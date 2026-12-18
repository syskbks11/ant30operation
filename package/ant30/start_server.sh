#!/bin/bash
SCRIPT_DIR=$(cd $(dirname $0); pwd)

echo starting srv_penweather...
${SCRIPT_DIR}/srv_penweather > ./out_penweather.txt 2>&1 &
sleep 1
cat ./out_penweather.txt
echo ---------
ps aux |grep srv_penweather |grep -v grep
echo ---------

echo starting srvSignalG...
${SCRIPT_DIR}/srvSignalG > ./out_signalG.txt 2>&1 &
sleep 1
cat ./out_signalG.txt
echo ---------
ps aux | grep srvSignalG | grep -v grep
echo ---------
