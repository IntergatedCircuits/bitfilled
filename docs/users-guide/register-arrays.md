# Register arrays and spans

Some arrays of fields continue in the next register, e.g. the STM32 GPIO alternate function
selection: 16 items of 4 bits, pins 0 to 7 in `AFRL`, pins 8 to 15 in `AFRH`. A **register array**
(`bitfilled/span.hpp`) holds such registers, and a **span** is a bit field set over all of them,
with a fixed number of items per register.

Not available on MSVC.

## Spans

```cpp
struct afr : BF_MMREGARRAY(std::uint32_t, rw, 2)
{
    BF_COPY_SUPERCLASS(afr)
    BF_MMREGBITSPAN(af_e, rw, 4, 16, 0, 8) AFSEL; // 16 items of 4 bits, from bit 0, 8 per register
} AFR;

GPIOA.AFR.AFSEL[pin] = af_e::AF7; // one read-modify-write of AFR[pin / 8]
GPIOA.AFR[1] = 0;                 // a whole register
```

- `BF_MMREGARRAY(TYPE, ACCESS, COUNT)` declares `COUNT` registers of the integer `TYPE`.
  `BF_MMREGARRAY_MODWRITE(TYPE, ACCESS, COUNT, ONE_TO, ZERO_TO[, ZERO_FILL])` gives each register
  [write-action bits](write-actions.md). `array[i]` is register `i`.
- The span's parameters are `ITEM_SIZE, ITEM_COUNT, OFFSET, REG_ITEMS[, STRIDE]`. Every register
  holds `REG_ITEMS` items from bit `OFFSET`, `STRIDE` bits apart (`ITEM_SIZE` by default), except
  the last one, which may hold fewer (e.g. `ADC.SMPR`: 19 items, 10 per register).
- `BF_MMREGBITSPAN_REVERSE` takes the same parameters, and puts the first items in the last register
  (STM32F4 `ADC.SQR3` holds `SQ1`..`SQ6`):
  `BF_MMREGBITSPAN_REVERSE(std::uint8_t, rw, 5, 16, 0, 6) SQ;`.
- `BF_MMREGBITSPAN_ACT(TYPE, ACCESS, ACTION, ITEM_SIZE, ITEM_COUNT, OFFSET, REG_ITEMS)` is a span with
  a [write action](write-actions.md#action-fields), of adjacent items, the first ones in register 0.

## How items are accessed

An item access is a single access to the register that holds the item, by that register's own
operations. So write-action bits, zero-fill bits, write-once rules and bit-band work as they do for
a set in one register. The index is checked with `BITFILLED_ASSERT`.

There's no conversion of all items to or from one integer, as they're in several registers. Copying
a span (`a.SPAN = b.SPAN;`) and the action functions for all items (`clear()`) write register by
register.

## Registers with the same fields

Fields that every register of the array has belong to the register type. `BF_REGARRAY(REG, COUNT)`
makes an array of a register type, whose fields are reached by index:

```cpp
struct freq : BF_MMREG(std::uint32_t, rw)
{
    BF_COPY_SUPERCLASS(freq)
    BF_MMREGBITS(std::uint16_t, rw, 16, 31) PASSWD;
};
struct freqs : BF_REGARRAY(freq, 2)
{
    BF_COPY_SUPERCLASS(freqs)
} FREQ;

ROSC.FREQ[1].PASSWD = 0x9696;
```

## Fields of one register

A field that only one register of the array has is declared in the array with the register's index
and its own bit numbers, e.g. `L` in bits 20..23 of `SQR1`, register 0 of the `SQR` array:

```cpp
struct sqr : BF_MMREGARRAY(std::uint32_t, rw, 3)
{
    BF_COPY_SUPERCLASS(sqr)
    BF_MMREGBITSPAN_REVERSE(std::uint8_t, rw, 5, 16, 0, 6) SQ;
    BF_MMREGBITS_AT(std::uint8_t, rw, 0, 20, 23) L; // a field of register 0
} SQR;

ADC1.SQR.L = 5; // accesses SQR[0] only
```

It's a field of that register, with its access rights, write actions and bit-band, and only that
register is accessed. `BF_MMREGBITS_AT_ACT`, `BF_MMREGBITSET_AT` and `BF_MMREGBITSET_AT_ACT` are the
other field forms. A [builder](builder.md) value of such a field composes into that register.

## Group arrays across registers

A [group array](groups-and-views.md#group-arrays) spans the registers of a register array with a
fifth parameter, the number of elements per register. E.g. the STM32F1 GPIO `CRL` and `CRH`, with a
`MODE` and `CNF` pair per pin:

```cpp
template <typename bf_ops>
struct pin_config
{
    BF_GROUP(pin_config);
    BF_MMREGBITS(std::uint8_t, rw, 0, 1) MODE;
    BF_MMREGBITS(std::uint8_t, rw, 2, 3) CNF;
};
struct cr : BF_MMREGARRAY(std::uint32_t, rw, 2)
{
    BF_COPY_SUPERCLASS(cr)
    BF_MMREGGROUPS(pin_config, rw, 16, 4, 8) PIN; // 16 pins, 4 bits apart, 8 per register
} CR;

GPIOB.CR.PIN[9].MODE = 3;
```

## Copying

The array is copied register by register: `copy = GPIOA.AFR;` takes a snapshot, and
`GPIOA.AFR = copy;` stores it (with `BF_COPY_SUPERCLASS`).

The [SVD generator](../svd-generator/index.md) merges numbered fields that continue from one register
to the next (`AFSEL0`..`7` in `AFRL`, `AFSEL8`..`15` in `AFRH`) into a register array with a span.

See [`example/register_arrays.cpp`](../../example/register_arrays.cpp).
