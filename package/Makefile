# 32bit コンパイル用の共通フラグ
CFLAGS=-m32
LDFLAGS=-m32
BIN_DIR = ../tcs01/bin
DEVICE_TOOLS = motor_rpcomfit/test_penmotor \
	weather/cln_penweather \
	powermeter_rpcomfit/srv_penpowermeter powermeter_rpcomfit/cln_powermeter powermeter_rpcomfit/test_penpower \
	frontend_rpcomfit/srv_penfrontend frontend_rpcomfit/cln_penfrontend frontend_rpcomfit/test_penfrontend \
	signalG/srv_signalgen signalG/cln_signalgen signalG/test_signalgen signalG/vxi11Test

.PHONY: all 32bit 64bit clean install-device-tools
all:
	make 32bit

32bit:
	make -C libtkb/
	make -C libcssl-0.9.4/
	make -C glacier/serial/
	make -C cosmoslibs_ssl2+trk/libsrc/
	make -C tracking/
	make -C weather/
	make -C weather/ test
	make -C weather/ srv
	make -C signalG/
	make -C signalG/ test
	make -C signalG/ srv
	make -C rpcomfit/
	make -C motor_rpcomfit/
	make -C motor_rpcomfit/ test
	make -C powermeter_rpcomfit/
	make -C frontend_rpcomfit/
	make -C ant30/
	rm -f 64bit
	touch 32bit
	mkdir -p ../tcs01/bin
	mkdir -p ../tcs01/log/ant30
#	cp weather/test_penweather ../tcs01/bin/
#	cp weather/srv_penweather ../tcs01/bin/
	$(MAKE) install-device-tools
	cp ./ant30/tkb32 ../tcs01/bin/ant30
	install -m 0755 ./ant30/start_server.sh ../tcs01/bin/start_server
	install -m 0755 ./ant30/stop_server.sh ../tcs01/bin/stop_server
	cp ./ant30/makeSch ./ant30/cln_telemetry ../tcs01/bin/
	cp 32bit ../tcs01/bin/32bit
	rm -rf ../tcs01/bin/64bit

install-device-tools:
	install -d $(BIN_DIR)
	install -m 0755 $(DEVICE_TOOLS) $(BIN_DIR)/
	ln -sfn cln_penweather $(BIN_DIR)/cln_weather
	ln -sfn srv_signalgen $(BIN_DIR)/srvSignalG
	ln -sfn test_signalgen $(BIN_DIR)/signalGTest

clean:
	make -C libtkb/ clean
	make -C libcssl-0.9.4/ clean
	make -C glacier/serial/ clean
	make -C cosmoslibs_ssl2+trk/libsrc/ clean
	make -C tracking/ clean
	make -C weather/ clean
	make -C signalG/ clean
	make -C rpcomfit/ clean
	make -C motor_rpcomfit/ clean
	make -C frontend_rpcomfit/ clean
	make -C ant30/ clean
	rm -f 32bit
	rm -f 64bit

64bit:
	CFLAGS=-m64 LDFLAGS=-m64 make -C libtkb/
	CFLAGS=-m64 LDFLAGS=-m64 make -C libcssl-0.9.4/
	CFLAGS=-m64 LDFLAGS=-m64 make -C glacier/serial/
	CFLAGS=-m64 LDFLAGS=-m64 make -C cosmoslibs_ssl2+trk/libsrc/
	CFLAGS=-m64 LDFLAGS=-m64 make -C tracking/
	CFLAGS=-m64 LDFLAGS=-m64 make -C weather/
	CFLAGS=-m64 LDFLAGS=-m64 make -C signalG/
	CFLAGS=-m64 LDFLAGS=-m64 make -C signalG/ test
	CFLAGS=-m64 LDFLAGS=-m64 make -C rpcomfit/
	CFLAGS=-m64 LDFLAGS=-m64 make -C motor_rpcomfit/
	CFLAGS=-m64 LDFLAGS=-m64 make -C motor_rpcomfit/ test
	make -C powermeter_rpcomfit/
	make -C frontend_rpcomfit/
	CFLAGS=-m64 LDFLAGS=-m64 make -C ant30/
	rm -f 32bit
	touch 64bit
	mkdir -p ../tcs01/bin
	mkdir -p ../tcs01/log/ant30
	cp weather/srv_penweather ../tcs01/bin/
	$(MAKE) install-device-tools
	cp ./ant30/tkb32 ../tcs01/bin/ant30
	install -m 0755 ./ant30/start_server.sh ../tcs01/bin/start_server
	install -m 0755 ./ant30/stop_server.sh ../tcs01/bin/stop_server
	cp ./ant30/makeSch ./ant30/cln_telemetry ../tcs01/bin/
	cp 64bit ../tcs01/bin/64bit
	rm -rf ../tcs01/bin/32bit
