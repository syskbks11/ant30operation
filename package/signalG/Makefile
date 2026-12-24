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

PROGRAMS = srv_signalgen cln_signalgen test_signalgen
LIBRARY = libpenguin_signalG.a

SERVER_OBJECTS = srv_signalgen.o penguin_signalG.o

.PHONY: all test srv install clean srvSignalG signalGTest
all: $(PROGRAMS) srvSignalG signalGTest $(LIBRARY)

srv_signalgen.o: if1Protocol.h
srv_signalgen.o cln_signalgen.o signalgenStatus.o: signalgenStatus.h
srv_signalgen.o test_signalgen.o penguin_signalG.o: penguin_signalG.h

srv_signalgen: $(SERVER_OBJECTS) $(LINK_DEPS)
	$(CCP) $(LDFLAGS) -o $@ $(SERVER_OBJECTS) $(LIBS) -pthread

cln_signalgen: cln_signalgen.o signalgenStatus.o
	$(CCP) $(LDFLAGS) -o $@ $^

test_signalgen: test_signalgen.o $(LIBRARY) $(LINK_DEPS)
	$(CCP) $(LDFLAGS) -o $@ test_signalgen.o $(LIBRARY) $(LIBS)

srvSignalG: srv_signalgen
	ln -sfn srv_signalgen $@

signalGTest: test_signalgen
	ln -sfn test_signalgen $@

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

test: test_signalgen signalGTest vxi11Test

vxi11Test: vxi11Test.o $(LINK_DEPS)
	$(CCP) $(LDFLAGS) -o $@ vxi11Test.o $(LIBS)

srv: srv_signalgen srvSignalG

install: all

clean:
	/bin/rm -f core *.o *.BAK *.ti *.ii
	/bin/rm -f $(PROGRAMS) srvSignalG signalGTest vxi11Test $(LIBRARY)
