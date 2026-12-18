#!/usr/bin/env python3
"""Serve the latest temperatures from an existing Lake Shore logger."""

import argparse
import ipaddress
import logging
import math
import threading
import time
from datetime import datetime, timedelta
from pathlib import Path

from penfrontend import PORT, TEMPERATURE_CHANNELS, State, channels, format_readings
from srv_penfrontend import FrontendHandler, FrontendServer


def reverse_rows(stream):
    """Read complete lines from a snapshot of the file, starting at the end."""
    position = stream.seek(0, 2)
    prefix = b""
    at_end = True
    while position:
        size = min(position, 4096)
        position -= size
        stream.seek(position)
        rows = (stream.read(size) + prefix).split(b"\n")
        prefix = rows[0]
        for row in reversed(rows[1:]):
            if at_end:
                # The last fragment might still be getting written by the logger.
                at_end = False
            else:
                yield row
    if not at_end:
        yield prefix


def kelvin(field):
    try:
        value = float(field)
    except ValueError:
        return None
    return value if math.isfinite(value) and value > 0 else None


def latest_row(path):
    try:
        with path.open("rb") as stream:
            for row in reverse_rows(stream):
                fields = row.split()
                if len(fields) != TEMPERATURE_CHANNELS + 2 or fields[0].startswith(b"#"):
                    continue
                try:
                    timestamp = float(fields[1])
                except ValueError:
                    continue
                if math.isfinite(timestamp) and timestamp > 0:
                    return timestamp, tuple(kelvin(field) for field in fields[2:])
    except FileNotFoundError:
        pass
    return None


def daily_path(root, day):
    return root / day.strftime("%Y/%m/%Y%m%d_lakeshore.raw")


class LogMonitor:
    def __init__(self, args):
        self.args = args
        self.stop = threading.Event()
        self.timestamp = None
        self.readings = tuple(
            (State.UNAVAILABLE if channel in args.channels else State.DISABLED, 0.0)
            for channel in range(1, TEMPERATURE_CHANNELS + 2)
        )

    def snapshot(self):
        return self.readings

    def find_latest(self, now):
        if self.args.log_file is not None:
            return latest_row(self.args.log_file)
        today = daily_path(self.args.log_dir, now)
        yesterday = daily_path(self.args.log_dir, now - timedelta(days=1))
        for path in (today, yesterday):
            sample = latest_row(path)
            if sample is not None:
                return sample
        if self.timestamp is None:
            # At startup the most recent log can be older than yesterday.
            for path in sorted(self.args.log_dir.glob("*/*/*_lakeshore.raw"), reverse=True):
                if path < yesterday:
                    sample = latest_row(path)
                    if sample is not None:
                        return sample
        return None

    def sample(self):
        now = time.time()
        try:
            sample = self.find_latest(datetime.fromtimestamp(now))
        except OSError as error:
            logging.warning("Cannot read Lake Shore log: %s", error)
            sample = None

        fresh = False
        temperatures = (None,) * TEMPERATURE_CHANNELS
        if sample is not None:
            timestamp, logged = sample
            if self.timestamp is None or timestamp >= self.timestamp:
                self.timestamp = timestamp
                temperatures = logged
                fresh = 0 <= time.time() - timestamp <= self.args.max_age

        readings = list(self.readings)
        for channel in self.args.channels:
            index = channel - 1
            value = temperatures[index]
            state, previous_value = readings[index]
            if value is not None:
                readings[index] = (State.MEASURED if fresh else State.HELD, value)
            elif state == State.MEASURED:
                readings[index] = (State.HELD, previous_value)
        self.readings = tuple(readings)

    def run(self):
        while not self.stop.is_set():
            self.sample()
            self.stop.wait(self.args.interval)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    source = parser.add_mutually_exclusive_group()
    source.add_argument("--log-dir", type=Path, default=Path(__file__).resolve().parent.parent / "data/thermo",
                        help="Lake Shore log root containing YYYY/MM directories (default: ../data/thermo)")
    source.add_argument("--log-file", type=Path, help="Read a specific Lake Shore .raw file")
    parser.add_argument("--channels", type=channels, default=tuple(range(1, TEMPERATURE_CHANNELS + 1)),
                        help="PENFRONTEND1 channels 1–8 (log columns ch0–ch7)")
    parser.add_argument("--bind", type=ipaddress.IPv4Address, default="192.168.11.33")
    parser.add_argument("--port", type=int, default=PORT)
    parser.add_argument("--interval", type=float, default=1.0, help="Log polling interval in seconds")
    parser.add_argument("--max-age", type=float, default=45.0, help="Maximum sample age in seconds before Held")
    parser.add_argument("--read-once", action="store_true")
    args = parser.parse_args()
    if not 1 <= args.port <= 65535:
        parser.error("--port must be between 1 and 65535")
    if any(not math.isfinite(value) or value <= 0 for value in (args.interval, args.max_age)):
        parser.error("--interval and --max-age must be positive and finite")

    logging.basicConfig(level=logging.INFO, format="%(levelname)s %(message)s")
    monitor = LogMonitor(args)
    if args.read_once:
        monitor.sample()
        readings = monitor.snapshot()
        format_readings(readings)
        return int(all(state < State.MEASURED for state, _ in readings))

    try:
        with FrontendServer((str(args.bind), args.port), FrontendHandler) as server:
            server.monitor = monitor
            worker = threading.Thread(target=monitor.run)
            worker.start()
            try:
                logging.info("Frontend listening on %s:%d", *server.server_address)
                server.serve_forever()
            except KeyboardInterrupt:
                pass
            finally:
                monitor.stop.set()
                worker.join()
    except OSError as error:
        logging.error("%s", error)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
