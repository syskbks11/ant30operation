/*!
¥file obstablePath.cpp
¥author NAGAI Makoto
¥date 2009.8.12
¥brief For Tsukuba 32-m telescope & Antarctic 30-cm telescope 
*/

#include <string>

#include "obstablePath.h"


typedef struct sParamObstablePath{
	std::string directory;
	std::string group;
	std::string observer;
}tParamObstablePath;

static tParamObstablePath p;


void obstablePath_Init(){
	p = tParamObstablePath{};
}
void obstablePath_End(){
}

void obstablePath_setDirectory(const char* dir){
	p.directory = dir;
}
const char* obstablePath_getDirectory(){
	return p.directory.c_str();
}
void obstablePath_setGruop(const char* dir){
	p.group = dir;
}
const char* obstablePath_getGroup(){
	return p.group.c_str();
}
void obstablePath_setObserver(const char* dir){
	p.observer = dir;
}
const char* obstablePath_getObserver(){
	return p.observer.c_str();
}

