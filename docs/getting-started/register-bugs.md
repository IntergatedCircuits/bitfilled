# Avoiding register bugs

Some of the hardest driver bugs come from one line that looks right: `REG |= FLAG;`. It compiles, it
passes review, and it works until two events happen at the same time. This page shows how bitfilled
can prevent these kinds of bugs, with fixes from the [Zephyr](https://github.com/zephyrproject-rtos/zephyr)
drivers as examples.

The cause is always the same. With mask macros, the register's rules (this bit is cleared by writing
1, that one is write-only) are in the reference manual, and every line that touches the register must
follow them. With bitfilled, they're stated once, in the register's type, and every access follows
from it.

## Clearing one flag clears the others

Flags that are cleared by writing 1 must not be written back as read. This interrupt handler
of the STM32 CAN controller acknowledged one transmit mailbox, and with it any other mailbox that had
completed, before its callback ran:

```cpp
can->TSR |= CAN_TSR_RQCP0; // writes every pending flag back as 1
can->TSR = CAN_TSR_RQCP0;  // the fix
```

In bitfilled, the register type names the bits that act when 1 is written to them. The
other bits of this register are read-only or reserved, so they don't need to be preserved:

```cpp
struct tsr : BF_MMREG_MODWRITE(std::uint32_t, rw, 0x008F'8F8F, 0, 0xFF70'7070)
{
    BF_COPY_SUPERCLASS(tsr)
    BF_MMREGBITS_ACT(bool, rw, clear, 0, 0) RQCP0;
    BF_MMREGBITS_ACT(bool, rw, clear, 8, 8) RQCP1;
    BF_MMREGBITS_ACT(bool, rw, clear, 16, 16) RQCP2;
    // ...
};

CAN.TSR.RQCP0.clear(); // a single store of 0x1, without reading the register
```

There is no `|=` to get wrong, and `clear()` writes the value that clears, whether that is 1 or 0.

## Writing another field repeats an action

The same hazard exists without any flag in sight. The channel enable bit of the STM32U5 DMA reads 1
while the channel runs, and the hardware clears it when the transfer completes. Suspending the channel
changes another bit of the same register:

```cpp
channel->CCR |= DMA_CCR_SUSP; // if the transfer completes between the read and the write,
                              // this enables the channel again
```

The window is a few instructions wide, but in the stress test of the
[proposed fix](https://github.com/zephyrproject-rtos/zephyr/pull/129194), 8 to 24 of 2048 stopped
transfers ended with an error. With `EN` declared as an action bit, every write of another field
writes it as 0, which the hardware ignores:

```cpp
CHANNEL.CR.SUSP = true; // never enables the channel
CHANNEL.CR.EN.set();    // enables it
```

See [bits cleared by the hardware](../users-guide/write-actions.md#bits-cleared-by-the-hardware) for
the register type.

## Reading what can't be read

A clear register is often write-only, and what it reads as is undefined. A read-modify-write of it
clears whatever the read happens to return. Without read access, a field write doesn't read the
register, and reading it in the code is a compile error:

```cpp
struct int_clear : BF_MMREG(std::uint32_t, w)
{
    BF_COPY_SUPERCLASS(int_clear)
    BF_MMREGBITS(bool, w, 0) TX_END;
    BF_MMREGBITS(bool, w, 1) RX_END;
};

UART.INT_CLEAR.RX_END = true;       // a single store of 0x2
bool end = UART.INT_CLEAR.RX_END;   // compile error
```

## Fixed bugs of these kinds

These fixes in Zephyr correct register writes that a bitfilled register with the right description
wouldn't have performed:

| Fix | What went wrong |
|---|---|
| [STM32 bxCAN](https://github.com/zephyrproject-rtos/zephyr/commit/a4c362eac7) | acknowledging a mailbox cleared the completion flags of the others |
| [NXP i.MX GPIO](https://github.com/zephyrproject-rtos/zephyr/commit/03fa5a117e) | configuring a pin's interrupt discarded the pending interrupts of the whole port |
| [NXP MRT counter](https://github.com/zephyrproject-rtos/zephyr/commit/b53fd5224b) | acknowledging the interrupt could clear the channel's other flag |
| [NXP S32 WKPU](https://github.com/zephyrproject-rtos/zephyr/commit/a1b211f9b5) | acknowledging a wake-up source discarded other events (one of several defects fixed) |
| [NXP ENET MDIO](https://github.com/zephyrproject-rtos/zephyr/commit/2ab104625e) | clearing the MDIO flag cleared the other Ethernet event flags (one of two defects fixed) |
| [Nuvoton NPCX I2C](https://github.com/zephyrproject-rtos/zephyr/commit/c3beabd3c8) | clearing one bus event could clear others |
| [Nuvoton NPCX eSPI](https://github.com/zephyrproject-rtos/zephyr/commit/0a64fd7731) | a status bit written back as 1 made the host send an extra flash read |
| [RISC-V PLIC](https://github.com/zephyrproject-rtos/zephyr/commit/772ac418dd) | setting a pending interrupt could set one again that another CPU had just claimed |
| [Nuvoton NPCX BBRAM](https://github.com/zephyrproject-rtos/zephyr/commit/e555f20462) | flags that are cleared by writing 1 were written with 0 |
| [Bouffalo Lab UART](https://github.com/zephyrproject-rtos/zephyr/commit/b33e28d233) | a write-only clear register was read |

They were selected by searching the commit messages, and judged by reading the changes. The drivers
are C code and weren't ported to bitfilled, which needs C++20.

## What it takes

The type is only as good as its description:

- **Generate the register map** with the [SVD generator](../svd-generator/index.md) where the vendor's
  SVD file describes the write actions. NXP's i.MX RT1062 file does, for example, for the GPIO flags
  above.
- **Check the registers with flags and triggers** against the reference manual. Vendors often leave the
  actions out: ST's files describe neither the CAN flags nor the DMA enable bit above, so the
  generated registers have the same hazards as the mask macros. Some files describe them in another
  way, which `--infer-write-actions` [understands](../svd-generator/options.md).
- **Use the action's function** (`clear()`, `set()`, `toggle()`). Assigning the value that does nothing,
  e.g. `CHANNEL.CR.EN = false;`, compiles.

Correcting the description once corrects every access to the register.

## What bitfilled doesn't prevent

- **Lost updates of ordinary bits.** A field write is still a read-modify-write. If an interrupt
  handler or the hardware changes a stored bit in between, its change is lost. Use the register's
  set and clear registers if it has them, or lock.
- **Actions that depend on the whole write.** Writing `CR2` of the STM32F1 ADC without changing it
  starts a conversion, which no mask describes
  ([fix](https://github.com/zephyrproject-rtos/zephyr/commit/a1783fac9deecfc9407027d0d6b19df63dd87f71)).
- **The wrong order.** Clearing a flag after handling its event, when a new event may have set it
  again, loses the new one.
- **Wrong logic**, such as enabling an interrupt whose flag nothing clears.

[Safety features](safety.md) lists everything that is checked, and what isn't.
