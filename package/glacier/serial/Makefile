# Compiler settings
CC = /usr/bin/gcc
CPP = /usr/bin/g++

# Libraries
LIBS = ../../libcssl-0.9.4/libcssl.a

# Flag settings
CFLAGS_32 = -m32 -g -Wall
CFLAGS_64 = -m64 -g -Wall
INCLUDES =

# Archive tool settings
AR = ar
ARFLAGS = rc

# Object files and target
OBJS = glacier_serial.o
TARGET = libglacierserial.a

TEST_PROGRAM = test_glacier
TEST_DEPS = cssl-for-test
include ../../arch-library.mk

.PHONY: cssl-for-test
cssl-for-test:
	$(MAKE) -C ../../libcssl-0.9.4 $(BUILD_ARCH)
