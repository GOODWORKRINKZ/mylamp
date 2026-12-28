"""Puts an emulated lamp through updates over the air. Takes about 20 minutes.

A damaged file is refused. A good firmware stays, also after the power goes off and on. One
that crashes at start, freezes at start or never gets on the network gives way to the
firmware before it.
"""

import json
import os
import subprocess
import time
import urllib.error
import urllib.parse
import urllib.request

import run

LAMP = f"http://127.0.0.1:{run.PORT}"
START_S = 60
KEEP_S = 45  # the lamp keeps a new firmware after 30 s on the network
WATCHDOG_S = 120  # restarts a lamp that froze
PATIENCE_S = 10 * 60  # and gives one up after this long without it


def build(name, *flags):
    environment = dict(os.environ, BUILD_TIMESTAMP=name, PLATFORMIO_BUILD_FLAGS=" ".join(flags))
    command = ["pio", "run", "--silent", "-e", "esp32-c3-emulator"]
    subprocess.run(command, cwd=run.ROOT, env=environment, check=True)
    return (run.BUILD / "firmware.bin").read_bytes()


def ask(path, body=None, headers=None, timeout=20, method=None):
    request = urllib.request.Request(LAMP + path, data=body, headers=headers or {}, method=method)
    try:
        with urllib.request.urlopen(request, timeout=timeout) as answer:
            return answer.status, json.load(answer)
    except urllib.error.HTTPError as refusal:
        return refusal.code, json.load(refusal)


def upload(image):
    head = (
        '--lamp\r\nContent-Disposition: form-data; name="firmware"; filename="firmware.bin"\r\n'
        "Content-Type: application/octet-stream\r\n\r\n"
    )
    headers = {
        "Content-Type": "multipart/form-data; boundary=lamp",
        "X-Firmware-Size": str(len(image)),
    }
    body = head.encode() + image + b"\r\n--lamp--\r\n"
    code, answer = ask("/api/update/upload", body, headers, timeout=180)
    print("    upload:", code, answer, flush=True)
    return code


def status():
    try:
        return ask("/api/status", timeout=5)[1]
    except (OSError, ValueError):
        return {}


def starts():
    """How many times the chip has started since the power went on. QEMU's uptime does not tell."""
    return run.LOG.read_bytes().count(b"rst:0x")


def expect(what, version, seconds, started=1, no_sooner=0):
    """Waits for the lamp to be online with this version after exactly that many starts."""
    since = time.monotonic()
    while time.monotonic() - since < seconds:
        now = status()
        online = now.get("networkLink") in ("online", "access-point")
        if online and now["version"].endswith("-" + version) and starts() == started:
            waited = time.monotonic() - since
            if waited < no_sooner:
                raise SystemExit(f"FAIL {what}: already after {waited:.0f} s, so for another reason")
            print(f"ok   {what}: {version}, starts {started}, took {waited:.0f} s", flush=True)
            return
        time.sleep(1)
    raise SystemExit(f"FAIL {what}: {starts()} starts in {seconds} s, the lamp says {status()}")


def main():
    build("old")
    run.make_chip()
    good = build("good")
    falls = build("falls", "-D EMULATOR_FALLS=1")
    freezes = build("freezes", "-D EMULATOR_FREEZES=1")
    deaf = build("deaf", "-D EMULATOR_DEAF=1")

    lamp = run.Lamp()
    try:
        expect("the lamp starts", "old", START_S)
        home = {"mode": "client", "clientSsid": "home", "clientPassword": "password"}
        code, _ = ask("/api/settings/network", urllib.parse.urlencode(home).encode())
        assert code == 200

        damaged = bytearray(good)
        damaged[len(damaged) // 2] ^= 0xFF
        assert upload(bytes(damaged)) == 400
        expect("a damaged file changes nothing", "old", START_S)

        assert upload(good) == 200
        expect("a good firmware starts", "good", START_S, started=2)
        time.sleep(KEEP_S)
        lamp.power_off()
        lamp = run.Lamp()
        expect("it is there after the power was off", "good", START_S)

        # From here on every bad firmware costs two starts: its own and the one back.
        assert upload(falls) == 200
        expect("one that crashes gives way", "good", START_S, started=3)
        time.sleep(KEEP_S)

        assert upload(freezes) == 200
        expect(
            "so does one that freezes", "good", WATCHDOG_S + START_S, started=5, no_sooner=WATCHDOG_S - 5
        )
        time.sleep(KEEP_S)

        assert upload(deaf) == 200
        expect(
            "and one without a network", "good", PATIENCE_S + START_S, started=7, no_sooner=PATIENCE_S - 5
        )
        link = status()["networkLink"]
        assert link == "online", f"the network settings are gone: {link}"
        print("ok   the network settings are still there", flush=True)
    finally:
        lamp.power_off()


if __name__ == "__main__":
    main()
