#include "penguin_power.h"
#include <rpcomfit.h>
#include <fitprot.h>

int main() {
    penguin_power_t *power = penguin_power_init("192.168.11.3", 1);
    if (!power) {
        printf("Failed to initialize power meter\n");
        return -1;
    }

    printf("Power meter initialized with device ID: %d\n", power->pctrl->deviceid);

    penguin_power_end(power);
    return 0;
}
