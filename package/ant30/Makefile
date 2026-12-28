# Compiler settings
CC =/usr/bin/gcc
CCP =/usr/bin/g++

# Libraries
LIBS = ../tracking/libpenguintracking.a \
       -L../cosmoslibs_ssl2+trk/lib -ltrk -lssl2 \
       ../libtkb/export/libtkb.a \
       $(MOTOR_LIBS) \
       ../weather/libpenguinweather.a \
       ../glacier/serial/libglacierserial.a \
       ../libcssl-0.9.4/libcssl.a \
       ../signalG/libpenguin_signalG.a \
       ../libvxi11/libvxi11.a \
       -L/usr/lib -lnsl -lm -lc -lpthread -lgfortran -ltirpc -lstdc++

# Flag settings
CFLAGS_32 = -m32 -O -g -Wno-format-extra-args
CFLAGS_64 = -m64 -O -g -Wall -Wno-format-extra-args
CFLAGS = $(CFLAGS_32)
LDFLAGS =
INCLUDES = -I../cosmoslibs_ssl2+trk/inc \
           -I../rpcomfit \
           -I/usr/include

# Object files and target
TELEMETRY_OBJS = weatherClient.o frontendWire.o powermeterWire.o
MOTOR_LIBS = ../motor_rpcomfit/libpenguinmotor.a ../rpcomfit/librpcomfit.a
OBJS = fitprot.o errno.o weath.o acu.o celestialObject.o scanTable.o instrument.o calcBoth.o trk.o chop.o loadTemperature.o powerMeter.o fe.o $(TELEMETRY_OBJS) signalgenStatus.o if.o be.o tkb32Func.o controlBoard.o tkb32Parser.o tkb32.o
TARGET = tkb32
MAKESCH = makeSch
TELEMETRY = cln_telemetry

# File to store the build type
BUILD_TYPE = .build_type

.PHONY: all 32bit 64bit test clean

# Default target: compile in 32bit mode
all: 32bit

loadTemperature.o weath.o be.o tkb32Func.o tkb32Parser.o: loadTemperature.h loadTemperatureProtocol.h
powerMeter.o tkb32Func.o tkb32Parser.o: powerMeter.h powerMeterProtocol.h
powerMeter.o cln_telemetry.o: ../powermeter_rpcomfit/powermeterWire.h
acu.o cln_telemetry.o: ../motor_rpcomfit/penguin_motor.h
if.o: ../signalG/if1Protocol.h ../signalG/signalgenStatus.h
if.o: lo1FrequencySettings.h ifCalcBoth.h
calcBoth.o: ifCalcBoth.h
tkb32Func.o: if.h tkb32Func.h
fe.o: fe.h ../frontend_rpcomfit/frontendWire.h
cln_telemetry.o: ../frontend_rpcomfit/frontendWire.h
weath.o weatherClient.o cln_telemetry.o: weatherClient.h weatherSettingsProtocol.h ../weather/data_penweather.h
weath.o tkb32Func.o tkb32Parser.o: weath.h weatherSettingsProtocol.h
tkb32Func.o tkb32Parser.o: tkb32ParserTkb32Func.h observationStatusProtocol.h
tkb32.o: tkb32Protocol.h deviceAccess.h tkb32Func.h
cln_telemetry.o: deviceAccess.h
cln_telemetry.o: ../signalG/signalgenStatus.h

# Compile in 32bit mode
32bit: CFLAGS = $(CFLAGS_32)
32bit: $(TARGET) $(MAKESCH) $(TELEMETRY)
	echo "32bit" > $(BUILD_TYPE)

# Compile in 64bit mode
64bit: CFLAGS = $(CFLAGS_64)
64bit: $(TARGET) $(MAKESCH) $(TELEMETRY)
	echo "64bit" > $(BUILD_TYPE)

# Create the executable
$(TARGET): compileDate.h $(OBJS) ../libtkb/export/libtkb.a $(MOTOR_LIBS)
	${CCP} ${CFLAGS} ${CPPFLAGS} ${LDFLAGS} -o $@ ${OBJS} ${LIBS}

powermeterWire.o: ../powermeter_rpcomfit/powermeterWire.cpp ../powermeter_rpcomfit/powermeterWire.h
	$(CCP) $(CFLAGS) $(CPPFLAGS) -c $< -o $@

frontendWire.o: ../frontend_rpcomfit/frontendWire.cpp ../frontend_rpcomfit/frontendWire.h
	$(CCP) $(CFLAGS) $(CPPFLAGS) -c $< -o $@

signalgenStatus.o: ../signalG/signalgenStatus.cpp ../signalG/signalgenStatus.h
	$(CCP) $(CFLAGS) $(CPPFLAGS) -c $< -o $@

$(TELEMETRY): cln_telemetry.o $(TELEMETRY_OBJS) signalgenStatus.o $(MOTOR_LIBS) ../libtkb/export/libtkb.a
	$(CCP) $(CFLAGS) $(CPPFLAGS) $(LDFLAGS) -o $@ $^ -lpthread

$(MAKESCH): compileDate.h $(OBJS) ${MAKESCH}.o $(MOTOR_LIBS)
	${CCP} ${CFLAGS} ${CPPFLAGS} -o ${MAKESCH} ${MAKESCH}.o ${LIBS}

# Generate compileDate.h with the current date and time
compileDate.h:
	echo "#define COMPILE_DATE \"`date +%Y/%m/%d-%H:%M:%S`\"" > compileDate.h

.cpp.o:
	${CCP} ${CFLAGS} ${CPPFLAGS} ${INCLUDES} -c $<

.c.o:
	${CC} ${CFLAGS} ${CPPFLAGS} ${INCLUDES} -c $<

clean:
	rm -f *.o test_penmotor *~ ${TARGET} $(BUILD_TYPE)

test: CFLAGS = $(shell if [ -f $(BUILD_TYPE) ] && grep -q "64bit" $(BUILD_TYPE); then echo "$(CFLAGS_64)"; else echo "$(CFLAGS_32)"; fi)
test: testAcu.o instrumentTest.o acu.o instrument.o
	${CCP} ${CFLAGS} ${CPPFLAGS} -o testAcu testAcu.o acu.o ${LIBS}
	${CCP} ${CFLAGS} ${CPPFLAGS} -o instrumentTest instrumentTest.o instrument.o ${LIBS}

install: ${TARGET} ${MAKESCH} $(TELEMETRY)
	mkdir -p ../../tcs01/bin
	mkdir -p ../../tcs01/log/ant30
	cp ${TARGET} ../../tcs01/bin/ant30
	cp ${MAKESCH} ../../tcs01/bin/.
	cp $(TELEMETRY) ../../tcs01/bin/.

clean:
	/bin/rm -f compileDate.h
	/bin/rm -f core *.o *.BAK *.ti *.ii
	/bin/rm -f ${TARGET} ${MAKESCH} $(TELEMETRY)
