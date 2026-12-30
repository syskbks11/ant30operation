#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <fcntl.h>
#include <signal.h>
#include <stdexcept>
#include <string>
#include <thread>
#include <unistd.h>

#include "libtkb.h"
#include "import/tkb32clFunc.h"
#include "import/tkb32clPort.h"
#include "../../package/ant30/lo1FrequencySettings.h"

static constexpr double kelvinOffset = 273.15;
static volatile sig_atomic_t receivedSignal;
static FILE* output = stdout;

static void cancel(int signal){
  receivedSignal = signal;
}

struct Override {
  bool specified = false;
  bool automatic = false;
  double value = 0;
};

enum IfSetting {
  LO1_FREQUENCY, LO1_AMPLITUDE, LO1_ATTENUATION, LO2_FREQUENCY, LO2_AMPLITUDE, IF_SETTING_COUNT
};

struct Options {
  bool observe = false;
  bool verbose = false;
  bool watch = false;
  bool finite = false;
  bool lo1ModeSpecified = false;
  Lo1FrequencyMode lo1Mode = LO1_DEVICE;
  std::string config = "../etc/tkb32cl.conf";
  std::string table, host, port;
  std::string group, project;
  double timeout = 0;
  double ioTimeout = 60;
  Override temperatures[LOAD_TEMPERATURE_COUNT];
  Override weather[WEATHER_FIELD_COUNT];
  Override ifSettings[IF_SETTING_COUNT];
  Override offsets[2];
  Override onOffTime, rSkyTime;
};

static const char* const temperatureOptions[] = {"--load-temp", "--box-temp"};
static const char* const weatherOptions[] = {
  "--air-temp", "--pressure", "--water-pressure", "--wind-direction", "--wind-avg", "--wind-max"
};
static const char* const ifOptions[] = {
  "--lo1-freq", "--lo1-amp", "--lo1-att", "--lo2-freq", "--lo2-amp"
};
static const char* const weatherNames[] = {
  "Air temperature [°C]", "Atmospheric pressure [hPa]", "Water vapor pressure [hPa]",
  "Wind direction [deg]", "Average wind speed [m/s]", "Maximum wind speed [m/s]"
};

static void usage(){
  puts(
    "Usage: ant30-status.sh [--watch] [connection options]\n"
    "       ant30-observe.sh OBSFILE [connection options] [observation options]\n"
    "\nConnection options: --config FILE  --host HOST  --port PORT\n"
    "                    --io-timeout SECONDS (reply timeout, default 60)  --verbose\n"
    "\nStatus option: --watch (show chopper pulse position about once per second)\n"
    "\nObservation options (unspecified overrides retain their current settings):\n"
    "  --finite (start with request 10; default: request 3)\n"
    "  --group NAME  --project NAME\n"
    "  --load-temp VALUE|auto       --box-temp VALUE|auto       [°C]\n"
    "  --air-temp VALUE|auto                                    [°C]\n"
    "  --pressure VALUE|auto        --water-pressure VALUE|auto [hPa]\n"
    "  --wind-direction VALUE|auto                             [deg, 0 calm, 360 north]\n"
    "  --wind-avg VALUE|auto        --wind-max VALUE|auto        [m/s]\n"
    "  --lo1-mode device|manual-doppler|fixed\n"
    "  --lo1-freq GHz (Lo1 before Doppler correction, or SG output in fixed mode)\n"
    "      device uses DeviceTable Lo1 by default. Both manual modes require --lo1-freq.\n"
    "      --lo1-freq alone selects manual-doppler.\n"
    "  --lo1-amp dBm  --lo1-att dB\n"
    "  --lo2-freq GHz  --lo2-amp dBm\n"
    "  --az-offset ARCSEC  --el-offset ARCSEC\n"
    "  --onoff-time SECONDS  --rsky-time SECONDS (integer)\n"
    "  --timeout SECONDS (optional observation limit after Start)\n"
    "\nOBSFILE references DeviceTable, SourceTable, and ScanTable in its own directory.\n"
    "The observe command waits for the server's final result. Ctrl-C requests Stop.");
}

static double parseNumber(const char* value, const std::string& option){
  char* end;
  const double number = strtod(value, &end);
  if(end == value || *end || !std::isfinite(number)){
    throw std::runtime_error(option + " requires a finite number");
  }
  return number;
}

static void assign(Override& override, const char* value, const std::string& option, bool allowAuto){
  override.specified = true;
  override.automatic = allowAuto && !strcmp(value, "auto");
  if(!override.automatic){
    override.value = parseNumber(value, option);
  }
}

template<size_t N>
static bool assignNamed(Override (&overrides)[N], const char* const (&names)[N],
                        const std::string& option, const char* value, bool allowAuto){
  for(size_t i = 0; i < N; ++i){
    if(option == names[i]){
      assign(overrides[i], value, option, allowAuto);
      return true;
    }
  }
  return false;
}

static Options parse(int argc, char** argv){
  Options options;
  if(argc < 2 || (strcmp(argv[1], "status") && strcmp(argv[1], "observe"))){
    throw std::runtime_error("Specify status or observe");
  }
  options.observe = !strcmp(argv[1], "observe");
  for(int i = 2; i < argc; ++i){
    const std::string key = argv[i];
    if(key == "--verbose"){
      options.verbose = true;
      continue;
    }
    if(key == "--watch" && !options.observe){
      options.watch = true;
      continue;
    }
    if(key == "--finite"){
      if(!options.observe){
        throw std::runtime_error("--finite requires observe");
      }
      options.finite = true;
      continue;
    }
    if(key.size() < 2 || key.compare(0, 2, "--") != 0){
      if(!options.observe || !options.table.empty()){
        throw std::runtime_error("Unexpected argument: " + key);
      }
      options.table = key;
      continue;
    }
    if(++i == argc){
      throw std::runtime_error("Missing value for " + key);
    }
    const char* value = argv[i];
    if(key == "--config"){
      options.config = value;
    }
    else if(key == "--host"){
      options.host = value;
    }
    else if(key == "--port"){
      options.port = value;
    }
    else if(key == "--io-timeout"){
      options.ioTimeout = parseNumber(value, key);
    }
    else if(!options.observe){
      throw std::runtime_error("Status accepts --watch and connection options");
    }
    else if(key == "--group"){
      options.group = value;
    }
    else if(key == "--project"){
      options.project = value;
    }
    else if(key == "--lo1-mode"){
      options.lo1ModeSpecified = true;
      options.lo1Mode = parseLo1FrequencyMode(value);
      if(options.lo1Mode == LO1_INVALID){
        throw std::runtime_error("--lo1-mode requires device, manual-doppler or fixed");
      }
    }
    else if(assignNamed(options.temperatures, temperatureOptions, key, value, true) ||
            assignNamed(options.weather, weatherOptions, key, value, true) ||
            assignNamed(options.ifSettings, ifOptions, key, value, false)){
      continue;
    }
    else if(key == "--az-offset" || key == "--el-offset"){
      assign(options.offsets[key == "--el-offset"], value, key, false);
    }
    else if(key == "--onoff-time"){
      assign(options.onOffTime, value, key, false);
    }
    else if(key == "--rsky-time"){
      assign(options.rSkyTime, value, key, false);
    }
    else if(key == "--timeout"){
      options.timeout = parseNumber(value, key);
    }
    else{
      throw std::runtime_error("Unknown option: " + key);
    }
  }
  if(options.observe && options.table.empty()){
    throw std::runtime_error("Specify the observation table (.obs)");
  }
  if(options.ioTimeout <= 0 || options.ioTimeout > 86400 || options.timeout < 0 ||
     options.onOffTime.value < 0 || options.rSkyTime.value < 0 ||
     options.rSkyTime.value > 2147483647 || std::floor(options.rSkyTime.value) != options.rSkyTime.value){
    throw std::runtime_error("Invalid timeout or integration time");
  }
  for(const auto& value : options.temperatures){
    if(value.specified && !value.automatic && value.value <= -kelvinOffset){
      throw std::runtime_error("Temperatures must be above -273.15 °C");
    }
  }
  const auto& frequency = options.ifSettings[LO1_FREQUENCY];
  if(frequency.specified && !options.lo1ModeSpecified){
    options.lo1Mode = LO1_MANUAL_DOPPLER;
    options.lo1ModeSpecified = true;
  }
  if(options.lo1Mode == LO1_DEVICE && frequency.specified){
    throw std::runtime_error("Omit --lo1-freq when using --lo1-mode device");
  }
  if(options.lo1Mode != LO1_DEVICE && (!frequency.specified || !validLo1Frequency(options.lo1Mode, frequency.value))){
    throw std::runtime_error("The selected --lo1-mode requires a positive --lo1-freq in GHz");
  }
  if(options.ifSettings[LO1_ATTENUATION].specified && options.ifSettings[LO1_ATTENUATION].value > 0){
    throw std::runtime_error("--lo1-att must be zero or negative");
  }
  return options;
}

static void setConfig(const std::string& key, const std::string& value){
  if(value.find_first_of("\r\n\a#") != std::string::npos ||
     confAddStr((key + " " + value).c_str()) != 0){
    throw std::runtime_error("Invalid value for " + key);
  }
}

static void setConfig(const char* key, double number){
  char value[40];
  snprintf(value, sizeof(value), "%.17g", number);
  setConfig(key, std::string(value));
}

static void addFile(const std::string& path){
  if(confAddFile(path.c_str()) != 0){
    throw std::runtime_error("Could not read " + path);
  }
}

static std::string configValue(const char* key){
  const char* value = confGetStr(key);
  if(!value || !*value){
    throw std::runtime_error(std::string("Missing ") + key);
  }
  return value;
}

static void loadObservation(const Options& options){
  const size_t slash = options.table.find_last_of('/');
  const std::string directory = slash == std::string::npos ? "" : options.table.substr(0, slash + 1);
  const std::string name = options.table.substr(slash == std::string::npos ? 0 : slash + 1);
  if(name.size() < 5 || name.size() > 100 || name.substr(name.size() - 4) != ".obs" ||
     name.find_first_of("\r\n") != std::string::npos){
    throw std::runtime_error("Expected a .obs basename of up to 100 characters");
  }

  addFile(options.table);
  const std::string tables[] = {configValue("DeviceTable"), configValue("SourceTable"), configValue("ScanTable")};
  for(const auto& table : tables){
    addFile(table.front() == '/' ? table : directory + table);
  }
  setConfig("ObsTable", name);
  if(!options.group.empty()) setConfig("Group", options.group);
  if(!options.project.empty()) setConfig("Project", options.project);
  const std::string scanFlag = configValue("ScanFlag");
  const double scan = parseNumber(scanFlag.c_str(), "ScanFlag");
  if(scan < 1 || scan > 7 || std::floor(scan) != scan){
    throw std::runtime_error("Only finite observation tables (ScanFlag 1 through 7) are supported");
  }
  if(options.onOffTime.specified){
    setConfig("OnOffTime", options.onOffTime.value);
  }
  if(options.rSkyTime.specified){
    setConfig("RSkyTime", std::to_string(static_cast<int>(options.rSkyTime.value)));
  }
  if(options.lo1ModeSpecified){
    setConfig(LO1_FREQUENCY_MODE_KEY, lo1FrequencyModeName(options.lo1Mode));
    if(options.lo1Mode != LO1_DEVICE){
      setConfig(MANUAL_LO1_FREQUENCY_KEY, options.ifSettings[LO1_FREQUENCY].value);
    }
  }
  if(options.ifSettings[LO1_AMPLITUDE].specified){
    setConfig("Lo1Amp", options.ifSettings[LO1_AMPLITUDE].value);
  }
  if(options.ifSettings[LO1_ATTENUATION].specified){
    setConfig("IfAtt_1", options.ifSettings[LO1_ATTENUATION].value);
    setConfig("IfAttDecR_1", options.ifSettings[LO1_ATTENUATION].value);
  }
  if(options.ifSettings[LO2_AMPLITUDE].specified){
    setConfig("Lo2Amp", options.ifSettings[LO2_AMPLITUDE].value);
  }
}

static void quietLibrary(){
  const int fd = dup(STDOUT_FILENO);
  const int sink = open("/dev/null", O_WRONLY);
  if(fd < 0 || sink < 0 || dup2(sink, STDOUT_FILENO) < 0){
    throw std::runtime_error("Could not redirect protocol diagnostics");
  }
  close(sink);
  output = fdopen(fd, "w");
  if(!output){
    close(fd);
    throw std::runtime_error("Could not open command output");
  }
  setvbuf(output, nullptr, _IOLBF, 0);
}

static void refreshStatus(){
  if(tkb32clFuncReqStatus() != 0){
    throw std::runtime_error("Could not read ant30 status. Check the connection and close any other connected client.");
  }
}

static const char* observationState(int state){
  switch(state){
    case OBSERVATION_IDLE: return "Idle";
    case OBSERVATION_RUNNING: return "Running";
    case OBSERVATION_COMPLETED: return "Completed";
    case OBSERVATION_STOPPED: return "Stopped";
    case OBSERVATION_FAILED: return "Failed";
    default: return "Unknown";
  }
}

static const char* valueSource(int source){
  switch(source){
    case WEATHER_SOURCE_MEASURED: return "measured";
    case WEATHER_SOURCE_MANUAL: return "manual";
    case WEATHER_SOURCE_DEFAULT: return "default";
    case WEATHER_SOURCE_HELD: return "held";
    default: return "unavailable";
  }
}

static void printValue(const char* name, double effective, double offset, int source, bool hasDefault,
                       double fallback, bool hasMeasured, double measured, bool hasManual, double manual,
                       const char* sourceLabel = nullptr){
  fprintf(output, "  %-29s ", name);
  if(source == WEATHER_SOURCE_NONE){
    fprintf(output, "--");
  }
  else{
    fprintf(output, "%.3f (%s)", effective - offset, sourceLabel ? sourceLabel : valueSource(source));
  }
  if(hasDefault) fprintf(output, "  default=%.3f", fallback - offset);
  if(hasMeasured) fprintf(output, "  measured=%.3f", measured - offset);
  if(hasManual) fprintf(output, "  manual=%.3f", manual - offset);
  fputc('\n', output);
}

static void showChopperPulse(const tAnsState& status){
  if(status.chopPulseValid == 1){
    fprintf(output, "Chopper position [pulse] %d\n", status.chopPulse);
  }
  else{
    fprintf(output, "Chopper position [pulse] unavailable\n");
  }
}

static void showStatus(){
  const auto& status = *tkb32clFuncGetAnsData();
  const time_t jst = static_cast<time_t>(status.UT) + 9 * 3600, lst = status.LST;
  char time[40], sidereal[16];
  strftime(time, sizeof(time), "%Y-%m-%d %H:%M:%S JST", gmtime(&jst));
  strftime(sidereal, sizeof(sidereal), "%H:%M:%S", gmtime(&lst));
  fprintf(output, "%s  LST %s\n", time, sidereal);
  if(const auto* obs = tkb32clFuncGetObservationStatus()){
    fprintf(output, "Observation: %s  run=%u  result=%d  initialized=%s  On count=%d\n",
            observationState(obs->state), obs->runId, obs->result, obs->initialized ? "yes" : "no", status.trkScanCnt);
  }
  else{
    fprintf(output, "Observation: run status unavailable on this server  On count=%d\n", status.trkScanCnt);
  }

  fprintf(output, "Weather (device code %d)\n", status.weathState);
  const auto* weather = tkb32clFuncGetWeatherSettings();
  const auto* overrides = tkb32clFuncGetWeatherOverrides();
  const auto* defaults = tkb32clFuncGetWeatherDefaults();
  const WeatherValues unavailable{};
  const auto& measurements = weather ? weather->measured : unavailable;
  const auto& fallback = defaults ? *defaults : unavailable;
  const auto& manual = weather ? weather->manual : unavailable;
  for(int i = 0; i < WEATHER_FIELD_COUNT; ++i){
    const double offset = i == WEATHER_AIR_TEMPERATURE ? kelvinOffset : 0;
    const int source = overrides ? overrides->source[i] : weather ? weather->source : WEATHER_SOURCE_NONE;
    if(!weather && status.weathData[WEATHER_AIR_TEMPERATURE] > 0){
      fprintf(output, "  %-29s %.3f\n", weatherNames[i], status.weathData[i] - offset);
    }
    else{
      printValue(weatherNames[i], status.weathData[i], offset, source, fallback.values[0] > 0,
                 fallback.values[i], measurements.values[0] > 0, measurements.values[i],
                 overrides && (overrides->storedManualMask & (1 << i)), manual.values[i]);
    }
  }

  fprintf(output, "Load (device code %d, position %d, motor %d)\n",
          status.chopState, status.chopStat, status.chopMoter);
  showChopperPulse(status);
  if(const auto* temperatures = tkb32clFuncGetLoadTemperatures()){
    const char* names[] = {"Load temperature [°C]", "Box temperature [°C]"};
    for(int i = 0; i < LOAD_TEMPERATURE_COUNT; ++i){
      const int source = temperatures->source[i];
      const char* label = source == LOAD_TEMPERATURE_SOURCE_WEATHER ? "weather + offset" :
                          source == LOAD_TEMPERATURE_SOURCE_WEATHER_HELD ? "held" : nullptr;
      printValue(names[i], temperatures->effective.kelvin[i], kelvinOffset, temperatures->source[i],
                 temperatures->defaults.kelvin[i] > 0, temperatures->defaults.kelvin[i],
                 temperatures->measured.kelvin[i] > 0, temperatures->measured.kelvin[i],
                 temperatures->manual.kelvin[i] > 0, temperatures->manual.kelvin[i], label);
    }
    const auto* tracking = tkb32clFuncGetLoadWeatherTracking();
    if(tracking && tracking->enabled){
      fprintf(output, "  Load weather offset [°C]      %+.3f\n", tracking->offsetC);
    }
  }
  else{
    if(status.chopTemp2 > 0) fprintf(output, "  Load temperature [°C] %.3f\n", status.chopTemp2 - kelvinOffset);
    if(status.chopTemp1 > 0) fprintf(output, "  Box temperature [°C] %.3f\n", status.chopTemp1 - kelvinOffset);
    if(status.chopTemp1 <= 0 && status.chopTemp2 <= 0) fprintf(output, "  Box and load temperatures unavailable\n");
  }

  fprintf(output, "Antenna (device code %d, tracking %d, scan %d, coordinate %d)\n"
                  "  Command AZ/EL [deg] %.4f %.4f  Real AZ/EL [deg] %.4f %.4f\n"
                  "  AZ/EL error [deg] %.4f %.4f  Zone command/real %d/%d\n"
                  "  Position offset [arcsec] %.2f %.2f  Scan offset [arcsec] %.2f %.2f\n"
                  "  ACU status %d %d %d %d %d\n",
          status.trkState, status.trkTracking, status.trkScanNo, status.trkSofCoord,
          status.trkP3AZEL[0], status.trkP3AZEL[1], status.trkRAZEL[0], status.trkRAZEL[1],
          status.trkEAZEL[0], status.trkEAZEL[1], status.trkPZONE, status.trkRZONE,
          status.trkPof[0], status.trkPof[1], status.trkSof[0], status.trkSof[1],
          status.trkACUStatus[0], status.trkACUStatus[1], status.trkACUStatus[2],
          status.trkACUStatus[3], status.trkACUStatus[4]);
  char temperature[48] = "--";
  char pressure[48] = "--";
  if(std::isfinite(status.feK)){
    snprintf(temperature, sizeof(temperature), "%.3f", status.feK);
  }
  if(std::isfinite(status.fePa)){
    snprintf(pressure, sizeof(pressure), "%.3g", status.fePa);
  }
  fprintf(output, "Frontend (device code %d)  Temperature %s K  Vacuum %s Pa\n"
                  "IF1 (device code %d)  Command %.9f GHz %.2f dBm %.2f dB"
                  "  Real %.9f GHz %.2f dBm %.2f dB\n"
                  "IF2 (device code %d)  Command %.9f GHz %.2f dBm  Real %.9f GHz %.2f dBm\n"
                  "Spectrometer (device code %d)  Execution %d  Error %d  Tsys %.3g K  Total power %.3g dBm\n",
          status.feState, temperature, pressure, status.if1State, status.if1PFreq, status.if1PAmp,
          status.if1PAtt, status.if1RFreq / 1e9, status.if1RAmp, status.if1RAtt, status.if2State,
          status.if2PFreq, status.if2PAmp, status.if2RFreq, status.if2RAmp,
          status.saacqState, status.saacqExe, status.saacqErr, status.saacqTsys, status.saacqTotPow);
}

template<size_t N>
static bool hasOverrides(const Override (&values)[N]){
  for(const auto& value : values){
    if(value.specified) return true;
  }
  return false;
}

static void check(int result, const char* operation){
  if(result){
    throw std::runtime_error(std::string(operation) + " failed (code " + std::to_string(result) + ")");
  }
}

static void applyEnvironment(const Options& options){
  const auto* temperatures = tkb32clFuncGetLoadTemperatures();
  const auto* loadTracking = tkb32clFuncGetLoadWeatherTracking();
  const auto* weather = tkb32clFuncGetWeatherSettings();
  const auto* weatherOverrides = tkb32clFuncGetWeatherOverrides();
  if(hasOverrides(options.temperatures) && (!temperatures || temperatures->mode != LOAD_TEMPERATURE_INDEPENDENT)){
    throw std::runtime_error("The server does not support independent temperature overrides");
  }
  if(hasOverrides(options.weather) && (!weather || !weatherOverrides)){
    throw std::runtime_error("The server does not support independent weather overrides");
  }

  LoadTemperaturesRequest loadRequest = {};
  WeatherSettingsRequest weatherRequest = {};
  if(hasOverrides(options.temperatures)){
    loadRequest = {temperatures->manual, LOAD_TEMPERATURE_INDEPENDENT, temperatures->manualMask};
    for(int i = 0; i < LOAD_TEMPERATURE_COUNT; ++i){
      const auto& value = options.temperatures[i];
      if(!value.specified) continue;
      if(value.automatic){
        loadRequest.manualMask &= ~(1 << i);
      }
      else{
        loadRequest.manualMask |= 1 << i;
        loadRequest.manual.kelvin[i] = value.value + kelvinOffset;
      }
    }
  }
  if(hasOverrides(options.weather)){
    weatherRequest = {weather->manual, WEATHER_INDEPENDENT, weatherOverrides->manualMask};
    for(int i = 0; i < WEATHER_FIELD_COUNT; ++i){
      const auto& value = options.weather[i];
      if(!value.specified) continue;
      if(value.automatic){
        weatherRequest.manualMask &= ~(1 << i);
      }
      else{
        weatherRequest.manualMask |= 1 << i;
        weatherRequest.manual.values[i] = value.value + (i == WEATHER_AIR_TEMPERATURE ? kelvinOffset : 0);
      }
    }
  }
  if(hasOverrides(options.temperatures)){
    if(loadTracking){
      LoadWeatherTrackingRequest settings = {loadRequest, *loadTracking};
      if(options.temperatures[LOAD_TEMPERATURE_LOAD].specified){
        settings.tracking.enabled = 0;
      }
      check(tkb32clFuncSetLoadWeatherTracking(&settings), "Temperature overrides");
    }
    else{
      check(tkb32clFuncSetLoadTemperatures(&loadRequest), "Temperature overrides");
    }
  }
  if(hasOverrides(options.weather)){
    check(tkb32clFuncSetWeather(&weatherRequest), "Weather overrides");
  }
}

static void applyInstrument(const Options& options){
  if(options.ifSettings[LO2_FREQUENCY].specified){
    check(tkb32clFuncReqSetLo2Freq(options.ifSettings[LO2_FREQUENCY].value), "--lo2-freq");
  }
  if(hasOverrides(options.offsets)){
    refreshStatus();
    const auto& status = *tkb32clFuncGetAnsData();
    double offsets[] = {
      options.offsets[0].specified ? options.offsets[0].value : status.trkPof[0],
      options.offsets[1].specified ? options.offsets[1].value : status.trkPof[1]
    };
    check(tkb32clFuncReqPosoff(offsets), "Pointing offset");
  }
}

static int observe(const Options& options){
  const auto* initial = tkb32clFuncGetObservationStatus();
  if(!initial){
    throw std::runtime_error("Update ant30 to a version that reports observation completion");
  }
  if(initial->state == OBSERVATION_RUNNING){
    throw std::runtime_error("An observation is already running");
  }

  const uint32_t runId = initial->runId + 1;
  if(receivedSignal) return 128 + receivedSignal;
  applyEnvironment(options);
  if(receivedSignal) return 128 + receivedSignal;
  fprintf(output, "Initializing %s\n", options.table.c_str());
  check(tkb32clFuncReqInit(), "Observation initialization");
  try{
    if(!receivedSignal){
      applyInstrument(options);
    }
  }
  catch(...){
    if(tkb32clFuncReqEnd() != 0){
      fprintf(stderr, "Could not confirm observation cleanup\n");
    }
    throw;
  }
  if(receivedSignal){
    check(tkb32clFuncReqEnd(), "Observation cleanup");
    return 128 + receivedSignal;
  }

  int start;
  if(tkb32clFuncReqStartObsWithStatus(options.finite, &start) != 0){
    throw std::runtime_error("Could not confirm the Start reply. Check ant30 status before retrying.");
  }
  if(start != 0){
    refreshStatus();
    const auto* afterStart = tkb32clFuncGetObservationStatus();
    if(afterStart && afterStart->state != OBSERVATION_RUNNING && afterStart->initialized){
      if(tkb32clFuncReqEnd() != 0){
        fprintf(stderr, "Could not confirm observation cleanup\n");
      }
    }
    check(start, "Observation start");
  }

  fprintf(output, "Observation %u started\n", runId);
  const auto startedAt = std::chrono::steady_clock::now();
  bool stopRequested = false;
  int exitCode = 0;
  int previousCount = -1;
  for(;;){
    if(tkb32clFuncReqStatus() != 0){
      throw std::runtime_error("Lost contact with ant30. Observation completion could not be confirmed.");
    }
    const auto* status = tkb32clFuncGetObservationStatus();
    if(!status || status->runId != runId){
      throw std::runtime_error("The server is no longer reporting this observation");
    }
    if(status->state != OBSERVATION_RUNNING){
      const auto final = *status;
      fprintf(output, "Observation %u: %s (code %d)\n", runId, observationState(final.state), final.result);
      check(tkb32clFuncReqEnd(), "Observation cleanup");
      return exitCode ? exitCode : final.state == OBSERVATION_COMPLETED ? 0 : 1;
    }

    const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - startedAt).count();
    if(!stopRequested && (receivedSignal || (options.timeout > 0 && elapsed >= options.timeout))){
      exitCode = receivedSignal ? 128 + receivedSignal : 124;
      stopRequested = true;
      fprintf(output, "Requesting stop for observation %u\n", runId);
      const int result = tkb32clFuncReqStopObs();
      if(result != 0){
        fprintf(stderr, "Stop request returned code %d. Checking the final server state.\n", result);
      }
    }
    else if(stopRequested){
      throw std::runtime_error("ant30 has not confirmed that the observation stopped");
    }

    const int count = tkb32clFuncGetAnsData()->trkScanCnt;
    if(count != previousCount){
      fprintf(output, "  On count: %d\n", count);
      previousCount = count;
    }
    if(!stopRequested){
      std::this_thread::sleep_for(std::chrono::seconds(1));
    }
  }
}

int main(int argc, char** argv){
  for(int i = 1; i < argc; ++i){
    if(!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")){
      usage();
      return 0;
    }
  }
  bool connected = false;
  int result = 1;
  try{
    const Options options = parse(argc, argv);
    if(!options.verbose) quietLibrary();
    signal(SIGPIPE, SIG_IGN);
    signal(SIGINT, cancel);
    signal(SIGTERM, cancel);
    confInit();
    addFile(options.config);
    const std::string host = options.host.empty() ? configValue("tkb32ip") : options.host;
    const std::string port = options.port.empty() ? configValue("tkb32port") : options.port;
    if(options.observe) loadObservation(options);
    setConfig("tkb32ip", host);
    setConfig("tkb32port", port);
    tkb32clPortSetTimeout(options.ioTimeout);
    check(tkb32clFuncInit(), "Client initialization");
    connected = true;
    refreshStatus();

    if(options.observe){
      result = observe(options);
    }
    else if(options.watch){
      while(!receivedSignal){
        showChopperPulse(*tkb32clFuncGetAnsData());
        fflush(output);
        std::this_thread::sleep_for(std::chrono::seconds(1));
        if(!receivedSignal) refreshStatus();
      }
      result = 0;
    }
    else{
      showStatus();
      result = 0;
    }
  }
  catch(const std::exception& error){
    fprintf(stderr, "ant30: %s\n", error.what());
  }
  if(connected) tkb32clFuncEnd();
  if(output != stdout) fclose(output);
  return result;
}
