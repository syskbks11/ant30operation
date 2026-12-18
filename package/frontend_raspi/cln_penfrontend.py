#!/usr/bin/env python3
"""Read one snapshot from a penfrontend server."""

import argparse
import socket
import sys

from penfrontend import PORT, decode, format_readings


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", nargs="?", default="127.0.0.1")
    parser.add_argument("port", nargs="?", type=int, default=PORT)
    args = parser.parse_args()
    if not 1 <= args.port <= 65535:
        parser.error("port must be between 1 and 65535")
    try:
        with socket.create_connection((args.host, args.port), timeout=1) as connection:
            with connection.makefile("rb") as stream:
                line = stream.readline(512)
        readings = decode(line)
    except (OSError, ValueError) as error:
        print(error, file=sys.stderr)
        return 1
    format_readings(readings)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
