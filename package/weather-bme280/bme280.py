"""Read compensated measurements from the Linux IIO BME280 driver."""

import math
import time
from pathlib import Path

from penweather import Weather

IIO_ROOT = Path("/sys/bus/iio/devices")


def find_device():
    devices = []
    for device in sorted(IIO_ROOT.glob("iio:device*")):
        try:
            name = (device / "name").read_text(encoding="ascii").strip()
        except FileNotFoundError:
            # IIO devices can disappear during enumeration.
            continue
        if name == "bme280":
            devices.append(device)
    if not devices:
        raise OSError("BME280 IIO device not found. Check the sensor and i2c-sensor overlay.")
    if len(devices) != 1:
        raise OSError("Multiple BME280 devices found. Select one with --iio-device.")
    return devices[0]


def read_value(device, attribute):
    path = device / attribute
    try:
        return float(path.read_text(encoding="ascii"))
    except ValueError as error:
        raise ValueError(f"{path}: invalid numeric value") from error


def read_weather(device):
    temperature_c = read_value(device, "in_temp_input") / 1000.0
    humidity = read_value(device, "in_humidityrelative_input") / 1000.0
    pressure_hpa = read_value(device, "in_pressure_input") * 10.0
    if not (-40.0 <= temperature_c <= 85.0 and 0.0 <= humidity <= 100.0
            and 300.0 <= pressure_hpa <= 1100.0):
        raise ValueError(f"{device}: BME280 measurement out of range "
                         f"({temperature_c} °C, {humidity} %, {pressure_hpa} hPa)")

    temperature_k = temperature_c + 273.15
    # Use the same saturation-pressure calculation as the original srv_penweather.
    critical_temperature = 647.3
    tau = 1.0 - temperature_k / critical_temperature
    exponent = (-7.76451 * tau + 1.45838 * tau**1.5 - 2.7758 * tau**3
                - 1.23303 * tau**6) / (temperature_k / critical_temperature)
    water_hpa = math.exp(exponent) * 221200.0 * humidity / 100.0
    return Weather(
        status=0,
        temperature_k=temperature_k,
        humidity_percent=humidity,
        water_hpa=water_hpa,
        pressure_hpa=pressure_hpa,
        unix_time=time.time(),
    )
