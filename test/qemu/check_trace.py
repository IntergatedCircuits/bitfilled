#!/usr/bin/env python3
"""Runs the QEMU test firmware (main.cpp) with a trace of the memory-mapped I/O accesses,
and compares the accesses of each test case with the expected ones.

Usage: check_trace.py --log <trace log> -- <QEMU command line running the firmware>

The firmware marks each case by writing its number to the FPGAIO LED0 register before the
operation under test, and 0 after it. Only memory-mapped I/O is traced: accesses to plain RAM are
not, but bit-band alias accesses are, together with the accesses that the bit-band device makes
on its target when that is memory-mapped I/O.
"""

import argparse
import re
import subprocess
import sys

UART0 = 0x4000_4000
UART1 = 0x4000_5000
DATA, STATE, CTRL, INTSTATUS = 0x0, 0x4, 0x8, 0xC
FPGAIO_LED0 = 0x4002_8000
BITBAND_SRAM = 0x2000_0000  # the bit-band test register (section .bitband, see mps2-an386.ld)
BITBAND_ARRAY = 0x2000_0004  # the register array test object, after the register
RX_BYTE = ord("r")  # the bytes received by UART0 (see CMakeLists.txt)


def bitband_alias(address, bit):
    """The alias word of a bit in a Cortex-M3/M4 bit-band region."""
    return (address & 0xF000_0000) | 0x0200_0000 | ((address & 0xF_FFFF) << 5) | (bit << 2)


def R(address, value, size=4):
    return ("read", address, value, size)


def W(address, value, size=4):
    return ("write", address, value, size)


# the expected accesses of each case, in order (see the cases in main.cpp)
EXPECTED = {
    1: [W(UART0 + INTSTATUS, 0x0)],
    2: [W(UART0 + INTSTATUS, 0x1)],
    3: [R(UART0 + INTSTATUS, 0x3), W(UART0 + INTSTATUS, 0x3)],
    4: [R(UART1 + STATE, 0x5), W(UART1 + STATE, 0x5)],
    5: [W(UART0 + DATA, ord("A"))],
    6: [W(UART0 + INTSTATUS, 0x1)],
    7: [
        W(bitband_alias(UART0 + INTSTATUS, 0), 0x1),
        # the bus read-modify-write of the bit-band device
        R(UART0 + INTSTATUS, 0x3),
        W(UART0 + INTSTATUS, 0x3),
    ],
    8: [
        W(bitband_alias(BITBAND_SRAM, 0), 0x1),
        W(bitband_alias(BITBAND_SRAM, 1), 0x1),
        W(bitband_alias(BITBAND_SRAM, 31), 0x1),
        R(bitband_alias(BITBAND_SRAM, 0), 0x1),
        R(bitband_alias(BITBAND_SRAM, 1), 0x1),
        R(bitband_alias(BITBAND_SRAM, 31), 0x1),
        W(bitband_alias(BITBAND_SRAM, 1), 0x0),
    ],
    9: [R(UART0 + CTRL, 0xC), W(UART0 + CTRL, 0xF)],
    10: [W(UART0 + INTSTATUS, 0x1)],
    11: [R(UART0 + INTSTATUS, 0x3), W(UART0 + INTSTATUS, 0x1)],
    12: [W(UART1 + STATE, 0x4)],
    13: [W(UART0 + DATA, ord("C"))],
    14: [R(UART0 + DATA, RX_BYTE), W(UART0 + DATA, ord("B"))],
    15: [
        W(bitband_alias(BITBAND_ARRAY + 4, 1), 0x1),
        W(bitband_alias(BITBAND_ARRAY + 4, 30), 0x1),
        R(bitband_alias(BITBAND_ARRAY, 5), 0x1),
    ],
    16: [W(bitband_alias(BITBAND_ARRAY + 4, 4), 0x1)],
    17: [
        W(bitband_alias(BITBAND_ARRAY + 4, 7), 0x1),
        R(bitband_alias(BITBAND_ARRAY + 4, 7), 0x1),
    ],
}

# e.g. "memory_region_ops_write cpu 0 mr 0x5581... addr 0x4000400c value 0x1 size 4 name '...'",
# possibly prefixed with "<pid>@<timestamp>:"
TRACE_LINE = re.compile(
    r"memory_region_ops_(read|write) cpu -?\d+ mr \S+ "
    r"addr 0x([0-9a-f]+) value 0x([0-9a-f]+) size (\d+)"
)


def format_access(access):
    kind, address, value, size = access
    return f"{kind:5} 0x{address:08x} value 0x{value:x} size {size}"


def split_cases(log_path):
    """Returns the accesses between the case markers, by case number."""
    cases = {}
    current = None
    with open(log_path, encoding="utf-8", errors="replace") as log:
        for line in log:
            match = TRACE_LINE.search(line)
            if not match:
                continue
            access = (
                match.group(1),
                int(match.group(2), 16),
                int(match.group(3), 16),
                int(match.group(4)),
            )
            kind, address, value, _ = access
            if kind == "write" and address == FPGAIO_LED0:
                if value != 0:
                    if value in cases:
                        raise ValueError(f"case Q{value} is marked twice")
                    cases[value] = []
                current = value if value != 0 else None
            elif current is not None:
                cases[current].append(access)
    return cases


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--log", required=True, help="trace log file to write")
    parser.add_argument("qemu", nargs=argparse.REMAINDER, help="QEMU command line, after --")
    args = parser.parse_args()
    qemu = args.qemu[1:] if args.qemu[:1] == ["--"] else args.qemu
    if not qemu:
        parser.error("missing QEMU command line")

    trace = ["-d", "trace:memory_region_ops_read,trace:memory_region_ops_write", "-D", args.log]
    status = subprocess.run(qemu + trace, check=False).returncode
    failures = 0
    if status != 0:
        print(f"FAIL: the firmware exited with status {status}")
        failures += 1

    cases = split_cases(args.log)
    for number in sorted(EXPECTED.keys() | cases.keys()):
        expected = EXPECTED.get(number)
        actual = cases.get(number)
        if expected is None:
            print(f"Q{number}: FAIL: unexpected case")
        elif actual is None:
            print(f"Q{number}: FAIL: case not run")
        elif actual != expected:
            print(f"Q{number}: FAIL: unexpected accesses")
            print("  expected:")
            for access in expected:
                print(f"    {format_access(access)}")
            print("  actual:")
            for access in actual:
                print(f"    {format_access(access)}")
        else:
            continue
        failures += 1

    print(f"{'PASS' if failures == 0 else 'FAIL'}: {failures} failure(s) in {len(EXPECTED)} cases")
    return 0 if failures == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
