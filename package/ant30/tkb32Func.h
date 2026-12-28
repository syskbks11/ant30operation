#ifndef INCLUDE_GUARD_UUID_da38221c_4316_4b40_90b7_a49694486572
#define INCLUDE_GUARD_UUID_da38221c_4316_4b40_90b7_a49694486572
/*!
\file tkb32/tkb32Func.h
\author Y.Koide
\date 2007.01.01
\brief Tsukuba 32m Central Program Functions
\brief init() -> repeat() -> end()
*/
#ifndef __TKB32FUNC_H__
#define __TKB32FUNC_H__
#ifdef __cplusplus
extern "C"{
#endif

  double loadStartupDefaults(const char* fileName);
  int init(double initialLo1PowerDbm);
  int end();
//  int setReqData(unsigned char* req, int reqSize);
//  int getAnsData(unsigned char** ans, int *ansSize);

#ifdef __cplusplus
}
#endif
#endif
#endif

