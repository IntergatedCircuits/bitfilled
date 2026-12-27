# SVD generator

[`tools/svd2mmregmap.py`](../../tools/svd2mmregmap.py) creates bitfilled register maps from
[CMSIS-SVD](https://open-cmsis-pack.github.io/svd-spec/main/index.html) files, the device
descriptions that MCU vendors publish with their device packs.

## Installation

The generator needs Python 3 and the `cmsis-svd` package:

```sh
pip install -r tools/requirements.txt
```

## Usage

```sh
tools/svd2mmregmap.py STM32F407.svd GPIOA USART1 -o stm32f407_regs.hpp # omit the peripherals to generate all
```

```text
svd2mmregmap.py [-h] [-o OUTPUT] [--namespace NAMESPACE] [--bitband | --ops-macro]
                [--preserve-reserved] [--enums] [--infer-write-actions] [--no-spans] [-v]
                path [peripheral ...]
```

- `path`: the SVD file.
- `peripheral`: the peripherals or peripheral groups to generate, all of them if none is given.
- `-o OUTPUT`: the header to write, standard output by default.

The options are described on the [options](options.md) page. To generate the header as part of a
CMake build, see [build integration](build-integration.md).

## The generated header

```cpp
#include "stm32f407_regs.hpp"

stm32f407::GPIOA.MODER.MODER[5] = 1;
stm32f407::USART1.CR1.UE = true;
```

- The peripheral and register types have lowercase names (`gpio`, `gpio::moder`), in a namespace
  named after the device (`--namespace` changes it). The namespace is required, as lowercase names
  may collide with global ones (e.g. `clock()` of `<ctime>`).
- Each peripheral instance is bound to its address:
  `inline auto& GPIOA = *reinterpret_cast<volatile gpio*>(0x4002'0000);`. The instance names are the
  same as the CMSIS device header's peripheral macros, so don't include both in one translation unit.
- The instances of a peripheral type share one type: `GPIOA` and `GPIOB` are both `gpio`.
- Registers and fields get their access rights from the SVD, and registers with write actions get
  their [write-action masks](../users-guide/write-actions.md). See
  [access semantics](access-semantics.md) for every SVD attribute.
- Gaps between registers are reserved with `BF_MMREG_RESERVED`.

## What the generator merges

SVD files list numbered items one by one. The generator merges them into the bitfilled constructs
that index them at run time:

- **Bit field sets**: numbered adjacent fields of a register (`MODER0`, `MODER1`, ...) become one set,
  `MODER[i]`.
- **Register arrays**: numbered contiguous registers of the same type (`IPR0`, `IPR1`, ...) become an
  array, `IPR[i]`.
- **Spans**: numbered fields that continue from one register to the next (`AFSEL0`..`7` in `AFRL`,
  `AFSEL8`..`15` in `AFRH`) become a [register array with a span](../users-guide/register-arrays.md),
  `GPIOA.AFR.AFSEL[9] = 7;`. The registers must be adjacent, have the same size, access and
  write-action bits, and hold the same number of items at the same bits (the last register may hold
  fewer). Registers in descending address order give a reversed span. The other fields of the
  registers are fields of the element register type if every register has them, otherwise fields of
  one register (`BF_MMREGBITS_AT`). `--no-spans` turns this off.
- **Views**: registers at the same address with the same size and write-action masks become one
  register with a [view](../users-guide/groups-and-views.md#views) for each of them (`CCMR1_Output`,
  `CCMR1_Input`: `TIM2.CCMR1.Input.IC1F = 3;`), each with its own access rights.
- **Unions**: other registers that share addresses (word / halfword / byte views, alternate clusters,
  registers with different masks) are placed in anonymous unions, so every one is accessible at its
  address, with its own access rights.

Only numbering that starts at 0 is merged, so that the indexes match the SVD names. Run with `-v` to
list the other candidates for manual merging (e.g. `TIM2EN`..`TIM7EN`, or the STM32F4 `SQ1`..`SQ16`,
whose numbering starts at 1), and the merged registers.

## Limits

The generator represents what the C++ types can express, and documents the rest in comments of the
generated header: run-time behavior (read side effects, write-once, value ranges), bus attributes,
and SVD constructs that bitfilled doesn't model. The
[gap register](gap-register.md) lists every SVD concept with its status, and the
known gaps of real SVD files.
