"""Powers on an emulated ESP32-C3 with the firmware of `pio run -e esp32-c3-emulator`.

python emulator/run.py           the flash keeps what it had: settings, pictures, updates
python emulator/run.py --fresh   a new chip: the firmware just built and nothing else
"""

import os
import subprocess
import sys
import threading
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / ".pio/build/esp32-c3-emulator"
CHIP = ROOT / ".emulator"
FLASH = CHIP / "flash.bin"
FUSES = CHIP / "fuses.bin"
LOG = CHIP / "log.txt"
PORT = 8080
STREAM_PORT = 4048  # DDP: frames that somebody else draws


def make_chip():
    CHIP.mkdir(exist_ok=True)
    platformio = Path(os.environ.get("PLATFORMIO_CORE_DIR", Path.home() / ".platformio"))
    partition_tools = platformio / "packages/framework-arduinoespressif32/tools/partitions"
    layout = {
        "0x0": BUILD / "bootloader.bin",
        "0x8000": BUILD / "partitions.bin",
        "0xe000": partition_tools / "boot_app0.bin",
        "0x10000": BUILD / "firmware.bin",
    }
    command = [sys.executable, "-m", "esptool", "--chip", "esp32c3"]
    command += ["merge_bin", "--fill-flash-size", "4MB", "-o", str(FLASH)]
    for offset, part in layout.items():
        command += [offset, str(part)]
    subprocess.run(command, check=True)

    fuses = bytearray(1024)
    fuses[38] = 0x0C  # chip revision 0.3
    fuses[64] = 0x01  # "the ADC is calibrated": with blank fuses the firmware waits for it forever
    FUSES.write_bytes(fuses)


def start_qemu():
    return subprocess.Popen(
        [
            "qemu-system-riscv32",
            *("-M", "esp32c3"),
            *("-display", "none"),
            "-no-reboot",
            *("-chardev", f"file,id=log,path={LOG},append=on", "-serial", "chardev:log"),
            *("-monitor", "tcp:127.0.0.1:4444,server,nowait"),
            *("-drive", f"file={FLASH},if=mtd,format=raw"),
            *("-drive", f"file={FUSES},if=none,format=raw,id=fuses"),
            *("-global", "driver=nvram.esp32c3.efuse,property=drive,value=fuses"),
            *("-nic", f"user,model=open_eth,hostfwd=tcp::{PORT}-:80,hostfwd=udp::{STREAM_PORT}-:{STREAM_PORT}"),
        ],
        stdin=subprocess.DEVNULL,
    )


class Lamp:
    """A lamp that is on. Every restart of the chip is a new QEMU.

    QEMU runs a translation of the firmware and does not notice when an update replaces what
    was translated: after its own restart the chip would run pieces of the previous firmware.
    """

    def __init__(self):
        LOG.write_bytes(b"")  # one log from power on to power off, whatever happens in between
        self._lock = threading.Lock()
        self._is_on = True
        self._qemu = start_qemu()
        self._keeper = threading.Thread(target=self._restart_with_the_chip, daemon=True)
        self._keeper.start()

    def _restart_with_the_chip(self):
        while self._qemu.wait() == 0:
            with self._lock:
                if not self._is_on:
                    return
                self._qemu = start_qemu()

    def wait(self):
        """Returns only when QEMU itself fails."""
        self._keeper.join()
        return self._qemu.returncode

    def power_off(self):
        with self._lock:
            self._is_on = False
            self._qemu.kill()
        self._keeper.join()


if __name__ == "__main__":
    if "--fresh" in sys.argv[1:] or not FLASH.exists():
        make_chip()
    lamp = Lamp()
    try:
        sys.exit(lamp.wait())
    except KeyboardInterrupt:
        lamp.power_off()
