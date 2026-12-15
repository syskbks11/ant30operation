"""Wire format used by package/weather/data_penweather.h on the ant30 host."""

import struct
from typing import NamedTuple

PORT = 10102
REQUEST = struct.Struct(">i")
# The original server sends tDatWeath in host byte order (little-endian on ant30).
RESPONSE = struct.Struct("<ii7d")


class Weather(NamedTuple):
    status: int = 1
    direction: int = 0
    wind_ms: float = 0.0
    gust_ms: float = 0.0
    temperature_k: float = 0.0
    humidity_percent: float = 0.0
    water_hpa: float = 0.0
    pressure_hpa: float = 0.0
    unix_time: float = 0.0


def describe(weather):
    return (
        f"temperature={weather.temperature_k - 273.15:.2f} °C "
        f"humidity={weather.humidity_percent:.2f} % "
        f"pressure={weather.pressure_hpa:.2f} hPa "
        f"water_vapor={weather.water_hpa:.2f} hPa"
    )
