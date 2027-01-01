# Changelog

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/). Before 1.0, a minor
version may break the API, from 1.0 on the versions follow [Semantic Versioning](https://semver.org).

## [Unreleased]

## [0.2.0] - 2027-01-01

### Added

- `atomic_storage`: bit fields shared between threads, or with an interrupt handler. Its fields have
  named atomic operations (`load()`, `store()`, `exchange()`, `compare_exchange()`, `fetch_add()`,
  `fetch_sub()`) instead of operators, and all fields of one word are read, written or updated at once
  through a plain owner (a `host_integer`, or an `mmreg` without write-action and zero-fill bits). Its
  `ATOMIC` parameter replaces `std::atomic` on targets without atomic read-modify-write operations.
  `bitfilled.hpp` includes `<atomic>` for it. Not available on MSVC.

### Changed

- **Breaking:** `BF_MMREG(TYPE, ACCESS)` takes no bit field operations argument. Declare
  `using bf_mmr_ops = <operations>;` in the peripheral (or its namespace) instead, which also applies
  to the other register macros.
- **Breaking:** custom bit field operations must satisfy the `FieldOps` concept, i.e. define `int_type`
  and `storage_bits()`, and their policy `OpsPolicy`, i.e. a `bitfield_ops<T, ACCESS>` template.
  Operations derived from `bitfilled::base::bitfield_ops` already do.
- **Breaking:** `bitfield_traits.hpp` is a separate library, link `bitfilled::bitfield_traits` to
  include it. It measures the layout of standard bit fields in more detail:
  `fields_cross_units<T>` replaces `is_straddled` (with the opposite meaning), and `endianness` is a
  constant expression with every compiler.

### Removed

- **Breaking:** bit fields can't be constructed from a value, so owners can't be initialized with
  designated initializers (`owner{.field = 1}`). Use `bitfilled::builder`.
- **Breaking:** the bit field traits `has_padding_field`, which the standard guarantees, and
  `overflow_wraps`.

### Fixed

- CMake: configuring with a toolchain that forces the compiler (e.g. the MCUXpresso SDK) failed with
  "No known features for CXX compiler".
- CMake: `target_coverage()` counts atomically, as the corrupted counters of multi-threaded programs made
  the coverage report fail.

## [0.1.0] - 2026-12-27

The first versioned release.

### Added

- Storage types for bit fields: host integers (`host_integer`), packed integers of either endianness
  (`packed_integer`), byte arrays (`bytes`), and memory-mapped registers (`mmreg`).
- Bit fields at run-time positions of byte spans (`get_bits`, `set_bits`).
- Whole bit field sets are assigned from and read as an integer.
- Owners are constructed from field values, also at compile time, with `bitfilled::builder`.
- Registers with write-action bits (`BF_MMREG_MODWRITE`, SVD `modifiedWriteValues`): field writes don't
  trigger the actions of other bits, and skip reading the register when nothing needs preserving.
  Fields declared with `BF_MMREGBITS_ACT` have a `clear()`, `set()` or `toggle()` function.
- Write-once registers and fields (access `w1`, `rw1`), written through a copy.
- `bf_mmr_ops` selects the bit field operations of all registers of a peripheral or namespace.
- Bit field groups: several views of one register (`BF_MMREGVIEW`), and fields repeated at a constant
  distance (`BF_MMREGGROUPS`).
- Register arrays with bit field sets and groups spanning their registers (`BF_MMREGARRAY`,
  `BF_MMREGBITSPAN`).
- Read-only registers can be copied into RAM with a single read.
- Concepts for the requirements between the library's layers (`bitfilled/concepts.hpp`).
- The SVD generator `svd2mmregmap.py` covers the SVD access semantics, enumerated values, register
  and cluster arrays, bit-band selection, and whole devices.
- CMake package with the target `bitfilled::bitfilled`, `bitfilled/version.hpp`, and a tested single
  header for every release.
- Examples and [documentation](docs/index.md).

### Changed

- Owners must be declared with `BF_OWNER`, `BF_COPY_SUPERCLASS` or `BF_TEMPLATE_OWNER` to be copyable,
  since bit fields can't be copied out of their owner.
- The bit fields of big endian packed integers are numbered from the most significant bit (MSB0).
- Bit field definitions that don't fit in their storage or value type report the cause.
- The index check of bit field sets is done at the call site, where it costs no code for constant
  indexes.

### Deprecated

These are removed in the next minor version:

- The bit field operations argument of `BF_MMREG`: declare `bf_mmr_ops`.
- Constructing bit fields from a value (designated initializers): use `bitfilled::builder`.
- Custom bit field operations without `int_type` and `storage_bits()`.
- The current contents of `bitfield_traits.hpp`.

### Removed

- `access::read_ephemeralwrite` and `is_ephemeralwrite`: use `BF_MMREG_MODWRITE`.

### Fixed

- Bit-band access is only used for volatile objects, and not where the bus read-modify-write would
  trigger the write actions of other bits.
- Register maps with `BF_MMREG_RESERVED` gaps can be constructed.

[Unreleased]: https://github.com/IntergatedCircuits/bitfilled/compare/v0.2.0...HEAD
[0.2.0]: https://github.com/IntergatedCircuits/bitfilled/releases/tag/v0.2.0
[0.1.0]: https://github.com/IntergatedCircuits/bitfilled/releases/tag/v0.1.0
