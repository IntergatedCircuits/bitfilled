# Agent Notes

Bitfilled is a header-only C++20 library for defining bit fields and bit-field sets over host
integers, packed integers, and memory-mapped registers. Field members are lightweight descriptors,
not independent value storage: `BF_BITS` and related macros use `[[no_unique_address]]`, and the
containing type's base class and `bf_ops` provide access to the underlying storage. Keep those
storage and operations types consistent; prefer the library's existing host, packed, byte array, and register
types over custom layouts.

Important constraints when changing or defining containing types:

- `[[no_unique_address]]` is not a guarantee of zero size. Two fields that resolve to the same
  descriptor type (for example, the same value type, operations, access, and bit range) must still
  have distinct addresses, so layout may grow. `BF_OWNER` / `BF_COPY_SUPERCLASS` check that the
  owner has the size of its superclass. Class templates (`BF_TEMPLATE_OWNER`) and owners without
  these macros need a manual check, e.g. `static_assert(bitfilled::BitfieldOwner<my_type<8>>);`.
- Field ranges are absolute and may overlap intentionally. Avoid duplicate descriptor types unless
  the resulting layout is checked; different ranges usually produce different descriptor types.
- Fields can't be designated-initialized (`owner{.field = 1}`): a field constructible from a value
  would be a detached descriptor wherever the value is converted implicitly (e.g. passing `5` to a
  field-typed parameter), which writes beyond itself. Construct owners from field values with
  `bitfilled::builder` instead. `StatelessField` rejects descriptors constructible from a value.
- `BF_OWNER` keeps the owner an aggregate with a narrow interface: constructed from a storage value
  only explicitly (`owner{value}`), assigned from its own type only. `BF_COPY_SUPERCLASS` inherits the
  superclass constructors and assignment operators: implicit construction and assignment from a
  value, assignment from a volatile source to a non-volatile object (not a volatile destination
  from a non-volatile source), and, through the conversions, from other owners of the same storage
  type.
- Field descriptors must never be copied or moved out of their owner (a detached copy accesses
  memory beyond itself). Their copy constructor is trivial but private, and only accessible to the
  owner declared by `BF_OWNER(CLASS)` / `BF_COPY_SUPERCLASS(CLASS)` (via `bitfilled::owned_ops`),
  which must precede the fields. Class templates can't use these macros (dependent superclass),
  use `BF_TEMPLATE_OWNER(CLASS, BASE)` instead, which names the base explicitly.
  Generic code (e.g. boost.ut `that %`) needs the field value, not the field: convert it first
  with `bitfilled::value_of` (the tests use `bitfilled_test::value_of`, which also passes
  non-fields through).
- Constructing and copy constructing an owner must not execute bit field code. Keep descriptor
  default/copy constructors trivial, and check owners with `bitfilled::BitfieldOwner` (the tests'
  `bitfilled_test::passive_owner` also requires copyability) and descriptors with
  `bitfilled::StatelessField` (not on MSVC, where fields are `__declspec(property)` accessors). Copy *assignment* of an owner does assign field by field, as
  `a.field = b.field` must copy the value.
- `bitfilled::builder<OWNER>` (`bitfilled/builder.hpp`, type `builder_t<OWNER>`, derived from the
  owner) is a constant object of the owner, which holds no value (a copy is the same):
  its fields make field values when called (`b.ENABLE(true)`, a `const` call operator, deleted on
  non-const owners and missing on volatile ones, so it can't be mistaken for a write), and its
  `construct()` / `compose()` build an owner / storage value from them. They compose the storage
  value from the field *types* with the operations' `initial_value()`, `compose_field()` and
  `compose_item()` (`ComposingOps`), never through the descriptors, whose owner cast isn't a
  constant expression.
  The storage types take the result in their `detail::storage_value_tag` constructor; a new
  storage or operations type needs both to support `construct()`.
- On MSVC, fields are `__declspec(property)` accessors and bit field sets are indexed properties:
  a whole set can't be assigned at once (`a.set = b.set`), copy it item by item instead.
- Field definitions are validated (`DefinableField`, `DefinableItems`, `GroupsFitStorage`; ranges
  are inclusive, sets must be non-empty, sizes must not overflow, fields must fit both their value
  type and the operations' `int_type`) as class template constraints, and again with `static_assert`
  in the operations (`detail::check_field`, `detail::check_items`), which is the only check on MSVC.
  The concepts between the layers live in `bitfilled/concepts.hpp`: `FieldOps` documents the
  interface that bit field operations must provide to the descriptors, and the descriptors'
  operators are constrained by the operations' accessors (`ReadsField`, `WritesField`, ...).
  Clang ignores concepts with non-type parameters of a dependent type (`template <typename T, T V>`)
  in class template constraints: use `auto` parameters (see `ValidWriteMasks`).
- Register arrays (`mmreg_array`, `bitfilled/span.hpp`) hold the storage of bit field spans
  (`regbitfieldspan`) and of group arrays spanning registers (`regbitfieldgroups` with
  `REG_ELEMS`). Their `span_ops` find the register of an item and hand the access to the
  register's own operations (as a `regbitfieldset_props` item, or a `bitfield_props` block), so
  `storage_bits()`, `int_type` and the write masks are those of one register. Keep it that way:
  an item access must stay a single access to one register. A field of one register of the array
  (`BF_MMREGBITS_AT`) is a plain `regbitfield` whose operations (`reg_at_ops`) view the array as
  that register, and its builder value composes into that register (`field_init` composes with the
  field's own operations, `bit_base()` keeps the fields of different registers from overlapping). `regbitfieldspan_props` and
  `span_order` live in `span_props.hpp`, so that `group.hpp` doesn't include `span.hpp` (which
  includes `mmreg.hpp`, which includes `group.hpp`).
- Atomic storage (`atomic_storage.hpp`) has operations (`atomic_ops`) that only *locate* a field
  (`locate(props)`, `locate(props, index)`, concepts `LocatesField`, `LocatesItems`), and
  `atomic_field` (`atomic_field.hpp`) implements the named operations on that location, once, for fields,
  items and whole sets. Keep `atomic_ops` independent of `base::bitfield_ops`, without `get_*` / `set_*`
  accessors: an inherited accessor is silently non-atomic, and gives the fields operators. For the same
  reason `group_ops` constrains its accessors by those of the storage (`WritesItemsAt`, ...).
  Fields can't cross words, which `DefinableField` / `DefinableItems` check with the operations'
  `in_one_word()` (`WordOps`; `group_ops` checks every element). A whole set may cross them, so never
  name its `whole_type` for atomic storage: its whole operations are constrained by
  `LocatesField<TOps, whole_props_type>`. `locate(props, index)` can't check the word, as `group_ops`
  locates set items among all bit positions (stride 1).
  Use nothing of the `ATOMIC` word but the members documented at `atomic_storage` (called with explicit
  orders), the tests' replacements of it have nothing else. Derive the order of a
  load or a failed compare-exchange with `detail::load_order`. Compute on words in `wide_type`, as
  narrow words are promoted to `int`. Lost updates aren't data races: tests must compare values,
  ThreadSanitizer doesn't find them.
- Respect register and field access constraints, including volatile access and read-only or
  write-only semantics. Do not bypass them with raw casts or custom operations without a clear
  reason and tests.

Build with CMake and run the focused test suite with CTest, for example:

```sh
cmake -S . -B build/gcc -DCMAKE_CXX_COMPILER=g++
cmake --build build/gcc
ctest --test-dir build/gcc --output-on-failure
```

The QEMU tests (`test/qemu/`) cross-compile a Cortex-M4 firmware with `arm-none-eabi-gcc` and run
it on `qemu-system-arm -M mps2-an386`, checking the bus accesses of field writes (read skipped,
write-1-to-clear flags kept, bit-band) on real (emulated) registers. The expected accesses of each
case are in `test/qemu/check_trace.py`, keep them in sync with the cases in `test/qemu/main.cpp`
(details in `test/qemu/README.md`). `test/qemu/atomic.cpp` checks atomic storage shared with an interrupt
handler, also compiled for ARMv6-M with a replaced `ATOMIC`, which must stay the same as the one in
`docs/users-guide/atomic-storage.md`:

```sh
cmake -S . -B build/qemu --toolchain cmake/arm-none-eabi.cmake -DBITFILLED_QEMU_TESTS=ON
cmake --build build/qemu
ctest --test-dir build/qemu --output-on-failure
```

`test/package/` is a separate project that uses the library as an installed package
(`find_package`) and as a subdirectory, built and run by the `bitfilled-package-*-test` tests.

From WSL, `tools/wsl-msvc.sh` builds and tests with the MSVC toolchain of the Windows host
(Visual Studio 2022+ with the C++ workload, x64 or ARM64 host), in a build tree under
`%LOCALAPPDATA%\bitfilled` (`cmd.exe` can't use WSL paths as working directory).
Pass `--fresh` to reconfigure, `--build-type Debug` for a debug build, and ctest arguments after `--`.

The examples (`example/`, listed in the README's Examples table) are part of the same build
(`BITFILLED_EXAMPLES`): host examples run as tests that match their whole output
(`OUTPUT` lines in `example/CMakeLists.txt`, keep them in sync with the `printf`s), register
examples run on simulated registers in RAM unless `__arm__` is defined, and a cross build
(the QEMU build) compiles them all for Cortex-M4. Keep each example a self-contained single file
including only `<bitfilled.hpp>` and standard headers, so it runs on Compiler Explorer with the
single header. Examples are Apache-2.0 (`example/LICENSE`, `// SPDX-License-Identifier: Apache-2.0`
first line), not MPL-2.0 like the library. Mark examples using features MSVC lacks with `NO_MSVC`. Print fixed-width
integers through a cast (`uint32_t` is `unsigned long` on Arm).

The single header (`tools/single_header.py`, quom pinned in `tools/requirements-single-header.txt`)
is compiled by the tests when quom is installed (`bitfilled-single-header-check`, defined with
`cmake/single_header.cmake`, with only the single header on the include path, before each
`test/header_check/*.inc`), and published to
gh-pages by `.github/workflows/gh-pages.yml` from that same build.

The build helpers live in `cmake/` (on `CMAKE_MODULE_PATH`), `test/CMakeLists.txt` only calls them:
`header_check.cmake` (`add_header_check`, generic, for any header-only library target: each
header compiled on its own, with its `.inc` usage file), `single_header.cmake`,
`svd2mmregmap.cmake` (generator availability, build-time generation as used by the
`svd_regmap` example, and the golden output tests) and `coverage.cmake` (`target_coverage`,
`add_coverage_report`, generic). Keep the generic helpers free of bitfilled names and paths.

Test coverage (GCC or Clang, gcovr 8+, and `llvm-cov` with Clang) reports the library headers'
coverage by `bitfilled-test` and `bitfilled-index-check-test` in `build/coverage/coverage/`
(`index.html`, Cobertura `coverage.xml`):

```sh
cmake -S . -B build/coverage -DBITFILLED_COVERAGE=ON
cmake --build build/coverage --target bitfilled-coverage
```
