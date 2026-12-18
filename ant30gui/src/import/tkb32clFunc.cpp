/*!
\file tkb32clFunc.cpp
\date 2007.01.06
\author Y.Koide
\brief tkb32 Central Program Client Function
*/
#include <stdio.h>
#include <stdlib.h>
#include <memory.h>
#include <stddef.h>
#include <string.h>
#include "libtkb.h"
#include "tkb32clPort.h"
#include "tkb32clFunc.h"

typedef struct sParamTkb32cl{
/* 090616 out
  char ip[256];
  int port;
*/

/* 090616 moved to tParamTkb32clPort
  netClass_t* net;
*/
  tReq* req;
  tReq* reqRem;
  tReqRemote* rem;
  tAns* ans;
  tAnsState stat;
  bool hasLoadTemperature;
  LoadTemperatureStatus loadTemperature;
  bool hasWeatherSettings;
  WeatherSettingsStatus weatherSettings;
  bool hasEnvironmentDefaults;
  LoadTemperaturesStatus loadTemperatures;
  WeatherValues weatherDefaults;
  bool hasWeatherOverrides;
  WeatherOverridesStatus weatherOverrides;
  bool hasObservationStatus;
  ObservationStatus observationStatus;
  bool hasLoadWeatherTracking;
  LoadWeatherTracking loadWeatherTracking;
  bool hasPowerMeter;
  PowerMeterStatus powerMeter;
}tParamTkb32cl;

static tParamTkb32cl p;

/* 090616 moved to tkb32clPort.cpp
static int tkb32clFuncReq(tReq* req);
static int tkb32clFuncGetAns(tAns** ans);
*/
static int _tkb32clFuncReqObs(tReq* req, int reqFlg, tAns** ans, char* data, bool* acknowledged = NULL);
static int _tkb32clFuncReqRemote(tReqRemote* rem, tAns** ans, char* data);
/* 090616 out
static void setParam();
*/

int tkb32clFuncInit(){
  long size;

  uM2("Compile at %s %s", __DATE__, __TIME__);

  memset(&p, 0, sizeof(p));
  if(tkb32clPortInit()){
    return -1;
  }
/* 090616 moved to tkb32clPortInit()
  setParam();
  p.net = netclInit(p.ip, p.port);  
  if(!p.net){
    return -1;
  }
*/
  size = sizeof(p.req->size) + sizeof(p.req->reqVer) + sizeof(p.req->reqFlg) + sizeof(p.req->data);
  p.req = (tReq*)new unsigned char[size];
  size = sizeof(p.req->size) + sizeof(p.req->reqVer) + sizeof(p.req->reqFlg) + sizeof(tReqRemote);
  p.reqRem = (tReq*)new unsigned char[size];
  p.rem = (tReqRemote*)new unsigned char[sizeof(tReqRemote)];
  return 0;
}

int tkb32clFuncEnd(){
	tkb32clPortEnd();//090616 in
/* 090616 moved to tkb32clPortEnd()
  if(p.net){
    netclEnd(p.net);
    p.net = NULL;
  }
*/
  if(p.req){
    delete[] p.req;
    p.req = NULL;
  }
  if(p.reqRem){
    delete[] p.reqRem;
    p.reqRem = NULL;
  }
  if(p.rem){
    delete[] p.rem;
    p.rem = NULL;
  }
  if(p.ans){
    delete[] p.ans;
    p.ans = NULL;
  }
  return 0;
}

int tkb32clFuncReqInit(){
  long pSize, size;
  int ret;
  tReq* req;
  char data;
  const char* param;
  const size_t paramOffset = offsetof(tReq, data) + offsetof(tReqInit, param);

  //!Request initialize
  param = confGetAllKeyVal();
  pSize = strlen(param) + 1;
  size = paramOffset + pSize;
  req = (tReq*)new unsigned char[size];
  memset(req, 0, size);
  req->size = size;
  req->reqVer = TKB32_REQ_VER;
  req->reqFlg = 1;//initialize
  ((tReqInit*)&(req->data))->paramSize = pSize;
  
  // param is the first byte of a variable-length payload.
  memcpy((unsigned char*)req + paramOffset, param, pSize);
  ret = tkb32clPortReq(req);
  if(ret){
    uM1("tkb32clFuncReqInit(); tkb32clPortReq(); error %d", ret);
    delete[] req;
    return ret;
  }

  //!Check
  ret = tkb32clPortGetAns(&p.ans);
  delete[] req;
  if(ret || p.ans->ansFlg != 1 || p.ans->size != offsetof(tAns, data) + 1){
    return ret ? ret : -1;
  }
  data = p.ans->data;
  if(data){
    uM1("init reject return=%d", (int)data);
  }
  else{
    uM("init accept");
  }
  return (int)data;
}

static int requestStatus(int flags){
  long size;
  int ret;

  //!Request status
  size = sizeof(p.req->size) + sizeof(p.req->reqVer) + sizeof(p.req->reqFlg) + sizeof(p.req->data);
  memset(p.req, 0, size);
  p.req->size = size;
  p.req->reqVer = TKB32_REQ_VER;
  p.req->reqFlg = 0;//Status
  *reinterpret_cast<unsigned char*>(&p.req->data) = static_cast<unsigned char>(flags);
  ret = tkb32clPortReq(p.req);
  uM1("tkb32clFuncReqStatus(); tkb32clPortReq(); return %d", ret);
  if(ret){
    return ret;
  }

  //!Get status
  ret = tkb32clPortGetAns(&p.ans);
  uM1("tkb32clFuncReqStatus(); tkb32clPortGetAns(); return %d", ret);
  if(ret){
    return ret;
  }
  const size_t statusSize = offsetof(tAns, data) + sizeof(tAnsState);
  return p.ans->ansFlg == 0 && (size_t)p.ans->size >= statusSize ? 0 : -1;
}

int tkb32clFuncReqStatus(){
  const size_t statusSize = offsetof(tAns, data) + sizeof(tAnsState);
  const size_t weatherOffset = statusSize + sizeof(p.loadTemperature);
  p.hasLoadTemperature = false;
  const size_t defaultsOffset = weatherOffset + sizeof(p.weatherSettings);
  p.hasWeatherSettings = false;
  p.hasEnvironmentDefaults = false;
  p.hasWeatherOverrides = false;
  p.hasObservationStatus = false;
  p.hasLoadWeatherTracking = false;
  p.hasPowerMeter = false;

  int ret = requestStatus(TKB32_STATUS_LOAD_TEMPERATURE | TKB32_STATUS_WEATHER |
                          TKB32_STATUS_ENVIRONMENT_DEFAULTS | TKB32_STATUS_INDEPENDENT_TEMPERATURES |
                          TKB32_STATUS_INDEPENDENT_WEATHER | TKB32_STATUS_OBSERVATION |
                          TKB32_STATUS_LOAD_WEATHER_TRACKING | TKB32_STATUS_POWER_METER);
  if(ret){
    return ret;
  }
  if((size_t)p.ans->size == statusSize){
    // Earlier servers only return the load extension when asked for it alone.
    ret = requestStatus(TKB32_STATUS_LOAD_TEMPERATURE);
    if(ret){
      return ret;
    }
  }

  memcpy(&p.stat, &p.ans->data, sizeof(tAnsState));
  const size_t replySize = p.ans->size;
  const size_t overridesOffset = defaultsOffset + sizeof(p.loadTemperatures) + sizeof(p.weatherDefaults);
  const size_t observationOffset = overridesOffset + sizeof(p.weatherOverrides);
  const size_t trackingOffset = observationOffset + sizeof(p.observationStatus);
  const size_t powerMeterOffset = trackingOffset + sizeof(p.loadWeatherTracking);
  p.hasPowerMeter = replySize == powerMeterOffset + sizeof(p.powerMeter);
  p.hasLoadWeatherTracking = replySize == powerMeterOffset || p.hasPowerMeter;
  p.hasObservationStatus = replySize == trackingOffset || p.hasLoadWeatherTracking;
  p.hasWeatherOverrides = replySize == observationOffset || p.hasObservationStatus;
  p.hasEnvironmentDefaults = replySize == overridesOffset || p.hasWeatherOverrides;
  if(replySize == weatherOffset || replySize == defaultsOffset || p.hasEnvironmentDefaults){
    memcpy(&p.loadTemperature, (const unsigned char*)p.ans + statusSize,
           sizeof(p.loadTemperature));
    p.hasLoadTemperature = true;
  }
  if(replySize == defaultsOffset || p.hasEnvironmentDefaults){
    memcpy(&p.weatherSettings, (const unsigned char*)p.ans + weatherOffset,
           sizeof(p.weatherSettings));
    p.hasWeatherSettings = true;
  }
  if(p.hasEnvironmentDefaults){
    const unsigned char* extra = (const unsigned char*)p.ans + defaultsOffset;
    memcpy(&p.loadTemperatures, extra, sizeof(p.loadTemperatures));
    memcpy(&p.weatherDefaults, extra + sizeof(p.loadTemperatures), sizeof(p.weatherDefaults));
  }
  if(p.hasWeatherOverrides){
    memcpy(&p.weatherOverrides, (const unsigned char*)p.ans + overridesOffset, sizeof(p.weatherOverrides));
  }
  if(p.hasObservationStatus){
    memcpy(&p.observationStatus, (const unsigned char*)p.ans + observationOffset, sizeof(p.observationStatus));
  }
  if(p.hasLoadWeatherTracking){
    memcpy(&p.loadWeatherTracking, (const unsigned char*)p.ans + trackingOffset, sizeof(p.loadWeatherTracking));
  }
  if(p.hasPowerMeter){
    memcpy(&p.powerMeter, (const unsigned char*)p.ans + powerMeterOffset, sizeof(p.powerMeter));
  }
  const tAnsState* s = &p.stat;
  char tmp[10240];
  sprintf(tmp,"status(); Status\nweath=%d trk=%d chop=%d fe=%d if1=%d if2=%d saacq=%d\n", s->weathState, s->trkState, s->chopState, s->feState, s->if1State, s->if2State, s->saacqState);
  sprintf(tmp + strlen(tmp), "Tamb=%6.2lf Pamb=%6.2lf Moi=%6.2lf WindD=%6.2lf WindAvg=%6.2lf WindMax=%6.2lf\n", s->weathData[0], s->weathData[1], s->weathData[2], s->weathData[3], s->weathData[4], s->weathData[5]);
  sprintf(tmp + strlen(tmp), "trkXY= %lf %lf\n", s->trkXY[0], s->trkXY[1]);
  sprintf(tmp + strlen(tmp), "trkP3AZEL= %lf %lf\n", s->trkP3AZEL[0], s->trkP3AZEL[1]);
  sprintf(tmp + strlen(tmp), "trkRAZEL= %lf %lf\n", s->trkRAZEL[0], s->trkRAZEL[1]);
  sprintf(tmp + strlen(tmp), "trkEAZEL= %lf %lf\n", s->trkEAZEL[0], s->trkEAZEL[1]);
  sprintf(tmp + strlen(tmp), "trkTracking %d\n", s->trkTracking);
  sprintf(tmp + strlen(tmp), "trkPof= %lf %lf\n", s->trkPof[0], s->trkPof[1]);
  sprintf(tmp + strlen(tmp), "chopStat=%d chopMoter=%d chopTemp1=%6.2lf chopTemp1=%6.2lf\n", s->chopStat, s->chopMoter, s->chopTemp1, s->chopTemp2);
  sprintf(tmp + strlen(tmp), "feK=%6.2lf fePa=%6.2e\n", s->feK, s->fePa);
  sprintf(tmp + strlen(tmp), "Cmd if1 Freq=%eHz Amp=%6.2lf Att=%6.2lf\n", s->if1PFreq, s->if1PAmp, s->if1PAtt);
  sprintf(tmp + strlen(tmp), "Cmd if2 Freq=%eHz Amp=%6.2lf\n", s->if2PFreq, s->if2PAmp);
  sprintf(tmp + strlen(tmp), "saExe=%d saErr=%d saTsys=%6.2e saTotPow=%6.2e\n", s->saacqExe, s->saacqErr, s->saacqTsys, s->saacqTotPow);
  printf("%s \n", tmp);
  return 0;
}

/*! \fn tkb32clFuncReqPosoff(double* posoff)
\brief ポインティングオフセットの設定
\param[in] posoff ポインティングオフセット X Y [sec]
\return 0:Success other:失敗
*/
int tkb32clFuncReqPosoff(double* posoff){
  int ret;
  char data;

  //!Request Set Position Offset
  memset(p.rem, 0, sizeof(tReqRemote));
  p.rem->trkReq = 2;//Position offset
  p.rem->trkPof[0] = posoff[0];
  p.rem->trkPof[1] = posoff[1];
  ret = _tkb32clFuncReqRemote(p.rem, &p.ans, &data);
  return ret;
}

int tkb32clFuncReqTrkStop(){
  int ret;
  char data;

  //!Request Trcking stop
  memset(p.rem, 0, sizeof(tReqRemote));
  p.rem->trkReq = 4;
  ret = _tkb32clFuncReqRemote(p.rem, &p.ans, &data);
  return ret;
}

int tkb32clFuncReqUnStow(){
  int ret;
  char data;

  //!Request UnStow
  memset(p.rem, 0, sizeof(tReqRemote));
  p.rem->trkReq = 8;//UnStow
  ret = _tkb32clFuncReqRemote(p.rem, &p.ans, &data);
  return ret;
}

int tkb32clFuncReqStow(){
  int ret;
  char data;

  //!Request Stow
  memset(p.rem, 0, sizeof(tReqRemote));
  p.rem->trkReq = 16;//Stow
  ret = _tkb32clFuncReqRemote(p.rem, &p.ans, &data);
  return ret;
}

int tkb32clFuncReqProgramTracking(){
  int ret;
  char data;

  //!Request ProgramTracking
  memset(p.rem, 0, sizeof(tReqRemote));
  p.rem->trkReq = 32;//Program tracking
  ret = _tkb32clFuncReqRemote(p.rem, &p.ans, &data);
  return ret;
}

int tkb32clFuncReqACUStandby(){
  int ret;
  char data;

  //!Request ProgramTracking
  memset(p.rem, 0, sizeof(tReqRemote));
  p.rem->trkReq = 64;//ACU Standby
  ret = _tkb32clFuncReqRemote(p.rem, &p.ans, &data);
  return ret;
}

int tkb32clFuncReqDriveUnLock(){
  int ret;
  char data;

  //!Request Drive UnLock
  memset(p.rem, 0, sizeof(tReqRemote));
  p.rem->trkReq = 128;//ACU Drive UnLock
  ret = _tkb32clFuncReqRemote(p.rem, &p.ans, &data);
  return ret;
}

int tkb32clFuncReqDriveLock(){
  int ret;
  char data;

  //!Request Drive Lock
  memset(p.rem, 0, sizeof(tReqRemote));
  p.rem->trkReq = 256;//ACU Drive Lock
  ret = _tkb32clFuncReqRemote(p.rem, &p.ans, &data);
  return ret;
}

int tkb32clFuncReqTrkStart(){
  int ret;
  char data;

  //!Request Tracking Start
  memset(p.rem, 0, sizeof(tReqRemote));
  p.rem->trkReq = 512;//Tracking Start
  ret = _tkb32clFuncReqRemote(p.rem, &p.ans, &data);
  return ret;
}

int tkb32clFuncReqRclose(){
  int ret;
  char data;

  //!Request Set R close
  memset(p.rem, 0, sizeof(tReqRemote));
  p.rem->chopReq = 1;//close
  ret = _tkb32clFuncReqRemote(p.rem, &p.ans, &data);
  return ret;
}

int tkb32clFuncReqRopen(){
  int ret;
  char data;

  //!Request Set R open
  memset(p.rem, 0, sizeof(tReqRemote));
  p.rem->chopReq = 2;//open
  ret = _tkb32clFuncReqRemote(p.rem, &p.ans, &data);
  return ret;
}

int tkb32clFuncReqRorigine(){
  int ret;
  char data;
  
  //!Request Set R origine
  memset(p.rem, 0, sizeof(tReqRemote));
  p.rem->chopReq = 3;//origine
  ret = _tkb32clFuncReqRemote(p.rem, &p.ans, &data);
  return ret;
}

int tkb32clFuncReqRstop(){
  int ret;
  char data;

  //!Request Set R stop
  memset(p.rem, 0, sizeof(tReqRemote));
  p.rem->chopReq = 4;//stop
  ret = _tkb32clFuncReqRemote(p.rem, &p.ans, &data);
  return ret;
}

int tkb32clFuncReqSetLo1Freq(double freq){
  int ret;
  char data;

  //!Request Set Lo1 Freq
  memset(p.rem, 0, sizeof(tReqRemote));
  p.rem->if1Req |= 1;//SetFreq
  p.rem->if1Freq = freq;
  ret = _tkb32clFuncReqRemote(p.rem, &p.ans, &data);
  return ret;
}

int tkb32clFuncReqSetLo1Amp(double amp){
  int ret;
  char data;

  //!Request Set Lo1 Amp
  memset(p.rem, 0, sizeof(tReqRemote));
  p.rem->if1Req |= 2;//SetAmp
  p.rem->if1Amp = amp;
  ret = _tkb32clFuncReqRemote(p.rem, &p.ans, &data);
  return ret;
}

int tkb32clFuncReqSetLo1Att(double att){
  int ret;
  char data;

  //!Request Set Lo1 Att
  memset(p.rem, 0, sizeof(tReqRemote));
  p.rem->if1Req |= 4;//SetAtt
  p.rem->if1Att = att;
  ret = _tkb32clFuncReqRemote(p.rem, &p.ans, &data);
  return ret;
}

int tkb32clFuncReqSetLo2Freq(double freq){
  int ret;
  char data;

  //!Request Set Lo2 Freq
  memset(p.rem, 0, sizeof(tReqRemote));
  p.rem->if2Req |= 1;//SetFreq
  p.rem->if2Freq = freq;
  ret = _tkb32clFuncReqRemote(p.rem, &p.ans, &data);
  return ret;
}

int tkb32clFuncReqSetLo2Amp(double amp){
  int ret;
  char data;

  //!Request Set Lo2 Amp
  memset(p.rem, 0, sizeof(tReqRemote));
  p.rem->if2Req |= 2;//SetAmp
  p.rem->if2Amp = amp;
  ret = _tkb32clFuncReqRemote(p.rem, &p.ans, &data);
  return ret;
}

int tkb32clFuncReqSetSaIntegTime(double time){
  int ret;
  char data;

  //!Request Set Sa integ time
  memset(p.rem, 0, sizeof(tReqRemote));
  p.rem->saacqReq |= 1;//Set integ time
  //p.rem->saacqInteg = time;
  ret = _tkb32clFuncReqRemote(p.rem, &p.ans, &data);
  return ret;
}

int tkb32clFuncReqSaStart(int OnOffR){
  int ret;
  char data;
  if(OnOffR < 0 || OnOffR > 2){
    return -101;
  }
  //!Request Saacq Start
  memset(p.rem, 0, sizeof(tReqRemote));
  p.rem->saacqReq |= 2;//Start integ
  p.rem->saacqOnOffR = OnOffR;
  ret = _tkb32clFuncReqRemote(p.rem, &p.ans, &data);
  return ret;
}

int tkb32clFuncReqSaStop(){
  int ret;
  char data;

  //!Request Saacq Stop
  memset(p.rem, 0, sizeof(tReqRemote));
  p.rem->saacqReq |= 4;//Stop integ
  ret = _tkb32clFuncReqRemote(p.rem, &p.ans, &data);
  return ret;
}

const ObservationStatus* tkb32clFuncGetObservationStatus(){
  return p.hasObservationStatus ? &p.observationStatus : NULL;
}

int tkb32clFuncReqStartObsWithStatus(int finite, int* result){
  if(!p.hasObservationStatus){
    return -1;
  }
  char reply;
  bool acknowledged = false;
  const int request = finite ? TKB32_REQ_START_FINITE_OBSERVATION : 3;
  const int code = _tkb32clFuncReqObs(p.req, request, &p.ans, &reply, &acknowledged);
  if(!acknowledged){
    return code;
  }
  *result = code;
  return 0;
}

int tkb32clFuncReqStartObs(){
  int ret;
  char data;

  //!Request start observation
  ret = _tkb32clFuncReqObs(p.req, 3, &p.ans, &data);//3:Start obs
  if(ret){
    uM1("tkb32clFuncReqStartObs(); _tkb32clFuncReqObs(); error %d", ret);
  }
  return ret;
}

int tkb32clFuncReqStopObs(){
  int ret;
  char data;

  //!Request stop obs
  ret = _tkb32clFuncReqObs(p.req, 4, &p.ans, &data);//4:Stop obs
  if(ret){
    uM1("tkb32clFuncReqStopObs(); _tkb32clFuncReqObs(); error %d", ret);
  }
  return ret;
}

int tkb32clFuncReqEnd(){
  int ret;
  char data;

  //!Request end
  ret = _tkb32clFuncReqObs(p.req, 5, &p.ans, &data);//5:End obs
  return ret;
}


const tAnsState* tkb32clFuncGetAnsData(){
  return (const tAnsState*)&p.stat;
}

const PowerMeterStatus* tkb32clFuncGetPowerMeter(){
  return p.hasPowerMeter ? &p.powerMeter : NULL;
}

/* 090616 moved to tkb32clPort.cpp
int tkb32clFuncReq(tReq* req){
  int ret;
  
  //!Request
  req->reqVer = TKB32_REQ_VER;
  ret = netclWrite(p.net, (const unsigned char*)req, req->size);
  if(ret <= 0){
    uM1("tkb32clFuncReq(); netclWrite(); error %d", ret);
    return -101;
  }
  return 0;
}

int tkb32clFuncGetAns(tAns** ans){
  long ansSize;
  long size;
  int ret;
  unsigned char* buf;

  //!Get Answer
  ret = netclRead(p.net, (unsigned char*)&ansSize, sizeof(long));
  size = sizeof(long);
  if(ansSize <= 0){
    return -1;
  }
  buf = new unsigned char[ansSize];
  memset(buf, 0, ansSize);
  *((long*)buf) = ansSize;
  for(int i=0; size < ansSize && i < 10; i++){
    ret = netclRead(p.net, buf + size, ansSize - size);
    if(ret < 0){
      uM1("tkb32clFuncGetAns(); netclRead(); error %d", ret);
      delete[] buf;
      return -101;
    }
    size += ret;
    tmSleepMSec(1);//10msec待ってデータを更新する
  }
  if(size != ansSize){
    uM2("tkb32clFuncGetAns(); buf size error size=%ld ansSize=%ld", size, ansSize);
    delete[] buf;
    return -101;
  }

  int ver = ((tAns*)buf)->ansVer;
  if(ver != TKB32_ANS_VER){
    uM2("tkb32clFuncGetAns(); ansVer(%d) != TKB32_ANS_VER(%d) error!!", ver, TKB32_ANS_VER);
    delete[] buf;
    return -101;
  }
  
  if(*ans){
    delete[] *ans;
    *ans = NULL;
  }
  *ans = (tAns*)buf;

  return 0;
}
*/

int _tkb32clFuncReqObs(tReq* req, int reqFlg, tAns** ans, char* data, bool* acknowledged){
  long size;
  int ret;

  size = sizeof(p.req->size) + sizeof(p.req->reqVer) + sizeof(p.req->reqFlg) + sizeof(p.req->data);
  memset(req, 0, size);
  req->size = size;
  req->reqFlg = reqFlg;
  ret = tkb32clPortReq(req);
  if(ret){
    uM2("_tkb32clFuncReqObs(); tkb32clPortReq(); reqFlg = %d ret = %d", reqFlg, ret);
    return ret;
  }

  ret = tkb32clPortGetAns(ans);
  if(ret){
    uM1("_tkb32clFuncReqObs(); tkb32clPortGetAns(); return %d", ret);
    return ret;
  }
  if((*ans)->ansFlg != reqFlg || (*ans)->size != offsetof(tAns, data) + 1){
    return -1;
  }
  if(acknowledged) *acknowledged = true;
  *data = (*ans)->data;
  if(*data){
    uM2("_tkb32clFuncReqObs(); ansFlg = %d ret = %d reject!!", (*ans)->ansFlg, *data);
    return (int)(*data);
  }
  else{
    uM1("_tkb32clFuncReqObs(); ansFlg = %d accept", (*ans)->ansFlg);
  }
  return 0;
}

const LoadTemperatureStatus* tkb32clFuncGetLoadTemperature(){
  return p.hasLoadTemperature ? &p.loadTemperature : NULL;
}

const WeatherSettingsStatus* tkb32clFuncGetWeatherSettings(){
  return p.hasWeatherSettings ? &p.weatherSettings : NULL;
}

const LoadTemperaturesStatus* tkb32clFuncGetLoadTemperatures(){
  return p.hasEnvironmentDefaults ? &p.loadTemperatures : NULL;
}

const LoadWeatherTracking* tkb32clFuncGetLoadWeatherTracking(){
  return p.hasLoadWeatherTracking ? &p.loadWeatherTracking : NULL;
}

const WeatherValues* tkb32clFuncGetWeatherDefaults(){
  return p.hasEnvironmentDefaults ? &p.weatherDefaults : NULL;
}

const WeatherOverridesStatus* tkb32clFuncGetWeatherOverrides(){
  return p.hasWeatherOverrides ? &p.weatherOverrides : NULL;
}

template<typename Settings>
static int sendSettings(int requestFlag, const Settings& settings){
  const size_t offset = offsetof(tReq, data);
  alignas(tReq) unsigned char packet[offset + sizeof(settings)] = {};
  tReq* request = (tReq*)packet;
  request->size = sizeof(packet);
  request->reqFlg = requestFlag;
  memcpy(packet + offset, &settings, sizeof(settings));

  if(tkb32clPortReq(request) || tkb32clPortGetAns(&p.ans) ||
     p.ans->ansFlg != requestFlag ||
     p.ans->size != offsetof(tAns, data) + 1){
    return -1;
  }
  return p.ans->data;
}

int tkb32clFuncSetLoadTemperature(int mode, double kelvin){
  if(tkb32clFuncReqStatus() || !p.hasLoadTemperature){
    return -1;
  }
  const LoadTemperatureRequest settings = {kelvin, mode, 0};
  return sendSettings(TKB32_REQ_SET_LOAD_TEMPERATURE, settings);
}

int tkb32clFuncSetLoadTemperatures(const LoadTemperaturesRequest* settings){
  if(tkb32clFuncReqStatus() || !p.hasEnvironmentDefaults ||
     (settings->mode == LOAD_TEMPERATURE_INDEPENDENT &&
      p.loadTemperatures.mode != LOAD_TEMPERATURE_INDEPENDENT)){
    return -1;
  }
  return sendSettings(TKB32_REQ_SET_LOAD_TEMPERATURES, *settings);
}

int tkb32clFuncSetLoadWeatherTracking(const LoadWeatherTrackingRequest* settings){
  if(tkb32clFuncReqStatus() || !p.hasLoadWeatherTracking){
    return -1;
  }
  return sendSettings(TKB32_REQ_SET_LOAD_WEATHER_TRACKING, *settings);
}

int tkb32clFuncSetWeather(const WeatherSettingsRequest* settings){
  if(tkb32clFuncReqStatus() || !p.hasWeatherSettings ||
     (settings->mode == WEATHER_INDEPENDENT && !p.hasWeatherOverrides)){
    return -1;
  }
  return sendSettings(TKB32_REQ_SET_WEATHER, *settings);
}

int _tkb32clFuncReqRemote(tReqRemote* rem, tAns** ans, char* data){
  long size;
  int ret;

  size = sizeof(p.req->size) + sizeof(p.req->reqVer) + sizeof(p.req->reqFlg) + sizeof(tReqRemote);
  memset(p.reqRem, 0, size);
  p.reqRem->size = size;
  p.reqRem->reqFlg = 2;//Remote
  memcpy(&p.reqRem->data, rem, sizeof(tReqRemote));
  ret = tkb32clPortReq(p.reqRem);
  if(ret){
    uM1("_tkb32clFuncReqRemote(); tkb32clPortReq(); ret = %d", ret);
    return ret;
  }

  ret = tkb32clPortGetAns(ans);
  if(ret){
    uM1("_tkb32clFuncReqRemote(); tkb32clPortGetAns(); return %d", ret);
    return ret;
  }
  if((*ans)->ansFlg != 2 || (*ans)->size != offsetof(tAns, data) + 1){
    return -1;
  }
  *data = (*ans)->data;
  if(*data){
    uM2("_tkb32clFuncReqRemote(); ansFlg = %d ret = %d reject!!", (*ans)->ansFlg, *data);
    return (int)(*data);
  }
  else{
    uM1("_tkb32clFuncReqRemote(); ansFlg = %d accept", (*ans)->ansFlg);
  }
  return 0;
}
/* 090616 out
void setParam(){
  if(confSetKey("tkb32ip"))
    strcpy(p.ip, confGetVal());
  if(confSetKey("tkb32port"))
    p.port = atoi(confGetVal());
  return;
}*/

