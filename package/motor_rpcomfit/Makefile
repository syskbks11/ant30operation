# Compiler settings
CC = /usr/bin/gcc
CPP = /usr/bin/g++

# Libraries
LIBS = ../libtkb/export/libtkb.a ../rpcomfit/librpcomfit.a

# Flag settings
CFLAGS_32 = -m32 -g -Wall -Wno-format-extra-args
CFLAGS_64 = -m64 -g -Wall -Wno-format-extra-args
INCLUDES = -I../libtkb/export/ -I../rpcomfit/

# Archive tool settings
AR = ar
ARFLAGS = rc

# Object files and target
OBJS = penguin_motor.o
TARGET = libpenguinmotor.a

TEST_PROGRAM = test_penmotor
include ../arch-library.mk
