#ifndef INCLUDE_GUARD_UUID_54087d9f_9fe3_40ad_b418_5b749f8c5633
#define INCLUDE_GUARD_UUID_54087d9f_9fe3_40ad_b418_5b749f8c5633
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <termios.h>
#include <stdint.h>

#include "penguin_weather.h"

#define BUF_LEN 100000


/*
 * singleton, since we have only one chopper motor. 
 */
typedef struct penguin_weather_s{
  int id;
  char message[256];
}penguin_weather_t;

static penguin_weather_t p;

static int _receive(int id);
//static int _send_receive(int id, char* buf, const unsigned int bufSize);
static int _send_receive(const char* cmd, int length);
static void _buffered_write(int id, const char* buf, const unsigned int size);
static int _send_frame(char const* cmd, int length);
static int _receive_more(int id, int length);
static int _messageState(int received);

int penguin_weather_init(const char* devName){
  /* open device file */
  const int fd = open(devName,O_RDWR | O_NOCTTY);// open as readable/writable w/o tty operation
  if(fd<0){
    perror(devName);
    return -1;
  }
  // printf("%s opened as a penguin_weather.\n", devName);

  /* configure the port */
  struct termios tio, oldtio;
  tcgetattr(fd, &oldtio);

  memset(&tio,0,sizeof(tio));
  tio.c_cflag = CS8 | CLOCAL | CREAD;
  tio.c_oflag = 0;// raw mode
  tio.c_lflag = 0;// no echo
  tio.c_iflag = IGNPAR;

  tio.c_cc[VTIME] = 100;

  cfsetispeed(&tio, B19200);
  cfsetospeed(&tio, B19200);

  tcflush(fd, TCIFLUSH);
  tcflush(fd, TCOFLUSH);
  tcsetattr(fd,TCSANOW,&tio);

  p.id = fd;
  memset(p.message, 0, 256);
  return 0;
}

int penguin_weather_end(){
  if(close(p.id))
    printf("some trouble when close.");

  return 0;
}


int penguin_weather_getData(double* res){
  //static double res[3];

  if(penguin_weather_send_simple_command(0x33, 0x00)){
    printf("penguin_weather_getData(); send_simple_command failed.\n");
    return 1;
  }

  int len = penguin_weather_receive();
  if(len != 26){
    printf("penguin_weather_getData(); received data size (%d) is not expected value(26).\n", len);
    if(len < 11)
      return 1;
  }
  uint16_t rawTemp, rawHum, rawPre;
  memcpy(&rawTemp, p.message+5, sizeof(uint16_t));
  memcpy(&rawHum, p.message+7, sizeof(uint16_t));
  memcpy(&rawPre, p.message+9, sizeof(uint16_t));
  res[0] = (double)(rawTemp-1000)/10.0;//temperature [deg C]
  res[1] = (double)(rawHum-1000)/10.0;//humidity [%]
  res[2] = (double)rawPre/10.0;//pressure [hPa]

  return 0;
}

int penguin_weather_send_simple_command(char cmd, char subCmd){
  // printf("penguin_weather_send_command(%02X, %02X)\n", cmd, subCmd);
  char frame[256];
  frame[0] = 0x00;
  frame[1] = 0x01;
  frame[2] = cmd;
  frame[3] = subCmd;
  frame[4] = 0x04;
  frame[5] = 0x00;
  frame[6] = 0x00;
  frame[7] = 0x00;
  frame[8] = 0x00;
  frame[9] = 0x00;

  unsigned char sum = 0;
  int i;
  for ( i=1; i < 5; i ++ ){
    sum += frame[i];
  }
  frame[10] = (char)sum;
  frame[11] = 0x00;

  return _send_frame(frame, 12);

}

int penguin_weather_send_frame(const char* cmd, int length){
  // printf("penguin_weather_send_command(%s, %d)\n", cmd, length);
  return _send_frame(cmd, length);
}

int _send_frame(const char* cmd, int length){
  // int len = strlen(cmd);
  _buffered_write(p.id, cmd, length);
  return 0;
}


int penguin_weather_receive(){
  memset(p.message, 0, sizeof(p.message));
  int res = _receive(p.id);
  for(int i = 0; res >= 0; ++i){
    int state = _messageState(res);
    if(state != 0)
      return state < 0 ? -1 : res;
    if(i == 4 || res == sizeof(p.message)){
      printf("penguin_weather_receive(); timeout.\n");
      fflush(stdout);
      return -1;
    }
    usleep(1000*10);
    res = _receive_more(p.id, res);
  }
  return res;
}

char* penguin_weather_getMassage(){
  return p.message;
}

int _messageState(int received){
  if(received < 5)
    return 0;
  if(p.message[0] != 0x01)
    return 0;
  if(p.message[1] == 0x00)
    return 0;
  if(p.message[2] == 0x00)
    return 0;
  if(p.message[3] == 0x00 && p.message[4] == 0x00)
    return 0;

  uint16_t num;
  memcpy(&num, p.message+3, sizeof(uint16_t));
  if(num > sizeof(p.message) - 7)
    return -1;
  if(received < num + 7)
    return 0;
  if(p.message[num+5] == 0x00 && p.message[num+6] == 0x00)
    return 0;
  return 1;
}


void penguin_weather_awake(){
  _buffered_write(p.id, "\x00", 1);
}


void _buffered_write(int id, const char* buf, const unsigned int size){
  // printf("_buffered_write(%d)\n", id);

  const char *p = buf;
  const char * const endp = p + size;

  while (p < endp) {
    int num_bytes = write(id, p, endp - p);
    if (num_bytes < 0) {
      perror("write failed");
      break;
    }
    p += num_bytes;
  }

}

int _send_receive(const char* cmd, int length){
  // printf("_send_receive(%s)\n", cmd);

  int ret = _send_frame(cmd, length);
  if(ret){
    printf("_send_receive(); send failed.\n");
    return ret;
  }
  return _receive(p.id);
}

int _receive(int id){
  // printf("_receive(%d)\n", id);
  int len;                            //  受信データ数（バイト）
  p.message[0] = 0;//090218 in
  // ここで受信待ち
  len = read(id, p.message, 256);
  //printf("%s\n", "data recieved. ");
  if(len < 0){
    perror("send_receive(): IO error!");
    return len;
  }
  // 受信したデータを 16進数形式で表示 
  /*
    int i;   
    for(i=0; i<len; i++){
    //           printf("%02X ",p.message[i]);
    printf("%02x,",p.message[i]);
    }
  */
  // buf[0] = 'x';
  /* 受信したデータ*/
  /*
    p.message[len] = 0;
    printf("[]%s:%d\n", p.message, len);
  */
  return len;
  //return 0;

}

int _receive_more(int id, int length){
  //	printf("_receive_more(%d, %d)\n", id, length);
  int len;                            //  受信データ数（バイト）
  // ここで受信待ち
  len = read(id, p.message+length, 256-length);
  //printf("%s\n", "data recieved. ");
  if(len < 0){
    perror("send_receive(): IO error!");
    return len;
  }
  // 受信したデータを 16進数形式で表示 
  /*
    int i;   
    for(i=0; i<len; i++){
    printf("%02X ",p.message[length+i]);
    }
  */
  //buf[0] = 'x';
  /* 受信したデータ*/
  /*
    p.message[length+len] = 0;
    printf("[]%s:%d\n", p.message, len);
  */
  return length+len;
}
#endif

