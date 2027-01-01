# Examples

The [`example/`](../example/) directory holds complete programs, one topic each, which CI builds with
GCC, Clang and MSVC, and for Cortex-M4.

- Those that run on a PC are tests, which check their whole output.
- The register examples use the register map at its address on an Arm target, and simulated
  registers in RAM elsewhere, so they run on a PC too.
- Each one includes only `<bitfilled.hpp>` and standard headers, so it runs on Compiler Explorer with
  the [single header](getting-started/installation.md#single-header).
- They're licensed under the [Apache License 2.0](../example/LICENSE) (unlike the library, which is
  MPL-2.0), so their code can be copied into projects freely.

| Example | Shows | Read with | MSVC |
|---|---|---|---|
| [hello_bitfilled](../example/hello_bitfilled.cpp) | `host_integer`, fields and field sets, compared with standard bit fields | [Fields](users-guide/fields.md) | yes |
| [packed_integer](../example/packed_integer.cpp) | an integer of fixed size and byte order, with its fields | [Containing types](users-guide/containing-types.md#packed-integers-with-fixed-endianness) | yes |
| [ipv4_header](../example/ipv4_header.cpp) | `bytes`: a protocol header with big endian fields spanning bytes, and overlapping bit field sets | [Containing types](users-guide/containing-types.md#byte-arrays-with-fixed-endianness) | yes |
| [runtime_bits](../example/runtime_bits.cpp) | `get_bits` / `set_bits` at run-time positions of byte spans | [Run-time bit ranges](users-guide/runtime-bits.md) | yes |
| [builder](../example/builder.cpp) | constructing owners from field values, in constant expressions | [Builder](users-guide/builder.md) | no |
| [atomic_storage](../example/atomic_storage.cpp) | fields shared with an interrupt handler: atomic operations, taking all events, snapshots | [Atomic storage](users-guide/atomic-storage.md) | no |
| [systick](../example/systick.cpp) | a register map with access rights | [Register maps](users-guide/registers.md) | no |
| [write_actions](../example/write_actions.cpp) | write-1-to-clear flags, `BF_MMREG_MODWRITE`, `clear()`, `ZERO_FILL` | [Write actions](users-guide/write-actions.md) | no |
| [write_once](../example/write_once.cpp) | write-once and write-only registers | [Write actions](users-guide/write-actions.md#write-once-registers) | no |
| [groups_and_views](../example/groups_and_views.cpp) | group arrays (CAN mailboxes) and views (timer modes) | [Groups and views](users-guide/groups-and-views.md) | no |
| [register_arrays](../example/register_arrays.cpp) | register arrays, bit field spans, a field of one register of the array | [Register arrays](users-guide/register-arrays.md) | no |
| [bitband](../example/bitband.cpp) | bit-band access (compiled only) | [Operations](users-guide/operations.md#bit-banding) | no |
| [svd_regmap](../example/svd_regmap.cpp) | a register map generated from an [SVD file](../example/svd/example_device.svd) at build time (compiled only, needs `cmsis-svd`) | [SVD generator](svd-generator/build-integration.md) | no |

The examples are built when bitfilled is the top-level project; set `BITFILLED_EXAMPLES` to change
that. To build and run them:

```sh
cmake -S . -B build/gcc
cmake --build build/gcc
ctest --test-dir build/gcc -R example --output-on-failure
```

## Projects using bitfilled

- [bluepill-can-bl](https://github.com/benedekkupper/bluepill-can-bl): a CAN bootloader, which uses
  bitfilled to cut down on code size; see its
  [bit-band analysis](https://github.com/benedekkupper/bluepill-can-bl/blob/main/docs/bitband-analysis.md).
