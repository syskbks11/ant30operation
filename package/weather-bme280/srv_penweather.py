#!/usr/bin/env python3
"""Serve BME280 measurements to ant30 using the penweather TCP protocol."""

import argparse
import logging
import socketserver
import threading
import time
from datetime import datetime
from pathlib import Path

from bme280 import find_device, read_weather
from penweather import PORT, REQUEST, RESPONSE, Weather, describe


class WeatherServer(socketserver.ThreadingTCPServer):
    allow_reuse_address = True
    daemon_threads = True
    sample = RESPONSE.pack(*Weather())


class WeatherHandler(socketserver.StreamRequestHandler):
    timeout = 60

    def handle(self):
        try:
            while len(self.rfile.read(REQUEST.size)) == REQUEST.size:
                # The original server ignores the control code and returns the current sample.
                self.request.sendall(self.server.sample)
        except OSError:
            return


def save_sample(directory, weather, previous):
    timestamp = datetime.fromtimestamp(weather.unix_time)
    date = timestamp.strftime("%Y%m%d")
    key = (date, round(weather.temperature_k, 2),
           round(weather.humidity_percent, 2), round(weather.pressure_hpa, 2))
    if key == previous:
        return previous

    path = directory / f"penguin-weather-{date}.log"
    with path.open("a", encoding="ascii") as log:
        if log.tell() == 0:
            log.write("#date temperature[K] humidity% water[hPa] pressure[hPa] "
                      "windDirec windVel windVelmax statusCode\n")
        stamp = timestamp.strftime("%Y%m%d%H%M%S.%f")
        log.write(f"{stamp} {weather.temperature_k:.2f} {weather.humidity_percent:.2f} "
                  f"{weather.water_hpa:.2f} {weather.pressure_hpa:.2f} "
                  f"{weather.direction} {weather.wind_ms:.2f} {weather.gust_ms:.2f} "
                  f"{weather.status}\n")
    return key


def sample_weather(server, args, stop):
    device = args.iio_device
    measured = None
    previous_log = None
    while not stop.is_set():
        try:
            if device is None:
                device = find_device()
            weather = read_weather(device)
        except (OSError, ValueError) as error:
            server.sample = RESPONSE.pack(*Weather(unix_time=time.time()))
            if measured is not False:
                logging.warning("BME280 unavailable: %s", error)
            measured = False
            device = args.iio_device
        else:
            # Publish one complete, immutable frame for all connected clients.
            server.sample = RESPONSE.pack(*weather)
            if not measured:
                logging.info("Reading %s (%s)", device, describe(weather))
            measured = True
            if args.log_dir is not None:
                try:
                    previous_log = save_sample(args.log_dir, weather, previous_log)
                except OSError as error:
                    logging.warning("Weather log failed: %s", error)
        stop.wait(1.0)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bind", default="0.0.0.0", help="IPv4 address to listen on")
    parser.add_argument("--port", type=int, default=PORT, help=f"TCP port (default {PORT})")
    parser.add_argument("--iio-device", type=Path, help="IIO directory (default: discover BME280)")
    parser.add_argument("--log-dir", type=Path, help="Write daily weather logs to this directory")
    parser.add_argument("--read-once", action="store_true", help="Read the sensor without opening a socket")
    args = parser.parse_args()
    if not 1 <= args.port <= 65535:
        parser.error("--port must be between 1 and 65535")
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")

    try:
        if args.read_once:
            print(describe(read_weather(args.iio_device or find_device())))
            return 0
        if args.log_dir is not None:
            args.log_dir.mkdir(parents=True, exist_ok=True)
        with WeatherServer((args.bind, args.port), WeatherHandler) as server:
            stop = threading.Event()
            sampler = threading.Thread(target=sample_weather, args=(server, args, stop), daemon=True)
            sampler.start()
            logging.info("Listening on %s:%d", *server.server_address)
            try:
                server.serve_forever()
            except KeyboardInterrupt:
                pass
            finally:
                stop.set()
                sampler.join()
    except (OSError, ValueError) as error:
        logging.error("%s", error)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
