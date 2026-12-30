#ifndef INCLUDE_GUARD_UUID_d1a172ec_12b8_40bc_a589_62cd5fbd6ae9
#define INCLUDE_GUARD_UUID_d1a172ec_12b8_40bc_a589_62cd5fbd6ae9
/*!
  ¥file chop.cpp
  ¥author Y.Koide
  ¥date 2006.11.20
  ¥brief Chopper Wheel Function
  *
  * Changed by NAGAI Makoto
  * for 32-m telescope & 30-cm telescope
  *
  */
#include <stdlib.h>
#include <memory.h>
#include <mutex>

#include "configuration.h"
#include "errno.h"
#include "chop.h"
#include "controlBoard.h"
#include "loadTemperature.h"

static const double ABS_ZERO = 273.15;

//! 強度較正装置へのリクエスト構造体
typedef struct sReqChop{
  int reqSet;        //!< 制御コマンド 0:none, 1:status, 2:close, 3:open, 4:origin, 5:stop
}tReqChop;

//! 強度較正装置からの応答構造体
typedef struct aAnsChop{
  int ansState;      //!< 状態 0:none, 1:close, 2:open(origin), 3:No Signal
  int ansMotor;      //!<  モータの状態 0:none, 1:closeへ回転中, 2:open, 3:originへ回転中, 4:stop
  double ansTemp1;   //!< 温度計Ch1  -300:Error, other(>-273):℃
  double ansTemp2;   //!< 温度計Ch2(Chopper)  -300:Error, other(>-273):℃
  int ansInterlock;  //!< インターロック 0:OFF, 1:ON
  int ansError;      //!< エラーデータ(予備) 0:No Error
}tAnsChop;

//! Chopのパラメーター構造体
typedef struct sParamChop{
  /*
    char ChopIp[256];  //!< 制御プログラムのIP
    int ChopPort;      //!< 制御プログラムのPort
  */
  /*
    int reqSet;        //!< 制御プログラムへのリクエストコード
  */
  tAnsChop aChop;    //!< 制御プログラムからの応答データ
}tParamChop;


static int init = 0;
static netClass_t* netChop = NULL;
static tParamChop p;
static thread_local tReqChop reqChop;
static std::mutex chopNetMutex;
static std::mutex chopPulseMutex;
static int chopPulse;
static bool chopPulseValid;

static int _chopNet();
static int _chopNetInit();
static void setParam();
static int checkParam();

/*! ¥fn int chopInit()
  ¥brief chopを使用する際、必ず最初に呼び出す。
  ¥retval 0 成功
  ¥retval 0以外 エラーコード
  * thread 1, phase A0
  */
int chopInit(){

  if(init){
    chopEnd();
  }
  init = 0;
  reqChop.reqSet = 0;
  memset(&p, 0, sizeof(p));
  setParam();
  if(checkParam()){
    uM("chopInit(); checkParam(); error");
    return CHOP_PARAM_ERR;
  }
  if(controlBoardGetChopper() == CONTROL_BOARD_USE_NO){//090611 in
    return CHOP_NOT_USE;
  }
  if(controlBoardGetChopper() == CONTROL_BOARD_USE_FULL){//090611 in
    _chopNetInit();
    if(netChop==NULL){
      uM("chopInit(); netclInit(); error");
      return CHOP_NET_ERR;
    }
  }
  init = 1;
  return 0;
}

/*! ¥fn int chopEnd()
  ¥brief 終了時に呼び出す。
  ¥retval 0 成功
  * thread 1, phase A2
  */
int chopEnd(){
  std::lock_guard<std::mutex> netLock(chopNetMutex);
  {
    std::lock_guard<std::mutex> lock(chopPulseMutex);
    chopPulseValid = false;
  }
  loadTemperatureUpdateMeasured(LoadTemperatureValues{});
  if(netChop){
    netclEnd(netChop);
    netChop = NULL;
  }
  return 0;
}

/*! ¥fn int chopRepeat()
  ¥brief chopの繰り返し処理部
  ¥retval 0 成功
  ¥retval 0以外 エラーコード
*/
int chopRepeat(){
  int ret;

  if(controlBoardGetChopper() == CONTROL_BOARD_USE_NO){//090611 in
    return CHOP_NOT_USE;
  }
  if(controlBoardGetChopper() == CONTROL_BOARD_USE_FULL){//090611 in
    std::lock_guard<std::mutex> netLock(chopNetMutex);
    ret = _chopNet();
    if(ret){
      {
        std::lock_guard<std::mutex> lock(chopPulseMutex);
        chopPulseValid = false;
      }
      loadTemperatureUpdateMeasured(LoadTemperatureValues{});
      return ret;
    }
  }

  return 0;
}

/*! ¥fn int chopGetState()
  ¥return 制御プログラムの状態
*/
int chopGetState(){
  return p.aChop.ansState;
}

/*! ¥fn chopGetMoter()
  ¥return モータ−の状態
*/
int chopGetMoter(){
  return p.aChop.ansMotor;
}

int chopGetPulse(int* pulse){
  std::lock_guard<std::mutex> lock(chopPulseMutex);
  *pulse = chopPulseValid ? chopPulse : 0;
  return chopPulseValid;
}

/*! ¥fn double chopGetTemp1()
  ¥return 温度計Ch1
*/
double chopGetTemp1(){
  return p.aChop.ansTemp1;
}

/*! ¥fn double chopGetTemp2()
  ¥return 温度計Ch2(Chopper)
*/
double chopGetTemp2(){
  return p.aChop.ansTemp2;
}

/*! ¥fn int chopGetInterlock()
  ¥return インターロックの状態
*/
int chopGetInterlock(){
  return p.aChop.ansInterlock;
}

/*! ¥fn int chopGetError()
  ¥return 制御プログラムエラー情報
*/
int chopGetError(){
  return p.aChop.ansError;
}

/*! ¥fn int chopSetReq(int reqSet)
  ¥param[in] reqSet 制御プログラムへ渡す制御コード
  ¥retval 0 成功
  ¥retval 0以外 エラーコード
*/
int chopSetReq(int reqSet){
  if(reqSet < 0 || reqSet >= 6){
    uM1("chopSetReq(); invalid reqSet=%d",reqSet);
    return CHOP_SET_ERR;
  }
  //uM1("debug chopSetReq(); reqSet = %d", reqSet);
  reqChop.reqSet = reqSet;
  return 0;
}

/*! ¥fn int _chopNet()
  ¥brief 制御プログラムとのネットワーク通信処理
  ¥retval 0 成功
  ¥retval 0以外 エラーコード
*/
int _chopNet(){

  tAnsChop aChop;
  int ret;

  // Use the status request with pulse information at the existing polling interval.
  const bool pulseStatus = reqChop.reqSet == 1;
  tReqChop request = {pulseStatus ? 6 : reqChop.reqSet};
  netuCnvInt((unsigned char*)&request.reqSet);
  ret = netclWrite(netChop, (const unsigned char*)&request, sizeof(request));
  if(ret < 0){
    uM1("_chopNet(); Chopper network error = %d", ret);
    return CHOP_NET_ERR;
  }
  else if(ret != sizeof(request)){
    uM1("_chopNet(); Chopper send size error = %d", ret);
    return CHOP_NET_DAT_ERR;
  }
  ret = netclRead(netChop, (unsigned char*)&aChop, sizeof(aChop));
  if(ret < 0){
    uM1("_chopNet(); Chopper network error = %d", ret);
    return CHOP_NET_ERR;
  }
  if(ret != sizeof(aChop)){
    uM1("_chopNet(); Chopper receive size error = %d", ret);
    return CHOP_NET_DAT_ERR;
  }
  netuCnvInt((unsigned char*)&aChop.ansState);
  netuCnvInt((unsigned char*)&aChop.ansMotor);
  netuCnvLong((unsigned char*)&aChop.ansTemp1);
  netuCnvLong((unsigned char*)&aChop.ansTemp2);
  netuCnvInt((unsigned char*)&aChop.ansInterlock);
  netuCnvInt((unsigned char*)&aChop.ansError);
  p.aChop.ansState = aChop.ansState;
  p.aChop.ansMotor = aChop.ansMotor;
  p.aChop.ansTemp1 = aChop.ansTemp1 + ABS_ZERO;
  p.aChop.ansTemp2 = aChop.ansTemp2 + ABS_ZERO;
  {
    std::lock_guard<std::mutex> lock(chopPulseMutex);
    chopPulseValid = pulseStatus && aChop.ansInterlock == 1;
    if(chopPulseValid){
      chopPulse = aChop.ansError;
    }
  }
  if(!pulseStatus){
    p.aChop.ansInterlock = aChop.ansInterlock;
    p.aChop.ansError = aChop.ansError;
  }
  LoadTemperatureValues measured = {};
  measured.kelvin[LOAD_TEMPERATURE_LOAD] = p.aChop.ansTemp2;
  measured.kelvin[LOAD_TEMPERATURE_BOX] = p.aChop.ansTemp1;
  loadTemperatureUpdateMeasured(measured);
  return 0;
}

/**
 * thread 1, phase A0
 */
int _chopNetInit(){

  char chopIp[256];  //!< 制御プログラムのIP
  int chopPort = 0;  //!< 制御プログラムのPort

  // load and check parameters from configuration
  if(confSetKey("ChopIp"))
    memcpy(&chopIp, confGetVal(), strlen(confGetVal())+1);
  else{
    uM("_chopNetInit(); ERROR: There is no ChopIp in conf.");
    return 1;
  }
  if(confSetKey("ChopPort"))
    chopPort = atoi(confGetVal());
  if(chopPort <= 0){
    uM1("_chopNetInit(); ERROR: Invalid ChopPort (%d).", chopPort);
    return 1;
  }

  // init net
  uM2("chopInit(); connecting to %s:%d", chopIp, chopPort);
  netChop = netclInitWithTimeOut(chopIp, chopPort, 3.0);
  if(netChop){
    netclSetTimeOut(netChop, -1);
  }

  return 0;
}

/*! ¥fn void setParam()
  ¥brief パラメーター情報を取得する
  * thread 1, phase A0
  */
void setParam(){
}

/*! ¥fn int checkParam()
  ¥brief パラメーターのチェック
  ¥retval 0 成功
  ¥retval -1 失敗
  * thread 1, phase A0
  */
int checkParam(){
  return 0;
}
#endif

