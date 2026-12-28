#!/bin/bash
SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P) || exit 1

echo starting srv_penweather...
"${SCRIPT_DIR}/srv_penweather" > ./out_penweather.txt 2>&1 &
sleep 1
cat ./out_penweather.txt
echo ---------
ps aux |grep srv_penweather |grep -v grep
echo ---------

echo starting srvSignalG...
"${SCRIPT_DIR}/srvSignalG" > ./out_signalG.txt 2>&1 &
sleep 1
cat ./out_signalG.txt
echo ---------
ps aux | grep srvSignalG | grep -v grep
echo ---------

echo starting srv_penpowermeter...
"${SCRIPT_DIR}/srv_penpowermeter" 192.168.11.3 5 10013 > ./out_penpowermeter.txt 2>&1 &
power_meter_pid=$!
sleep 1
cat ./out_penpowermeter.txt
echo ---------
ps -f -p "$power_meter_pid"
echo ---------
