# Gap register: CMSIS-SVD and bitfilled

| | |
|---|---|
| Scope | The CMSIS-SVD description model compared with the bitfilled library and its generator, `tools/svd2mmregmap.py` |
| Reference | CMSIS-SVD schema 1.3.11 (`CMSIS-SVD_1_3_11.xsd`), [SVD specification](https://open-cmsis-pack.github.io/svd-spec/main/index.html) |
| Corpus | 21 device SVDs, kept in `svds/` (not in git, see [Corpus](#corpus)) |

This register has these parts:

- **[SVD coverage](#1-svd-coverage):** how each SVD concept is represented by bitfilled and the
  generator, and what is missing.
- **[Beyond SVD](#2-bitfilled-capabilities-beyond-svd):** bitfilled capabilities that SVD doesn't model,
  and whether the generator derives them anyway.
- **[Format limits](#3-limits-of-the-svd-format):** hardware that even a correct SVD can't describe
  in the form bitfilled could represent.
- **[SVD practice](#4-svd-practice):** hardware that the SVD format could describe well, but real
  SVDs don't.
- **[Translation limits](#5-translation-limits):** correct SVD descriptions that C++, bitfilled or
  the tooling can't represent fully.

[Open items](#6-open-items) collects the actionable gaps of all parts.

Entries have stable IDs (`S`, `B`, `F`, `P`, `T`, `O`), so they can be referenced from code, commits and
issues. When an entry is resolved, its status changes, and it stays in the register.

## Status legend

| Status | Meaning |
|---|---|
| **Full** | Expressed in the C++ types, checked at compile time where it matters |
| **Partial** | The static part is expressed. Run-time behaviour, or some values, are not |
| **Comment** | Not expressed in the types, the generator emits a comment |
| **Ignored** | Not read by the generator. The note says whether that loses anything |
| **N/A** | Doesn't apply to a C++ register map, for example toolchain or debugger information |

## 1. SVD coverage

### 1.1 Device

| ID | SVD element | Status | Representation | Gap |
|---|---|---|---|---|
| S1 | `name` | Full | Namespace of the generated types, in lowercase (`namespace stm32f407`). `--namespace` overrides it | |
| S2 | `cpu/name` | Partial | Only used by `--bitband`, which warns unless it is `CM3`, `CM4` or `SC300` | The CPU doesn't say whether bit-band is implemented, and it may be missing or wrong: [F1](#f1), [P9](#p9) |
| S3 | `cpu/*` (other: `revision`, `endian`, `mpuPresent`, `fpuPresent`, `nvicPrioBits`, `sauRegionsConfig`, ...) | N/A | | CMSIS core header configuration, not register layout |
| S4 | `endian` | Ignored | Registers are accessed in the CPU's own byte order, which is right for memory-mapped I/O | None in the corpus is big-endian |
| S5 | `addressUnitBits`, `width` | Ignored | Byte addressing and 8-bit units are assumed | A device with other units would be mapped wrong. None in the corpus |
| S6 | `size`, `access`, `protection`, `resetValue`, `resetMask` (defaults) | Full | Inherited by registers through the cmsis-svd parser, then as S20 to S24 | |
| S7 | `headerSystemFilename`, `headerDefinitionsPrefix`, `licenseText`, `vendor`, `series`, `version` | Ignored | | `licenseText` could go in the header comment |
| S8 | `vendorExtensions` | Ignored | | No standard content |

### 1.2 Peripheral

| ID | SVD element | Status | Representation | Gap |
|---|---|---|---|---|
| S9 | `name`, `baseAddress` | Full | An instance reference bound to the address: `inline auto& GPIOA = *reinterpret_cast<volatile gpio*>(0x4002'0000);` | Instance at address 0: [P12](#p12). Name clash with CMSIS headers: [T7](#t7) |
| S10 | `derivedFrom` | Full | Resolved by the parser. Peripherals with identical register maps share one type, with or without `derivedFrom` | |
| S11 | `groupName` | Full | The type is named after the group when all of the group's peripherals share it (`gpio`), otherwise after the first peripheral | |
| S12 | `prependToName`, `appendToName` | Full | Stripped from the register names, as are `<peripheral>_` and `<group>_` prefixes | |
| S13 | `headerStructName` | Ignored | | The type name is derived instead. Honouring it would match the CMSIS header names ([O11](#o11)) |
| S14 | `alternatePeripheral` | Full | Each instance gets its own reference, so overlapping peripherals both work | |
| S15 | `addressBlock` | Ignored | The struct's size is the end of the last register, checked by `static_assert(sizeof(...))` | Gaps after the last register, and `reserved` blocks, aren't represented |
| S16 | `interrupt` | Ignored | | No IRQ numbers are generated ([O10](#o10)) |
| S17 | `disableCondition` | Ignored | | Could be a comment on the peripheral ([O12](#o12)) |
| S18 | `description`, `version` | Ignored | | No doc comments ([O9](#o9)) |
| S19 | `dim` (peripheral arrays) | Partial | Expanded by the parser into instances, which share a type and each get their own reference | No array of instances |

### 1.3 Register and cluster

| ID | SVD element | Status | Representation | Gap |
|---|---|---|---|---|
| S20 | `register/name`, `addressOffset` | Full | A struct type in the peripheral, in lowercase, with a member of the SVD name (`moder MODER`). Offsets are checked by the layout and the `sizeof` assertion | Naming conflicts: [T6](#t6) |
| S21 | `size` | Full | `std::uint8_t` to `std::uint64_t` storage. Other sizes are rounded up to the next of these, when the register stays aligned and overlaps nothing new, with a comment `24-bit register in the SVD`; the added bits are reserved. Otherwise the register is skipped with a comment | No compiler or bus makes a single access of another size: `_BitInt(24)` is stored and loaded as 32 bits, and byte arrays split the access. A 24-bit SVD register is in practice a 32-bit register with 24 used bits. None in the corpus |
| S22 | `access` | Full | `r`, `w`, `rw`, `w1`, `rw1` on the register ([S33](#14-access-semantics), [S34](#14-access-semantics)) | Missing access defaults to `rw`: [P2](#p2) |
| S23 | `resetValue`, `resetMask` | Partial | Only used to decide which reserved bits are written as 0 ([B5](#b5)) | No reset value constant or reset function ([O14](#o14)) |
| S24 | `protection` | Comment | `protection: s/n/p` on the register or peripheral | A bus attribute, not a register property. None in the corpus differs from its peripheral |
| S25 | `dim`, `dimIncrement` with `NAME[%s]` | Full | A C array of the register type when the elements are contiguous | Non-contiguous elements (`dimIncrement` larger than the size) stay separate members |
| S26 | `dim` with `NAME%s`, `dimIndex` | Partial | Elements numbered from 0 with identical types and contiguous offsets merge into an array, others stay named members | 127 runs numbered from 1 or another offset aren't merged: [P3](#p3) |
| S27 | `dimName`, `dimArrayIndex` | Ignored | | `dimArrayIndex` could generate an index enum ([O15](#o15)) |
| S28 | `cluster` | Full | Flattened into the parent with a `<cluster>_` name prefix, or a nested struct when it overlaps other units. Contiguous cluster arrays indexed from 0 become struct arrays | |
| S29 | `alternateRegister`, `alternateGroup`, `alternateCluster` | Full | Used to order and name views. The overlaps themselves are found from the addresses, as SVDs leave many undeclared. Same-address registers with equal masks become one register with [group views](#b2), the others anonymous unions | Unions instead of views: [P5](#p5), [F5](#f5), [F3](#f3) |
| S30 | `dataType` | Ignored | | The field value types are derived from the widths |
| S31 | `displayName`, `description` | Ignored | | No doc comments ([O9](#o9)) |
| S32 | `derivedFrom` (register, cluster) | Full | Resolved by the parser. Identical register types are reused through aliases (`using cnt = prescale;`) | |

### 1.4 Access semantics

| ID | SVD attribute | Value | Status | Representation | Gap |
|---|---|---|---|---|---|
| S33 | `access` | `read-only`, `write-only`, `read-write` | Full | `r`, `w`, `rw` on registers and fields. A field's access is limited by its register's, and violations don't compile | |
| S34 | | `writeOnce`, `read-writeOnce` | Partial | `w1`, `rw1`: field writes compile only on a RAM copy, which is stored with one write | The run-time "once" isn't tracked. A once field in an ordinary register may lose its write to the other fields' writes: [T2](#t2) |
| S35 | `modifiedWriteValues` | `oneToClear`, `oneToSet`, `oneToToggle` | Full | Field bits in the register's `ONE_TO` mask, written as 0 by other fields' writes. The field gets `clear()`, `set()` or `toggle()` | |
| S36 | | `zeroToClear`, `zeroToSet`, `zeroToToggle` | Full | The same with the `ZERO_TO` mask, written as 1 by other fields' writes | |
| S37 | | `clear`, `set` | Comment | `any write to <REG> clears/sets <FIELD>` | Every write of the register triggers it, which no mask can avoid: [F4](#f4) |
| S38 | | `modify` | Full | The default, read-modify-write | |
| S39 | `readAction` | `clear`, `set`, `modify`, `modifyExternal` | Partial | No bit-band opt-in for the peripheral, a comment, and a warning when field writes read the register. Reads into a RAM copy take one load | Side effects of reads, including the read of a read-modify-write, can't be prevented in the types: [T1](#t1) |
| S40 | `writeConstraint` | `writeAsRead` | Partial | The field becomes read-only, and isn't written as 0 by other fields' writes | |
| S41 | | `useEnumeratedValues` | Full with `--enums` | The field's value type is its `enum class` | Number-only and single-value sets keep the integer type: [P4](#p4) |
| S42 | | `range` | Comment | `valid range: <min>..<max>` | No run-time check ([O16](#o16)) |

### 1.5 Fields and enumerated values

| ID | SVD element | Status | Representation | Gap |
|---|---|---|---|---|
| S43 | `field/name`, `bitOffset`, `bitWidth`, `bitRange`, `lsb`, `msb` | Full | `BF_MMREGBITS(TYPE, ACCESS, FIRST, LAST)`, with `bool` for single bits and the smallest fitting unsigned integer otherwise | Fields outside the register are skipped with a warning. None in the corpus |
| S44 | `field/dim` | Partial | Expanded by the parser. Fields numbered from 0, adjacent and with equal properties, become a [bit field set](#b1) | Runs from other indexes stay separate: [P3](#p3) |
| S45 | `field/derivedFrom` | Full | Resolved by the parser. cmsis-svd 0.6 fails on `PERIPHERAL.REGISTER.FIELD` paths, which the generator patches ([T8](#t8)) | |
| S46 | `enumeratedValues` | Full with `--enums` | An `enum class` in the peripheral, named `<field>_enum`, shared between fields with equal sets. Registers add `using enum` where no names clash. Without `--enums`, fields keep their integer or `bool` type | Clashes and number-only names: [P4](#p4), [T4](#t4) |
| S47 | `enumeratedValues/usage` | Full | `read` and `write` sets merge into one enum, marking each enumerator `// read` or `// write`. With `--infer-write-actions`, a single `Clear`, `Set` or `Toggle` write value becomes a write action | Without the flag, nRF's set/clear registers are unsafe: [P1](#p1) |
| S48 | `enumeratedValues/headerEnumName`, `name` | Ignored | | The enum is named after the field |
| S49 | `enumeratedValue/value` with don't-care bits (`#1xx`) | Comment | Dropped from the enum, listed in a comment | [T3](#t3) |
| S50 | `enumeratedValue/isDefault` | Comment | `other values: <name>` comment | [T3](#t3) |
| S51 | `enumeratedValue/description` | Comment | The enumerator's comment, or the field's comment when no enum is generated | |
| S52 | `field/description` | Ignored | | No doc comments ([O9](#o9)) |

## 2. bitfilled capabilities beyond SVD

These are library features without an SVD element. The generator column says whether it derives
them anyway, and how.

| ID | Capability | Library | Generator | SVD relation |
|---|---|---|---|---|
| <a id="b1"></a>B1 | **Bit field sets:** adjacent equal-width fields as one indexable field (`MODER[5] = 1`), with a run-time index check and whole-set integer assignment (`ODR.ODR = 0x00FF`) | `BF_MMREGBITSET`, `regbitfieldset` | Inferred from numbered adjacent fields with equal properties and enums, numbered from 0 (`MODER0` to `MODER15`): 1555 sets in the corpus | SVD has `field/dim`, but vendors mostly list numbered fields, so the sets must be found by name |
| <a id="b2"></a>B2 | **Group views:** several named field layouts of one register, each with its own access | `BF_GROUP`, `BF_MMREGVIEW` (`group.hpp`) | Same-offset, same-size registers with equal masks: 291 view registers in the corpus | SVD only has alternate registers, which are separate objects at one address |
| <a id="b3"></a>B3 | **Group arrays:** a group repeated at a constant bit stride, with a run-time index (`TSR.MB[i].ABRQ`) | `BF_MMREGGROUPS` | Not inferred ([O2](#o2)) | No equivalent. SVD lists the bits per channel (`RQCP0`, `TXOK0`, ... `RQCP2`) |
| <a id="b4"></a>B4 | **Write action functions:** `clear()`, `set()`, `toggle()` on fields with a write action, also per set item and for a whole set | `BF_MMREGBITS_ACT`, `BF_MMREGBITSET_ACT` | From `modifiedWriteValues`, and with `--infer-write-actions` from write value names | SVD has the action, bitfilled adds a named operation |
| <a id="b5"></a>B5 | **Zero-fill bits:** bits that field writes needn't preserve, written as 0, so that more writes skip the read | `ZERO_FILL`, the third mask of `BF_MMREG_MODWRITE` | Read-only fields in writable registers, and reserved bits whose reset value is 0 (unless `--preserve-reserved`) | Derived from `access`, `resetValue` and `resetMask` |
| <a id="b6"></a>B6 | **RAM copies and snapshots:** `v = PERIPH.REG; v.A = 1; v.B = 2; PERIPH.REG = v;` with one load and one store, and only RAM field writes on once registers | `mmreg` copy operations, `access::once` | Always available | Makes `writeOnce` and `readAction` usable ([S34](#14-access-semantics), [S39](#14-access-semantics)) |
| <a id="b7"></a>B7 | **Bit-band access** for single-bit writes and reads, falling back to a plain write when action bits would be triggered | `bitband<BASE>` ops | `--bitband` (where all instances are in the region and no read side effects), or per peripheral with `--ops-macro` | SVD can't say whether bit-band is implemented ([F1](#f1)) |
| <a id="b8"></a>B8 | **Value types:** `bool`, integers and enums, chosen per field. A `bool` replaces two-value enums that are a boolean pair (`Disabled` / `Enabled`) | `BitfieldValue` | `--enums` with the `bool` and number-only rules | SVD has only integers and enumerations |
| <a id="b9"></a>B9 | **Register spans:** a bit field set or group array over the registers of a register array, a fixed number of items per register, with a run-time index (`AFR.AFSEL[pin] = 7`, `CR.PIN[i].MODE = 3`). An item access is one access to the register that holds it | `BF_MMREGARRAY`, `BF_MMREGBITSPAN`, `BF_MMREGGROUPS` with elements per register, `BF_MMREGBITS_AT` for a field of one register (`span.hpp`) | Set spans inferred ([O17](#o17)), group spans not ([O2](#o2)) | No equivalent. SVD lists the continuation of a numbered run in the next register (`AFRL0..7`, `AFRH8..15`): 143 set spans and 61 group spans in the corpus, 80 and 28 of them in adjacent registers in ascending order |

## 3. Limits of the SVD format

These need SVD elements that don't exist. Even a complete and correct SVD can't describe the
hardware in the form that bitfilled could represent.

Counts are from the [survey](#survey-method), per generated peripheral type: peripherals that
share a type count once. "Impact" rates the risk to a user of the generated header:

- **Unsafe:** a plausible write has an unintended hardware effect.
- **Lossy:** information about the hardware doesn't reach the types.
- **Awkward:** correct, but harder to use than a hand-written map.

| ID | Limitation | Example | Count | Current output | Impact | Remedy |
|---|---|---|---|---|---|---|
| <a id="f1"></a>F1 | Bit-band presence can't be described. The CPU type doesn't imply it, as bit-band is optional in the Cortex-M3 and M4 | nRF52840 declares `CM4`, but has no bit-band | All Cortex-M3/M4 SVDs | `--bitband` is opt-in and trusts the user | Unsafe if misused: alias writes hit unmapped memory | |
| <a id="f2"></a>F2 | No element for a group of fields repeated per channel inside one register. `field/dim` only repeats a single field | bxCAN `TSR`: `RQCP0`, `TXOK0`, ... `ABRQ2` at stride 8, `TME0..2` and `LOW0..2` at stride 1 | Not measured | Separate fields, or several sets. The channel can't be selected at run time | Awkward | Group array inference ([O2](#o2)), and a per-field stride ([O4](#o4)) |
| <a id="f3"></a>F3 | No access widths: a register that also allows halfword or byte accesses must be described as separate narrower registers | Renesas RA6M5 `PFS.P000PFS` / `P000PFS_HA` / `P000PFS_BY`; Kinetis `CRC.DATA` / `DATAL` / `DATALL` | 172 unions in RA6M5 (131 of them pin function select), some in Kinetis | Unions of struct views with synthesized names (`DATAL_H`, `DATALL_HU`, `CTRL_HU`) | Awkward | Narrower accesses are only needed for atomic byte writes, so the word register alone would usually do |
| <a id="f4"></a>F4 | No self-clearing trigger (write 1 to start, the hardware clears it). Vendors use `modifiedWriteValues` `clear`, which means that any write clears the field | RP2040 `XIP_CTRL.FLUSH`, `ADC.CS.START_ONCE`, `I2C0.IC_DATA_CMD.STOP` | 31 (RP2040) | A comment, `any write to CS clears START_ONCE`. Taken literally, writing `ADC.CS.EN` would also affect `START_ONCE` | Lossy | A trigger that always reads 0 needs no mask, so the plain field write is right. One that reads 1 until the hardware clears it does: a read-modify-write of another field can write the 1 back after the hardware cleared it, and trigger again (STM32U5 `GPDMA_CxCR.EN`, see [bits cleared by the hardware](../users-guide/write-actions.md#bits-cleared-by-the-hardware)). If writing 0 has no effect, `oneToSet` describes it, but the ST SVDs only say so in the description |
| <a id="f5"></a>F5 | An alternate register doesn't say whether it is another layout of the same register, or another register at the same address (a write-only command register over a read-only status register) | One register: i.MX RT1062 `TRNG.PKRMAX` / `PKRSQ`, Renesas RA6M5 `SCI0.SSR` / `SSR_FIFO` / `SSR_SMCI`. Two registers: XMC4500 `CAN_MO0.MOCTR` / `MOSTAT` | 23 with different write masks (i.MX RT1062 10, XMC4500 7, RA6M5 3, STM32H743 2, M367 1), some of them SVD errors ([P10](#p10)) | Views when the masks are equal, otherwise a union of the registers, each with its own masks. A write through the view without masks performs a plain read-modify-write | Awkward | None in the types. Masks belong to the register, not to a view |

## 4. SVD practice

The SVD format could describe these well, but vendors don't. The column "Better SVD" says what
would translate well.

| ID | Practice | Better SVD | Example | Count | Current output | Impact | Remedy |
|---|---|---|---|---|---|---|---|
| <a id="p1"></a>P1 | Write actions described with value sets | `modifiedWriteValues` `oneToClear` / `oneToSet` | nRF52840 `CLOCK.INTENCLR.HFCLKSTARTED`: read `Disabled`/`Enabled`, write `Clear = 1` | 712 fields (nRF52840) | Without `--infer-write-actions`, a plain `rw` register: a field write reads all enabled interrupts as 1 and writes them back, which disables them all. With the flag, the bits are `oneToClear` and a field write is one store | **Unsafe** by default | Use `--infer-write-actions` for nRF ([O6](#o6)) |
| <a id="p2"></a>P2 | No `access` on registers or fields | `access` on every read-only register or field | esp32c3, XMC4500, RP2040 | 3386 (esp32c3 1424, XMC4500 933, RP2040 641) | Defaults to `rw`, as the SVD specification does. Read-only status registers become writable and are preserved by read-modify-writes | Lossy | None without vendor knowledge. `-v` lists each fallback |
| <a id="p3"></a>P3 | Numbered fields and registers listed one by one, numbered from other than 0 | `dim` with `dimIndex`, numbered from 0 where the hardware is | STM32 `RCC.APB1ENR.TIM2EN`..`TIM7EN`, STM32G474 `HRTIM` compare events | 1535 field runs (STM32G474 456, STM32H743 391), 127 register runs | Separate fields and registers, so that the indexes match the SVD names. `-v` lists the candidates | Awkward | An option to merge them with an index offset ([O5](#o5)) |
| <a id="p4"></a>P4 | Enumerators named only by number | Names that say what the value means | Kinetis `B_0x1`, XMC `value1`, RA `10` | 97 to 100% of the sets of Kinetis, Renesas RA, STM32G4 and XMC; 60% of i.MX RT | No enum: the integer type, with the descriptions in a comment. Single enumerators get no enum either | Lossy | |
| <a id="p5"></a>P5 | One register described in several layouts, two of them identical | One layout per distinct field set, or `alternateCluster` arrays per layout | i.MX RT FlexCAN message buffers: `CS0`, `MB0_8B_CS`, `MB0_16B_CS`, `MB0_32B_CS`, `MB0_64B_CS` | 259 (256 in i.MX RT1062, SAMD21 `SERCOM.BAUD`, STM32F407 / L4 `OTG_FS_GLOBAL.FS_GRXSTSR`) | Union of the registers: identical views would have the same type, which `[[no_unique_address]]` can't place twice | Awkward | Give identical views distinct group templates ([O3](#o3)). FlexCAN would also need per-layout message buffer arrays |
| <a id="p6"></a>P6 | Duplicate register names | Unique names, or alternates in clusters | STM32F407 `HASH.HR0` at `0x0C` and `HASH_HR0` at `0x310`, which loses its `HASH_` prefix; TI TM4C alternate groups repeating `USB0IS` | 49 (TM4C 43, STM32F407 5, L4 1) | Renamed `<name>_<alternateGroup>` or `<name>_<offset>` (`HR0_310`) | Awkward | |
| <a id="p7"></a>P7 | Numbered fields with the same values, but enumerated values on some of them only | The same `enumeratedValues` on every item, with `derivedFrom` | XMC `CCU80_CC80.TC.TRAPE0` with values, `TRAPE1`..`3` without | 64 runs | A set with the integer type, the values in a comment | Lossy | |
| <a id="p8"></a>P8 | Reserved bits that the SVD doesn't describe, or whose reset value is left undefined | Every used bit in a field, `resetValue` and `resetMask` over all bits | PSoC 6 masks reserved bits out of `resetMask` | Not measured | Bits with reset value 0 are written as 0 by field writes ([B5](#b5)). PSoC 6 keeps the read-modify-write. An incomplete SVD would have a used bit cleared | Unsafe with incomplete SVDs | `--preserve-reserved` |
| <a id="p9"></a>P9 | Missing or wrong `cpu` | The actual core | No `<cpu>` in STM32F103xx, ARM_Sample, EFR32MG24, M367. GD32VF103 is RISC-V but declares `CM3` | 5 SVDs | `--bitband` works for both, with a warning for STM32F103, which has bit-band, and none for GD32VF103, which doesn't | STM32F103: a false warning. GD32VF103: **unsafe** with `--bitband` | A `--cpu` override ([O7](#o7)) |
| <a id="p10"></a>P10 | Overlapping registers by mistake | Correct offsets | STM32H743 `OTG1_HS_DEVICE.OTG_HS_DIEPCTL5` over `OTG_HS_DIEPTSIZ6`, and `DIEPINT5` over `DIEPTSIZ7` | 2 (STM32H743), maybe more among [F5](#f5) | Union of unrelated registers, so the map compiles, but at least one register is at the wrong address | **Unsafe** | Report to the vendor, or patch the SVD before generating |
| <a id="p11"></a>P11 | Invalid enumerated values | Values that fit the field, each once | i.MX RT1062 `OPEN_CONFIG` / `CLOSED_CONFIG` repeated in one set | 1 too wide, 5 repeated | Skipped with a log message | None | |
| <a id="p12"></a>P12 | Something that isn't memory-mapped described as a peripheral | Leave it out, or use a vendor extension | ATSAME70Q21 `LOCKBIT` at address 0 | 1 | Type only, no instance reference (binding a reference to a null address is undefined) | None | |

## 5. Translation limits

The SVD describes these correctly, but C++, bitfilled or the tooling can't represent them fully.

| ID | Pattern | Example | Count | Current output | Impact | Remedy |
|---|---|---|---|---|---|---|
| <a id="t1"></a>T1 | Read side effects (`readAction`) | XMC4500 `USIC0_CH0.RBUF`, `VADC.GLOBRES`; nRF52840 `UART.RXD` (all `modifyExternal`) | 18 (XMC4500 14, nRF52840 4); 2 where field writes read the register (XMC4500 `USB0_CH0.HCDMA`) | A comment, no bit-band for the peripheral, and a warning where a field write reads the register | Unsafe in the 2 warned registers | Write such registers whole, or from a RAM copy |
| <a id="t2"></a>T2 | `read-writeOnce` fields in an ordinary register | i.MX RT1062 `EWM.CTRL.EWMEN`, `ASSIN`, `INEN` next to the `rw` field `INTEN` | 4 fields in `EWM.CTRL` and `EWM.CLKCTRL` (i.MX RT1062) | The fields are `rw1`. Writing `INTEN` rewrites them, which the hardware may count as their one write. Comment `any write to CTRL may use up this field's write` | Unsafe if overlooked | Initialize the register whole, once |
| <a id="t3"></a>T3 | Don't-care (`#1xx`) and default (`isDefault`) enumerated values | i.MX RT1062 (don't care), Renesas RA6M5 (default) | 100 don't care (i.MX RT 91), 88 default (RA6M5) | Left out of the enum, listed in a comment | Lossy | Enumerators of a range would need a matcher type, not an enum |
| <a id="t4"></a>T4 | Enumerators clashing between a register's enums, or with its field names, which `using enum` can't bring into one scope | SAMD21 `ADC.INPUTCTRL`: `MUXPOS` and `MUXNEG` both have `PIN0`; `MCKDIV` enumerators named like fields | 403 and 53 of 2805 registers with enums | No `using enum` for the clashing enums. They are named in full (`adc::muxpos_enum::PIN0`) | Awkward | |
| <a id="t5"></a>T5 | Numbered fields whose enums differ: a set has one value type | SAMD21 `TCC0.EVCTRL.EVACT0` / `EVACT1` | 1 run | Separate fields | Awkward | |
| <a id="t6"></a>T6 | Names that clash in C++ | Registers named like their peripheral (`UART.UART`), lowercase SVD names, keywords (`IF`, `INT`, `OR`), C library names in lowercase (`clock`, `system`) | 3 like the peripheral, 2 in lowercase | `r` suffix on the register type (`uartr`, `mode_ar`), `_` after keywords, everything in a device namespace | Awkward | |
| <a id="t7"></a>T7 | Instance names equal the CMSIS device header's macros | `GPIOA` here and `#define GPIOA ((GPIO_TypeDef *) GPIOA_BASE)` there | All | A translation unit can't include both headers | Awkward | Accepted, as the names are the SVD's |
| <a id="t8"></a>T8 | cmsis-svd 0.6 parser defects | `writeConstraint/range` parsed as booleans, don't-care values replaced with 0, `PERIPHERAL.REGISTER.FIELD` `derivedFrom` paths crash | Parser-wide | Patched in the generator | None while the patches hold | Remove the `derivedFrom` patch once [cmsis-svd #201](https://github.com/cmsis-svd/cmsis-svd/pull/201) is released ([O8](#o8)) |

## 6. Open items

| ID | Item | Addresses | Notes |
|---|---|---|---|
| <a id="o1"></a>O1 | QEMU test tier: bus access counts, real side effects and bit-band on `mps2-an386` | [B7](#b7) | Planned in the CR: `cmake/arm-none-eabi.cmake`, `test/qemu/`, cases Q1 to Q10 and a CI job. Not implemented; only host tests exist |
| <a id="o2"></a>O2 | Infer group arrays from several numbered field runs with the same count and stride | [B3](#b3), [F2](#f2) | SVD gives the group no name. Needs a naming rule or a per-device option |
| <a id="o3"></a>O3 | Views for identical layouts, with a distinct group template each | [P5](#p5) | Turns 259 unions into view registers |
| <a id="o4"></a>O4 | Per-field stride in a group array, so that `MB[i].TME` works | [F2](#f2) | Library change |
| <a id="o5"></a>O5 | Merge numbered runs that don't start at 0, with an index offset | [P3](#p3) | Option, as the C++ index would differ from the SVD name |
| <a id="o6"></a>O6 | Decide whether `--infer-write-actions` becomes the default | [P1](#p1) | All 712 nRF candidates qualify, and the write value names keep false positives out |
| <a id="o7"></a>O7 | `--cpu` override for SVDs with a missing or wrong CPU | [P9](#p9) | `--bitband` only warns about the CPU, so the override would only silence a false warning, or add one for GD32VF103 |
| <a id="o8"></a>O8 | Drop the cmsis-svd `derivedFrom` patch after the upstream release | [T8](#t8) | |
| <a id="o9"></a>O9 | Doc comments from `description` (peripheral, register, field) | [S18](#12-peripheral), [S31](#13-register-and-cluster), [S52](#15-fields-and-enumerated-values) | Header size grows considerably. Could be an option |
| <a id="o10"></a>O10 | IRQ numbers from `interrupt` | [S16](#12-peripheral) | Overlaps the CMSIS device header, which [T7](#t7) already excludes |
| <a id="o11"></a>O11 | Type names from `headerStructName` | [S13](#12-peripheral) | |
| <a id="o12"></a>O12 | `disableCondition` as a peripheral comment | [S17](#12-peripheral) | None in the corpus uses it |
| <a id="o13"></a>O13 | Register sizes other than 8, 16, 32 and 64 bits | [S21](#13-register-and-cluster) | Resolved: rounded up to the next access size, or skipped with a comment when that would be misaligned, overlap another register, or exceed 64 bits (test peripheral `SIZ`) |
| <a id="o14"></a>O14 | Reset value constants, or a reset function on the RAM copy | [S23](#13-register-and-cluster) | |
| <a id="o15"></a>O15 | Index enums from `dimArrayIndex` | [S27](#13-register-and-cluster) | |
| <a id="o16"></a>O16 | Range check of `writeConstraint/range` with `BITFILLED_ASSERT` | [S42](#14-access-semantics) | One instance in the corpus |
| <a id="o17"></a>O17 | Infer register spans from numbered runs that continue in the adjacent registers, merging the registers into a register array | [B9](#b9) | Resolved: on by default, `--no-spans` opts out. The other fields are fields of the element type if every register has them, otherwise of one register (`BF_MMREGBITS_AT`). 64 arrays in the corpus; runs starting at 1 (`SQ1`) wait for [O5](#o5), group spans for [O2](#o2) |

## Survey method

The counts come from running the generator over the corpus with `--enums -v`, and from the
generated headers. Counts per generated peripheral type undercount SVD occurrences, because
peripherals with identical register maps share a type, and their log messages appear once. To
repeat the survey:

```sh
mkdir -p /tmp/svd-survey
for svd in svds/*.svd; do
  n=$(basename "$svd" .svd)
  tools/svd2mmregmap.py "$svd" --enums -v -o /tmp/svd-survey/$n.hpp 2>&1 | sed "s/^/$n|/"
done > /tmp/svd-survey/all.log
grep -c "no access specified" /tmp/svd-survey/all.log                       # P2
grep -c "identical views" /tmp/svd-survey/all.log                           # P5
grep -c "different write masks" /tmp/svd-survey/all.log                     # F5
grep -h "any write to .* clears" /tmp/svd-survey/*.hpp | wc -l              # F4
```

All 21 generated headers compile with GCC 15 and Clang 22 under `-Wall -Wextra -Werror -Wshadow`,
after `<ctime>`, `<cstdlib>` and `<unistd.h>`, with and without `--enums` and `--bitband`.

## Corpus

The files are from [cmsis-svd-data](https://github.com/cmsis-svd/cmsis-svd-data) at commit
[`c65f855`](https://github.com/cmsis-svd/cmsis-svd-data/tree/c65f8551e57c770344d229dcaa0bf838fa29aff4), which the links pin, so that
the survey can be repeated on the same files. Save them to `svds/`.

| SVD | Vendor | Declared CPU | File |
|---|---|---|---|
| `ARM_Sample` | Arm (CMSIS example) | none | [download](https://raw.githubusercontent.com/cmsis-svd/cmsis-svd-data/c65f8551e57c770344d229dcaa0bf838fa29aff4/data/ARM_SAMPLE/ARM_Sample.svd) |
| `ATSAMD21G18A` | Microchip SAM D21 | CM0+ | [download](https://raw.githubusercontent.com/cmsis-svd/cmsis-svd-data/c65f8551e57c770344d229dcaa0bf838fa29aff4/data/Atmel/ATSAMD21G18A.svd) |
| `ATSAME70Q21` | Microchip SAM E70 | CM7 | [download](https://raw.githubusercontent.com/cmsis-svd/cmsis-svd-data/c65f8551e57c770344d229dcaa0bf838fa29aff4/data/Atmel/ATSAME70Q21.svd) |
| `EFR32MG24A010F1024IM40` | Silicon Labs | none | [download](https://raw.githubusercontent.com/cmsis-svd/cmsis-svd-data/c65f8551e57c770344d229dcaa0bf838fa29aff4/data/SiliconLabs/Series2/EFR32MG24/EFR32MG24A010F1024IM40.svd) |
| `GD32VF103` | GigaDevice (RISC-V) | CM3 (wrong, [P9](#p9)) | [download](https://raw.githubusercontent.com/cmsis-svd/cmsis-svd-data/c65f8551e57c770344d229dcaa0bf838fa29aff4/data/GigaDevice/GD32VF103.svd) |
| `M367` | Toshiba | none | [download](https://raw.githubusercontent.com/cmsis-svd/cmsis-svd-data/c65f8551e57c770344d229dcaa0bf838fa29aff4/data/Toshiba/M367.svd) |
| `MIMXRT1062` | NXP i.MX RT | CM7 | [download](https://raw.githubusercontent.com/cmsis-svd/cmsis-svd-data/c65f8551e57c770344d229dcaa0bf838fa29aff4/data/NXP/MIMXRT1062.svd) |
| `MK64F12` | NXP Kinetis K | CM4 | [download](https://raw.githubusercontent.com/cmsis-svd/cmsis-svd-data/c65f8551e57c770344d229dcaa0bf838fa29aff4/data/Freescale/MK64F12.svd) |
| `MKL26Z4` | NXP Kinetis L | CM0PLUS | [download](https://raw.githubusercontent.com/cmsis-svd/cmsis-svd-data/c65f8551e57c770344d229dcaa0bf838fa29aff4/data/NXP/MKL26Z4.svd) |
| `R7FA6M5BH` | Renesas RA6M5 | CM33 | [download](https://raw.githubusercontent.com/cmsis-svd/cmsis-svd-data/c65f8551e57c770344d229dcaa0bf838fa29aff4/data/Renesas/R7FA6M5BH.svd) |
| `STM32F103xx` | ST | none | [download](https://raw.githubusercontent.com/cmsis-svd/cmsis-svd-data/c65f8551e57c770344d229dcaa0bf838fa29aff4/data/STMicro/STM32F103xx.svd) |
| `STM32F407` | ST | CM4 | [download](https://raw.githubusercontent.com/cmsis-svd/cmsis-svd-data/c65f8551e57c770344d229dcaa0bf838fa29aff4/data/STMicro/STM32F407.svd) |
| `STM32G474xx` | ST | CM4 | [download](https://raw.githubusercontent.com/cmsis-svd/cmsis-svd-data/c65f8551e57c770344d229dcaa0bf838fa29aff4/data/STMicro/STM32G474xx.svd) |
| `STM32H743x` | ST | CM7 | [download](https://raw.githubusercontent.com/cmsis-svd/cmsis-svd-data/c65f8551e57c770344d229dcaa0bf838fa29aff4/data/STMicro/STM32H743x.svd) |
| `STM32L4x6` | ST | CM4 | [download](https://raw.githubusercontent.com/cmsis-svd/cmsis-svd-data/c65f8551e57c770344d229dcaa0bf838fa29aff4/data/STMicro/STM32L4x6.svd) |
| `TM4C123GH6PM` | Texas Instruments | CM4 | [download](https://raw.githubusercontent.com/cmsis-svd/cmsis-svd-data/c65f8551e57c770344d229dcaa0bf838fa29aff4/data/TexasInstruments/TM4C123GH6PM.svd) |
| `XMC4500` | Infineon | CM4 | [download](https://raw.githubusercontent.com/cmsis-svd/cmsis-svd-data/c65f8551e57c770344d229dcaa0bf838fa29aff4/data/Infineon/XMC4500.svd) |
| `esp32c3` | Espressif (RISC-V) | RV32IMC | [download](https://raw.githubusercontent.com/cmsis-svd/cmsis-svd-data/c65f8551e57c770344d229dcaa0bf838fa29aff4/data/Espressif/esp32c3.svd) |
| `nrf52840` | Nordic | CM4 | [download](https://raw.githubusercontent.com/cmsis-svd/cmsis-svd-data/c65f8551e57c770344d229dcaa0bf838fa29aff4/data/Nordic/nrf52840.svd) |
| `psoc63` | Cypress / Infineon PSoC 6 | CM4 | [download](https://raw.githubusercontent.com/cmsis-svd/cmsis-svd-data/c65f8551e57c770344d229dcaa0bf838fa29aff4/data/Cypress/psoc63.svd) |
| `rp2040` | Raspberry Pi | CM0PLUS | [download](https://raw.githubusercontent.com/cmsis-svd/cmsis-svd-data/c65f8551e57c770344d229dcaa0bf838fa29aff4/data/RaspberryPi/rp2040.svd) |
