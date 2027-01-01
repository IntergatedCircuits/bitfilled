# QEMU tests

The host tests check the value that a field write produces. These tests check what the host can't
see, on an emulated Cortex-M4:

- the bus accesses of field writes, e.g. that a write skips the read when no bit needs preserving;
- the real side effects of write-1-to-clear flags and of reads;
- bit-band address calculation and its fallback to the base operations;
- atomic storage shared by an interrupt handler and the main loop.

## Running

The tests need `arm-none-eabi-gcc` with newlib, `qemu-system-arm` (checked with QEMU 8.2 and 10.2)
and Python 3. They are cross-compiled in a separate build tree:

```sh
cmake --workflow --preset qemu
```

or without the preset:

```sh
cmake -S . -B build/qemu --toolchain cmake/arm-none-eabi.cmake -DBITFILLED_QEMU_TESTS=ON
cmake --build build/qemu
ctest --test-dir build/qemu --output-on-failure
```

- The toolchain file [`cmake/arm-none-eabi.cmake`](../../cmake/arm-none-eabi.cmake) compiles with
  `-mcpu=cortex-m4 -mthumb`. It takes the compiler from `PATH`, or from
  `ARM_NONE_EABI_TOOLCHAIN_PATH`.
- `QEMU_SYSTEM_ARM` selects the emulator.
- The build type defaults to `MinSizeRel`, as in CI. The expected accesses don't depend on it (all
  register accesses are volatile), e.g. `-DCMAKE_BUILD_TYPE=Debug` must pass as well.
- `BITFILLED_QEMU_TESTS` requires the toolchain file: a host build stops with an error.
- `BITFILLED_TESTS` (the host suite) defaults to off when cross-compiling, as its sanitizer flags
  don't apply.

On Debian and Ubuntu:

```sh
sudo apt-get install gcc-arm-none-eabi libnewlib-arm-none-eabi libstdc++-arm-none-eabi-newlib qemu-system-arm
```

**CI:** the `qemu` job in `.github/workflows/cmake-multi-platform.yml` installs these packages and
runs this tree. A failing test fails the job.

## Files

| File | Content |
|---|---|
| `main.cpp` | The register types under test and the test cases, with their self-checks |
| `atomic.cpp` | The atomic storage test, a firmware of its own |
| `check_trace.py` | Runs the firmware with an access trace, and holds the expected accesses of each case |
| `startup.cpp` | Vector table, `.bss` initialization, constructors, semihosting exit |
| `mps2-an386.ld` | Linker script |
| `CMakeLists.txt` | The firmwares and the CTest tests |

When adding or changing a case, keep `main.cpp` and the `EXPECTED` table of `check_trace.py` in
sync.

## Platform

`qemu-system-arm -M mps2-an386` is a Cortex-M4 with bit-band enabled
([mps2.c](https://github.com/qemu/qemu/blob/master/hw/arm/mps2.c)).

| Region | Address | Use |
|---|---|---|
| SSRAM1, 4 MB | `0x0000'0000` | Code, starting with the vector table |
| SSRAM2/3, 4 MB | `0x2000'0000` | Data and stack, inside the SRAM bit-band region; the bit-band test register is placed at its start (section `.bitband`), followed by a register array of two registers at `0x2000'0004` (section `.bitband.array`) |
| CMSDK UART0 | `0x4000'4000` | Registers under test, connected to a file chardev (see below) |
| CMSDK UART1 | `0x4000'5000` | TX overrun (`STATE.TXO`), with TX disabled and no backend |
| FPGAIO | `0x4002'8000` | Case markers for the access trace (LED0 register) |

UART0 has the side effects the tests need
([cmsdk-apb-uart.c](https://github.com/qemu/qemu/blob/master/hw/char/cmsdk-apb-uart.c)):

| Register | Offset | Behaviour |
|---|---|---|
| `DATA` | `0x0` | Read pops the received byte and clears `STATE.RXFULL`; write transmits a byte |
| `STATE` | `0x4` | `TXFULL` (bit 0) and `RXFULL` (bit 1) read-only; `TXO` (bit 2) and `RXO` (bit 3) write-1-to-clear |
| `CTRL` | `0x8` | Ordinary read-write enables |
| `INTSTATUS` | `0xC` | `TX`, `RX`, `TXO`, `RXO` (bits 0 to 3), all write-1-to-clear |

## Firmware

- The firmware brings its own startup (`startup.cpp`) and linker script (`mps2-an386.ld`), and links
  with `-nostartfiles --specs=rdimon.specs`: the newlib semihosting runtime provides `printf` and
  the exit status.
- A fault prints the exception number and exits with status 2.
- The tests run QEMU directly, not through `CMAKE_CROSSCOMPILING_EMULATOR`, as each test needs its
  own UART0 output file.

## Checks

The firmware of `main.cpp` is registered as two CTest tests. The [atomic storage](#atomic-storage)
firmwares only check themselves.

1. **Self-checking** (`bitfilled-qemu-test-self-check`). The firmware checks register state after
   each case, prints failures through semihosting, and exits non-zero on failure.
2. **Access-checked** (`bitfilled-qemu-test-trace`). `check_trace.py` runs the same image with
   `-d trace:memory_region_ops_read,trace:memory_region_ops_write -D <log>`:
   - The firmware writes the case number to FPGAIO LED0 right before the operation under test,
     and 0 right after it. Setup and self-checks run outside these markers.
   - The script collects the accesses between the markers, and compares each case's accesses
     (read or write, address, value, size) with its expected list. It fails on a missing or
     unexpected case, and on a non-zero exit status of the firmware.
   - Only memory-mapped I/O is traced. Accesses to plain SRAM are not, but bit-band alias accesses
     are, together with the read and write the bit-band device makes on an I/O target.

## Atomic storage

`atomic.cpp` is built twice, both run on the emulated Cortex-M4:

- `bitfilled-qemu-atomic-test` for Cortex-M4, with `std::atomic`, i.e. exclusive accesses;
- `bitfilled-qemu-atomic-test-armv6m` for Cortex-M0+, which has none. The `ATOMIC` parameter of
  `atomic_storage` is replaced by a type that masks the interrupts, the one shown in the
  [user's guide](../../docs/users-guide/atomic-storage.md#targets-without-atomic-read-modify-write).
  This checks that the replacement is all that the library needs to link.

The SysTick handler and the main loop write different fields and group elements of the same words, and
increment a shared counter, for 2000 interrupts. No write may be lost:

- the main loop reads back its fields after each write, and the counters are compared at the end;
- an update of several fields (`fetch_update`) waits for an interrupt in its function, so it's always
  preempted once, and must be repeated with what the handler wrote;
- as a control, a separate load and store of the word, with an interrupt between them, loses the
  handler's write.

These are accesses to plain RAM, which the trace doesn't show, so `check_trace.py` has no cases for them.
Without `cpsid i` in the replaced word type, the ARMv6-M firmware fails with lost updates.

## Raising flags

The firmware enables TX, RX and both interrupts in UART0's `CTRL`.

- `INTSTATUS.TX` is set when a byte written to `DATA` is transmitted, which happens within the
  write.
- `INTSTATUS.RX` and `STATE.RXFULL` need an incoming byte. UART0's chardev is
  `-chardev file,...,input-path=uart0-rx.txt`, a file of `r` bytes. QEMU delivers one byte at a
  time, only while RX is enabled and `RXFULL` is clear. It checks this whenever its main loop runs,
  and a read of `DATA` wakes the main loop (enabling RX in `CTRL` doesn't). So the firmware reads
  `DATA`, then polls `STATE.RXFULL` with a timeout.
- Between the cases, UART0 always holds a received byte (`release_rx()`, also at startup), so QEMU
  can't deliver one unprompted: the flags change only when the firmware reads `DATA`, and the cases
  are deterministic.
- `STATE.RXO` can't be raised: QEMU doesn't accept a byte while `RXFULL` is set. The overrun cases
  use `STATE.TXO` of UART1 instead. With TX disabled, a written byte is never transmitted, so
  `TXFULL` stays set, and the next written byte sets `TXO`.
- The `DATA` cases disable RX after a byte is received, so that a popping read can't be hidden by
  the next byte arriving.

## Cases

The register types under test are the masked ones that `tools/svd2mmregmap.py` generates:

- write-1-to-clear bits in `ONE_TO`;
- read-only and reserved bits (reset value 0) in `ZERO_FILL`, which makes a field write skip the
  read.

The cases without `ZERO_FILL` show the read that it saves.

| # | Case | Self-check | Expected accesses |
|---|---|---|---|
| Q1 | `INTSTATUS.TX = 0` with `TX` pending, masked register (`ONE_TO = 0xF`, `ZERO_FILL = 0xFFFF'FFF0`) | `TX` still pending | 1 write of `0x0`, no read |
| Q2 | `INTSTATUS.TX = 1` with `TX` and `RX` pending, masked register | `TX` cleared, `RX` still pending | 1 write of `0x1`, no read |
| Q3 | Q2 on an unmasked register (control) | Both cleared | 1 read of `0x3`, 1 write of `0x3` |
| Q4 | UART1 `STATE.TXO = 1` with `TXFULL` and `TXO` set, `ONE_TO = TXO \| RXO` | `TXO` cleared, `TXFULL` still set | 1 read of `0x5`, 1 write of `0x5` (`TXO = 1`, `RXO = 0`) |
| Q5 | Full-width write to `DATA` with an RX byte pending, no masks | `RXFULL` still set | 1 write, no read |
| Q6 | Q2 with `bitband<0x4000'0000>` ops, masked register (fallback) | As Q2 | No alias access; 1 write of `0x1` to `0x4000'400C` |
| Q7 | Q2 with `bitband<0x4000'0000>` ops, unmasked register (control) | Both cleared | Alias write to `0x4208'0180`, then 1 read and 1 write of `0x3` at `0x4000'400C` by the bit-band device |
| Q8 | Bit-band field writes and reads at bits 0, 1 and 31 of a volatile `mmreg` in SRAM | Same values as with `base` ops | Alias accesses only |
| Q9 | `CTRL` declared `rw1`: `v = CTRL; v.TX_EN = 1; v.RX_EN = 1; CTRL = v;` | `CTRL` has both enables set | 1 read, 1 write of `CTRL`; no other accesses |
| Q10 | `INTSTATUS` as a group array, `{ INT: bit 0, OVR: bit 2 }`, `COUNT = 2`, `STRIDE = 1`, masked register: `CH[i].INT = 1` with a run-time `i = 0`, `TX` and `RX` pending | `TX` cleared, `RX` still pending | 1 write of `0x1`, no read |
| Q11 | Q2 with `ONE_TO` only, without `ZERO_FILL` | As Q2 | 1 read of `0x3` (to preserve the reserved bits), 1 write of `0x1` |
| Q12 | Q4 with the read-only and reserved bits in `ZERO_FILL` | As Q4 | 1 write of `0x4`, no read |
| Q13 | Field write `DATA.DATA = 'C'` with an RX byte pending, `ZERO_FILL = 0xFFFF'FF00` | `RXFULL` still set | 1 write of `'C'`, no read |
| Q14 | Q13 without `ZERO_FILL` (control) | `RXFULL` cleared: the read popped the byte | 1 read of the received byte, 1 write of `'B'` |
| Q15 | A span of 64 single-bit items, 32 per register, over a register array of two `mmreg`s in SRAM with `bitband<0x2000'0000>` ops: writes of items 33 (run-time index) and 62, a read of item 5 (run-time index) | The register values of the items | Alias writes to bits 1 and 30 of the second register (`0x2000'0008`), an alias read of bit 5 of the first one; no other accesses |
| Q16 | A group array spanning the same registers, `{ EN: bit 0, MODE: bits 1..3 }`, `COUNT = 16`, `STRIDE = 4`, 8 per register: `CH[9].EN = 1` and `CH[9].MODE = 5`, run-time index | The second register holds `0xB0` | 1 alias write to bit 4 of the second register; the multi-bit write goes to plain RAM (not traced) |
| Q17 | A field of the second register only (`BF_MMREGBITS_AT`, bit 7) of the same array: a write of 1, then a read | The second register holds `0x80`, the first `0` | 1 alias write and 1 alias read of bit 7 of the second register |

The control cases Q3, Q7 and Q14 show the hazards, so they are expected to clear both flags or
pop the received byte. They confirm that the emulator reproduces the hazards, which is what makes a
passing Q2, Q6 or Q13 meaningful.

The tests were also checked against deliberately broken operations:

- a field write that always reads first fails Q1, Q2, Q6, Q10, Q12 and Q13;
- bit-band ops that ignore the action bits fail Q6.
