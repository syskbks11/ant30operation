#!/bin/bash

SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P) || exit 1

is_managed_service() {
    local executable="/proc/$1/exe"
    [[ "$executable" -ef "$SCRIPT_DIR/srv_penweather" ||
       "$executable" -ef "$SCRIPT_DIR/srvSignalG" ||
       "$executable" -ef "$SCRIPT_DIR/srv_signalgen" ]]
}

pids=()
while IFS= read -r pid; do
    if is_managed_service "$pid"; then
        pids+=("$pid")
    fi
done < <(pgrep -u "$EUID" -x 'srv_penweather|srvSignalG|srv_signalgen')

if (( ${#pids[@]} == 0 )); then
    echo "No srv_penweather, srvSignalG or srv_signalgen processes found in $SCRIPT_DIR."
    exit 0
fi

ps -f -p "${pids[@]}"
read -r -p 'Stop the listed services? (y/n): ' confirmation
if [[ "$confirmation" != y ]]; then
    echo "Aborted."
    exit 0
fi

status=0
for pid in "${pids[@]}"; do
    if is_managed_service "$pid" && ! kill -TERM "$pid"; then
        status=1
    fi
done
exit "$status"
