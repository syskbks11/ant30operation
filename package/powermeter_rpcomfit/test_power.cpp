#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <fcntl.h>
#include <termios.h>
#include <errno.h>
#include <time.h>
#include <sys/stat.h>

#define BUFFER_SIZE 256
#define DATA_INTERVAL_SEC 1  // データ取得間隔（秒）

// シリアルポートの設定
int configure_serial_port(const char *devfile) {
    int fd = open(devfile, O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd == -1) {
        perror("Failed to open serial port");
        return -1;
    }

    struct termios options;
    tcgetattr(fd, &options);  // 現在の設定を取得

    // ボーレート9600、パリティなし、データビット8、ストップビット1に設定
    cfsetispeed(&options, B9600);
    cfsetospeed(&options, B9600);
    options.c_cflag &= ~PARENB;    // パリティなし
    options.c_cflag &= ~CSTOPB;    // ストップビット1
    options.c_cflag &= ~CSIZE;
    options.c_cflag |= CS8;        // データビット8
    options.c_cflag |= CREAD | CLOCAL; // 受信有効、ローカル接続

    tcsetattr(fd, TCSANOW, &options); // 設定を適用
    return fd;
}

// シリアルポートからデータを読み取る関数
int read_serial(int fd, char *buffer, int size) {
    int bytes_read = read(fd, buffer, size - 1);
    if (bytes_read > 0) {
        buffer[bytes_read] = '\0';  // Null terminate the string
        return bytes_read;
    } else {
        return -1;  // エラーまたはデータなし
    }
}

// パワーメーターからデータを取得する関数
float get_power(int fd) {
    char buffer[BUFFER_SIZE];
    memset(buffer, 0, sizeof(buffer));

    // コマンド 'FETC?' を送信してデータを要求
    write(fd, "FETC?\r\n", 7);
    sleep(1);  // データの取得まで待機

    // シリアルポートからレスポンスを読み取る
    if (read_serial(fd, buffer, sizeof(buffer)) > 0) {
        // 無効なレスポンス（'-'または空文字）の場合は無視してリトライ
        if (strcmp(buffer, "-") == 0 || strlen(buffer) == 0) {
            printf("Received invalid response, retrying...\n");
            return -1;  // 無効なデータの場合は再試行
        }

        // レスポンスの前後に余分な空白や改行を削除
        char *end = buffer + strlen(buffer) - 1;
        while (end >= buffer && (*end == '\n' || *end == '\r' || *end == ' ')) {
            *end-- = '\0';
        }

        // パワー値に変換
        char *endptr;
        float power_value = strtof(buffer, &endptr);
        if (*endptr == '\0') {
            return power_value;
        } else {
            printf("Error: Could not convert response '%s' to float.\n", buffer);
            return -1;
        }
    }

    return -1;  // 読み取りエラー
}

// 現在の日時を取得する関数
void get_current_time(char *buffer, int size) {
    time_t t = time(NULL);
    struct tm tm = *localtime(&t);
    snprintf(buffer, size, "%04d%02d%02d%02d%02d%02d",
             tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
             tm.tm_hour, tm.tm_min, tm.tm_sec);
}

int main() {
    // Powermeterのシリアルポートを開く
    const char *devfile = "/dev/ttyUSB0";  // 例として/dev/ttyUSB0を使用
    int fd = configure_serial_port(devfile);
    if (fd == -1) {
        return 1;
    }

    // ログファイルを保存するディレクトリの作成
    const char *log_dir = "log";
    if (access(log_dir, F_OK) == -1) {
        if (mkdir(log_dir, 0777) == -1) {
            perror("Failed to create log directory");
            close(fd);
            return 1;
        }
    }

    // ログファイルの名前に現在の日時を使用
    char log_filename[256];
    get_current_time(log_filename, sizeof(log_filename));

    // 'power-' をログファイル名の先頭に追加
    char full_log_filename[300];
    snprintf(full_log_filename, sizeof(full_log_filename), "%s/power-%s.log", log_dir, log_filename);

    FILE *logfile = fopen(full_log_filename, "a");
    if (!logfile) {
        perror("Failed to open log file");
        close(fd);
        return 1;
    }

    // パワーメーターからデータを取得してログファイルに書き込む
    while (1) {
        float power_value = get_power(fd);

        if (power_value != -1) {
            // 時刻とともにログファイルに書き込む
            char current_time[20];
            get_current_time(current_time, sizeof(current_time));
            fprintf(logfile, "%s, %.2f\n", current_time, power_value);
            fflush(logfile);  // ログを即座に書き込む

            // コンソールにも表示
            printf("%s, %.2f\n", current_time, power_value);
        }

        sleep(DATA_INTERVAL_SEC);  // 定義したデータ取得間隔で待機
    }

    fclose(logfile);
    close(fd);
    return 0;
}

