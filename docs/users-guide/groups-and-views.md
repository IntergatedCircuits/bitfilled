# Groups and views

A **bit field group** is a named set of fields. A group is used in two ways:

- **Views**: several groups over the same register, whose bits may overlap. They describe alternate
  layouts of one register, e.g. a timer's capture/compare mode register in output and input mode.
- **Group arrays**: a group repeated at a constant bit distance, indexed at run time, e.g. the
  status bits of each CAN transmit mailbox.

Not available on MSVC.

## Declaring a group

A group is a class template of its bit field operations, named `bf_ops`, starting with `BF_GROUP`.
Its field positions are absolute bit positions in the register (for group arrays, those of
element 0):

```cpp
template <typename bf_ops>
struct tx_mailbox_status
{
    BF_GROUP(tx_mailbox_status);
    BF_MMREGBITS_ACT(bool, rw, clear, 0, 0) RQCP; // request completed, write 1 to clear
    BF_MMREGBITS(bool, r, 1) TXOK;
    BF_MMREGBITS(bool, rw, 7) ABRQ;               // abort request
};
```

Like a field, a group can only be copied by its parent, so it can't be detached from it. Assigning
one group from another copies the values of its fields.

## Group arrays

`BF_MMREGGROUPS(GROUP, ACCESS, COUNT, STRIDE)` repeats a group `COUNT` times, `STRIDE` bits apart:

```cpp
struct tsr : BF_MMREG_MODWRITE(std::uint32_t, rw, 0x0001'0101, 0)
{
    BF_COPY_SUPERCLASS(tsr)
    BF_MMREGGROUPS(tx_mailbox_status, rw, 3, 8) MB; // 3 mailboxes, 8 bits apart
} TSR;

CAN1.TSR.MB[i].ABRQ = true; // run-time index
if (CAN1.TSR.MB[i].TXOK) { CAN1.TSR.MB[i].RQCP.clear(); }
```

- Indexing returns a proxy, which the compiler removes: with a constant index, the access is the same
  as a plain field's. The index is checked with `BITFILLED_ASSERT`.
- The proxy can't be copied, but an element can be named for several accesses:
  `auto mb = CAN1.TSR.MB[i];`.
- Assign the fields of another element from a named element, or convert them to their value
  (`MB[0].ABRQ = static_cast<bool>(MB[1].ABRQ);`), as the fields of a temporary element can't be
  assigned from.
- The write-action masks belong to the register: here `0x0001'0101` holds `RQCP` of all three
  mailboxes.

A group array may also span the registers of a [register array](register-arrays.md#group-arrays-across-registers).

## Views

`BF_MMREGVIEW(GROUP, ACCESS)` places a group in its register, with its own access rights. The views
of a register may overlap:

```cpp
template <typename bf_ops>
struct ccmr1_output
{
    BF_GROUP(ccmr1_output);
    BF_MMREGBITS(std::uint8_t, rw, 0, 1) CC1S;
    BF_MMREGBITS(bool, rw, 3) OC1PE;
    BF_MMREGBITS(std::uint8_t, rw, 4, 6) OC1M;
};
template <typename bf_ops>
struct ccmr1_input
{
    BF_GROUP(ccmr1_input);
    BF_MMREGBITS(std::uint8_t, rw, 0, 1) CC1S;
    BF_MMREGBITS(std::uint8_t, rw, 2, 3) IC1PSC;
    BF_MMREGBITS(std::uint8_t, rw, 4, 7) IC1F;
};

struct ccmr1 : BF_MMREG(std::uint32_t, rw)
{
    BF_COPY_SUPERCLASS(ccmr1)
    BF_MMREGVIEW(ccmr1_output, rw) Output;
    BF_MMREGVIEW(ccmr1_input, rw) Input;
} CCMR1;

TIM2.CCMR1.Input.IC1F = 3;
```

- A view's access limits the access of its fields, as a register's does.
- The write-action masks belong to the register, so they're shared by its views.
- The [builder](builder.md) initializes the fields of a view through the view: `b.Input.IC1F(3)`.

Views replace unions of register types for alternate layouts: there's one register, one address and
one set of write-action masks, and the layout is chosen at each access.

## Groups in other owners

Groups work in owners other than registers too, with `BF_VIEW(GROUP)` and
`BF_GROUPS(GROUP, COUNT, STRIDE)`, which have read-write access. The fields of the group use the
macros of the owner, e.g. `BF_BITS` in a `host_integer`. In [atomic storage](atomic-storage.md), they
have its named operations (`shared.channel[i].enable.store(true)`), and a group array may span the
words, as long as no field crosses them in any element.

See [`example/groups_and_views.cpp`](../../example/groups_and_views.cpp).
