"""Fills an emulated lamp with the largest programs it takes. Takes two minutes.

A program of 20 KB is shown, saved, read back and saved over itself while it is on the lamp. A
firmware without exceptions restarts when it runs out of memory, and that is what must not be.

pio run -e esp32-c3-emulator && python emulator/check_memory.py
"""

import json
import re
import time

import run
from check_updates import START_S, ask, starts, status

REQUEST_BYTES = 1024 * int(
    re.search(r"kMaxProgramRequestBytes = (\d+) \* 1024", (run.ROOT / "include/AppConfig.h").read_text())[1]
)
COLUMNS, ROWS = 32, 16
PAINTS = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
SETTLED_S = 14  # the lamp writes down the picture it shows after ten seconds


def program(frames):
    colors = [f"  {letter} = rgb({index * 9}, {255 - index * 9}, 90)" for index, letter in enumerate(PAINTS)]
    pictures = []
    for number in range(frames):
        rows = [
            "".join(PAINTS[(row * 5 + column + number) % len(PAINTS)] for column in range(COLUMNS))
            for row in range(ROWS)
        ]
        pictures += [f"  frame f{number} {{", '    bitmap """', *rows, '    """', "  }"]
    layer = ["layer all {", "  use pages", "  frame = t * 4", "}"]
    return "\n".join(['effect "largest"', "palette p {", *colors, "}", "sprite pages palette p {", *pictures, "}", *layer])


def preset(name, source):
    moment = "2026-12-28T00:00:00.000Z"
    body = {"name": name, "source": source, "createdAt": moment, "updatedAt": moment, "tags": ["largest"]}
    return json.dumps(body, ensure_ascii=False).encode()


def largest_program():
    frames = 1
    while len(preset("Самая большая", program(frames + 1))) <= REQUEST_BYTES:
        frames += 1
    return program(frames)


def put(path, body):
    request = {"Content-Type": "application/json"}
    return ask(path, body, request, method="PUT")


def expect(what, condition):
    lamp = status()
    if not condition or starts() != 1 or not lamp:
        raise SystemExit(f"FAIL {what}: {starts()} starts, the lamp says {lamp}")
    print(f"ok   {what}: {lamp['freeHeapBytes']} bytes free, {lamp['minFreeHeapBytes']} at the worst", flush=True)


def main():
    source = largest_program()
    body = preset("Самая большая", source)
    print(f"a program of {len(source)} characters, a request of {len(body)} bytes")
    run.make_chip()
    lamp = run.Lamp()
    try:
        since = time.monotonic()
        while not status() and time.monotonic() - since < START_S:
            time.sleep(1)
        expect("the lamp starts", True)

        shown, _ = ask("/api/live/run", json.dumps({"source": source}).encode(), {"Content-Type": "application/json"})
        expect("it shows the program", shown == 200)
        time.sleep(SETTLED_S)
        expect("it has written down what it shows", True)
        saved, _ = put("/api/presets/largest", body)
        expect("it saves the program", saved == 200)
        _, kept = ask("/api/presets/largest")
        expect("it gives the program back", kept.get("source") == source)
        lit, _ = ask("/api/presets/largest/activate", b"")
        expect("it shows what was saved", lit == 200)
        again, _ = put("/api/presets/largest", body)
        expect("it saves the program that is on it", again == 200)
        for number in range(4):
            put(f"/api/presets/another-{number}", body)
        _, listed = ask("/api/presets")
        ids = [item["id"] for item in listed["items"]]
        expect("it keeps five of them", all(f"another-{number}" in ids for number in range(4)))
        time.sleep(SETTLED_S)
    finally:
        lamp.power_off()

    lamp = run.Lamp()
    try:
        since = time.monotonic()
        while status().get("activePresetId") != "largest" and time.monotonic() - since < START_S:
            time.sleep(1)
        expect("after the power was off it shows the same", status().get("activePresetId") == "largest")
        _, listed = ask("/api/presets")
        expect("and knows all the others", len(listed["items"]) == len(ids))
    finally:
        lamp.power_off()


if __name__ == "__main__":
    main()
