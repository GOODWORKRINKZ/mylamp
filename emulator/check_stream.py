"""Draws on an emulated lamp over the network, frame by frame. Takes half a minute.

A frame gets to the lights as it was sent; a picture chosen on the lamp is not painted over; the
lamp goes back to its own one when nobody draws any more, and the memory comes back with it.

pio run -e esp32-c3-emulator && python emulator/check_stream.py
"""

import json
import math
import socket
import time
import urllib.request

import run
from check_updates import LAMP, START_S, ask, starts, status

COLUMNS, ROWS = 32, 16
FRAME_BYTES = COLUMNS * ROWS * 3
PART_BYTES = 1440  # what WLED, xLights and LedFx put into one packet
PUSH, VERSION_1, RGB, LIGHTS = 0x01, 0x40, 0x0B, 1
FPS = 30
SILENCE_S = 2.5
PLAIN = 'effect "plain"\nsprite dot {\n  bitmap """\n#\n  """\n}\nlayer all {\n  use dot\n  color rgb(9, 90, 9)\n  scale = 40\n}\n'


class Artist:
    """Whoever sends pictures to the lamp."""

    def __init__(self):
        self._socket = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)

    def packet(self, pixels, offset=0, push=True):
        head = bytes([VERSION_1 | (PUSH if push else 0), 1, RGB, LIGHTS])
        head += offset.to_bytes(4, "big") + len(pixels).to_bytes(2, "big")
        self._socket.sendto(head + pixels, ("127.0.0.1", run.STREAM_PORT))

    def show(self, frame):
        for offset in range(0, FRAME_BYTES, PART_BYTES):
            self.packet(frame[offset : offset + PART_BYTES], offset, offset + PART_BYTES >= FRAME_BYTES)

    def draw(self, seconds, picture):
        """Frames of `picture`, a function of the time, as evenly as a computer can."""
        began = time.monotonic()
        for number in range(int(seconds * FPS)):
            self.show(picture(number / FPS))
            time.sleep(max(0.0, began + (number + 1) / FPS - time.monotonic()))

    def say_goodbye(self):
        self.packet(b"")


def waves(moment):
    pixels = bytearray()
    for row in range(ROWS):
        for column in range(COLUMNS):
            height = math.sin(column * math.tau / COLUMNS * 2 + moment * 3) + math.sin(row * 0.7 - moment * 2)
            pixels += bytes([int(60 + 50 * math.sin(height)), 40, int(60 - 50 * math.sin(height))])
    return bytes(pixels)


def still(_moment):
    return bytes((index * 7) % 200 for index in range(FRAME_BYTES))


def lights():
    with urllib.request.urlopen(f"{LAMP}/api/frame", timeout=10) as answer:
        return answer.read()


def expect(what, condition, seconds=5):
    since = time.monotonic()
    while not condition() and time.monotonic() - since < seconds:
        time.sleep(0.1)
    lamp = status()
    if not condition() or starts() != 1:
        raise SystemExit(f"FAIL {what}: {starts()} starts, the lamp says {lamp}")
    print(f"ok   {what}: {lamp['fps']} fps, {lamp['freeHeapBytes']} bytes free", flush=True)


def is_streaming():
    return status()["streaming"]


def main():
    run.make_chip()
    lamp, artist = run.Lamp(), Artist()
    try:
        expect("the lamp starts", status, START_S)
        ask("/api/live/run", json.dumps({"source": PLAIN}).encode(), {"Content-Type": "application/json"})
        expect("and shows a picture of its own", lambda: lights()[:3] == bytes([9, 90, 9]))
        before = status()["freeHeapBytes"]

        artist.draw(4, waves)
        expect("it shows what comes over the network", is_streaming)
        artist.draw(1, still)
        shown = lights()
        expect("light for light as it was sent", lambda: shown == still(0))

        ask("/api/live/run", json.dumps({"source": PLAIN}).encode(), {"Content-Type": "application/json"})
        artist.draw(3, waves)
        expect("a picture chosen on the lamp is not painted over", lambda: not is_streaming())
        expect("and it is there", lambda: lights()[:3] == bytes([9, 90, 9]))

        time.sleep(SILENCE_S)
        artist.draw(1, still)
        expect("whoever begins anew is let in", is_streaming)
        artist.say_goodbye()
        expect("a goodbye ends it at once", lambda: not is_streaming(), 1)

        artist.draw(1, still)
        expect("the lamp waits for one who has fallen silent", is_streaming)
        time.sleep(SILENCE_S)
        expect("but not for long", lambda: not is_streaming(), 1)
        expect("and has its memory back", lambda: status()["freeHeapBytes"] > before - 1024)
    finally:
        lamp.power_off()


if __name__ == "__main__":
    main()
