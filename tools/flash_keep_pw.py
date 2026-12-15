#!/usr/bin/env python3
"""Flash the SN50V3-NB firmware and keep the device password from the label.

The stock Dragino firmware stores the AT password at flash page 1210
(0x08025D00). This firmware is larger and overwrites that page; its own
password page is 1290 (0x08028500). The script therefore

  1. reads the password from the old page (ISP mode, no login needed),
  2. flashes the application at 0x08007800,
  3. writes the password to the new page and reads it back.

The firmware then finds a valid password on first boot and does not fall
back to its built-in default.

Device must be in ISP mode (SW1 = ISP, USB cable re-plugged).

  python tools/flash_keep_pw.py --port COM3
  python tools/flash_keep_pw.py --port /dev/ttyUSB0 --bin build/NBSN95.bin
"""
import argparse
import os
import subprocess
import sys
import tempfile

APP_ADDR = 0x08007800
PAGE_SIZE = 128
OLD_PW_ADDR = 0x08000000 + PAGE_SIZE * (1200 + 10)   # stock Dragino layout
NEW_PW_ADDR = 0x08000000 + PAGE_SIZE * (1280 + 10)   # FLASH_USER_START_PASSWORD
PW_BYTES = 8


def decode_pw(raw):
    """Flash bytes -> password, or None if the page holds no valid password.

    The firmware packs the 8 characters big-endian into two uint32 words,
    the MCU stores the words little-endian.
    """
    if len(raw) == PAGE_SIZE:
        # A password page holds the password and nothing else. Without this check
        # firmware code or strings at the old address of an already converted
        # device could pass as a password.
        if any(raw[PW_BYTES:]):
            return None
        raw = raw[:PW_BYTES]
    if len(raw) != PW_BYTES:
        return None
    chars = raw[3::-1] + raw[7:3:-1]
    text = chars.rstrip(b"\x00")
    if not text or b"\x00" in text:
        return None
    if any(c < 0x21 or c > 0x7E for c in text):
        return None
    return text.decode("ascii")


def encode_pw(pw):
    chars = pw.encode("ascii").ljust(PW_BYTES, b"\x00")
    return chars[3::-1] + chars[7:3:-1]


class Programmer:
    def __init__(self, cli, port, baud):
        self.base = [cli, "-c", "port=%s" % port, "br=%d" % baud, "parity=EVEN"]

    def run(self, *args):
        res = subprocess.run(self.base + list(args), stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT, universal_newlines=True)
        if res.returncode != 0:
            sys.stderr.write(res.stdout)
            raise RuntimeError("STM32_Programmer_CLI failed: %s" % " ".join(args))
        return res.stdout

    def read(self, addr, size):
        fd, path = tempfile.mkstemp(suffix=".bin")
        os.close(fd)
        os.remove(path)          # the CLI refuses to overwrite an existing file
        try:
            self.run("-u", "0x%08X" % addr, str(size), path)
            with open(path, "rb") as f:
                return f.read()
        finally:
            if os.path.exists(path):
                os.remove(path)

    def write(self, addr, data):
        fd, path = tempfile.mkstemp(suffix=".bin")
        try:
            os.write(fd, data)
            os.close(fd)
            self.run("-d", path, "0x%08X" % addr, "-v")
        finally:
            os.remove(path)

    def flash(self, path, addr):
        self.run("-d", path, "0x%08X" % addr, "-v")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--port", required=True, help="serial port, e.g. COM3 or /dev/ttyUSB0")
    ap.add_argument("--bin", default="build/NBSN95.bin", help="application image")
    ap.add_argument("--cli", default="STM32_Programmer_CLI", help="path to STM32_Programmer_CLI")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--password", help="use this password instead of the one read from the device")
    ap.add_argument("--yes", action="store_true", help="do not ask for confirmation")
    ap.add_argument("--read-only", action="store_true", help="only read and show the password")
    args = ap.parse_args()

    size = os.path.getsize(args.bin)
    if APP_ADDR + size > NEW_PW_ADDR - PAGE_SIZE * 10:
        sys.exit("%s is too large (%d bytes), it would reach the config area" % (args.bin, size))

    prog = Programmer(args.cli, args.port, args.baud)

    old = decode_pw(prog.read(OLD_PW_ADDR, PAGE_SIZE))
    new = decode_pw(prog.read(NEW_PW_ADDR, PAGE_SIZE))
    overlaps_old = APP_ADDR + size > OLD_PW_ADDR

    if args.password:
        if not 1 <= len(args.password) <= PW_BYTES or decode_pw(encode_pw(args.password)) != args.password:
            sys.exit("--password must be 1..8 printable ASCII characters without spaces")
        pw, source = args.password, "command line"
    elif old:
        pw, source = old, "stock firmware page 0x%08X" % OLD_PW_ADDR
    elif new:
        pw, source = new, "already converted device, page 0x%08X" % NEW_PW_ADDR
    else:
        sys.exit("No valid password found on the device. Nothing was flashed.\n"
                 "Read it on the console (label password, then AT+PWORD=?) and pass it with --password.")

    print("Device password: %s   (%s)" % (pw, source))
    if old and new and old != new and not args.password:
        print("Note: the new password page also holds a valid entry (%s); it will be replaced." % new)
    if args.read_only:
        return
    if not args.yes:
        answer = input("Does it match the label? Flash now? [y/N] ")
        if answer.strip().lower() not in ("y", "yes", "j", "ja"):
            sys.exit("Aborted, nothing was flashed.")

    print("Flashing %s (%d bytes) at 0x%08X ..." % (args.bin, size, APP_ADDR))
    prog.flash(args.bin, APP_ADDR)
    if not overlaps_old:
        print("Image does not reach the old password page.")

    print("Writing password to 0x%08X ..." % NEW_PW_ADDR)
    prog.write(NEW_PW_ADDR, encode_pw(pw))
    check = decode_pw(prog.read(NEW_PW_ADDR, PAGE_SIZE))
    if check != pw:
        sys.exit("Read-back mismatch (%r). The firmware will fall back to its default password." % check)
    print("Done. Password kept: %s. Set SW1 back to Normal and re-plug USB." % pw)


if __name__ == "__main__":
    main()
