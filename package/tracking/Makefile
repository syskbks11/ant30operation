CC = /usr/bin/gcc
CPP = /usr/bin/g++

CFLAGS_32 = -m32 -O -g -Wall -Wno-format-extra-args
CFLAGS_64 = -m64 -O -g -Wall -Wno-format-extra-args
TRK_LIBS = ../cosmoslibs_ssl2+trk/lib/libtrk.a ../cosmoslibs_ssl2+trk/lib/libssl2.a
TKB_LIB = ../libtkb/export/libtkb.a
LIBS = $(TRK_LIBS) $(TKB_LIB) -lnsl -lm -lpthread -lgfortran
INCLUDES = -I../cosmoslibs_ssl2+trk/inc -I../libtkb/export

OBJS = glacier_celestialObject.o glacier_trackingInformation.o glacier_scanOffset.o penguin_tracking.o tracking_calculator.o
TARGET = libpenguintracking.a
EXTRA_CLEAN = tracking_calculator

include ../arch-library.mk

.PHONY: tracking_calculator
build-library: tracking_calculator

tracking_calculator: $(BUILD_DIR)/tracking_calculator
	install -C $< $@

$(BUILD_DIR)/tracking_calculator: $(ARCH_OBJECTS) $(TRK_LIBS) $(TKB_LIB)
	$(CPP) $(CFLAGS) $(CPPFLAGS) $(LDFLAGS) -o $@ $(ARCH_OBJECTS) $(LIBS)
