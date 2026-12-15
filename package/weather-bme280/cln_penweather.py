#!/usr/bin/env python3
"""Query a penweather TCP server once."""

import argparse
import socket
import sys

from penweather import PORT, REQUEST, RESPONSE, Weather, describe


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", nargs="?", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=PORT)
    args = parser.parse_args()
    if not 1 <= args.port <= 65535:
        parser.error("--port must be between 1 and 65535")
    try:
        with socket.create_connection((args.host, args.port), timeout=5) as connection:
            connection.sendall(REQUEST.pack(0))
            with connection.makefile("rb") as stream:
                data = stream.read(RESPONSE.size)
        if len(data) != RESPONSE.size:
            raise OSError(f"received {len(data)} of {RESPONSE.size} bytes")
        weather = Weather(*RESPONSE.unpack(data))
        if weather.status != 0:
            raise OSError(f"weather unavailable (status={weather.status})")
    except OSError as error:
        print(error, file=sys.stderr)
        return 1
    print(describe(weather))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
