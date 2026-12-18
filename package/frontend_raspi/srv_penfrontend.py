#!/usr/bin/env python3
"""Sample the local serial instruments and serve their latest readings."""

import argparse
import ipaddress
import logging
import math
import os
import socketserver
import termios
import threading
import time
from datetime import datetime
from pathlib import Path

from penfrontend import (
    PORT, TEMPERATURE_CHANNELS, SerialPort, State, channels, encode,
    format_readings, pressure, temperature,
)


def save_sample(directory, index, channel, value, previous):
    timestamp = datetime.now()
    date = timestamp.strftime("%Y%m%d")
    if index == TEMPERATURE_CHANNELS:
        name, column, formatted = "vacgauge", "pressure[Pa]", f"{value:.6e}"
    else:
        name, column, formatted = "lakeshore", "temperature[K]", f"{value:.2f}"
    key = (date, formatted)
    if previous.get(index) == key:
        return
    path = directory / f"penguin-{name}-{date}.log"
    with path.open("a", encoding="ascii") as log:
        if log.tell() == 0:
            log.write(f"#date channel {column}\n")
        stamp = timestamp.strftime("%Y%m%d%H%M%S.%f")
        log.write(f"{stamp} {channel} {formatted}\n")
    previous[index] = key


class Monitor:
    def __init__(self, args):
        self.interval = args.interval
        self.log_dir = args.log_dir
        self.lock = threading.Lock()
        self.stop = threading.Event()
        self.readings = [(State.DISABLED, 0.0)] * (TEMPERATURE_CHANNELS + 1)
        self.devices = []
        if args.lakeshore:
            jobs = [(channel - 1, channel) for channel in args.channels]
            self.devices.append((SerialPort(args.lakeshore, odd_parity=True), temperature, jobs))
        if args.vacgauge:
            jobs = [(TEMPERATURE_CHANNELS, args.gauge_channel)]
            self.devices.append((SerialPort(args.vacgauge), pressure, jobs))
        for _, _, jobs in self.devices:
            for index, _ in jobs:
                self.readings[index] = (State.UNAVAILABLE, 0.0)

    def snapshot(self):
        with self.lock:
            return list(self.readings)

    def sample(self, serial, read, jobs, once, previous_log):
        for index, channel in jobs:
            if self.stop.is_set():
                break
            try:
                value = read(serial, channel)
            except (OSError, ValueError, termios.error) as error:
                if not isinstance(error, ValueError):
                    serial.close()
                with self.lock:
                    previous, value = self.readings[index]
                    state = State.HELD if previous >= State.MEASURED else State.UNAVAILABLE
                    self.readings[index] = (state, value)
                if once or previous != state:
                    logging.warning("%s channel %d: %s", serial.path, channel, error)
            else:
                with self.lock:
                    self.readings[index] = (State.MEASURED, value)
                if self.log_dir is not None and not once:
                    try:
                        save_sample(self.log_dir, index, channel, value, previous_log)
                    except OSError as error:
                        logging.warning("Frontend log failed: %s", error)

    def run_device(self, serial, read, jobs, once=False):
        previous_log = {}
        try:
            while not self.stop.is_set():
                start = time.monotonic()
                self.sample(serial, read, jobs, once, previous_log)
                if once:
                    break
                self.stop.wait(max(0, self.interval - (time.monotonic() - start)))
        finally:
            serial.close()


class FrontendHandler(socketserver.BaseRequestHandler):
    def handle(self):
        self.request.settimeout(1)
        try:
            self.request.sendall(encode(self.server.monitor.snapshot()))
        except OSError:
            pass


class FrontendServer(socketserver.TCPServer):
    allow_reuse_address = True


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--lakeshore", metavar="DEVICE")
    parser.add_argument("--vacgauge", metavar="DEVICE")
    parser.add_argument("--channels", type=channels, default=(1, 2, 3))
    parser.add_argument("--gauge-channel", type=int, choices=(1, 2), default=1)
    parser.add_argument("--bind", type=ipaddress.IPv4Address, default="192.168.11.33")
    parser.add_argument("--port", type=int, default=PORT)
    parser.add_argument("--interval", type=float, default=1.0)
    parser.add_argument("--log-dir", type=Path, help="Write daily frontend logs to this directory")
    parser.add_argument("--read-once", action="store_true")
    args = parser.parse_args()
    if not (args.lakeshore or args.vacgauge):
        parser.error("specify --lakeshore, --vacgauge, or both")
    if args.lakeshore and args.vacgauge and (
        os.path.realpath(args.lakeshore) == os.path.realpath(args.vacgauge)
    ):
        parser.error("the instruments must use separate serial ports")
    if not 1 <= args.port <= 65535 or not math.isfinite(args.interval) or args.interval <= 0:
        parser.error("specify a valid TCP port and positive sampling interval")

    logging.basicConfig(level=logging.INFO, format="%(levelname)s %(message)s")
    monitor = Monitor(args)
    if args.read_once:
        for device in monitor.devices:
            monitor.run_device(*device, once=True)
        readings = monitor.snapshot()
        format_readings(readings)
        return int(any(state == State.UNAVAILABLE for state, _ in readings))

    try:
        if args.log_dir is not None:
            args.log_dir.mkdir(parents=True, exist_ok=True)
        with FrontendServer((str(args.bind), args.port), FrontendHandler) as server:
            server.monitor = monitor
            workers = []
            try:
                for device in monitor.devices:
                    worker = threading.Thread(target=monitor.run_device, args=device)
                    worker.start()
                    workers.append(worker)
                logging.info("Frontend listening on %s:%d", args.bind, args.port)
                server.serve_forever()
            except KeyboardInterrupt:
                pass
            finally:
                monitor.stop.set()
                for worker in workers:
                    worker.join()
    except OSError as error:
        logging.error("%s", error)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
