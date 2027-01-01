# bitfilled documentation

bitfilled is a header-only C++20 library for bit fields over host integers, fixed-endian packed
integers, byte arrays and memory-mapped registers. Fields are declared at absolute bit positions,
read and written like members, and compile to the same code as standard bit fields or hand-written
masks.

- **Portable**: the layout is the same with every compiler and on every target, unlike standard
  bit fields, whose allocation order and packing are implementation-defined.
- **Zero overhead**: a field is an empty member. Access to it compiles to the same instructions as
  a standard bit field or a mask-and-shift.
- **Flexible**: fields over any storage the library provides, arrays of fields indexed at run time,
  access rights and write actions of hardware registers, and replaceable bit operations
  (e.g. bit-banding).

## Getting started

| Page | Read it to |
|---|---|
| [Quick start](getting-started/quick-start.md) | add bitfilled to a CMake project and define your first fields |
| [Look and feel](getting-started/look-and-feel.md) | compare bitfilled with standard bit fields, mask macros and byte shifting |
| [Safety features](getting-started/safety.md) | see which mistakes are compile errors |
| [Avoiding register bugs](getting-started/register-bugs.md) | see which driver bugs register types prevent, with real fixes as examples |
| [Installation](getting-started/installation.md) | use bitfilled from CMake, the single header, Zephyr or MCUXpresso |
| [Compiler support](getting-started/compiler-support.md) | know what works on GCC, Clang and MSVC |
| [FAQ](getting-started/faq.md) | find out why a line doesn't compile |

## User's guide

| Page | Covers |
|---|---|
| [Containing types](users-guide/containing-types.md) | `host_integer`, `packed_integer`, `bytes`, `mmreg`: the storage of the fields |
| [Bit fields and bit field sets](users-guide/fields.md) | `BF_BITS`, `BF_BITSET`, value types, positions, overlap |
| [Owners and copying](users-guide/owners.md) | `BF_OWNER`, `BF_COPY_SUPERCLASS`, `BF_TEMPLATE_OWNER`, layout checks |
| [Constructing from field values](users-guide/builder.md) | `bitfilled::builder`, constant owners and register values |
| [Register maps](users-guide/registers.md) | `mmreg`, access rights, peripherals, gaps, snapshots |
| [Write actions and write-once registers](users-guide/write-actions.md) | write-1-to-clear flags, `ZERO_FILL`, `w1` / `rw1` |
| [Groups and views](users-guide/groups-and-views.md) | several layouts of one register, fields repeated per channel |
| [Register arrays and spans](users-guide/register-arrays.md) | field arrays that continue in the next register |
| [Atomic storage](users-guide/atomic-storage.md) | `atomic_storage`: fields shared between threads and interrupt handlers |
| [Bit field operations](users-guide/operations.md) | `bf_ops`, `bf_mmr_ops`, bit-banding, custom operations |
| [Run-time bit ranges](users-guide/runtime-bits.md) | `get_bits` / `set_bits` on byte spans |
| [Standard bit field traits](users-guide/bitfield-traits.md) | `bitfield_traits.hpp`: how your compiler lays out standard bit fields |
| [Theory of operation](users-guide/theory-of-operation.md) | how an empty member reads and writes its owner's storage |

## SVD generator

| Page | Covers |
|---|---|
| [Overview](svd-generator/index.md) | generating register maps from CMSIS-SVD files, what the output looks like |
| [Options](svd-generator/options.md) | the command line options |
| [Access semantics](svd-generator/access-semantics.md) | how SVD `access`, `modifiedWriteValues`, `readAction` and `writeConstraint` map to bitfilled |
| [Build integration](svd-generator/build-integration.md) | generating a register map at build time with CMake |
| [Gap register](svd-generator/gap-register.md) | every SVD concept with its status in bitfilled and the generator, and the known gaps |

## Reference

| Page | Covers |
|---|---|
| [Examples](examples.md) | the complete programs of `example/`, and projects using bitfilled |
| [Macros](reference/macros.md) | every `BF_*` macro on one page |
| [Headers](reference/headers.md) | what each header provides |
| [Concepts](reference/concepts.md) | the concepts of `bitfilled/concepts.hpp` |
| [Configuration](reference/configuration.md) | `BITFILLED_ASSERT` and the CMake options |
| [Glossary](reference/glossary.md) | descriptor, owner, storage, operations, view, ... |

## Project

| Page | Covers |
|---|---|
| [Contributing](contributing.md) | building, the test suites, the single header, the rules of the code base |
