CC = /usr/bin/gcc
CPP = /usr/bin/g++

CFLAGS_32 = -m32 -O -g -Wall -Wno-format-extra-args
CFLAGS_64 = -m64 -O -g -Wall -Wno-format-extra-args
TKB_LIB = ../libtkb/export/libtkb.a
LIBS = $(TKB_LIB) -lpthread
INCLUDES = -I../libtkb/export

OBJS = penguin_weather.o
TARGET = libpenguinweather.a
PROGRAMS = test_penweather srv_penweather cln_penweather
EXTRA_CLEAN = $(PROGRAMS)
ARCH_ALL_TARGET = weather-all

include ../arch-library.mk

.PHONY: weather-all srv cln build-programs $(PROGRAMS)
weather-all:
	$(MAKE) BUILD_ARCH=32bit build-library build-programs

build-programs: $(PROGRAMS)
test: test_penweather
srv: srv_penweather
cln: cln_penweather

$(PROGRAMS): %: $(BUILD_DIR)/%
	install -C $< $@

$(addprefix $(BUILD_DIR)/,$(PROGRAMS)): $(BUILD_DIR)/%: $(BUILD_DIR)/%.o $(ARCH_OBJECTS) $(TKB_LIB)
	$(CPP) $(CFLAGS) $(CPPFLAGS) $(LDFLAGS) -o $@ $(filter %.o,$^) $(LIBS)

-include $(addprefix $(BUILD_DIR)/,$(addsuffix .d,$(PROGRAMS)))
