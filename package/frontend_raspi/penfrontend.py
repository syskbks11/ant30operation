"""Serial readers and the PENFRONTEND1 snapshot protocol used by ant30."""

import math
import os
import select
import termios
import time
from enum import IntEnum

PORT = 10003
TEMPERATURE_CHANNELS = 8
PROTOCOL = b"PENFRONTEND1"


class State(IntEnum):
    DISABLED = 0
    UNAVAILABLE = 1
    MEASURED = 2
    HELD = 3


def channels(text):
    result = tuple(int(channel) for channel in text.split(","))
    if len(set(result)) != len(result) or any(
        not 1 <= channel <= TEMPERATURE_CHANNELS for channel in result
    ):
        raise ValueError("choose distinct Lake Shore channels from 1 to 8")
    return result


class SerialPort:
    def __init__(self, path, odd_parity=False):
        self.path = path
        self.odd_parity = odd_parity
        self.fd = None

    def open(self):
        if self.fd is not None:
            return
        fd = os.open(self.path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        try:
            attrs = termios.tcgetattr(fd)
            framing = (
                termios.CS7 | termios.PARENB | termios.PARODD
                if self.odd_parity else termios.CS8
            )
            attrs[:6] = [
                termios.INPCK if self.odd_parity else 0, 0,
                termios.CLOCAL | termios.CREAD | framing, 0,
                termios.B9600, termios.B9600,
            ]
            attrs[6][termios.VMIN] = 1
            attrs[6][termios.VTIME] = 0
            termios.tcsetattr(fd, termios.TCSAFLUSH, attrs)
        except (OSError, termios.error):
            os.close(fd)
            raise
        self.fd = fd

    def close(self):
        if self.fd is not None:
            os.close(self.fd)
            self.fd = None

    def write(self, data):
        self.open()
        deadline = time.monotonic() + 1
        while data:
            _, writable, _ = select.select(
                [], [self.fd], [], max(0, deadline - time.monotonic())
            )
            if not writable or time.monotonic() >= deadline:
                raise TimeoutError("serial write timed out")
            try:
                data = data[os.write(self.fd, data):]
            except BlockingIOError:
                continue

    def line(self):
        deadline = time.monotonic() + 1
        data = bytearray()
        while len(data) < 128:
            readable, _, _ = select.select(
                [self.fd], [], [], max(0, deadline - time.monotonic())
            )
            if not readable or time.monotonic() >= deadline:
                raise TimeoutError("serial response timed out")
            try:
                byte = os.read(self.fd, 1)
            except BlockingIOError:
                continue
            if not byte:
                raise OSError("serial port disconnected")
            if byte == b"\n":
                if data.endswith(b"\r"):
                    del data[-1]
                return bytes(data)
            data.extend(byte)
        raise OSError("serial response is too long")


def temperature(serial, channel):
    serial.write(f"KRDG? {channel}\r\n".encode("ascii"))
    value = float(serial.line())
    if not math.isfinite(value) or value <= 0:
        raise ValueError("invalid Lake Shore temperature")
    return value


def gauge_query(serial, command):
    serial.write(command + b"\r\n")
    if serial.line() != b"\x06":
        raise OSError("Pfeiffer did not acknowledge the command")
    serial.write(b"\x05")
    return serial.line()


def pressure(serial, channel):
    factor = {b"0": 100.0, b"1": 101325 / 760, b"2": 1.0}.get(
        gauge_query(serial, b"UNI")
    )
    if factor is None:
        raise ValueError("unknown Pfeiffer pressure unit")
    status, value = gauge_query(serial, f"PR{channel}".encode("ascii")).split(b",")
    if status != b"0":
        raise ValueError(f"Pfeiffer measurement status {status!r}")
    pascal = float(value) * factor
    if not math.isfinite(pascal) or pascal < 0:
        raise ValueError("invalid Pfeiffer pressure")
    return pascal


def encode(readings):
    fields = " ".join(f"{int(state)} {value:.17g}" for state, value in readings)
    return PROTOCOL + b" " + fields.encode("ascii") + b"\n"


def decode(line):
    fields = line.split()
    if not line.endswith(b"\n") or len(fields) != 19 or fields[0] != PROTOCOL:
        raise ValueError("invalid PENFRONTEND1 response")
    readings = []
    for index in range(TEMPERATURE_CHANNELS + 1):
        state = State(int(fields[1 + index * 2]))
        value = float(fields[2 + index * 2])
        if (not math.isfinite(value) or value < 0
                or (state < State.MEASURED and value != 0)
                or (index < TEMPERATURE_CHANNELS and state >= State.MEASURED and value == 0)):
            raise ValueError("invalid PENFRONTEND1 reading")
        readings.append((state, value))
    return readings


def format_readings(readings):
    for index, (state, value) in enumerate(readings):
        if state == State.DISABLED:
            continue
        if index < TEMPERATURE_CHANNELS:
            label, unit = f"Lake Shore Ch{index + 1}", "K"
        else:
            label, unit = "Vacuum", "Pa"
        if state == State.UNAVAILABLE:
            print(f"{label}: unavailable")
        else:
            suffix = " (Held)" if state == State.HELD else ""
            print(f"{label}: {value:.9g} {unit}{suffix}")
