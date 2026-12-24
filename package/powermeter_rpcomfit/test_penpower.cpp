#include "penguin_power.h"

int main(int argc, char** argv){
  const bool legacyReadOnce = argc == 4 && strcmp(argv[3], "--read-once") == 0;
  if(argc != 3 && !legacyReadOnce){
    fprintf(stderr, "Usage: %s RPCOM_IPV4 DEVICE_ID\n", argv[0]);
    return 2;
  }

  penguin_power_t* meter = penguin_power_init(argv[1], penguin_power_device_id(argv[2]));
  if(!meter){
    fprintf(stderr, "Could not open the RP-COM power meter. Check the IPv4 address and device ID.\n");
    return 1;
  }

  double dbm;
  const char* error = nullptr;
  const bool measured = penguin_power_read(meter, dbm, &error);
  penguin_power_end(meter);
  if(!measured){
    fprintf(stderr, "Power meter measurement unavailable: %s.\n", error);
    return 1;
  }
  printf("%.2f dBm\n", dbm);
  return 0;
}
