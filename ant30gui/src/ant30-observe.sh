#!/bin/sh
set -eu
directory=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
exec "$directory/ant30ctl" observe --config "${ANT30_CLIENT_CONFIG:-$directory/../../tcs01/etc/tkb32cl.conf}" "$@"
