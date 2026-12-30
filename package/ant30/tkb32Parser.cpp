#ifndef INCLUDE_GUARD_UUID_f9de4c62_f95f_4515_a3ba_fc95885c5a64
#define INCLUDE_GUARD_UUID_f9de4c62_f95f_4515_a3ba_fc95885c5a64
/*!
  ¥file tkb32/tkb32Parser.cpp
  ¥author NAGAI Makoto
  ¥date 2008.12.08
  ¥brief Tsukuba 32m Central Program, parser for messages from a clint. 
  * for 32-m telescope & 30-cm telescope
  * 
  */
#include <stdlib.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <memory.h>
#include <time.h>
#include <math.h>
#include <unistd.h>
#include <pthread.h>

#include "configuration.h"
#include "compileDate.h"
#include "weath.h"
#include "trk.h"
//#include "calc.h"
#include "calcBoth.h"
#include "acu.h"
#include "chop.h"
#include "loadTemperature.h"
#include "powerMeter.h"
#include "fe.h"
#include "if.h"
//#include "calc2.h"
#include "be.h"
#include "tkb32Protocol.h"
#include "errno.h"
#include "tkb32Func.h"
#include "tkb32Parser.h"
#include "tkb32ParserTkb32Func.h"
#include "controlBoard.h"

typedef struct sParamTkb32Parser{
  tReq* req;           //!< クライアントからの要求
  tAns* ans;           //!< クライアントへの応答データ
}tParamTkb32Parser;


static void _parseTrackingRequest(int trkReq, tReqRemote* rem, tParamTkb32* p);
static void _parseChopperRequest(int chopReq, tParamTkb32* p);
static void _parseIfRequest(tReqRemote* rem);
static int _parseSaacqRequest(int saacqReq, tReqRemote* rem, tParamTkb32* p);

void _obsEnd();

static tParamTkb32Parser pParser;
static unsigned char settingsResult;

/*! ¥fn int setReqData(unsigned char* req, int reqSize)
  ¥brief 中央制御クライアント(tkb32cl,tkb32clGUI)から来たリクエストをセットして処理する。
  ¥brief 通信プロトコルはtkb32Protocol.hにて定義する。
  ¥param[in] req リクエストデータ
  ¥param[in] reqSize リクエストデータのサイズ[Byte]
  ¥retval 0 成功
  ¥retval -1 失敗
  * thread 1, phase A1
  */
int setReqData(unsigned char* req, int reqSize){
  static const char tkb32ConfName[] = "../etc/ant30_phaseC0.conf";
  /*
    static const char tkb32ConfName[] = "../etc/tkb32.conf";
  */
  int ret;
  tParamTkb32* p = getParam();

  if(((tReq*)req)->size != reqSize){
    uM2("setReqData(); size=%d not reqSize=%d", ((tReq*)req)->size, reqSize);
    return -1;
  }
  pParser.req = (tReq*)req;
  settingsResult = 1;

  //! プロトコルバージョンチェック
  if(pParser.req->reqVer != TKB32_REQ_VER){
    uM2("setReqData(); reqVer(%d) != TKB32_REQ_VER(%d)", pParser.req->reqVer, TKB32_REQ_VER);
    (*p).reqRet = 1;
    return 0;
  }

  //uM1("setReqData(); reqFlg=%d", pParser.req->reqFlg);
  switch(pParser.req->reqFlg){
  case 0:
    {
      //uM("setReqData(); Request Status");//090610 in, but it's noisy.
    break;
    /*
      if((*p).req->reqFlg == 0){
      //! Status
      */
    }
  case 1:
    {
    /*
      }
      else if((*p).req->reqFlg == 1){
    */
    //! Initialize
    uM("setReqData(); Request Initialize");
    const size_t paramOffset = offsetof(tReq, data) + offsetof(tReqInit, param);
    if((size_t)reqSize <= paramOffset){
      (*p).reqRet = 1;
      return -1;
    }
    tReqInit* ini = (tReqInit*)(&(pParser.req->data));
    if(ini->paramSize <= 0 || (size_t)ini->paramSize > (size_t)reqSize - paramOffset){
      uM("setReqData(); invalid initialize request size");
      (*p).reqRet = 1;
      return -1;
    }
    if((*p).thrdObsRun){
      uM("Reject Alreqdy Startobs");
      (*p).reqRet = 1;
    }
    else{
      //phase C0: initialization of an observation
      if((*p).isInitialized){
	uM("End current obs");
	_obsEnd();
	tmSleepMSec(1000); //!< 分光計のネットワークソケットの再起動が終わるまで1sec待つ。
      }
      (&ini->param)[(ini->paramSize)-1] = '\0';
      //uM2("setReqData(); reqSize=%d paramSize=%d", reqSize, ini->paramSize);
      if((&ini->param)[ini->paramSize - 1] != '\0'){
	uM("setReqData(); invalid request data");
	(*p).reqRet = 1;
	return -1;
      }
      confInit();
      confAddFile(tkb32ConfName);
      confAddStr((const char*)&ini->param);
      ret = obsInit();
      if(ret){
	uM("Error in obsInit();");
	(*p).reqRet = 1;
	_obsEnd();
	return -1;
      }
      (*p).reqRet = 0;
    }
    break;
    }
  case 2:
    {
    /*
      }
      else if((*p).req->reqFlg == 2){
    */
    //! RemoteControle
    if((size_t)reqSize < offsetof(tReq, data) + sizeof(tReqRemote)){
      (*p).reqRet = 1;
      return -1;
    }
    (*p).reqRet = 0;
    uM("setReqData(); Request remote control");
    tReqRemote* rem = (tReqRemote*)&pParser.req->data;
    //! debug
    //uM1("trkReq = %u", rem->trkReq); 
    //uM1("chopReq = %u", rem->chopReq);
    //uM1("saacqReq = %u", rem->saacqReq);
    //uM1("sasoftReq = %u", rem->sasoftReq);
    _parseTrackingRequest(rem->trkReq, rem, p);//081208 in
    /* 081208 out
       if(rem->trkReq & 1){
       //! AzEl
       }
       if(rem->trkReq & 2){
       //! Pointing Offset
       //trkSetPof(rem->trkPof, rem->trkPofCoord);
       //! 取りあえずAZEL指定で。
       trkSetPof(rem->trkPof, 3);
       }
       if(rem->trkReq & 4){
       //! Trcking Stop
       uM("Request Trcking Stop");
       trkStop();
       }
       if(rem->trkReq & 8){
       //! Stow unlock
       uM("Request Stow unlock");
       if((*p).useTrk == 1){
       (*p).reqRet = acuSetAcuUnStow();
       }else{
       (*p).reqRet = 0;
       }

       }
       if(rem->trkReq & 16){
       //! Stow lock
       uM("Request Stow lock");
       if((*p).thrdObsRun){
       uM("Reject  Already startobs");
       (*p).reqRet = 1;
       }
       else{
       if((*p).useTrk == 1){
       ret = acuSetAcuMood(3);
       if(ret){
       (*p).reqRet = 1;
       }
       }
       }
       }
       if(rem->trkReq & 32){
       //! Progrum tracking mood
       uM("Request program tracking mood");
       if((*p).useTrk == 1){
       ret = acuSetAcuMood(2);
       if(ret){
       (*p).reqRet = 1;
       }
       }
       }
       if(rem->trkReq & 64){
       //! ACU Standby
       uM("Request ACU Standby");
       if((*p).useTrk == 1){
       ret = acuSetAcuMood(0);
       if(ret){
       (*p).reqRet = 1;
       }
       }
       }
       if(rem->trkReq & 128){
       //! Drive unlock
       uM("Request Drive unlock");
       if((*p).useTrk == 1){
       ret = acuSetAcuBan(0);
       if(ret){
       (*p).reqRet = 1;
       }
       }
       }
       if(rem->trkReq & 256){
       //! Drive lock
       uM("Request Drive lock");
       //if((*p).thrdObsRun){
       //uM("Reject  Already startobs");
       //(*p).reqRet = 1;
       //}
       //else{
       if((*p).useTrk == 1){
       ret = acuSetAcuBan(1);
       if(ret){
       (*p).reqRet = 1;
       }
       }
       //}
       }
       //if(rem->trkReq & 512){
       //!Tracking Start
       //uM("Request Tracking Start");
       //}
       */
    _parseChopperRequest(rem->chopReq, p);
    /* 081208 out
       if(rem->chopReq == 1){
       //! close
       uM("Requset Chopper close");
       chopSetReq(2);       //!< 2:close
       ret = chopRepeat();
       (*p).stat.chopState = ret;
       if(ret){
       const char* hoge = "ERR";
       uM2("setReqData(); chopRepeat(); [%d(%s)] error!!", ret, hoge);//errnoStrAnt30(ret));
       (*p).reqRet = ret;
       }
       }
       else if(rem->chopReq == 2){
       //! open
       uM("Requset Chopper open");
       chopSetReq(3);       //!< 3:open
       ret = chopRepeat();
       (*p).stat.chopState = ret;
       if(ret){
       const char* hoge = "ERR";
       uM2("setReqData(); chopRepeat(); [%d(%s)] error!!", ret, hoge);//errnoStrAnt30(ret));
       (*p).reqRet = ret;
       }
       }
       else if(rem->chopReq == 3){
       //! origine
       uM("Request Chopper origine");
       chopSetReq(4);       //!< 4:origine
       ret = chopRepeat();
       (*p).stat.chopState = ret;
       if(ret){
       const char* hoge = "ERR";
       uM2("setReqData(); chopRepeat(); [%d(%s)]", ret, hoge);//errnoStrAnt30(ret));
       (*p).reqRet = ret;	
       }
       }
       else if(rem->chopReq == 4){
       //! stop
       uM("Request Chopper stop");
       chopSetReq(5);       //!< 5:stop
       ret = chopRepeat();
       (*p).stat.chopState = ret;
       if(ret){
       const char* hoge = "ERR";
       uM2("setReqData(); chopRepeat(); [%d(%s)]", ret, hoge);//errnoStrAnt30(ret));
       (*p).reqRet = ret;
       }
       }
    */
    _parseIfRequest(rem);
    /* 081208 out
       if(rem->if1Req & 1){
       //! SetFreq
       ifSetLo1Freq(rem->if1Freq);
       }
       if(rem->if1Req & 2){
       //! SetAmplitude
       ifSetLo1Amp(rem->if1Amp);
       }
       if(rem->if1Req & 4){
       //! SetAtt
       ifSetLo1Att(rem->if1Att);
       }
       if(rem->if2Req & 1){
       //! SetFreq
       ifSetLo2Freq(rem->if2Freq);
       }
       if(rem->if2Req & 2){
       //! SetAmp
       ifSetLo2Amp(rem->if2Amp);
       }
       if(rem->if1Req || rem->if2Req){
       //! Update if
       ifRepeat();
       }
    */
    ret = _parseSaacqRequest(rem->saacqReq, rem, p);
    if(ret){
      return ret;
    }
    /* 081208 out
       if(rem->saacqReq & 1){
       //! Backend Set Integ Time
       if((*p).isInitialized == 0){
       uM("setReqData(); Not initialized");
       (*p).reqRet = 1;
       return -1;
       }
       //uM("Request Set SaAcq Integ");
       }
       if(rem->saacqReq & 2){
       //! Start integration
       uM1("Request start integration OnOffR=%d", rem->saacqOnOffR);
       if((*p).isInitialized == 0){
       uM("setReqData(); Not initialized");
       (*p).reqRet = 1;
       return -1;
       }
       if((*p).thrdObsRun){
       uM("Reject  Already startobs");
       (*p).reqRet = 1;
       }
       else{
       ret = beReqState();
       if(ret){
       const char* hoge = "ERR";
       uM2("setReqData(); sacqReqState(); [%d(%s)] error!!", ret, hoge);//errnoStrAnt30(ret));
       (*p).reqRet = 1;
       }
       else{
       //int exe;
       //int saerr;
       //double tsys;
       //double totPow;
       time_t t;
       //beGetAns(&exe, &saerr, &tsys, &totPow);
       //if(exe == 3){
       //  uM("Request Integ start backend is in execution");
       //  (*p).reqRet = 1;
       //}
       //else{
       int OnOffR;
       //! 分光計への指示だし
       OnOffR = rem->saacqOnOffR;
       time(&t);
       t += 1;
       ret = integStart(OnOffR, t);
       if(ret){
       const char* hoge = "ERR";
       uM2("setReqData(); integStart(); [%d(%s)] error!!", ret, hoge);//errnoStrAnt30(ret));
       (*p).reqRet = ret;	  
       }
       //}
       }//!< if(beReqState())
       }//!< if((*p).thrdObsRun)
       }
       if(rem->saacqReq & 4){
       //! Stop backend
       if((*p).isInitialized == 0){
       uM("setReqData(); Not initialized");
       (*p).reqRet = 1;
       return -1;
       }
       uM("Request Stop Backend");
       (*p).reqRet = beReqStop();
       }
    */
    if(rem->sasoftReq & 1){
      //! Dummy
      if((*p).isInitialized == 0){
	uM("setReqData(); Not initialized");
	(*p).reqRet = 1;
	return -1;
      }
    }
    break;
    }
  case 3:
  case TKB32_REQ_START_FINITE_OBSERVATION:
    (*p).reqRet = obsLaunch(pParser.req->reqFlg == TKB32_REQ_START_FINITE_OBSERVATION);
    break;
  case 4:
    {
    /*
      }
      else if((*p).req->reqFlg == 4){
    */
    //! Stop observation
    (*p).reqRet = 1;
    uM("setReqData(); Request stop observation");
    if((*p).isInitialized == 0){
      uM("Reject  Not initialized");
    }
    else if((*p).thrdObsRun == 0){
      uM("Reject  Not Startobs");
    }
    else{
      obsStop();
      (*p).reqRet = 0;
    }
    break;
    }
  case 5:
    {
    /*
      }
      else if((*p).req->reqFlg == 5){
    */
    //! End Obs
    (*p).reqRet = 1;
    uM("setReqData(); Request end observation");
    if((*p).isInitialized == 0){
      uM("Reject  Not Initialized");
    }
    else{
      //phase C2: terminate an observation
      obsStop();
      _obsEnd();
      (*p).reqRet = 0;
    }
    break;
    }
  case 6:
    {
    /*
      }
      else if((*p).req->reqFlg == 6){
    */
    //! Paramter List
    uM("setReqData(); Request Parameter list");//090610 in
    break;
    }
  case TKB32_REQ_SET_LOAD_TEMPERATURE:
    {
      const size_t payloadOffset = offsetof(tReq, data);
      LoadTemperatureRequest request;
      if((size_t)reqSize == payloadOffset + sizeof(request)){
        memcpy(&request, req + payloadOffset, sizeof(request));
        if(loadTemperatureConfigure(request)){
          settingsResult = 0;
          uM2("Load temperature configuration: mode=%d manualK=%lf",
              request.mode, request.manualK);
        }
      }
      break;
    }
  case TKB32_REQ_SET_LOAD_TEMPERATURES:
    {
      const size_t payloadOffset = offsetof(tReq, data);
      LoadTemperaturesRequest request;
      if((size_t)reqSize == payloadOffset + sizeof(request)){
        memcpy(&request, req + payloadOffset, sizeof(request));
        if(loadTemperatureConfigure(request)){
          settingsResult = 0;
        }
      }
      break;
    }
  case TKB32_REQ_SET_LOAD_WEATHER_TRACKING:
    {
      const size_t payloadOffset = offsetof(tReq, data);
      LoadWeatherTrackingRequest request;
      if((size_t)reqSize == payloadOffset + sizeof(request)){
        memcpy(&request, req + payloadOffset, sizeof(request));
        if(loadTemperatureConfigure(request)){
          settingsResult = 0;
        }
      }
      break;
    }
  case TKB32_REQ_SET_WEATHER:
    {
      const size_t payloadOffset = offsetof(tReq, data);
      WeatherSettingsRequest request;
      if((size_t)reqSize == payloadOffset + sizeof(request)){
        memcpy(&request, req + payloadOffset, sizeof(request));
        if(weathConfigure(request)){
          settingsResult = 0;
          uM1("Weather configuration: mode=%d", request.mode);
        }
      }
      break;
    }
  default:
    {
    uM1("setReqData(); Invalid request [%d]!! Ignore.", pParser.req->reqFlg);//090610 in
    break;
    }
  }

  //uM1("debug (*p).req->reqFlg=%d", (*p).req->reqFlg);
  return 0;
}

/*! ¥fn int getAnsData(unsigned char** ans, int *ansSize)
  ¥brief 応答データを取得する
  ¥brief 通信プロトコルはtkb32Protocol.hにて定義する。
  ¥param[out] ans 応答データ
  ¥param[out] ansSize 応答データのサイズ[Byte]
  ¥retval 0 成功
  * thread 1, phase A1
  */
int getAnsData(unsigned char** ans, int *ansSize){

  tParamTkb32* p = getParam();

  const size_t headSize = sizeof(pParser.ans->size) + sizeof(pParser.ans->ansVer) + sizeof(pParser.ans->ansFlg);

  //uM1("20231030; ansflg = %d", pParser.ans->ansFlg);
  //uM2("20231030; ansSize = %d, size = %ld", ansSize, pParser.ans->size);

  uM("getAnsData();");
  if(pParser.ans){
    delete[] pParser.ans;
    pParser.ans = NULL;
  }
  long size;
  time_t t;

  if(pParser.req->reqFlg==0){
    //! Status
    time(&t);
    (*p).stat.UT = t;
    (*p).stat.LST = calcGetLST();
    //trkGetLST(&(*p).stat.LST);//081113 out
    LoadTemperatureSnapshot load;
    const WeatherSnapshot weather = weathGetSettings(&load);
    const WeatherValues effectiveWeather = weathGetEffective(weather);
    static_assert(sizeof((*p).stat.weathData) == sizeof(effectiveWeather.values),
                  "Weather status payload must have six values");
    memcpy((*p).stat.weathData, effectiveWeather.values, sizeof(effectiveWeather.values));
    (*p).stat.trkScanCnt = (*p).cntOn;
    trkGetXY(&(*p).stat.trkXYCoord, (*p).stat.trkXY);
    calcGetScanOff(&(*p).stat.trkSofCoord, (*p).stat.trkSof);
    calcGetPointOff(&(*p).stat.trkPofCoord, (*p).stat.trkPof);
    trkGetPZONE(&(*p).stat.trkPZONE);
    (*p).stat.trkRZONE = acuGetRZONE();
    //trkGetRZONE(&(*p).stat.trkRZONE);//081113
    calcGetPAZEL((*p).stat.trkP3AZEL);
    //printf("PAZEL %lf %lf¥n", (*p).stat.trkPAZEL[0], (*p).stat.trkPAZEL[1]);
    acuGetRAZEL((*p).stat.trkRAZEL);
    trkGetEAZEL((*p).stat.trkEAZEL);
    (*p).stat.trkTracking = trkGetTrackStatus();
    //trkGetTrackStatus(&(*p).stat.trkTracking);//081113 out
    acuGetACUStatus((*p).stat.trkACUStatus);
    //chopSetReq(1);
    //chopRepeat();
    (*p).stat.chopStat = chopGetState();
    (*p).stat.chopMoter = chopGetMoter();
    const LoadTemperaturesStatus& temperatures = load.temperatures;
    (*p).stat.chopTemp1 = temperatures.effective.kelvin[LOAD_TEMPERATURE_BOX];
    (*p).stat.chopTemp2 = temperatures.effective.kelvin[LOAD_TEMPERATURE_LOAD];

    (*p).stat.ifVrad = calc2GetVRAD();
    (*p).stat.if1PFreq = ifGetLo1PFreq();
    (*p).stat.if1PAmp = ifGetLo1PAmp();
    (*p).stat.if1PAtt = ifGetLo1PAtt();
    (*p).stat.if1RFreq = ifGetLo1RFreq();
    (*p).stat.if1RAmp = ifGetLo1RAmp();
    (*p).stat.if1RAtt = ifGetLo1RAtt();
    (*p).stat.if2PFreq = ifGetLo2PFreq();
    (*p).stat.if2PAmp = ifGetLo2PAmp();
    (*p).stat.if2RFreq = ifGetLo2RFreq();
    (*p).stat.if2RAmp = ifGetLo2RAmp();
    /* 081121 out
       ifGetVRAD(&(*p).stat.ifVrad);
       ifGetLo1PFreq(&(*p).stat.if1PFreq);
       ifGetLo1PAmp(&(*p).stat.if1PAmp);
       ifGetLo1PAtt(&(*p).stat.if1PAtt);
       ifGetLo1RFreq(&(*p).stat.if1RFreq);
       ifGetLo1RAmp(&(*p).stat.if1RAmp);
       ifGetLo1RAtt(&(*p).stat.if1RAtt);
       ifGetLo2PFreq(&(*p).stat.if2PFreq);
       ifGetLo2PAmp(&(*p).stat.if2PAmp);
       ifGetLo2RFreq(&(*p).stat.if2RFreq);
       ifGetLo2RAmp(&(*p).stat.if2RAmp);
    */
    //if((*p).thrdObsRun  == 0 && (*p).useSaacq){
    //if((*p).thrdObsRun == 0){
    //  (*p).stat.saacqState = beReqState();
    //  if((*p).stat.saacqState){
    //beGetAns(0, &(*p).stat.saacqExe, &(*p).stat.saacqErr, &(*p).stat.saacqTsys, &(*p).stat.saacqTotPow);
    //  }
    //}
    uM("getAnsData(); get data");
    uM1("getAnsData(); pParser.req->reqFlg=%d", pParser.req->reqFlg)
    // uM1("20231030; ansflg = %d", pParser.ans->ansFlg);
    const int statusFlags = pParser.req->size == offsetof(tReq, data) + 1 ?
                            static_cast<unsigned char>(pParser.req->data) : 0;
    const bool includeLoadTemperature = statusFlags & TKB32_STATUS_LOAD_TEMPERATURE;
    const bool includeWeather = statusFlags & TKB32_STATUS_WEATHER;
    const size_t weatherOffset = headSize + sizeof((*p).stat) +
                                 (includeLoadTemperature ? sizeof(LoadTemperatureStatus) : 0);
    const bool includeDefaults = statusFlags & TKB32_STATUS_ENVIRONMENT_DEFAULTS;
    const size_t defaultsOffset = weatherOffset + (includeWeather ? sizeof(weather.status) : 0);
    const bool includeWeatherOverrides = includeWeather && (statusFlags & TKB32_STATUS_INDEPENDENT_WEATHER);
    const size_t overridesOffset = defaultsOffset +
                                   (includeDefaults ? sizeof(temperatures) + sizeof(weather.defaults) : 0);
    const size_t observationOffset = overridesOffset + (includeWeatherOverrides ? sizeof(weather.overrides) : 0);
    const bool includeObservation = statusFlags & TKB32_STATUS_OBSERVATION;
    const size_t trackingOffset = observationOffset + (includeObservation ? sizeof(ObservationStatus) : 0);
    const bool includeTracking = statusFlags & TKB32_STATUS_LOAD_WEATHER_TRACKING;
    const size_t powerMeterOffset = trackingOffset + (includeTracking ? sizeof(load.tracking) : 0);
    const bool includePowerMeter = statusFlags & TKB32_STATUS_POWER_METER;
    size = powerMeterOffset + (includePowerMeter ? sizeof(PowerMeterStatus) : 0);
    pParser.ans = (tAns*)new unsigned char[size];
    pParser.ans->size = size;
    pParser.ans->ansFlg = 0;
    tAnsState status = (*p).stat;
    status.chopPulseValid = chopGetPulse(&status.chopPulse);
    status.feState = feGetStatus(&status.feK, &status.fePa);
    memcpy(&(pParser.ans->data), &status, sizeof(status));
    if(includeLoadTemperature){
      const int load = LOAD_TEMPERATURE_LOAD;
      const LoadTemperatureStatus temperature = {
        temperatures.manual.kelvin[load], temperatures.measured.kelvin[load],
        temperatures.effective.kelvin[load],
        (temperatures.manualMask & (1 << load)) ? LOAD_TEMPERATURE_MANUAL : LOAD_TEMPERATURE_AUTO,
        temperatures.source[load]
      };
      memcpy((unsigned char*)pParser.ans + headSize + sizeof((*p).stat),
             &temperature, sizeof(temperature));
    }
    if(includeWeather){
      memcpy((unsigned char*)pParser.ans + weatherOffset, &weather.status, sizeof(weather.status));
    }
    if(includeDefaults){
      LoadTemperaturesStatus extended = temperatures;
      if(statusFlags & TKB32_STATUS_INDEPENDENT_TEMPERATURES){
        extended.mode = LOAD_TEMPERATURE_INDEPENDENT;
      }
      else{
        extended.manualMask = 0;
      }
      memcpy((unsigned char*)pParser.ans + defaultsOffset, &extended, sizeof(extended));
      memcpy((unsigned char*)pParser.ans + defaultsOffset + sizeof(temperatures),
             &weather.defaults, sizeof(weather.defaults));
    }
    if(includeWeatherOverrides){
      memcpy((unsigned char*)pParser.ans + overridesOffset, &weather.overrides, sizeof(weather.overrides));
    }
    if(includeObservation){
      const ObservationStatus observation = obsGetStatus();
      memcpy((unsigned char*)pParser.ans + observationOffset, &observation, sizeof(observation));
    }
    if(includeTracking){
      memcpy((unsigned char*)pParser.ans + trackingOffset, &load.tracking, sizeof(load.tracking));
    }
    if(includePowerMeter){
      const PowerMeterStatus power = powerMeterGetStatus();
      memcpy((unsigned char*)pParser.ans + powerMeterOffset, &power, sizeof(power));
    }
  }
  else if(pParser.req->reqFlg == TKB32_REQ_SET_LOAD_TEMPERATURE ||
          pParser.req->reqFlg == TKB32_REQ_SET_WEATHER ||
          pParser.req->reqFlg == TKB32_REQ_SET_LOAD_TEMPERATURES ||
          pParser.req->reqFlg == TKB32_REQ_SET_LOAD_WEATHER_TRACKING){
    size = headSize + 1;
    pParser.ans = (tAns*)new unsigned char[size];
    pParser.ans->size = size;
    pParser.ans->ansFlg = pParser.req->reqFlg;
    pParser.ans->data = settingsResult;
  }
  else if((pParser.req->reqFlg > 0 && pParser.req->reqFlg < 6) ||
          pParser.req->reqFlg == TKB32_REQ_START_FINITE_OBSERVATION){
    size = headSize + sizeof(pParser.ans->data);
    pParser.ans = (tAns*)new unsigned char[size];
    pParser.ans->size = size;
    pParser.ans->ansFlg = pParser.req->reqFlg;
    pParser.ans->data = (*p).reqRet;
    uM1("20231030; ansflg = %d", pParser.ans->ansFlg);
  }
  /* 081208 out
     else if((*p).req->reqFlg==1){
     //! Initialize
     size = headSize + sizeof(pParser.ans->data);
     pParser.ans = (tAns*)new unsigned char[size];
     pParser.ans->size = size;
     pParser.ans->ansFlg = (*p).req->reqFlg;
     pParser.ans->data = (*p).reqRet;
     }
     else if((*p).req->reqFlg==2){
     //! RemoteControle
     size = headSize + sizeof(pParser.ans->data);
     pParser.ans = (tAns*)new unsigned char[size];
     pParser.ans->size = size;
     pParser.ans->ansFlg = (*p).req->reqFlg;
     pParser.ans->data = (*p).reqRet;
     }
     else if((*p).req->reqFlg==3){
     //! Strat Obs
     size = headSize + sizeof(pParser.ans->data);
     pParser.ans = (tAns*)new unsigned char[size];
     pParser.ans->size = size;
     pParser.ans->ansFlg = (*p).req->reqFlg;
     pParser.ans->data = (*p).reqRet;
     }
     else if((*p).req->reqFlg==4){
     //! Stop Obs
     size = headSize + sizeof(pParser.ans->data);
     pParser.ans = (tAns*)new unsigned char[size];
     pParser.ans->size = size;
     pParser.ans->ansFlg = (*p).req->reqFlg;
     pParser.ans->data = (*p).reqRet;
     }
     else if((*p).req->reqFlg==5){
     //! End
     size = headSize + sizeof(pParser.ans->data);
     pParser.ans = (tAns*)new unsigned char[size];
     pParser.ans->size = size;
     pParser.ans->ansFlg = (*p).req->reqFlg;
     pParser.ans->data = (*p).reqRet;
     }
  */
  pParser.ans->ansVer = TKB32_ANS_VER;
  *ans = (unsigned char*)pParser.ans;
  *ansSize = size;
  uM1("20231030; ansflg = %d", pParser.ans->ansFlg);
  uM2("20231030; ansSize = %ld, size = %ld", *ansSize, size);
  return 0;
}

/**
 * thread 1, phase A1
 */
void _parseTrackingRequest(int trkReq, tReqRemote* rem, tParamTkb32* p){
  int ret;

  if(trkReq & 1){
    //! AzEl
  }
  if(trkReq & 2){
    //! Pointing Offset
    //trkSetPof(rem->trkPof, rem->trkPofCoord);
    //! 取りあえずAZEL指定で。
    trkSetPof(rem->trkPof, 3);
  }
  if(trkReq & 4){
    //! Trcking Stop
    uM("Request Trcking Stop");
    trkStop();
  }
  if(trkReq & 8){
    //! Stow unlock
    uM("Request Stow unlock");
    if(controlBoardGetAntenna() == CONTROL_BOARD_USE_FULL){//090610 in
      /* 090610 out
         if((*p).useTrk == 1){
      */
      (*p).reqRet = acuSetAcuUnStow();
    }else{
      (*p).reqRet = 0;
    }

  }
  if(trkReq & 16){
    //! Stow lock
    uM("Request Stow lock");
    if((*p).thrdObsRun){
      uM("Reject  Already startobs");
      (*p).reqRet = 1;
    }
    else{
      if(controlBoardGetAntenna() == CONTROL_BOARD_USE_FULL){//090610 in
        /* 090610 out
           if((*p).useTrk == 1){
        */
        ret = acuSetAcuMood(3);
        if(ret){
          (*p).reqRet = 1;
        }
      }
    }
  }
  if(trkReq & 32){
    //! Progrum tracking mood
    uM("Request program tracking mood");
    if(controlBoardGetAntenna() == CONTROL_BOARD_USE_FULL){//090610 in
      /* 090610 out
         if((*p).useTrk == 1){
      */
      ret = acuSetAcuMood(2);
      if(ret){
        (*p).reqRet = 1;
      }
    }
  }
  if(trkReq & 64){
    //! ACU Standby
    uM("Request ACU Standby");
    if(controlBoardGetAntenna() == CONTROL_BOARD_USE_FULL){//090610 in
      /* 090610 out
         if((*p).useTrk == 1){
      */
      ret = acuSetAcuMood(0);
      if(ret){
        (*p).reqRet = 1;
      }
    }
  }
  if(trkReq & 128){
    //! Drive unlock
    uM("Request Drive unlock");
    if(controlBoardGetAntenna() == CONTROL_BOARD_USE_FULL){//090610 in
      /* 090610 out
         if((*p).useTrk == 1){
      */
      ret = acuSetAcuBan(0);
      if(ret){
        (*p).reqRet = 1;
      }
    }
  }
  if(trkReq & 256){
    //! Drive lock
    uM("Request Drive lock");
    //if((*p).thrdObsRun){
    //uM("Reject  Already startobs");
    //(*p).reqRet = 1;
    //}
    //else{
    if(controlBoardGetAntenna() == CONTROL_BOARD_USE_FULL){//090610 in
      /* 090610 out
         if((*p).useTrk == 1){
      */
      ret = acuSetAcuBan(1);
      if(ret){
        (*p).reqRet = 1;
      }
    }
    //}
  }
  //if(trkReq & 512){
  //!Tracking Start
  //uM("Request Tracking Start");
  //}
}

/**
 * thread 1, phase A1
 */
void _parseChopperRequest(int chopReq, tParamTkb32* p){
  int ret;
  if(chopReq == 1){
    //! close
    uM("Requset Chopper close");
    chopSetReq(2);       //!< 2:close
    ret = chopRepeat();
    (*p).stat.chopState = ret;
    if(ret){
      const char* hoge = "ERR";
      uM2("setReqData(); chopRepeat(); [%d(%s)] error!!", ret, hoge);//errnoStrAnt30(ret));
      (*p).reqRet = ret;
    }
  }
  else if(chopReq == 2){
    //! open
    uM("Requset Chopper open");
    chopSetReq(3);       //!< 3:open
    ret = chopRepeat();
    (*p).stat.chopState = ret;
    if(ret){
      const char* hoge = "ERR";
      uM2("setReqData(); chopRepeat(); [%d(%s)] error!!", ret, hoge);//errnoStrAnt30(ret));
      (*p).reqRet = ret;
    }
  }
  else if(chopReq == 3){
    //! origine
    uM("Request Chopper origine");
    chopSetReq(4);       //!< 4:origine
    ret = chopRepeat();
    (*p).stat.chopState = ret;
    if(ret){
      const char* hoge = "ERR";
      uM2("setReqData(); chopRepeat(); [%d(%s)]", ret, hoge);//errnoStrAnt30(ret));
      (*p).reqRet = ret;	
    }
  }
  else if(chopReq == 4){
    //! stop
    uM("Request Chopper stop");
    chopSetReq(5);       //!< 5:stop
    ret = chopRepeat();
    (*p).stat.chopState = ret;
    if(ret){
      const char* hoge = "ERR";
      uM2("setReqData(); chopRepeat(); [%d(%s)]", ret, hoge);//errnoStrAnt30(ret));
      (*p).reqRet = ret;
    }
  }
}

/**
 * thread 1, phase A1
 */
void _parseIfRequest(tReqRemote* rem){
  if(rem->if1Req & 1){
    //! SetFreq
    ifSetLo1Freq(rem->if1Freq);
  }
  if(rem->if1Req & 2){
    //! SetAmplitude
    ifSetLo1Amp(rem->if1Amp);
  }
  if(rem->if1Req & 4){
    //! SetAtt
    ifSetLo1Att(rem->if1Att);
  }
  if(rem->if2Req & 1){
    //! SetFreq
    ifSetLo2Freq(rem->if2Freq);
  }
  if(rem->if2Req & 2){
    //! SetAmp
    ifSetLo2Amp(rem->if2Amp);
  }
  if(rem->if1Req || rem->if2Req){
    //! Update if
    ifRepeat();
  }
}

/**
 * thread 1, phase A1
 */
int _parseSaacqRequest(int saacqReq, tReqRemote* rem, tParamTkb32* p){
  int ret;
  if(saacqReq & 1){
    //! Backend Set Integ Time
    if((*p).isInitialized == 0){
      uM("setReqData(); Not initialized");
      (*p).reqRet = 1;
      return -1;
    }
    //uM("Request Set SaAcq Integ");
  }
  if(saacqReq & 2){
    //! Start integration
    uM1("Request start integration OnOffR=%d", rem->saacqOnOffR);
    if((*p).isInitialized == 0){
      uM("setReqData(); Not initialized");
      (*p).reqRet = 1;
      return -1;
    }
    if((*p).thrdObsRun){
      uM("Reject  Already startobs");
      (*p).reqRet = 1;
    }
    else{
      ret = beReqState();
      if(ret){
        const char* hoge = "ERR";
        uM2("setReqData(); sacqReqState(); [%d(%s)] error!!", ret, hoge);//errnoStrAnt30(ret));
        (*p).reqRet = 1;
      }
      else{
        //int exe;
        //int saerr;
        //double tsys;
        //double totPow;
        time_t t;
        //beGetAns(&exe, &saerr, &tsys, &totPow);
        //if(exe == 3){
        //  uM("Request Integ start backend is in execution");
        //  (*p).reqRet = 1;
        //}
        //else{
        int OnOffR;
        //! 分光計への指示だし
        OnOffR = rem->saacqOnOffR;
        time(&t);
        t += 1;
        ret = integStart(OnOffR, t);
        if(ret){
          const char* hoge = "ERR";
          uM2("setReqData(); integStart(); [%d(%s)] error!!", ret, hoge);//errnoStrAnt30(ret));
          (*p).reqRet = ret;	  
        }
        //}
      }//!< if(beReqState())
    }//!< if((*p).thrdObsRun)
  }
  if(saacqReq & 4){
    //! Stop backend
    if((*p).isInitialized == 0){
      uM("setReqData(); Not initialized");
      (*p).reqRet = 1;
      return -1;
    }
    uM("Request Stop Backend");
    (*p).reqRet = beReqStop();
  }
  return 0;//normal end
}

/**
 * thread 1, phase C2
 */
void _obsEnd(){
  if(pParser.ans){
    delete[] pParser.ans;
    pParser.ans = NULL;
  }
  obsEnd();
}

#endif
