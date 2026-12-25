"""Powers on an emulated ESP32-C3 with the firmware of `pio run -e esp32-c3-emulator`.

python emulator/run.py           the flash keeps what it had: settings, pictures, updates
python emulator/run.py --fresh   a new chip: the firmware just built and nothing else
"""

import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / ".pio/build/esp32-c3-emulator"
CHIP = ROOT / ".emulator"
FLASH = CHIP / "flash.bin"
FUSES = CHIP / "fuses.bin"
LOG = CHIP / "log.txt"
PORT = 8080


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


def power_on():
    return subprocess.Popen(
        [
            "qemu-system-riscv32",
            *("-M", "esp32c3"),
            *("-display", "none"),
            *("-serial", f"file:{LOG}"),
            *("-monitor", "tcp:127.0.0.1:4444,server,nowait"),
            *("-drive", f"file={FLASH},if=mtd,format=raw"),
            *("-drive", f"file={FUSES},if=none,format=raw,id=fuses"),
            *("-global", "driver=nvram.esp32c3.efuse,property=drive,value=fuses"),
            *("-nic", f"user,model=open_eth,hostfwd=tcp::{PORT}-:80"),
        ],
        stdin=subprocess.DEVNULL,
    )


if __name__ == "__main__":
    if "--fresh" in sys.argv[1:] or not FLASH.exists():
        make_chip()
    try:
        sys.exit(power_on().wait())
    except KeyboardInterrupt:
        pass
