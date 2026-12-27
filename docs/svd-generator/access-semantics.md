# Access semantics

CMSIS-SVD describes register behavior with four groups of attributes: `access`,
`modifiedWriteValues`, `readAction` and `writeConstraint`. The generator maps each in one of three
ways:

- **Represented**: expressed in the C++ type, and checked at compile time.
- **Approximated**: reduced to the closest safe type-level rule.
- **Dropped**: documented in a comment of the generated header, as it depends on run-time state
  that the type system can't track.

| SVD attribute | Value | Meaning | Disposition | bitfilled |
|---|---|---|---|---|
| `access` | `read-only` | reads only | represented | `r` |
| | `write-only` | writes only | represented | `w` |
| | `read-write` | reads and writes | represented | `rw` |
| | `writeOnce` | reads undefined; only the first write after reset takes effect | represented, except the run-time "once" | `w1`: fields written on a copy, stored whole |
| | `read-writeOnce` | reads allowed; only the first write after reset takes effect | represented, except the run-time "once" | `rw1`: as `w1`, and readable |
| `modifiedWriteValues` | `oneToClear`, `oneToSet`, `oneToToggle` | writing 1 triggers the action, 0 has no effect | represented | field bits in the `ONE_TO` mask, `clear()` / `set()` / `toggle()` |
| | `zeroToClear`, `zeroToSet`, `zeroToToggle` | writing 0 triggers the action, 1 has no effect | represented | field bits in the `ZERO_TO` mask |
| | `clear`, `set` | any write clears / sets the field | dropped | every write triggers the action, whatever its value; comment |
| | `modify` (default) | the written value is stored | represented | default: bits preserved by read-modify-write |
| `readAction` | `clear`, `set`, `modify`, `modifyExternal` | reading has a side effect | approximated | no bit-band access; writes skip the read where possible; comment. Read such registers once, into a [snapshot](../users-guide/registers.md#snapshots) |
| `writeConstraint` | `writeAsRead` | only the last read value may be written | approximated | the field's write access is removed (`rw` to `r`) |
| | `useEnumeratedValues` | only enumerated values may be written | represented (with `--enums`) | the field's value type is the generated `enum class` |
| | `range` | the written value must be in `[min, max]` | dropped | comment |
| `protection` | `s`, `n`, `p` | secure / non-secure / privileged bus access | dropped | a bus attribute, not a register property; comment |

Reserved bits (described by no field) with a reset value of 0 are `ZERO_FILL` bits, written as 0
instead of being preserved, unless `--preserve-reserved` is given (see [options](options.md)).

The "once" behavior, read side effects and value ranges depend on run-time state or values. The
type system can't track them, so the generator keeps only their static part.

## Further reading

- [Write actions and write-once registers](../users-guide/write-actions.md): how the library writes
  registers with action bits.
- [Gap register](gap-register.md): every SVD concept with its status, and the known
  limits of the format, of real SVDs and of the translation.
