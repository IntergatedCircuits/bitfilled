# Glossary

**Access rights**
: What a register or field allows: read (`r`), write (`w`), both (`rw`), and write-once (`w1`,
  `rw1`). A field's rights are limited by its register's and its view's.

**Action field**
: A register field with a write action (`BF_MMREGBITS_ACT`), which provides `clear()`, `set()` or
  `toggle()`, writing the value that triggers the action.

**Atomic storage**
: A containing type of atomic integers, the words (`atomic_storage`), whose fields have named atomic
  operations (`load()`, `store()`, `fetch_add()`, ...) instead of operators.

**Bit-band**
: A feature of Arm Cortex-M3/M4 cores that maps each bit of a memory region to a word of an alias
  region, so a single bit is written in one bus transaction. Used by the `bitband<BASE>` policy.

**Bit field**
: A field of a contiguous bit range, declared with `BF_BITS` or `BF_MMREGBITS`.

**Bit field set**
: An array of adjacent fields of the same width, indexed at run time, declared with `BF_BITSET` or
  `BF_MMREGBITSET`.

**Builder**
: `bitfilled::builder<OWNER>`, a constant object of an owner type, whose fields make field values
  when called, and which constructs an owner or its storage value from them.

**Containing type**
: A library type that holds the storage of fields and defines their operations: `host_integer`,
  `packed_integer`, `bytes`, `mmreg`, `mmreg_array`, `atomic_storage`. Owners derive from one. Also called the
  storage type, or `superclass` in the code.

**Descriptor**
: The empty member that a field macro declares. It holds no value: its type describes the field
  (value type, bit range, access, operations), and it reads and writes the storage of its owner.

**Group**
: A class template of named fields (`BF_GROUP`), placed in a register as a view, or repeated as a
  group array.

**Group array**
: A group repeated at a constant bit distance, indexed at run time (`BF_MMREGGROUPS`).

**LSB0 / MSB0**
: Bit numbering conventions: bit 0 is the least / most significant bit. bitfilled uses LSB0 for
  integers, registers and little endian byte arrays, MSB0 for big endian byte arrays.

**Operations (`ops`)**
: The static functions that read and write the storage for the fields (`bf_ops`), provided by the
  containing type, and selected by a policy.

**Owner**
: The class that declares fields, derived from a containing type, and declared with `BF_OWNER`,
  `BF_COPY_SUPERCLASS` or `BF_TEMPLATE_OWNER`. Only the owner can copy its fields.

**Policy**
: A type that provides the operations of a containing type: `bitfilled::base` or
  `bitfilled::bitband<BASE>`; for registers, selected through `bf_mmr_ops`.

**Properties (`props`)**
: The location of a field (its bit range, or its item size, count and offset) that the descriptor
  passes to the operations.

**Register array**
: Several adjacent registers of the same type (`BF_MMREGARRAY`, `BF_REGARRAY`), holding spans, group
  arrays spanning the registers, and fields of single registers.

**Snapshot**
: A non-volatile copy of a register, taken with a single read, whose fields are then read in RAM. Also
  the plain owner that holds the fields of an atomic storage, taken with a single atomic load.

**Span**
: A bit field set over the registers of a register array, with a fixed number of items per register
  (`BF_MMREGBITSPAN`).

**Storage**
: The memory that holds the values of the fields: the integer, bytes or register of the containing
  type.

**View**
: A group placed in its register (`BF_MMREGVIEW`), one of possibly several overlapping layouts of the
  register, with its own access rights.

**Write action**
: A register bit's response to being written that isn't storing the value: clearing, setting or
  toggling the bit when 1 (`ONE_TO`) or 0 (`ZERO_TO`) is written (SVD `modifiedWriteValues`).

**Write-once**
: A register or field where only the first write after reset takes effect (`w1`, `rw1`); written
  whole, from a copy.

**`ZERO_FILL`**
: The bits of a register that a field write may write as 0 instead of preserving them (read-only
  bits, reserved bits with a reset value of 0), so that the write can skip reading the register.
