/*!
¥file srv_signalgen.cpp
* written by NAGAI Makoto
* 2008.12.11
* for 30-cm telescope
* 
* original version is written for 32-m telescope by
¥author Y.Koide
¥date 2007.01.08
¥brief 1stIF controle program

¥ 2025/1/20 R.Enohi
*/

#include <stdio.h>
#include <memory.h>
#include <string.h>
#include <time.h>
#include <stdlib.h>
#include <errno.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <functional>
#include <mutex>
#include <poll.h>
#include <sys/file.h>
#include <thread>
#include "../libtkb/src/libtkb.h"
#include "if1Protocol.h"
#include "penguin_signalG.h"
#include "signalgenStatus.h"

static netServerClass_t* net = NULL;

static void _setStepAttenuator(double reqAtt);
static double _getCurrentAttenuation();

static void usage(FILE* output){
	fprintf(output, "Usage: srv_signalgen [--test [PORT] | --no-output]\n"
	        "--test: simulate ant30 IF1 on 127.0.0.1:%u by default; no hardware access.\n"
	        "Without --test, the server connects to the SMB100A and resets it.\n",
	        static_cast<unsigned>(signalgenControlPort));
}

static int listenTcp(unsigned short port, uint32_t bindAddress, int flags = 0){
	const int listener = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC | flags, 0);
	const int reuse = 1;
	sockaddr_in address = {};
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = htonl(bindAddress);
	address.sin_port = htons(port);
	if(listener < 0 || setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) != 0 ||
	   bind(listener, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0 ||
	   listen(listener, 4) != 0){
		perror("Signal generator TCP listen");
		if(listener >= 0){
			close(listener);
		}
		return -1;
	}
	return listener;
}

static bool sendReply(int client, const void* data, size_t size){
	const auto* bytes = static_cast<const char*>(data);
	size_t sent = 0;
	while(sent < size){
		const ssize_t count = send(client, bytes + sent, size - sent, MSG_NOSIGNAL);
		if(count < 0 && errno == EINTR){
			continue;
		}
		if(count <= 0){
			return false;
		}
		sent += count;
	}
	return true;
}

class StatusServer {
public:
	using ApplySettings = std::function<SignalgenSettingsReply(const SignalgenSettingsRequest&)>;

	StatusServer(const SignalgenStatus& initial, unsigned short controlPort, ApplySettings applySettings)
		: status(initial){
		listener = listenTcp(signalgenStatusPort, initial.simulated ? INADDR_LOOPBACK : INADDR_ANY, SOCK_NONBLOCK);
		if(listener < 0){
			fprintf(stderr, "Signal generator TCP status port %u is unavailable.\n",
			        static_cast<unsigned>(signalgenStatusPort));
		}

		datagram = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
		sockaddr_in address = {};
		address.sin_family = AF_INET;
		address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		address.sin_port = htons(controlPort);
		if(datagram < 0 || bind(datagram, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0){
			fprintf(stderr, "Signal generator UDP status port 127.0.0.1:%u is unavailable: %s\n",
			        static_cast<unsigned>(controlPort), strerror(errno));
			if(datagram >= 0){
				close(datagram);
				datagram = -1;
			}
		}
		try{
			if(listener >= 0 || datagram >= 0){
				worker = std::thread(&StatusServer::serve, this);
			}
		}catch(const std::system_error& error){
			fprintf(stderr, "Could not start signal generator status server: %s\n", error.what());
		}

		settingsListener = listenTcp(signalgenSettingsPort, INADDR_LOOPBACK, SOCK_NONBLOCK);
		if(settingsListener < 0){
			fprintf(stderr, "Signal generator settings port 127.0.0.1:%u is unavailable.\n",
			        static_cast<unsigned>(signalgenSettingsPort));
			return;
		}
		try{
			settingsWorker = std::thread(&StatusServer::serveSettings, this, applySettings);
		}catch(const std::system_error& error){
			fprintf(stderr, "Could not start signal generator settings server: %s\n", error.what());
		}
	}

	~StatusServer(){
		stopping = true;
		if(settingsWorker.joinable()){
			settingsWorker.join();
		}
		if(worker.joinable()){
			worker.join();
		}
		if(settingsListener >= 0){
			close(settingsListener);
		}
		if(listener >= 0){
			close(listener);
		}
		if(datagram >= 0){
			close(datagram);
		}
	}

	bool ready() const {
		return listener >= 0 && datagram >= 0 && worker.joinable() && settingsWorker.joinable();
	}

	std::unique_lock<std::mutex> lockControl(){
		return std::unique_lock<std::mutex>(control);
	}

	void publish(const SignalgenStatus& latest){
		const std::lock_guard<std::mutex> lock(mutex);
		status = latest;
	}

private:
	void serveSettings(const ApplySettings& applySettings){
		pollfd port = {settingsListener, POLLIN, 0};
		while(!stopping){
			const int ready = poll(&port, 1, 250);
			if(ready < 0 && errno != EINTR){
				perror("Signal generator settings poll");
				return;
			}
			if(ready <= 0 || !(port.revents & POLLIN)){
				continue;
			}
			const int client = accept4(settingsListener, nullptr, nullptr, SOCK_CLOEXEC);
			if(client < 0){
				continue;
			}
			const timeval timeout = {1, 0};
			SignalgenSettingsRequest request;
			if(setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0 &&
			   recv(client, &request, sizeof(request), MSG_WAITALL) == sizeof(request) && request.valid()){
				const auto lock = lockControl();
				const auto reply = applySettings(request);
				publish(reply.status);
				sendReply(client, &reply, sizeof(reply));
			}
			close(client);
		}
	}

	SignalgenStatus snapshot(){
		const std::lock_guard<std::mutex> lock(mutex);
		return status;
	}

	void serveTcp(){
		const int client = accept4(listener, nullptr, nullptr, SOCK_CLOEXEC | SOCK_NONBLOCK);
		if(client >= 0){
			const auto latest = snapshot();
			sendReply(client, &latest, sizeof(latest));
			close(client);
		}
	}

	void serveUdp(){
		char request[sizeof(signalgenStatusRequest) - 1];
		sockaddr_in peer = {};
		socklen_t peerSize = sizeof(peer);
		const ssize_t size = recvfrom(datagram, request, sizeof(request), MSG_TRUNC,
		                              reinterpret_cast<sockaddr*>(&peer), &peerSize);
		if(size == static_cast<ssize_t>(sizeof(request)) &&
		   memcmp(request, signalgenStatusRequest, sizeof(request)) == 0){
			const auto latest = snapshot();
			sendto(datagram, &latest, sizeof(latest), 0, reinterpret_cast<const sockaddr*>(&peer), peerSize);
		}
	}

	void serve(){
		pollfd ports[] = {{listener, POLLIN, 0}, {datagram, POLLIN, 0}};
		while(!stopping){
			const int ready = poll(ports, 2, 250);
			if(ready < 0 && errno != EINTR){
				perror("Signal generator status poll");
				return;
			}
			if(ready > 0){
				if(ports[0].revents & POLLIN){
					serveTcp();
				}
				if(ports[1].revents & POLLIN){
					serveUdp();
				}
			}
		}
	}

	SignalgenStatus status;
	int listener;
	int datagram;
	int settingsListener;
	std::atomic<bool> stopping{false};
	std::mutex mutex;
	std::mutex control;
	std::thread worker;
	std::thread settingsWorker;
};

static std::filesystem::path logRootDirectory(){
	std::error_code error;
	const auto executable = std::filesystem::read_symlink("/proc/self/exe", error);
	if(error){
		fprintf(stderr, "Could not locate the signal generator executable: %s\n", error.message().c_str());
		return {};
	}
	const auto directory = executable.parent_path().parent_path() / "log";
	std::filesystem::create_directories(directory, error);
	if(error){
		fprintf(stderr, "Could not create signal generator log directory %s: %s\n",
		        directory.c_str(), error.message().c_str());
	}
	return directory;
}

static std::filesystem::path serverLogPrefix(const std::filesystem::path& logRoot){
	if(logRoot.empty()){
		return {};
	}
	const auto directory = logRoot / "signalG";
	const auto prefix = directory / "signalG";
	// uInit appends the timestamp and extension in a 256-byte buffer.
	if(prefix.native().size() + sizeof("-YYYYMMDDHHMMSS.log") > 256){
		fprintf(stderr, "Signal generator log path is too long: %s\n", prefix.c_str());
		return {};
	}
	std::error_code error;
	std::filesystem::create_directories(directory, error);
	if(error){
		fprintf(stderr, "Could not create signal generator log directory %s: %s\n",
		        directory.c_str(), error.message().c_str());
		return {};
	}
	return prefix;
}

static void logParameter(const std::filesystem::path& directory, const char* parameter, double value){
	if(directory.empty()){
		return;
	}
	const time_t now = time(nullptr);
	struct tm local;
	char timestamp[32];
	if(!localtime_r(&now, &local) || !strftime(timestamp, sizeof(timestamp), "%Y%m%d%H%M%S", &local)){
		fputs("Could not determine the signal generator log timestamp.\n", stderr);
		return;
	}
	const auto path = directory / ("penguin-signalgen-" + std::string(timestamp, 8) + ".log");
	FILE* file = fopen(path.c_str(), "a");
	if(!file){
		fprintf(stderr, "Could not open signal generator log %s: %s\n", path.c_str(), strerror(errno));
		return;
	}
	bool saved = false;
	if(flock(fileno(file), LOCK_EX) == 0 && fseek(file, 0, SEEK_END) == 0){
		const long size = ftell(file);
		saved = size >= 0 && (size > 0 || fputs("#date parameter value\n", file) >= 0) &&
		        fprintf(file, "%s %s %.12g\n", timestamp, parameter, value) >= 0;
	}
	if(fclose(file) != 0 || !saved){
		fprintf(stderr, "Could not append signal generator change to %s\n", path.c_str());
	}
}

static void updateParameter(double& previous, double current, const char* parameter,
                            const std::filesystem::path& directory){
	if(previous != current){
		logParameter(directory, parameter, current);
		previous = current;
	}
}

static bool setAndConfirmRf(bool enabled, SignalgenStatus& status, const std::filesystem::path& logDirectory){
	if(penguin_signalG_setOutput(enabled) != 0){
		return false;
	}
	updateParameter(status.rfCommand, enabled, "rf_command", logDirectory);
	double actual;
	return penguin_signalG_queryNumber("OUTP:STAT?", actual) && actual == enabled;
}

static uint32_t setParameters(const SignalgenSettingsRequest& request, SignalgenStatus& status,
                              const std::filesystem::path& logDirectory, bool allowRfOn){
	if(status.simulated){
		if(request.fields & signalgenSetFrequency){
			status.frequencyGHz = request.frequencyGHz;
		}
		if(request.fields & signalgenSetPower){
			status.powerDbm = request.powerDbm;
		}
		if(request.fields & signalgenRfMask){
			status.rfCommand = (request.fields & signalgenRfOn) != 0;
		}
		return request.fields;
	}

	uint32_t confirmed = 0;
	if(request.fields & signalgenRfOff){
		if(!setAndConfirmRf(false, status, logDirectory)){
			return 0;
		}
		confirmed |= signalgenRfOff;
	}
	if(request.fields & signalgenSetFrequency){
		const bool sent = penguin_signalG_setFrequency(request.frequencyGHz) == 0;
		double frequencyHz;
		if(penguin_signalG_queryNumber("FREQ:CW?", frequencyHz)){
			updateParameter(status.frequencyGHz, frequencyHz / 1.0e9, "frequency_GHz", logDirectory);
			if(sent && std::abs(frequencyHz - request.frequencyGHz * 1.0e9) <= 1.0){
				confirmed |= signalgenSetFrequency;
			}
		}else{
			status.frequencyGHz = std::numeric_limits<double>::quiet_NaN();
		}
	}
	if(request.fields & signalgenSetPower){
		const bool sent = penguin_signalG_setPower(request.powerDbm) == 0;
		double powerDbm;
		if(penguin_signalG_queryNumber("POW:AMPL?", powerDbm)){
			updateParameter(status.powerDbm, powerDbm, "power_dBm", logDirectory);
			if(sent && std::abs(powerDbm - request.powerDbm) <= 0.01){
				confirmed |= signalgenSetPower;
			}
		}else{
			status.powerDbm = std::numeric_limits<double>::quiet_NaN();
		}
	}
	if(allowRfOn && (request.fields & signalgenRfOn) && (request.fields & ~signalgenRfOn) == confirmed &&
	   setAndConfirmRf(true, status, logDirectory)){
		confirmed |= signalgenRfOn;
	}
	return confirmed;
}

static int serveTest(unsigned short port){
	const int listener = listenTcp(port, INADDR_LOOPBACK);
	if(listener < 0){
		return 1;
	}
	SignalgenStatus status;
	status.simulated = 1;
	StatusServer monitor(status, port, [&](const SignalgenSettingsRequest& request){
		const uint32_t confirmed = setParameters(request, status, {}, true);
		return SignalgenSettingsReply{signalgenSettingsTag, confirmed, status};
	});
	if(!monitor.ready()){
		close(listener);
		return 1;
	}
	printf("Signal generator simulation listening on 127.0.0.1:%u (no hardware access)\n",
	       static_cast<unsigned>(port));
	fflush(stdout);
	while(true){
		const int client = accept4(listener, nullptr, nullptr, SOCK_CLOEXEC);
		if(client < 0){
			if(errno == EINTR){
				continue;
			}
			perror("Signal generator simulation accept");
			close(listener);
			return 1;
		}
		tReqIf1 request;
		while(recv(client, &request, sizeof(request), MSG_WAITALL) == static_cast<ssize_t>(sizeof(request))){
			const tAnsIf1 answer = {request.lo1freq, request.lo1amp};
			{
				const auto lock = monitor.lockControl();
				status.frequencyGHz = request.lo1freq;
				status.powerDbm = request.lo1amp;
				monitor.publish(status);
			}
			if(!sendReply(client, &answer, sizeof(answer))){
				break;
			}
		}
		close(client);
	}
}

void _setStepAttenuator(double reqAtt){
	char tmp[256];
	//! Set Step Att 
	int att = -reqAtt;                //!< [dB]->[-dB]
	sprintf(tmp, "A");                //!< ONにするスイッチ番号の列挙
	if(((att % 4) % 2) == 1){
		sprintf(tmp + strlen(tmp), "1");
	}
	if(((att % 4) / 2) == 1){
		sprintf(tmp + strlen(tmp), "2");
	}
	if((att / 4) >= 2){
		sprintf(tmp + strlen(tmp), "34");      
	}
	else if((att / 4) >= 1){
		sprintf(tmp + strlen(tmp), "3");      
	}
	sprintf(tmp + strlen(tmp), "B");  //!< OFFにするスイッチ番号の列挙
	if(((att % 4) % 2) != 1){
		sprintf(tmp + strlen(tmp), "1");
	}
	if(((att % 4) / 2) != 1){
		sprintf(tmp + strlen(tmp), "2");
	}
	if((att / 4) < 1){
		sprintf(tmp + strlen(tmp), "34");      
	}
	else if((att / 4) < 2){
		sprintf(tmp + strlen(tmp), "4");      
	}
	sprintf(tmp + strlen(tmp), "567890");
	uM1("%s", tmp);
	//gpibWdmWrite(attId, tmp);

}

double _getCurrentAttenuation(){
	/*tmp[0] = '¥0';
	gpibWdmRead(attId, tmp, tmpSize);
	c = tmp;
	ansAtt = 0
	while(*c++ != '¥0'){
		if(*c == 'A'){
			flg = 1;
		}
		else if(*c == 'B'){
			flg = -1;
		}
		else if(flg){
			int n = *c - '0';
			switch(n){
			case 1:
				ansAtt += 1;
				break;
			case 2:
				ansAtt += 2;
				break;
			case 3:
			case 4:
				ansAtt += 4;
				break;
			default:
			}
		}
	}
	return ansAtt;
	*/
}

int main(int argc, char* argv[]){
	if(argc == 2 && strcmp(argv[1], "--help") == 0){
		usage(stdout);
		return 0;
	}
	if(argc >= 2 && strcmp(argv[1], "--test") == 0){
		long port = signalgenControlPort;
		if(argc == 3){
			char* end;
			port = strtol(argv[2], &end, 10);
			if(*end != '\0' || port < 1 || port > 65535){
				usage(stderr);
				return 2;
			}
		}else if(argc != 2){
			usage(stderr);
			return 2;
		}
		return serveTest(static_cast<unsigned short>(port));
	}
	if(argc != 1 && (argc != 2 || strcmp(argv[1], "--no-output") != 0)){
		usage(stderr);
		return 2;
	}
	const int outputMode = argc == 1 ? 1 : 0;
	if(!outputMode){
		puts("Hardware mode with RF output disabled on client connection.");
	}

	const auto logDirectory = logRootDirectory();
	const auto logPrefix = serverLogPrefix(logDirectory);
	if(!logPrefix.empty()){
		uInit(logPrefix.c_str());
	}
	uM2("This program is Compiled at %s %s", __DATE__, __TIME__);
	uM1("output mode is %d", outputMode);
	int ret = penguin_signalG_init();
	if(ret){
		uM1("main(); penguin_signalG_init(); return %d", ret);
		return 1;
	}
	if(penguin_signalG_send_command("*RST") == 0){
		logParameter(logDirectory, "reset", 1.0);
	}else{
		uM("SMB100A reset command failed.");
	}

	SignalgenStatus status;
	double frequencyHz;
	if(penguin_signalG_queryNumber("FREQ:CW?", frequencyHz)){
		status.frequencyGHz = frequencyHz / 1.0e9;
		uM1("Initial SMB100A frequency: %.10f GHz", status.frequencyGHz);
	}else{
		uM("Could not read the initial SMB100A frequency (FREQ:CW?).");
	}
	if(penguin_signalG_queryNumber("POW:AMPL?", status.powerDbm)){
		uM1("Initial SMB100A power: %.2f dBm", status.powerDbm);
	}else{
		uM("Could not read the initial SMB100A power (POW:AMPL?).");
	}

	net = netsvInit(signalgenControlPort);
	if(net == NULL){
		perror("Signal generator control listen");
		return 1;
	}
	if(uFp()){
		uEnd();
	}

	double reqLoFreq = 0;
	double reqLoAmp = 0;
	double reqAtt = 0;
	StatusServer monitor(status, signalgenControlPort, [&](const SignalgenSettingsRequest& request){
		const uint32_t confirmed = setParameters(request, status, logDirectory, outputMode != 0);
		if(confirmed & signalgenSetFrequency){
			reqLoFreq = status.frequencyGHz;
		}
		if(confirmed & signalgenSetPower){
			reqLoAmp = status.powerDbm;
		}
		return SignalgenSettingsReply{signalgenSettingsTag, confirmed, status};
	});
	while(true){
		if(netsvWaiting(net) < 0){
			continue;
		}
		if(!logPrefix.empty()){
			uInit(logPrefix.c_str());
		}
		{
			const auto lock = monitor.lockControl();
			if(penguin_signalG_setOutput(outputMode) == 0){
				updateParameter(status.rfCommand, outputMode, "rf_command", logDirectory);
			}
			monitor.publish(status);
		}

		while(true){
			double req[3] = {};  // Frequency [GHz], amplitude [dBm], attenuation [dB]
			ret = netsvRead(net, reinterpret_cast<unsigned char*>(req), sizeof(req));
			if(ret <= 0){
				uM1("main(); netsvRead(); return %d", ret);
				break;
			}
			uM3("main(); req FREQ=%.10lf GHz POW=%5.1lf dBm Att=%5.1lf dB", req[0], req[1], req[2]);

			double ans[3] = {};
			{
				const auto lock = monitor.lockControl();
				if(req[0] > 0){
					reqLoFreq = req[0];
				}
				if(req[1] > 0){
					reqLoAmp = req[1];
				}
				if(req[2] <= 0){
					reqAtt = req[2];
				}
				penguin_signalG_setFrequency(reqLoFreq);
				penguin_signalG_setPower(reqLoAmp);
				_setStepAttenuator(reqAtt);

				ans[2] = reqAtt;
				double frequencyHz;
				if(penguin_signalG_queryNumber("FREQ:CW?", frequencyHz)){
					ans[0] = frequencyHz / 1.0e9;
					updateParameter(status.frequencyGHz, ans[0], "frequency_GHz", logDirectory);
				}
				if(penguin_signalG_queryNumber("POW:AMPL?", ans[1])){
					updateParameter(status.powerDbm, ans[1], "power_dBm", logDirectory);
				}
				monitor.publish(status);
			}

			uM3("main(); ans FREQ=%.10lf GHz POW=%5.1lf dBm Att=%5.1lf dB", ans[0], ans[1], ans[2]);
			ret = netsvWrite(net, reinterpret_cast<const unsigned char*>(ans), sizeof(ans));
			if(ret <= 0){
				uM1("main(); netsvWrite(); return %d", ret);
				break;
			}
		}
		netsvDisconnect(net);
		if(uFp()){
			uEnd();
		}
	}
}
