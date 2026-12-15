LDFLAGS = -m32 
VXI11_DIR = ../libvxi11
VXI11_LIB = $(VXI11_DIR)/libvxi11.a
TKB_LIB = ../libtkb/export/libtkb.a
LINK_DEPS = $(VXI11_LIB) $(TKB_LIB)
LIBS = $(LINK_DEPS) -ltirpc -lstdc++

CFLAGS = -O -g -Wall -m32 -I/usr/include/tirpc -fPIC
INCLUDES =
CCP = /usr/bin/g++
CC = /usr/bin/gcc

TARGET = srvSignalG
LIBRARY = libpenguin_signalG.a

OBJS = srvSignalG.o penguin_signalG.o

.PHONY: all test srv install clean
all: ${TARGET} ${LIBRARY}

${TARGET}: ${OBJS} $(LINK_DEPS)
	${CCP} ${LDFLAGS} -o $@ ${OBJS} ${LIBS}

$(VXI11_LIB): $(addprefix $(VXI11_DIR)/,Makefile vxi11.x vxi11.h vxi11_user.h vxi11_user.cc vxi11_clnt.c vxi11_xdr.c)
	$(MAKE) -C $(VXI11_DIR) libvxi11.a

$(TKB_LIB):
	$(MAKE) -C ../libtkb 32bit

${LIBRARY}: penguin_signalG.o
	ar rcs $@ penguin_signalG.o

.cpp.o:
	${CCP} ${CFLAGS} ${INCLUDES} -c $<

.c.o:
	${CC} ${CFLAGS} ${INCLUDES} -c $<

test: vxi11Test.o signalGTest.o ${LIBRARY} $(LINK_DEPS)
	${CCP} ${LDFLAGS} -o vxi11Test vxi11Test.o ${LIBS}
	${CCP} ${LDFLAGS} -o signalGTest signalGTest.o ${LIBRARY} ${LIBS}

srv: ${TARGET}

install: all

clean:
	/bin/rm -f core *.o *.BAK *.ti *.ii
	/bin/rm -f ${TARGET} ${LIBRARY}
