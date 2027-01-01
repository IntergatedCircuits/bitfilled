# Write actions and write-once registers

Some register bits don't store what's written to them: writing triggers an action instead. The SVD
format calls these `modifiedWriteValues`; the most common are write-1-to-clear interrupt flags.
A plain read-modify-write of another field in such a register reads the pending flags as 1 and
writes them back as 1, clearing them. bitfilled registers that know their action bits avoid this.

## Write-action bits

Registers with action bits are declared with
`BF_MMREG_MODWRITE(TYPE, ACCESS, ONE_TO, ZERO_TO[, ZERO_FILL])`:

- `ONE_TO`: the bits where writing 1 triggers an action, and writing 0 has no effect
  (`oneToClear`, `oneToSet`, `oneToToggle`);
- `ZERO_TO`: the bits where writing 0 triggers an action, and writing 1 has no effect
  (`zeroToClear`, `zeroToSet`, `zeroToToggle`).

A field write then writes these bits with their no-effect value (`ONE_TO` bits as 0, `ZERO_TO` bits
as 1) instead of writing back what was read:

```cpp
// the flags RXNE and OVR (bits 0 and 1) are cleared by writing 1
struct isr : BF_MMREG_MODWRITE(std::uint32_t, rw, 0x0000'0003, 0)
{
    BF_COPY_SUPERCLASS(isr)
    BF_MMREGBITS_ACT(bool, rw, clear, 0, 0) RXNE;
    BF_MMREGBITS_ACT(bool, rw, clear, 1, 1) OVR;
    BF_MMREGBITS(std::uint8_t, rw, 4, 5) MODE;
};

PERIPH.ISR.MODE = 2;     // reads ISR, writes the flags as 0: they stay pending
PERIPH.ISR.OVR.clear();  // writes 1 to OVR only, RXNE stays pending
```

The masks are checked at compile time: a bit can't be in both `ONE_TO` and `ZERO_TO`.

### Bits cleared by the hardware

Interrupt flags aren't the only bits that need a mask. An enable or start bit that software sets and
the hardware clears when it's done has the same hazard, if writing 0 to it has no effect. The channel
enable of the STM32U5 GPDMA is one: it reads 1 while the channel runs. If the transfer completes
between the read and the write of a plain read-modify-write of another field, the write sets the
bit again, and restarts the completed channel. In the `ONE_TO` mask, it's always written as 0:

```cpp
// writing 1 to EN enables the channel, writing 1 to RESET resets it, writing 0 is ignored
struct cr : BF_MMREG_MODWRITE(std::uint32_t, rw, 0x0000'0003, 0)
{
    BF_COPY_SUPERCLASS(cr)
    BF_MMREGBITS_ACT(bool, rw, set, 0, 0) EN;
    BF_MMREGBITS_ACT(bool, w, set, 1, 1) RESET;
    BF_MMREGBITS(bool, rw, 2) SUSP; // not an action bit: writing 0 resumes the channel
    BF_MMREGBITS(bool, rw, 8) TCIE;
};

CHANNEL.CR.EN.set();    // enables the channel
CHANNEL.CR.SUSP = true; // writes EN as 0: a channel that completed meanwhile stays disabled
```

- This only works if the hardware ignores writing 0. Where writing 0 disables the peripheral, the bit
  must be preserved, and the race has to be avoided in the driver.
- The mask protects the action bits only. Other bits that the hardware or an interrupt handler changes
  between the read and the write are still written back with their old value.
- SVD files often mention this only in the field's description. The generated register then has no
  mask for the bit, unless the SVD is patched with `modifiedWriteValues` `oneToSet`.

## Action fields

Fields with an action are declared with `BF_MMREGBITS_ACT(TYPE, ACCESS, ACTION, FIRST_BIT, LAST_BIT)`
or `BF_MMREGBITSET_ACT(TYPE, ACCESS, ACTION, ITEM_SIZE, ITEM_COUNT, OFFSET)`, where `ACTION` is
`clear`, `set` or `toggle`. They provide the member function of the same name, which writes the value
that triggers the action:

- `FLAG.clear()` on a field;
- `PENDING.clear(i)` on one item of a set, `PENDING.clear()` on all items.

The field's bits must be within the register's `ONE_TO` or `ZERO_TO` bits, which is checked at
compile time. Whether the trigger value is 1 or 0 follows from the mask the field is in.

## Skipping the read

A field write reads the register only when a bit outside of the written field needs preserving.
In a register of action flags and read-only bits, nothing needs preserving, but the read-only bits
would still be read and written back. The optional fifth argument, `ZERO_FILL`, holds the bits that
need no preserving because writing 0 doesn't change them (read-only bits, and reserved bits with a
reset value of 0). They're written as 0 when that saves reading the register:

```cpp
// write-1-to-clear flags in bits 0..3, everything else read-only or reserved
struct sr : BF_MMREG_MODWRITE(std::uint32_t, rw, 0x0000'000F, 0, 0xFFFF'FFF0)
{
    BF_COPY_SUPERCLASS(sr)
    BF_MMREGBITSET_ACT(bool, rw, clear, 1, 4, 0) PENDING;
    BF_MMREGBITS(bool, r, 8) BUSY;
};

PERIPH.SR.PENDING.clear(2); // a single store of 0x4, without reading SR
```

- When the write reads the register anyway, the `ZERO_FILL` bits are written back as read, which
  keeps the mask of the read-modify-write simple.
- `ZERO_FILL` bits can't be action bits. Unlike the action bits, they don't prevent
  [bit-band access](operations.md#bit-banding).
- In a write-only register, the `ZERO_TO` bits are written as 1 when another field is written.

The QEMU tests (`test/qemu/`) check the bus accesses of these writes on an emulated Cortex-M4: the
skipped reads, the flags kept, the bit-band accesses.

See [`example/write_actions.cpp`](../../example/write_actions.cpp), which also shows the hazard with
a plain register.

## Other actions

SVD describes actions that depend on run-time values or on any write (`clear` / `set` on any write,
read side effects, value ranges). The type system can't express them; see
[access semantics](../svd-generator/access-semantics.md) for how the generator handles them.
Registers with read side effects are best read once into a [snapshot](registers.md#snapshots).

## Write-once registers

Registers where only the first write after reset takes effect (SVD `writeOnce` / `read-writeOnce`)
use the `w1` / `rw1` access. Their fields can't be written on the register, as each field write
would be a separate write of the register, and only the first would take effect. Fields are written
on a copy, which is then stored in the register as a whole, in a single write:

```cpp
cfg_t v{};           // or `v = PERIPH.CFG;` if the register is readable (rw1)
v.MODE = 5;
v.LOCK = true;
PERIPH.CFG = v;      // one store
PERIPH.CFG.MODE = 5; // compile error

// or in one statement, a store of a constant (see constructing from field values):
constexpr auto b = bitfilled::builder<cfg_t>;
PERIPH.CFG = b.construct(b.MODE(5), b.LOCK(true));
```

The same applies to a `w1` / `rw1` field in an ordinary register.

The library makes sure each write is a single store of the whole register. It can't make sure the
register is written only once: that's run-time state.

## Write-only registers

A write-only register can't be read, so it can't be copied either. Write it from an integer, or
from the composed value of its fields:

```cpp
constexpr auto b = bitfilled::builder<cmd_t>;
PERIPH.CMD = b.compose(b.OPCODE(0x42));
```

A field write in a write-only register writes the other bits with 0 (and `ZERO_TO` bits with 1), as
there's nothing to preserve.

See [`example/write_once.cpp`](../../example/write_once.cpp).
