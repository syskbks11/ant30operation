/*!
  ¥file weath.cpp
  ¥author S.Honda
  ¥date 2024.10.24
  ¥brief Weather Function
  *
  */
#include <memory.h>
#include <mutex>

#include "configuration.h"
#include "errno.h"
#include "weath.h"
#include "controlBoard.h"
#include "loadTemperature.h"
#include "weatherClient.h"

static std::mutex networkMutex;
static weather::Client client;
static int request;
static pthread_mutex_t settingsMutex = PTHREAD_MUTEX_INITIALIZER;
static WeatherSnapshot settings;
static WeatherValues lastMeasured;
static int measuredState;

// Publish changes under settingsMutex so weather and load status form one snapshot.
static void updateLoadWeather(){
  const WeatherValues& air = (settings.overrides.manualMask & (1 << WEATHER_AIR_TEMPERATURE))
                              ? settings.status.manual : settings.status.measured;
  loadTemperatureUpdateWeather(air.values[WEATHER_AIR_TEMPERATURE]);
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

  if(!weather::validValues(requested.manual, mask)){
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
  settings.status.measured = weather::validValues(values) ? values : WeatherValues{};
  if(settings.status.measured.values[WEATHER_AIR_TEMPERATURE] > 0.0){
    lastMeasured = settings.status.measured;
  }
  updateLoadWeather();
  pthread_mutex_unlock(&settingsMutex);
}

bool weathSetDefaults(const WeatherValues& values){
  const bool valid = weather::validValues(values);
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

/*! ¥fn int weathInit()
  ¥brief weathを使用する際、必ず最初に呼び出す。
  ¥retval 0 成功
  ¥retval 0以外 エラーコード
  * thread 1, phase A0
  */
int weathInit(){
  const std::lock_guard<std::mutex> lock(networkMutex);
  client.close();
  request = 0;
  if(controlBoardGetWeather() == CONTROL_BOARD_USE_NO){
    return WEATH_NOT_USE;
  }
  if(controlBoardGetWeather() == CONTROL_BOARD_USE_FULL){
    // The client keeps a copy because observations replace the shared configuration.
    if(!client.configure(confGetStr("WeathIp"), confGetStr("WeathPort"))){
      uM("weathInit(); ERROR: Invalid WeathIp or WeathPort in conf.");
      return WEATH_PARAM_ERR;
    }
    if(!client.connect()){
      uM("weathInit(); netclInit(); error");
      return WEATH_NET_ERR;
    }
  }
  return 0;
}

/*! ¥fn int weathEnd()
  ¥brief 終了時に呼び出す。
  ¥retval 0 成功
  * thread 1, phase A2
  */
int weathEnd(){
  const std::lock_guard<std::mutex> lock(networkMutex);
  client.close();
  return 0;
}

/*! ¥fn int weathRepeat()
  ¥brief weathの繰り返し処理部
  ¥retval 0 成功
  ¥retval 0以外 エラーコード
*/
int weathRepeat(){
  if(controlBoardGetWeather() == CONTROL_BOARD_USE_NO){
    return WEATH_NOT_USE;
  }
  if(controlBoardGetWeather() == CONTROL_BOARD_USE_FULL){
    const std::lock_guard<std::mutex> lock(networkMutex);
    tDatWeath sample;
    const auto result = client.query(request, sample);
    if(result == weather::Result::Measured || result == weather::Result::InvalidSample){
      measuredState = sample.status;
    }
    if(result != weather::Result::Measured){
      weathUpdateMeasured(WeatherValues{});
      return result == weather::Result::NetworkError ? WEATH_NET_ERR : WEATH_NET_DAT_ERR;
    }
    weathUpdateMeasured(weather::values(sample));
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
  request = reqSet;
  return 0;
}
