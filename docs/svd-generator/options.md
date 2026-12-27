# Generator options

| Option | Effect |
|---|---|
| `-o`, `--output OUTPUT` | the header to write (default: standard output) |
| `--namespace NAME` | the namespace of the generated types (default: the device name, in lowercase) |
| `--enums` | `enum class` value types from `enumeratedValues` |
| `--infer-write-actions` | write actions from a single `Clear` / `Set` / `Toggle` write value |
| `--no-spans` | don't merge registers into register arrays with spans |
| `--preserve-reserved` | field writes preserve the bits no field describes |
| `--bitband` | opt peripherals in to bit-band access where possible |
| `--ops-macro` | take each peripheral's bit field operations from a macro |
| `-v`, `--verbose` | also log access fallbacks, and the merge candidates and decisions |

## `--enums`

Fields with `enumeratedValues` get an `enum class` value type, declared in the peripheral
(`adc::mode_enum`), and made available in their register with `using enum` where that doesn't clash:

```cpp
ADC1.CR.MODE = adc::cr::Scan;
```

- Sets with only numbers as names (`B_0x1`, `value2`) keep the integer type, with the value
  descriptions in a comment.
- 1-bit fields with a boolean pair (`Disabled` / `Enabled`) keep `bool`.
- A single enumerator gets no enum, as it would allow writing that value only: a 1-bit field keeps
  `bool` with the enumerator in a comment (`// Set = 1`), a wider field keeps its integer type, and the
  enumerator becomes a constant of the register, named after the field
  (`static constexpr std::uint8_t KEY_PASSWD = 0xA5;`).

## `--infer-write-actions`

A field with a single `Clear`, `Set` or `Toggle` write value gets that
[write action](../users-guide/write-actions.md), as if it had `oneToClear` etc. (e.g. the nRF
`INTENCLR` registers). The write value is the single value of the write set, or the single enumerator
of a write-only field (e.g. the STM32 `GPIO.BSRR.BS` `Set`). A single enumerator of a readable field
isn't inferred, as it may name a setting.

## `--no-spans`

Don't merge registers into [register arrays with spans](../users-guide/register-arrays.md): keep the
registers and their fields as in the SVD.

## `--preserve-reserved`

Field writes preserve the bits that no field describes. By default these are written as 0 when their
reset value is 0 (`ZERO_FILL`, as read-only bits), which lets more field writes skip reading the
register, but would clear bits that an incomplete SVD doesn't describe. Use it when the SVD of a
device is known to leave out fields.

## `--bitband`

Opt peripherals in to [bit-band access](../users-guide/operations.md#bit-banding), when all instances
of the peripheral are in the bit-band region and it has no read side effects.

- Intended for Cortex-M3, M4 and SC300 devices. A warning is logged for other or undeclared CPUs.
- Use it only if the device implements bit-band, which the SVD doesn't tell (e.g. the nRF52 doesn't).

Without it, a header of a single peripheral type declares the base operations in the peripheral, so
that it doesn't depend on the `bf_mmr_ops` of the including code.

## `--ops-macro`

Each peripheral takes its bit field operations from a macro named after its type,
`using bf_mmr_ops = BF_GPIO_MMR_OPS;`, which must be defined before including the header (`#error`
otherwise). It selects the operations with the build configuration, e.g. bit-band access:

```sh
-DBF_GPIO_MMR_OPS=::bitfilled::bitband<0x40000000>
```

Excludes `--bitband`.

## `-v`, `--verbose`

Also logs:

- the access fallbacks (SVD access values the generator resolved to a default);
- the merged register arrays and spans;
- the candidates that weren't merged, with the reason (e.g. numbering starting at 1, as the STM32F4
  `SQ1`..`SQ16`), for manual merging.
