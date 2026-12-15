#include <unistd.h>
#include "penguin_power.h"

int main(int argc, char *argv[]) {
    printf("This software is a test program for powermeter.\n");

    const bool once = argc == 4 && strcmp(argv[3], "--read-once") == 0;
    if (argc != 3 && !once) {
        printf("Usage: %s RPCOM_IPV4 DEVICE_ID [--read-once]\n", argv[0]);
        return -1;
    }

    penguin_power_t* ppenpwr = penguin_power_init(argv[1], penguin_power_device_id(argv[2]));
    if (!ppenpwr) {
        printf("penguin_power_init(); Error: Failed to initialize power meter\n");
        return -1;
    }

    printf("Power meter communication success!\n");
    if (once) {
        double dbm;
        const bool measured = penguin_power_read(ppenpwr, dbm);
        penguin_power_end(ppenpwr);
        if (!measured) {
            fprintf(stderr, "Power meter measurement unavailable.\n");
            return 1;
        }
        printf("%.2f dBm\n", dbm);
        return 0;
    }

    // ログファイル設定
    const char *log_dir = "log";
    if (access(log_dir, F_OK) == -1) {
        if (mkdir(log_dir, 0777) == -1) {
            perror("Error: Failed to create log directory");
            penguin_power_end(ppenpwr);
            return 1;
        }
    }

    // ログファイル名の設定
    char log_filename[256];
    get_current_time(log_filename, sizeof(log_filename));

    char full_log_filename[300];
    snprintf(full_log_filename, sizeof(full_log_filename), "%s/power-%s.log", log_dir, log_filename);

    FILE *logfile = fopen(full_log_filename, "w");
    if (!logfile) {
        perror("Error: Failed to open log file");
        penguin_power_end(ppenpwr);
        return 1;
    }
    printf("Log file created: %s\n", full_log_filename);

    while (1) {
        //タイムスタンプ用
        char current_time[64];
        get_current_time(current_time, sizeof(current_time));  // リアルタイムの時刻を取得

        float power_value = get_power(ppenpwr);
        if (power_value != -1) {
            fprintf(logfile, "%s, %f\n", current_time, power_value);
            fflush(logfile);
            printf("%s, %f\n", current_time, power_value);
        } else {
            printf("Error: Failed to retrieve power data.\n");
        }
        usleep(150000); //0.15秒 
    }

    fclose(logfile);
    penguin_power_end(ppenpwr);
    return 0;
}

