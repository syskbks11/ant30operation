/*!
  ¥file weath.cpp
  ¥author S.Honda
  ¥date 2024.10.24
  ¥brief Weather Function
  *
  */
#include <stdlib.h>
#include <memory.h>
#include <math.h>
#include <chrono>
#include <mutex>
#include <string>

#include "configuration.h"
#include "errno.h"
#include "weath.h"
#include "controlBoard.h"
#include "loadTemperature.h"
#include "../weather/data_penweather.h"

static int init = 0;
static std::mutex networkMutex;
static netClass_t* netWeath = NULL;
static std::string weatherHost;
static int weatherPort;
static tReqWeath request;
static pthread_mutex_t settingsMutex = PTHREAD_MUTEX_INITIALIZER;
static WeatherSnapshot settings;
static WeatherValues lastMeasured;
static int measuredState;
static constexpr double weatherReplyTimeout = 1.0;

// Publish changes under settingsMutex so weather and load status form one snapshot.
static void updateLoadWeather(){
  const WeatherValues& air = (settings.overrides.manualMask & (1 << WEATHER_AIR_TEMPERATURE))
                              ? settings.status.manual : settings.status.measured;
  loadTemperatureUpdateWeather(air.values[WEATHER_AIR_TEMPERATURE]);
}

static bool validWeatherField(int field, double value){
  if(!isfinite(value)){
    return false;
  }
  switch(field){
    case WEATHER_AIR_TEMPERATURE:
    case WEATHER_AIR_PRESSURE:
      return value > 0.0;
    case WEATHER_WIND_DIRECTION:
      return value >= 0.0 && value <= 360.0;
    default:
      return value >= 0.0;
  }
}

static bool validWeather(const WeatherValues& weather, int mask = WEATHER_ALL_FIELDS){
  for(int i = 0; i < WEATHER_FIELD_COUNT; ++i){
    if((mask & (1 << i)) && !validWeatherField(i, weather.values[i])){
      return false;
    }
  }

  const int pressures = (1 << WEATHER_AIR_PRESSURE) | (1 << WEATHER_WATER_PRESSURE);
  const int windSpeeds = (1 << WEATHER_WIND_AVERAGE) | (1 << WEATHER_WIND_MAXIMUM);
  return ((mask & pressures) != pressures ||
          weather.values[WEATHER_WATER_PRESSURE] <= weather.values[WEATHER_AIR_PRESSURE]) &&
         ((mask & windSpeeds) != windSpeeds ||
          weather.values[WEATHER_WIND_MAXIMUM] >= weather.values[WEATHER_WIND_AVERAGE]);
}

bool weathConfigure(const WeatherSettingsRequest& requested){
  int mask;
  if(requested.mode == WEATHER_INDEPENDENT){
    if((requested.manualMask & ~WEATHER_ALL_FIELDS) != 0){
      return false;
    }
    mask = requested.manualMask;
  }
  else{
    if(requested.manualMask != 0 || (requested.mode != WEATHER_AUTO && requested.mode != WEATHER_MANUAL)){
      return false;
    }
    mask = requested.mode == WEATHER_MANUAL ? WEATHER_ALL_FIELDS : 0;
  }

  if(!validWeather(requested.manual, mask)){
    return false;
  }

  pthread_mutex_lock(&settingsMutex);
  for(int i = 0; i < WEATHER_FIELD_COUNT; ++i){
    if(mask & (1 << i)){
      settings.status.manual.values[i] = requested.manual.values[i];
    }
  }
  settings.overrides.manualMask = mask;
  settings.overrides.storedManualMask |= mask;
  settings.status.mode = mask ? WEATHER_MANUAL : WEATHER_AUTO;
  updateLoadWeather();
  pthread_mutex_unlock(&settingsMutex);
  return true;
}

void weathUpdateMeasured(const WeatherValues& values){
  pthread_mutex_lock(&settingsMutex);
  settings.status.measured = validWeather(values) ? values : WeatherValues{};
  if(settings.status.measured.values[WEATHER_AIR_TEMPERATURE] > 0.0){
    lastMeasured = settings.status.measured;
  }
  updateLoadWeather();
  pthread_mutex_unlock(&settingsMutex);
}

bool weathSetDefaults(const WeatherValues& values){
  const bool valid = validWeather(values);
  pthread_mutex_lock(&settingsMutex);
  settings.defaults = valid ? values : WeatherValues{};
  pthread_mutex_unlock(&settingsMutex);
  return valid;
}

WeatherSnapshot weathGetSettings(LoadTemperatureSnapshot* load){
  pthread_mutex_lock(&settingsMutex);
  WeatherSnapshot current = settings;
  const WeatherValues held = lastMeasured;
  if(load){
    *load = loadTemperatureGetSettings();
  }
  pthread_mutex_unlock(&settingsMutex);

  const bool hasMeasured = current.status.measured.values[WEATHER_AIR_TEMPERATURE] > 0.0;
  const bool hasHeld = held.values[WEATHER_AIR_TEMPERATURE] > 0.0;
  const bool hasDefaults = current.defaults.values[WEATHER_AIR_TEMPERATURE] > 0.0;
  const int automaticSource = hasMeasured ? WEATHER_SOURCE_MEASURED :
                              hasHeld ? WEATHER_SOURCE_HELD :
                              hasDefaults ? WEATHER_SOURCE_DEFAULT : WEATHER_SOURCE_NONE;
  const WeatherValues& automatic = hasMeasured ? current.status.measured :
                                    hasHeld ? held : current.defaults;
  for(int i = 0; i < WEATHER_FIELD_COUNT; ++i){
    const bool manual = (current.overrides.manualMask & (1 << i)) != 0;
    current.overrides.source[i] = manual ? WEATHER_SOURCE_MANUAL : automaticSource;
    current.effective.values[i] = manual ? current.status.manual.values[i] : automatic.values[i];
  }

  const int mask = current.overrides.manualMask;
  current.status.source = mask == WEATHER_ALL_FIELDS ? WEATHER_SOURCE_MANUAL :
                          mask != 0 ? WEATHER_SOURCE_MIXED : automaticSource;
  return current;
}

WeatherValues weathGetEffective(const WeatherSnapshot& current){
  return current.effective;
}

static int _weathNet();

static bool readWeatherEndpoint(){
  const char* host = confGetStr("WeathIp");
  if(!host || !*host){
    uM("weathInit(); ERROR: Missing WeathIp in conf.");
    return false;
  }
  const char* port = confGetStr("WeathPort");
  char* end = nullptr;
  const long number = port ? strtol(port, &end, 10) : 0;
  if(number <= 0 || number > 65535 || *end != '\0'){
    uM("weathInit(); ERROR: Invalid WeathPort in conf.");
    return false;
  }

  // Observation initialization replaces the shared configuration after startup.
  weatherHost = host;
  weatherPort = static_cast<int>(number);
  return true;
}

static bool connectWeather(){
  netWeath = netclInitWithTimeOut(weatherHost.c_str(), weatherPort, weatherReplyTimeout);
  return netWeath != nullptr;
}

static void closeWeatherConnection(){
  if(netWeath){
    netclEnd(netWeath);
    netWeath = NULL;
  }
}

/*! ¥fn int weathInit()
  ¥brief weathを使用する際、必ず最初に呼び出す。
  ¥retval 0 成功
  ¥retval 0以外 エラーコード
  * thread 1, phase A0
  */
int weathInit(){
  const std::lock_guard<std::mutex> lock(networkMutex);
  if(init){
    closeWeatherConnection();
  }
  init = 0;
  memset(&request, 0, sizeof(request));
  if(controlBoardGetWeather() == CONTROL_BOARD_USE_NO){//090611 in
    return WEATH_NOT_USE;
  }
  if(controlBoardGetWeather() == CONTROL_BOARD_USE_FULL){//090611 in
    if(!readWeatherEndpoint()){
      return WEATH_PARAM_ERR;
    }
    if(!connectWeather()){
      uM("weathInit(); netclInit(); error");
      return WEATH_NET_ERR;
    }
  }
  init = 1;
  return 0;
}

/*! ¥fn int weathEnd()
  ¥brief 終了時に呼び出す。
  ¥retval 0 成功
  * thread 1, phase A2
  */
int weathEnd(){
  const std::lock_guard<std::mutex> lock(networkMutex);
  closeWeatherConnection();
  return 0;
}

/*! ¥fn int weathRepeat()
  ¥brief weathの繰り返し処理部
  ¥retval 0 成功
  ¥retval 0以外 エラーコード
*/
int weathRepeat(){
  int ret;

  if(controlBoardGetWeather() == CONTROL_BOARD_USE_NO){//090611 in
    return WEATH_NOT_USE;
  }
  if(controlBoardGetWeather() == CONTROL_BOARD_USE_FULL){//090611 in
    const std::lock_guard<std::mutex> lock(networkMutex);
    ret = _weathNet();
    if(ret){
      weathUpdateMeasured(WeatherValues{});
      return ret;
    }
  }

  return 0;
}

/*! ¥fn int weathGetState()
  ¥return 制御プログラムの状態
*/
int weathGetState(){
  const std::lock_guard<std::mutex> lock(networkMutex);
  return measuredState;
}
/*! ¥fn int weathGetWeath(double* weath)
  ¥brief 気象データ気温・気圧・水上気圧を取得する
  ¥param[out] weath データを格納するための配列。[気温][気圧][水上気圧]の順
  ¥retval 0 成功
*/
int weathGetWeath(double* weath){
  const WeatherValues current = weathGetEffective(weathGetSettings());
  memcpy(weath, current.values, sizeof(*weath) * WEATHER_WIND_DIRECTION);
  return 0;
}
/*! int weathGetWind(double* wind)
  ¥brief 気象データの風向・風速・最大瞬間風速を取得する
  ¥param[out] wind データを格納するための配列。[風向][風速][最大瞬間風速]の順
  ¥retval 0 成功
*/
int weathGetWind(double* wind){
  const WeatherValues current = weathGetEffective(weathGetSettings());
  memcpy(wind, current.values + WEATHER_WIND_DIRECTION,
         sizeof(*wind) * (WEATHER_FIELD_COUNT - WEATHER_WIND_DIRECTION));
  return 0;
}

/*! ¥fn int weathSetReq(int reqSet)
  ¥param[in] reqSet 制御プログラムへ渡す制御コード
  ¥retval 0 成功
  ¥retval 0以外 エラーコード
*/
int weathSetReq(int reqSet){
  if(reqSet < 0 || reqSet >= 6){
    uM1("weathSetReq(); invalid reqSet=%d",reqSet);
    return WEATH_SET_ERR;
  }
  const std::lock_guard<std::mutex> lock(networkMutex);
  request.reqSet = reqSet;
  return 0;
}

/*! ¥fn int _weathNet()
  ¥brief 制御プログラムとのネットワーク通信処理
  ¥retval 0 成功
  ¥retval 0以外 エラーコード
*/
int _weathNet(){
  if(!netWeath && !connectWeather()){
    return WEATH_NET_ERR;
  }

  tReqWeath wireRequest = request;
  netuCnvInt((unsigned char*)&wireRequest.reqSet);
  const int sent = netclWrite(netWeath, (const unsigned char*)&wireRequest, sizeof(wireRequest));
  if(sent != sizeof(wireRequest)){
    uM1("_weathNet(); Weather request write failed: %d", sent);
    closeWeatherConnection();
    return sent < 0 ? WEATH_NET_ERR : WEATH_NET_DAT_ERR;
  }

  tDatWeath aWeath;
  auto* payload = reinterpret_cast<unsigned char*>(&aWeath);
  using Clock = std::chrono::steady_clock;
  const auto deadline = Clock::now() + std::chrono::duration<double>(weatherReplyTimeout);
  size_t received = 0;
  while(received < sizeof(aWeath)){
    const double remaining = std::chrono::duration<double>(deadline - Clock::now()).count();
    if(remaining <= 0.0){
      break;
    }
    netclSetTimeOut(netWeath, remaining);
    const int count = netclRead(netWeath, payload + received, sizeof(aWeath) - received);
    if(count <= 0){
      break;
    }
    received += count;
  }
  if(received != sizeof(aWeath)){
    uM1("_weathNet(); Incomplete weather reply: %zu bytes", received);
    closeWeatherConnection();
    return received == 0 ? WEATH_NET_ERR : WEATH_NET_DAT_ERR;
  }
  measuredState = aWeath.status;
  const WeatherValues measured = {{aWeath.temp, aWeath.press, aWeath.water,
                                    (double)aWeath.direct, aWeath.windVel, aWeath.windVelMax}};
  if(measuredState != 0 || !validWeather(measured)){
    return WEATH_NET_DAT_ERR;
  }
  weathUpdateMeasured(measured);

  return 0;
}

