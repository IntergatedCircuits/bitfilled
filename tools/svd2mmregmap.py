#!/usr/bin/env python3
"""Generate bitfilled memory-mapped register map definitions from CMSIS-SVD files.

The SVD access semantics (access, modifiedWriteValues, readAction, writeConstraint, protection)
are mapped as described in docs/svd-generator/gap-register.md: what the C++ type can express is
represented, the rest is approximated or documented in a generated comment.
"""
import argparse
import contextlib
import dataclasses
import logging
import os
import pathlib
import re
import sys

from cmsis_svd import SVDParser
from cmsis_svd import parser as svd_parser
from cmsis_svd.model import (
    SVDAccessType,
    SVDCPUNameType,
    SVDEnumeratedValue,
    SVDEnumUsageType,
    SVDModifiedWriteValuesType as MWV,
    SVDReadActionType,
    SVDRegisterArray,
    SVDRegisterCluster,
    SVDRegisterClusterArray,
    SVDWriteConstraint,
    SVDWriteConstraintRange,
)

log = logging.getLogger("svd2mmregmap")


def _parse_write_constraint(node):
    # cmsis-svd 0.6 parses the range limits as booleans
    range_node = node.find("./range")
    return SVDWriteConstraint(
        write_as_read=svd_parser._get_bool(node, "writeAsRead"),
        use_enumerated_values=svd_parser._get_bool(node, "useEnumeratedValues"),
        range=SVDWriteConstraintRange(
            minimum=svd_parser._get_int(range_node, "minimum"),
            maximum=svd_parser._get_int(range_node, "maximum"),
        ) if range_node is not None else None,
    )


def _parse_enumerated_value(node):
    # cmsis-svd 0.6 replaces the don't care bits of values like #1xx with 0,
    # which would make the enumerator match a single value only: drop the value instead
    value_text = svd_parser._get_text(node, "value")
    dont_care = value_text is not None and "x" in value_text.strip().lower().removeprefix("0x")
    return SVDEnumeratedValue(
        name=svd_parser._get_text(node, "name"),
        description=svd_parser._get_text(node, "description"),
        value=None if dont_care else svd_parser._get_int(node, "value"),
        is_default=svd_parser._get_bool(node, "isDefault"),
    )


def _derived_from_field(self):
    # cmsis-svd 0.6 indexes past the end of PERIPHERAL.REGISTER.FIELD paths (IndexError),
    # fixed by https://github.com/cmsis-svd/cmsis-svd/pull/201: remove when released
    for dst in self._root.findall(".//field[@derivedFrom]"):
        path = dst.attrib["derivedFrom"].split(".")
        if len(path) == 1:
            src = dst.find(f'../field[name="{path[0]}"]')
        elif len(path) == 3:
            src = self._root.find(f'.//peripheral[name="{path[0]}"]'
                                  f'//register[name="{path[1]}"]//field[name="{path[2]}"]')
        else:
            src = None
        if src is not None and dst.find("./name") is not None and \
                dst.find("./description") is not None:
            self._derive_tag(src, dst)


SVDParser._parse_write_constraint = staticmethod(_parse_write_constraint)
SVDParser._parse_enumerated_value = staticmethod(_parse_enumerated_value)
svd_parser.SVDXmlPreprocessing._derived_from_field = _derived_from_field

# Cortex-M cores with the optional bit-band feature (implementing it is up to the vendor,
# which the SVD doesn't tell, so bit-band is opt-in)
BITBAND_CPUS = {SVDCPUNameType.CM3, SVDCPUNameType.CM4, SVDCPUNameType.SC300}
# the peripheral bit-band region: 1 MB starting at the base address of bitfilled::bitband
BITBAND_PERIPH_BASE = 0x4000_0000
BITBAND_REGION_SIZE = 0x10_0000

ONE_TO_ACTIONS = {MWV.ONE_TO_CLEAR, MWV.ONE_TO_SET, MWV.ONE_TO_TOGGLE}
ZERO_TO_ACTIONS = {MWV.ZERO_TO_CLEAR, MWV.ZERO_TO_SET, MWV.ZERO_TO_TOGGLE}
# the member function of fields with a write action
WRITE_ACTIONS = {
    MWV.ONE_TO_CLEAR: "clear", MWV.ZERO_TO_CLEAR: "clear",
    MWV.ONE_TO_SET: "set", MWV.ZERO_TO_SET: "set",
    MWV.ONE_TO_TOGGLE: "toggle", MWV.ZERO_TO_TOGGLE: "toggle",
}

ACCESS_SPECIFIERS = {
    SVDAccessType.READ_ONLY: "r",
    SVDAccessType.WRITE_ONLY: "w",
    SVDAccessType.READ_WRITE: "rw",
    SVDAccessType.WRITE_ONCE: "w1",
    SVDAccessType.READ_WRITE_ONCE: "rw1",
}
ONCE_ACCESS = {SVDAccessType.WRITE_ONCE, SVDAccessType.READ_WRITE_ONCE}
READABLE_ACCESS = {SVDAccessType.READ_ONLY, SVDAccessType.READ_WRITE,
                   SVDAccessType.READ_WRITE_ONCE}

CPP_KEYWORDS = set("""
alignas alignof and and_eq asm auto bitand bitor bool break case catch char char8_t char16_t
char32_t class compl concept const consteval constexpr constinit const_cast continue co_await
co_return co_yield decltype default delete do double dynamic_cast else enum explicit export extern
false float for friend goto if inline int long mutable namespace new noexcept not not_eq nullptr
operator or or_eq private protected public register reinterpret_cast requires return short signed
sizeof static static_assert static_cast struct switch template this thread_local throw true try
typedef typeid typename union unsigned using virtual void volatile wchar_t while xor xor_eq
""".split()) | {
    # macros of common host and toolchain headers
    "BIG_ENDIAN", "LITTLE_ENDIAN", "PDP_ENDIAN", "BYTE_ORDER", "EOF", "NULL", "errno", "assert",
    "linux", "unix", "i386", "stdin", "stdout", "stderr", "major", "minor", "makedev",
}

# names a register inherits from mmreg, or declares with BF_COPY_SUPERCLASS
REGISTER_MEMBER_NAMES = {
    "superclass", "bf_ops", "value_type", "size", "access", "one_to_mask", "zero_to_mask",
    "zero_fill_mask", "raw",
    "base_type", "bf_owner_size_check_",
}


def identifier(name):
    """Turn an SVD name into a valid C++ identifier."""
    name = re.sub(r"\W", "_", name)
    if name[0].isdigit():
        name = "_" + name
    if name in CPP_KEYWORDS:
        name += "_"
    return name


def type_name(name):
    """Peripheral and register types are the lowercase names (POSIX reserves the _t suffix)."""
    return identifier(name.lower())


REGISTER_SIZES = (8, 16, 32, 64)
# enum types are named after their field: the suffix keeps them apart from the register types
ENUM_SUFFIX = "_enum"


def register_int_type(bit_size):
    if bit_size not in REGISTER_SIZES:
        raise ValueError(f"unsupported register size: {bit_size} bits")
    return f"std::uint{bit_size}_t"


def field_value_type(bit_width):
    if bit_width == 1:
        return "bool"
    return enum_underlying_type(bit_width)


def enum_underlying_type(bit_width):
    for size in (8, 16, 32, 64):
        if bit_width <= size:
            return f"std::uint{size}_t"
    raise ValueError(f"unsupported field width: {bit_width} bits")


def hex_literal(value, bit_size):
    digits = f"{value:0{bit_size // 4}X}"
    # digit separators every 4 digits, from the right
    groups = [digits[max(i - 4, 0):i] for i in range(len(digits), 0, -4)][::-1]
    return "0x" + "'".join(groups)


def value_literal(value):
    return str(value) if value < 10 else f"0x{value:X}"


def bit_mask(lsb, width):
    return ((1 << width) - 1) << lsb


def round_up(value, align):
    return -(-value // align) * align


def indent(lines, level=1):
    return [("    " * level + line) if line else line for line in lines]


def comment(texts):
    return " // " + "; ".join(texts) if texts else ""


# ---------------------------------------------------------------------------------------------
# enumerated values
# ---------------------------------------------------------------------------------------------

@dataclasses.dataclass(frozen=True)
class Enumerator:
    name: str
    value: int
    usage: str | None  # "read" / "write" for an enumerator of a single-usage set


@dataclasses.dataclass
class EnumInfo:
    """The enumerated values of a field, as generated."""
    key: tuple | None = None  # (underlying type, enumerators) when the field gets an enum
    comments: list = dataclasses.field(default_factory=list)  # lines before the field
    inferred_mwv: MWV | None = None  # the write action inferred from the write value set
    # a single enumerator (name, value): a constant of a multi-bit field, a comment of a bit
    single: tuple | None = None
    # the indexes of the set items with the single enumerator, None if all items have it
    single_items: tuple | None = None

    @property
    def enumerators(self):
        return self.key[1] if self.key else ()


NUMBER_ONLY_RE = re.compile(r"(b_)?(0x[0-9a-f]+|[0-9]+)|value\d+|#?[0-9x]+", re.IGNORECASE)
VALUE_PREFIX_RE = re.compile(r"(0x[0-9a-f]+|\d+)_(.+)", re.IGNORECASE)
WORD_RE = re.compile(r"[A-Z]+(?![a-z])|[A-Z]?[a-z]+|\d+")
BOOLEAN_PAIRS = {("disabled", "enabled"), ("disable", "enable"), ("dis", "en"), ("off", "on"),
                 ("false", "true"), ("no", "yes")}
NEGATIONS = ("not", "no", "un", "in")
INFERRED_ACTIONS = {"clear", "set", "toggle"}


def strip_field_prefix(name, field_name):
    if field_name and name.upper().startswith(field_name.upper() + "_"):
        return name[len(field_name) + 1:]
    return name


def enumerator_name(name, field_name, value):
    """Strip the field name prefix, a value prefix after it, and trailing underscores."""
    stripped = strip_field_prefix(name, field_name)
    if stripped != name and (m := VALUE_PREFIX_RE.fullmatch(stripped)) and \
            int(m.group(1), 0) == value:
        stripped = m.group(2)
    stripped = stripped.rstrip("_")
    return identifier(stripped or name)


def is_number_only(names, field_name):
    return all(NUMBER_ONLY_RE.fullmatch(strip_field_prefix(n, field_name)) for n in names)


def last_word(name):
    words = WORD_RE.findall(name)
    return words[-1].lower() if words else name.lower()


def is_boolean_pair(false_name, true_name):
    """Whether the names of the values 0 and 1 mean false and true."""
    if (last_word(false_name), last_word(true_name)) in BOOLEAN_PAIRS:
        return True
    compact_false = re.sub(r"[^a-z0-9]", "", false_name.lower())
    compact_true = re.sub(r"[^a-z0-9]", "", true_name.lower())
    return any(compact_false == negation + compact_true for negation in NEGATIONS)


def field_enum(svd_field, width, mwv, readable, options, log_fn, context):
    """Process the enumerated values of a field: infer its write action, and create its enum,
    or for a single enumerator, a constant (multi-bit field) or a comment (single bit)."""
    field_name = svd_field.name
    info = EnumInfo()
    sets = svd_field.enumerated_values or []
    if not sets:
        return info
    read_sets = [s for s in sets if s.usage == SVDEnumUsageType.READ]
    write_sets = [s for s in sets if s.usage == SVDEnumUsageType.WRITE]
    common_sets = [s for s in sets if s not in read_sets and s not in write_sets]

    # the value of a write action: the single value of the write set, or of a write-only field
    # (a single value of a readable field may be a setting, e.g. a bit named Set)
    action_sets = None
    if len(write_sets) == 1 and len(write_sets[0].enumerated_values) == 1:
        action_sets = write_sets
    elif not readable and not read_sets and not write_sets and \
            sum(len(s.enumerated_values) for s in common_sets) == 1:
        action_sets = common_sets
    if options.infer_write_actions and mwv is None and action_sets:
        ev = action_sets[0].enumerated_values[0]
        word = strip_field_prefix(ev.name or "", field_name).lower()
        all_ones = (1 << width) - 1
        if ev.value in (all_ones, 0) and word in INFERRED_ACTIONS:
            info.inferred_mwv = MWV(("oneTo" if ev.value == all_ones else "zeroTo") +
                                    word.capitalize())
            # the action function replaces the enumerator
            if action_sets is write_sets:
                write_sets = []
            else:
                common_sets = []
    if not options.enums:
        return info

    entries = []  # (SVD name, value, description, usage)
    for svd_set, usage in ([(s, None) for s in common_sets] + [(s, "read") for s in read_sets] +
                           [(s, "write") for s in write_sets]):
        for ev in svd_set.enumerated_values:
            if ev.name is None:
                continue
            if ev.value is None:
                kind = "other values" if ev.is_default else "don't care value"
                info.comments.append(f"{ev.name}: {kind}" +
                                     (f", {ev.description}" if ev.description else ""))
                continue
            if ev.value >> width:
                log_fn(logging.WARNING, "%s: enumerated value %s = %#x doesn't fit the field, "
                       "skipped", context, ev.name, ev.value)
                continue
            entries.append((ev.name, ev.value, ev.description, usage))
    if not entries:
        return info

    if is_number_only([e[0] for e in entries], field_name):
        # the enum would add nothing over the integer: keep the descriptions only
        info.comments = [f"{value_literal(v)}: {' '.join((d or n).split())}"
                         for n, v, d, _ in entries] + info.comments
        return info

    names = [enumerator_name(n, field_name, v) for n, v, _, _ in entries]
    if len(set(names)) < len(set(e[0] for e in entries)):
        # stripping made names ambiguous
        names = [identifier(n) for n, _, _, _ in entries]

    if width == 1 and len(entries) == 2 and {e[1] for e in entries} == {0, 1}:
        by_value = {v: n for n, (_, v, _, _) in zip(names, entries)}
        if is_boolean_pair(by_value[0], by_value[1]):
            return info

    # merge the read and write sets
    enumerators = []
    for name, (_, value, _, usage) in zip(names, entries):
        same_name = [e for e in enumerators if e.name == name]
        if any(e.value == value for e in same_name):
            # in both sets: once, without usage
            enumerators = [dataclasses.replace(e, usage=None)
                           if e.name == name and e.value == value and e.usage != usage else e
                           for e in enumerators]
            continue
        if same_name:
            other = same_name[0]
            if usage is None or other.usage is None or usage == other.usage:
                log_fn(logging.INFO, "%s: enumerator %s = %d duplicates %s = %d, skipped",
                       context, name, value, other.name, other.value)
                continue
            # the same name with different values in the read and write sets
            enumerators = [dataclasses.replace(e, name=f"{e.name}_{e.usage[0].upper()}")
                           if e is other else e for e in enumerators]
            name = f"{name}_{usage[0].upper()}"
        enumerators.append(Enumerator(name, value, usage))
    if len(enumerators) == 1:
        # an enum would only allow writing this value
        info.single = (enumerators[0].name, enumerators[0].value)
        return info
    info.key = (enum_underlying_type(width), tuple(enumerators))
    return info


def enum_definition(name, key):
    underlying, enumerators = key
    lines = [f"enum class {name} : {underlying} {{"]
    for e in enumerators:
        lines.append(f"    {e.name} = {value_literal(e.value)}," +
                     (f" // {e.usage}" if e.usage else ""))
    lines.append("};")
    return lines


# ---------------------------------------------------------------------------------------------
# fields
# ---------------------------------------------------------------------------------------------

@dataclasses.dataclass
class Field:
    """A bit field (or bit field set) with resolved access semantics."""
    name: str
    lsb: int
    width: int  # width of one item
    count: int  # number of items, 1 for a single bit field
    access: SVDAccessType
    mwv: MWV | None
    read_action: SVDReadActionType | None
    write_constraint: object | None
    comments: list = dataclasses.field(default_factory=list)
    enum: EnumInfo = dataclasses.field(default_factory=EnumInfo)
    mwv_inferred: bool = False
    enum_type: str | None = None  # the name of the field's enum type, assigned per peripheral

    @property
    def mask(self):
        return bit_mask(self.lsb, self.width * self.count)

    @property
    def msb(self):
        return self.lsb + self.width * self.count - 1

    @property
    def writeable(self):
        return self.access != SVDAccessType.READ_ONLY

    def properties(self):
        """The properties that must match for fields to be grouped into a bit field set."""
        return (self.width, self.access, self.mwv, self.read_action,
                _write_constraint_key(self.write_constraint))


def _write_constraint_key(wc):
    if wc is None:
        return None
    rng = (wc.range.minimum, wc.range.maximum) if wc.range else None
    return (wc.write_as_read, wc.use_enumerated_values, rng)


# ---------------------------------------------------------------------------------------------
# bit field set detection
# ---------------------------------------------------------------------------------------------

NUMBER_RE = re.compile(r"\d+")


def _set_name(prefix, suffix):
    if not suffix:
        return prefix.rstrip("_")
    if not prefix:
        return suffix.lstrip("_")
    if prefix.endswith("_") and suffix.startswith("_"):
        return prefix + suffix[1:]
    return prefix + suffix


def index_runs(items, name_of, follows):
    """Find runs of items named X<n>, X<n+1>, ... (the number may be anywhere in the name),
    starting at the lowest index n of each name pattern.
    follows(run, item) tells whether the item can be the next element of the run.
    Returns (name, start index, items) tuples of at least 2 items, the longest runs first."""
    candidates = {}
    for item in items:
        name = name_of(item)
        for m in NUMBER_RE.finditer(name):
            pattern = (name[:m.start()], name[m.end():])
            candidates.setdefault(pattern, {}).setdefault(int(m.group()), item)
    runs = []
    for (prefix, suffix), by_index in candidates.items():
        start = min(by_index)
        run = [by_index[start]]
        while (item := by_index.get(start + len(run))) is not None and follows(run, item):
            run.append(item)
        name = _set_name(prefix, suffix)
        if len(run) >= 2 and name:
            runs.append((identifier(name), start, run))
    runs.sort(key=lambda r: -len(r[2]))
    return runs


def select_runs(runs, names, report=None):
    """Select the runs starting at index 0, so that the indexes match the SVD names, without
    sharing items with a longer run, or taking an other item's name. The other runs are passed
    to report(name, start, run), as candidates for manual merging."""
    used = set()
    selected = []
    for name, start, run in runs:
        if start != 0 or any(id(x) in used for x in run):
            continue
        if name in names and name not in {x.name for x in run}:
            log.debug("array %s not created, its name is taken", name)
            continue
        used.update(id(x) for x in run)
        names.add(name)
        selected.append((name, run))
    for name, start, run in runs:
        if start != 0 and not any(id(x) in used for x in run):
            used.update(id(x) for x in run)
            if report:
                report(name, start, run)
    return selected


def _set_item_follows(run, f):
    first = run[0]
    # TODO: with --infer-write-actions, an action inferred for some items only (e.g. a write-only
    # CGIF0 with a single Clear, CGIF1..3 without enumerators) makes the properties differ, so the
    # items stay separate fields. Decide whether to apply such an action to the whole set.
    if f.properties() != first.properties() or f.lsb != first.lsb + len(run) * first.width:
        return False
    # a set has one value type: items with different enums aren't merged
    keys = {x.enum.key for x in run + [f]} - {None}
    # nor items with different single enumerators (an item without one doesn't conflict)
    singles = {x.enum.single for x in run + [f]} - {None}
    return len(keys) <= 1 and len(singles) <= 1


def group_bitfieldsets(fields, report=None):
    """Merge sequences of fields named X0, X1, ... X(N-1) (the number may be anywhere in the name)
    into a bit field set X, when they are adjacent, in index order, and share all properties."""
    runs = index_runs(fields, lambda f: f.name, _set_item_follows)
    result = {}
    used = set()
    for name, run in select_runs(runs, {f.name for f in fields}, report):
        enum = run[0].enum
        keys = [f.enum.key for f in run]
        if any(keys) and not all(keys):
            # only some items have an enum: the set keeps the integer type
            described = next(f for f in run if f.enum.key)
            values = ", ".join(f"{e.name} = {value_literal(e.value)}"
                               for e in described.enum.enumerators)
            enum = EnumInfo(comments=[f"enum of some items dropped: {values}"])
        else:
            enum = run[0].enum
        singles = [f.enum.single for f in run]
        if any(singles) and not all(singles):
            # only some items have a single enumerator: a comment naming them, no constant
            enum = dataclasses.replace(
                enum, single=next(x for x in singles if x),
                single_items=tuple(i for i, x in enumerate(singles) if x))
        result[id(run[0])] = dataclasses.replace(run[0], name=name, count=len(run),
                                                 comments=list(run[0].comments), enum=enum)
        used.update(id(f) for f in run)

    out = []
    for f in fields:
        if id(f) in result:
            out.append(result[id(f)])
        elif id(f) not in used:
            out.append(f)
    return out


# ---------------------------------------------------------------------------------------------
# bit field spans across registers
# ---------------------------------------------------------------------------------------------

def field_key(f):
    """The definition of a field, which must match for it to be a field of every register."""
    return (f.name, f.lsb, f.width, f.count, f.properties(), f.enum.key, f.enum.single)


@dataclasses.dataclass
class RegisterRun:
    """A run of fields named X<n>, X<n+1>, ... of one register, at a uniform stride."""
    reg: Register
    first: int  # the index of the first item
    items: list
    stride: int | None  # None for a single item


def register_runs(reg_name, fields):
    """The runs of numbered fields of a register, by (prefix, suffix) of their names: of
    contiguous indexes, ascending bits at a uniform stride, and the same properties. The register's
    name in a field name is replaced by '@', so that AFRL0..7 of AFRL continue as AFRH8..15 of
    AFRH."""
    by_key = {}
    for f in fields:
        name = f.name
        if f.count != 1:
            continue
        if reg_name and name.startswith(reg_name):
            name = "@" + name[len(reg_name):]
        for m in NUMBER_RE.finditer(name):
            by_key.setdefault((name[:m.start()], name[m.end():]), {}).setdefault(
                int(m.group()), f)
    runs = {}
    for key, by_index in by_key.items():
        indexes = sorted(by_index)
        if indexes != list(range(indexes[0], indexes[0] + len(indexes))):
            continue
        items = [by_index[i] for i in indexes]
        first = items[0]
        if any(f.properties() != first.properties() or f.enum.key != first.enum.key or
               f.enum.single != first.enum.single for f in items):
            continue
        strides = {b.lsb - a.lsb for a, b in zip(items, items[1:])}
        if len(strides) > 1 or (strides and min(strides) < first.width):
            continue
        runs[key] = (indexes[0], items, strides.pop() if strides else None)
    return runs


def run_chains(regs, runs_of):
    """The chains of runs with the same key in consecutive, adjacent registers of the same size,
    whose indexes continue from one register to the next (in ascending or descending address
    order). Returns (key, [RegisterRun]) of at least 2 registers, the longest first."""
    by_key = {}
    for reg in regs:
        for key, (first, items, stride) in runs_of[id(reg)].items():
            by_key.setdefault(key, []).append(RegisterRun(reg, first, items, stride))
    chains = []
    for key, parts in by_key.items():
        parts.sort(key=lambda r: r.first)
        chain = [parts[0]]
        for part in parts[1:]:
            prev = chain[-1]
            step = part.reg.offset - prev.reg.offset
            if part.first == prev.first + len(prev.items) and part.reg.size == prev.reg.size and \
                    abs(step) == prev.reg.size // 8 and \
                    (len(chain) < 2 or step == prev.reg.offset - chain[-2].reg.offset):
                chain.append(part)
            else:
                chains.append((key, chain))
                chain = [part]
        chains.append((key, chain))
    chains = [(key, chain) for key, chain in chains if len(chain) >= 2]
    chains.sort(key=lambda c: -sum(len(r.items) for r in c[1]))
    return chains


@dataclasses.dataclass
class Span:
    field: Field  # the span, with the location of its first register's items
    reg_items: int
    stride: int
    reverse: bool


@dataclasses.dataclass
class SpanArray:
    """Registers merged into a register array, with bit field spans across them."""
    regs: list  # the registers, in address order
    access: SVDAccessType
    masks: tuple  # ONE_TO, ZERO_TO, ZERO_FILL of every register
    comments: list
    spans: list  # Span
    common: list  # the fields that every register has, on the element register type
    at: list  # (register index, field) of the fields of one register


# ---------------------------------------------------------------------------------------------
# register layout units
# ---------------------------------------------------------------------------------------------

@dataclasses.dataclass
class Register:
    name: str
    offset: int  # relative to the enclosing scope (peripheral or cluster)
    size: int  # in bits
    svd: object
    count: int = 1  # number of array elements
    definition: str | None = None  # the generated type definition, None if skipped
    skip_comment: str | None = None
    prelude: list = dataclasses.field(default_factory=list)  # definitions needed before it
    # a register array of bit field spans (see merge_spans): the registers of each element
    registers: int = 1
    span_array: "SpanArray | None" = None

    @property
    def extent(self):
        return self.size // 8 * self.registers * self.count

    @property
    def align(self):
        return self.size // 8

    @property
    def alternate(self):
        return bool(self.svd.alternate_register or self.svd.alternate_group)

    @property
    def alternate_group(self):
        return self.svd.alternate_group


@dataclasses.dataclass
class Cluster:
    """A cluster that overlaps other units: generated as a struct type."""
    name: str
    offset: int
    units: list
    svd: object
    count: int = 1  # number of array elements
    stride: int = 0  # distance of the array elements, in bytes
    definition: str | None = None
    skip_comment: str | None = None
    size: int = 0  # padded size of the generated struct, in bytes
    align: int = 1

    @property
    def element_extent(self):
        return max((u.offset + u.extent for u in self.units), default=0)

    @property
    def extent(self):
        return self.element_extent + self.stride * (self.count - 1)

    @property
    def alternate(self):
        return bool(self.svd.alternate_cluster)

    @property
    def alternate_group(self):
        return None


def svd_scope(svd_items, reg_origin, name_prefix, affixes=("", "")):
    """Units of a scope. The parser relocates the direct registers of a cluster to the cluster's
    parent scope (and prefixes their names with the cluster name), but not its sub-clusters.
    It also adds the peripheral's prependToName / appendToName (affixes) to every register."""
    prepend, append = affixes
    units = []
    for item in svd_items or []:
        if isinstance(item, (SVDRegisterCluster, SVDRegisterClusterArray)):
            clusters = item.clusters if isinstance(item, SVDRegisterClusterArray) else [item]
            first = svd_cluster(clusters[0], affixes)
            array = cluster_array(item)
            if array is not None and \
                    array[2] == round_up(first.element_extent, max_align(first.units)):
                # the elements are contiguous in a C array of the struct
                first.name, first.count, first.stride = array
                units.append(first)
                continue
            units.append(first)
            units += [svd_cluster(c, affixes) for c in clusters[1:]]
        else:
            regs = item.registers if isinstance(item, SVDRegisterArray) else [item]
            for r in regs:
                name = r.name.removeprefix(prepend)
                if append:
                    name = name.removesuffix(append)
                units.append(Register(name.removeprefix(name_prefix),
                                      r.address_offset - reg_origin, r.size, r))
    return units


def svd_cluster(c, affixes):
    """A cluster unit, which starts at its first register."""
    children = svd_scope(list(c.registers) + list(c.clusters), c.address_offset, c.name + "_",
                         affixes)
    cluster = Cluster(c.name, c.address_offset, children, c)
    if children:
        start = min(u.offset for u in children)
        cluster.offset += start
        for u in children:
            u.offset -= start
    return cluster


def cluster_array(item):
    """The name, element count and stride of a cluster array (`NAME%s`, `NAME[%s]`) that is
    indexed from 0, None for other clusters."""
    if not isinstance(item, SVDRegisterClusterArray) or len(item.clusters) < 2:
        return None
    meta = item.meta_cluster
    count = len(item.clusters)
    indexes = meta.dim_index if isinstance(meta.dim_index, list) else None
    if indexes is not None and indexes != [str(i) for i in range(count)]:
        return None
    name = re.sub(r"_?\[?%s\]?", "", meta.name)
    if not name or not meta.dim_increment:
        return None
    return name, count, meta.dim_increment


def max_align(units):
    """The alignment of a struct of the units."""
    return max((max_align(u.units) if isinstance(u, Cluster) else u.align for u in units),
               default=1)


def overlaps(a, b):
    return a.offset < b.offset + b.extent and b.offset < a.offset + a.extent


def sanitize_name(name):
    """Name of a cluster array element: CH[0] -> CH0."""
    return identifier(re.sub(r"\[(\w+)\]", r"\1", name))


def resolve_scope(units):
    """Flatten the clusters (but not cluster arrays) that don't overlap anything,
    sanitize the names."""
    for u in units:
        if isinstance(u, Cluster):
            u.units = resolve_scope(u.units)
    # decided before flattening any, which moves the registers out of the cluster's offset range
    flat = {id(u) for u in units if isinstance(u, Cluster) and u.count == 1 and
            not any(overlaps(u, o) for o in units if o is not u)}
    out = []
    for u in units:
        if isinstance(u, Cluster):
            if id(u) in flat:
                for c in u.units:
                    c.offset += u.offset
                    c.name = f"{sanitize_name(u.name)}_{c.name}"
                out.extend(u.units)
                continue
            u.name = sanitize_name(u.name)
        else:
            u.name = identifier(re.sub(r"\[(\w+)\]_", r"\1_", u.name))
        out.append(u)
    return out


def collect_registers(peripheral):
    """All registers of a peripheral, with offsets relative to the peripheral."""
    out = []

    def walk(units, base):
        for u in units:
            if isinstance(u, Cluster):
                for i in range(u.count):
                    walk(u.units, base + u.offset + i * u.stride)
            else:
                out.append(dataclasses.replace(u, offset=base + u.offset))

    walk(svd_scope(peripheral.registers, 0, "", affixes(peripheral)), 0)
    return out


def affixes(peripheral):
    return (peripheral.prepend_to_name or "", peripheral.append_to_name or "")


ARRAY_ELEMENT_RE = re.compile(r"^(.*)_(\d+)_$")


def merge_register_arrays(units):
    """Merge the expanded elements of `NAME[%s]` register arrays into C arrays,
    when the elements are contiguous. (`NAME%s` arrays have individually named elements.)"""
    out = []
    for reg in units:
        m = ARRAY_ELEMENT_RE.match(reg.name) if isinstance(reg, Register) else None
        prev = out[-1] if out else None
        if m and isinstance(prev, Register) and prev.skip_comment is None and \
                reg.skip_comment is None and prev.name == m.group(1) and \
                int(m.group(2)) == prev.count and prev.size == reg.size and \
                reg.offset == prev.offset + prev.count * reg.size // 8:
            prev.count += 1
            continue
        if m and m.group(2) == "0":
            reg = dataclasses.replace(reg, name=m.group(1))
        out.append(reg)
    return out


def shortened_view_name(first, last):
    common = 0
    while common < min(len(first), len(last)) and first[common] == last[common]:
        common += 1
    if common >= 2 and last[common:]:
        return f"{first}_{last[common:]}"
    return None


def first_fit_views(component):
    """Distribute the overlapping units into views of non-overlapping units.
    Units without an alternate attribute come first, so the primary register is the first view."""
    ordered = sorted(component, key=lambda u: (u.alternate, u.offset, -u.extent))
    views = []
    for u in ordered:
        for view in views:
            if not any(overlaps(u, o) for o in view):
                view.append(u)
                break
        else:
            views.append([u])
    return [sorted(v, key=lambda u: u.offset) for v in views]


def combined_access(accesses):
    """The access of a register with views of the given access: readable if any view is, writable
    if any view is, write once if all views are."""
    readable = any(a in READABLE_ACCESS for a in accesses)
    writable = any(a != SVDAccessType.READ_ONLY for a in accesses)
    if all(a in ONCE_ACCESS for a in accesses):
        return SVDAccessType.READ_WRITE_ONCE if readable else SVDAccessType.WRITE_ONCE
    if readable and writable:
        return SVDAccessType.READ_WRITE
    return SVDAccessType.READ_ONLY if readable else SVDAccessType.WRITE_ONLY


def view_names(names):
    """The register and view names of views of one register: CCMR1_Output and CCMR1_Input give
    the register CCMR1 with the views Output and Input. None without such a common prefix."""
    common = os.path.commonprefix(names)
    prefix = common[:common.rfind("_") + 1]
    if len(prefix) < 2 or any(not n[len(prefix):] for n in names):
        return None
    return prefix[:-1], [identifier(n[len(prefix):]) for n in names]


@dataclasses.dataclass
class UnionComponent:
    """Placeholder of a union in the list of registers to merge into arrays."""
    offset: int
    units: list
    name: str = ""
    count: int = 1
    definition: str | None = None


# ---------------------------------------------------------------------------------------------
# peripheral generation
# ---------------------------------------------------------------------------------------------

class PeripheralGenerator:
    def __init__(self, peripheral, options):
        self.peripheral = peripheral
        self.options = options
        self.name = peripheral.name
        self.has_read_action = False
        self._scope = None
        self._body = None
        self.fields = {}  # id(register) -> (register access, fields)
        self.raw_fields = {}  # id(register) -> the fields, before merging bit field sets
        self.enum_lines = []
        # (access path, offset, register) of each register, for layout tests
        self.layout = []
        # log messages are buffered, as the body is also generated to find identical peripherals
        self.messages = []

    def log(self, level, fmt, *args):
        self.messages.append((level, fmt, args))

    def flush_log(self):
        for level, fmt, args in self.messages:
            log.log(level, fmt, *args)

    def resolve_access(self, svd_access, context):
        if svd_access is None:
            self.log(logging.INFO, "%s: no access specified, defaulting to read-write", context)
            return SVDAccessType.READ_WRITE
        if svd_access not in ACCESS_SPECIFIERS:
            self.log(logging.WARNING, "%s: unknown access %s, defaulting to read-write", context,
                     svd_access)
            return SVDAccessType.READ_WRITE
        return svd_access

    def context(self, *names):
        return ".".join((self.name,) + names)

    # --- fields --------------------------------------------------------------------------------

    def resolve_fields(self, reg):
        svd = reg.svd
        reg_access = self.resolve_access(svd.access, self.context(reg.name))
        fields = []
        for f in svd.get_fields():
            ctx = self.context(reg.name, f.name)
            if f.bit_offset + f.bit_width > reg.size:
                self.log(logging.WARNING, "%s: bits %d..%d don't fit the %d bit register, skipped",
                         ctx, f.bit_offset, f.bit_offset + f.bit_width - 1, reg.size)
                continue
            mwv = f.modified_write_values or svd.modified_write_values
            access = self.resolve_access(f.access or svd.access, ctx)
            enum = field_enum(f, f.bit_width, mwv, access in READABLE_ACCESS, self.options,
                              self.log, ctx)
            fields.append(Field(
                name=identifier(f.name),
                lsb=f.bit_offset,
                width=f.bit_width,
                count=1,
                access=access,
                mwv=enum.inferred_mwv or mwv,
                read_action=f.read_action or svd.read_action,
                write_constraint=f.write_constraint or svd.write_constraint,
                enum=enum,
                mwv_inferred=enum.inferred_mwv is not None,
            ))
        self.raw_fields[id(reg)] = fields
        fields = group_bitfieldsets(fields, lambda name, start, run: self.log(
            logging.INFO, "%s: fields %s..%s could be a bit field set %s with index offset %d, "
            "consider merging them manually", self.context(reg.name), run[0].name, run[-1].name,
            name, start))
        return reg_access, fields

    def generate_field(self, reg, reg_access, field, constants=(), reg_index=None, span=None):
        """The declaration of a field of the register reg: of the register REG_INDEX of a register
        array (BF_MMREGBITS_AT) with reg_index, a span of a register array (BF_MMREGBITSPAN) with
        span."""
        access = field.access
        comments = list(field.comments)
        single = field.enum.single
        items = field.enum.single_items
        if items is not None:
            comments.append(f"{single[0]} = {value_literal(single[1])} (item"
                            f"{'s' if len(items) > 1 else ''} {', '.join(map(str, items))})")
        elif single is not None and \
                identifier(f"{field.name}_{single[0]}") not in constants:
            comments.append(f"{single[0]} = {value_literal(single[1])}")
        wc = field.write_constraint
        if wc is not None and wc.write_as_read:
            # only the last read value may be written: drop the write access
            if access in (SVDAccessType.READ_WRITE, SVDAccessType.READ_WRITE_ONCE):
                access = SVDAccessType.READ_ONLY
            elif access != SVDAccessType.READ_ONLY:
                comments.append("writeAsRead: only write the last read value")
        if wc is not None and wc.range is not None:
            comments.append(f"valid range: {wc.range.minimum}..{wc.range.maximum}")
        if wc is not None and wc.use_enumerated_values and field.enum_type is None:
            comments.append("only enumerated values may be written")

        if access in ONCE_ACCESS and reg_access not in ONCE_ACCESS:
            comments.append("write once after reset: set fields on a copy, then assign it; "
                            f"any write to {reg.name} may use up this field's write")
        if field.mwv in (MWV.CLEAR, MWV.SET):
            action = "clears" if field.mwv == MWV.CLEAR else "sets"
            comments.append(f"any write to {reg.name} {action} {field.name}")
        elif field.mwv is not None and field.mwv != MWV.MODIFY:
            comments.append(field.mwv.value + (" (inferred)" if field.mwv_inferred else ""))
        if field.read_action is not None and field.read_action != reg.svd.read_action:
            comments.append(f"read side effect: {field.read_action.value}")

        value_type = field.enum_type or field_value_type(field.width)
        spec = ACCESS_SPECIFIERS[access]
        action = WRITE_ACTIONS.get(field.mwv)
        if action and (access == SVDAccessType.READ_ONLY or reg_access == SVDAccessType.READ_ONLY):
            action = None  # never written, so it has no write action
        at = "" if reg_index is None else "_AT"
        index = "" if reg_index is None else f"{reg_index}, "
        if span is not None:
            location = [field.width, field.count, field.lsb, span.reg_items]
            if action:
                # adjacent items, the first ones in register 0 (see merge_spans)
                decl = f"BF_MMREGBITSPAN_ACT({value_type}, {spec}, {action}, "
            else:
                if span.stride != field.width:
                    location.append(span.stride)
                decl = f"BF_MMREGBITSPAN{'_REVERSE' if span.reverse else ''}({value_type}, {spec}, "
            decl += f"{', '.join(map(str, location))}) {field.name};"
        elif action and field.count > 1:
            decl = (f"BF_MMREGBITSET{at}_ACT({value_type}, {spec}, {action}, {index}{field.width}, "
                    f"{field.count}, {field.lsb}) {field.name};")
        elif action:
            decl = (f"BF_MMREGBITS{at}_ACT({value_type}, {spec}, {action}, {index}{field.lsb}, "
                    f"{field.msb}) {field.name};")
        elif field.count > 1:
            decl = (f"BF_MMREGBITSET{at}({value_type}, {spec}, {index}{field.width}, "
                    f"{field.count}, {field.lsb}) {field.name};")
        elif field.width == 1:
            decl = f"BF_MMREGBITS{at}({value_type}, {spec}, {index}{field.lsb}) {field.name};"
        else:
            decl = (f"BF_MMREGBITS{at}({value_type}, {spec}, {index}{field.lsb}, {field.msb}) "
                    f"{field.name};")
        return [f"// {c}" for c in field.enum.comments] + [decl + comment(comments)]

    def using_enums(self, reg, fields, taken=()):
        """The `using enum` declarations of a register: for the enums of its fields, whose
        enumerators clash neither with each other, nor with field or member names."""
        enums = {}
        for f in fields:
            if f.enum.key and f.enum.key not in enums:
                enums[f.enum.key] = self.enum_names[f.enum.key]
        taken = ({f.name for f in fields} | REGISTER_MEMBER_NAMES | set(taken) |
                 {type_name(reg.name), type_name(reg.name + "r")})
        counts = {}
        for key in enums:
            for e in key[1]:
                counts.setdefault(e.name, set()).add(key)
        lines = []
        for key, name in enums.items():
            if any(e.name in taken or len(counts[e.name]) > 1 for e in key[1]):
                continue
            lines.append(f"using enum {name};")
        return lines

    def register_masks(self, reg, covered=None):
        """The write-action masks of a register: (ONE_TO, ZERO_TO, ZERO_FILL).
        `covered` are the bits covered by fields, by default those of the register's own fields
        (for views of one register, those of every view)."""
        svd = reg.svd
        reg_access, fields = self.fields[id(reg)]
        reg_mask = (1 << reg.size) - 1

        # a register without fields acts as a single field covering the register
        mask_fields = fields or [Field(reg.name, 0, reg.size, 1, reg_access,
                                       svd.modified_write_values, svd.read_action,
                                       svd.write_constraint)]
        one_to = zero_to = 0
        for f in mask_fields:
            if f.mwv in ONE_TO_ACTIONS:
                one_to |= f.mask
            elif f.mwv in ZERO_TO_ACTIONS:
                zero_to |= f.mask
        zero_fill = 0
        if reg_access == SVDAccessType.READ_ONLY:
            one_to = zero_to = 0
        elif reg_access == SVDAccessType.READ_WRITE:
            # writes don't change read-only bits, so they need no preserving: written as 0
            # (ZERO_FILL), field writes may skip reading the register. (Not for writeAsRead
            # fields, which must be written as read.) Unlike the action bits, these don't
            # prevent bit-band access. Field writes of write-only registers don't read them,
            # and write-once registers are written whole from a copy, so they don't need it.
            for f in fields:
                if f.access == SVDAccessType.READ_ONLY:
                    zero_fill |= f.mask
            # reserved bits (not covered by any field) whose reset value is 0: written as 0
            # instead of being preserved, for the same reason
            if covered is None:
                covered = 0
                for f in fields:
                    covered |= f.mask
            reserved = reg_mask & ~covered
            if fields and reserved and svd.reset_value is not None and \
                    not self.options.preserve_reserved:
                reset_mask = reg_mask if svd.reset_mask is None else svd.reset_mask
                zero_fill |= reserved & reset_mask & ~svd.reset_value
            zero_fill &= ~(one_to | zero_to)
        return one_to, zero_to, zero_fill

    def register_comments(self, reg, masks):
        """The comments of a register's definition. Records read side effects."""
        svd = reg.svd
        reg_access, fields = self.fields[id(reg)]
        one_to, zero_to, zero_fill = masks
        comments = []
        if svd.size is not None and svd.size != reg.size:
            comments.append(f"{svd.size}-bit register in the SVD")
        if reg_access in ONCE_ACCESS:
            comments.append("write once after reset: set fields on a copy, then assign it")
        if svd.read_action is not None:
            comments.append(f"read side effect: {svd.read_action.value}")
        read_action = svd.read_action is not None or any(f.read_action for f in fields)
        if read_action:
            self.has_read_action = True
            # a field write that preserves other bits reads the register first
            preserve = ((1 << reg.size) - 1) & ~(one_to | zero_to | zero_fill)
            rmw = (reg_access == SVDAccessType.READ_WRITE and
                   any(f.writeable and (preserve & ~f.mask) for f in fields))
            if rmw:
                comments.append("warning: field writes read the register, triggering its "
                                "read side effect")
        if svd.protection is not None and svd.protection != self.peripheral.protection:
            comments.append(f"protection: {svd.protection.value}")
        return comments

    @staticmethod
    def register_base(size, reg_access, masks):
        int_type = register_int_type(size)
        spec = ACCESS_SPECIFIERS[reg_access]
        if not any(masks):
            return f"BF_MMREG({int_type}, {spec})"
        one_to, zero_to, zero_fill = masks
        literals = [hex_literal(one_to, size), hex_literal(zero_to, size)]
        if zero_fill:
            literals.append(hex_literal(zero_fill, size))
        return f"BF_MMREG_MODWRITE({int_type}, {spec}, {', '.join(literals)})"

    def field_lines(self, reg, taken=()):
        """The `using enum` declarations and the field declarations of a register (or of a
        view's group), `taken` are further member names of the enclosing type."""
        reg_access, fields = self.fields[id(reg)]
        constants, constant_lines = self.single_constants(reg, fields, taken)
        lines = self.using_enums(reg, fields, set(taken) | constants) + constant_lines
        seen = {}
        for f in fields:
            # identical descriptor types would break [[no_unique_address]]
            key = (f.lsb, f.width, f.count, f.access)
            if key in seen:
                lines.append(f"// {f.name}: duplicate of {seen[key]}")
                self.log(logging.WARNING, "%s: duplicate of %s, skipped",
                         self.context(reg.name, f.name), seen[key])
                continue
            seen[key] = f.name
            lines += self.generate_field(reg, reg_access, f, constants)
        return lines

    def single_constants(self, reg, fields, taken=()):
        """The constants of the single enumerators of multi-bit fields (FIELD_NAME), which an
        enum would restrict the field to. Returns their names and declarations."""
        names = {f.name for f in fields} | REGISTER_MEMBER_NAMES | set(taken)
        constants = set()
        lines = []
        for f in fields:
            if f.enum.single is None or f.enum.single_items is not None or f.width == 1:
                continue
            name = identifier(f"{f.name}_{f.enum.single[0]}")
            if name in names or name in constants:
                continue  # documented by a comment instead
            constants.add(name)
            lines.append(f"static constexpr {field_value_type(f.width)} {name} = "
                         f"{value_literal(f.enum.single[1])};")
        return constants, lines

    def generate_register(self, reg):
        """Return the register type definition, with the type name as a placeholder."""
        reg_access, _ = self.fields[id(reg)]
        masks = self.register_masks(reg)
        comments = self.register_comments(reg, masks)
        base = self.register_base(reg.size, reg_access, masks)
        lines = [f"struct @TYPE@ : {base} {{" + comment(comments),
                 "    BF_COPY_SUPERCLASS(@TYPE@);"]
        lines += indent(self.field_lines(reg))
        lines.append("}")
        return "\n".join(lines)

    # --- bit field spans -------------------------------------------------------------------------

    def merge_spans(self, units):
        """Merge registers whose numbered fields continue from one register to the next (e.g.
        AFSEL0..7 in AFRL, AFSEL8..15 in AFRH) into a register array with bit field spans, in the
        scope units and in its clusters. Returns the merged registers and the register arrays."""
        merged, arrays = [], []
        for u in units:
            if isinstance(u, Cluster):
                m, a = self.merge_spans(u.units)
                merged += m
                arrays += a
        regs = [u for u in units if isinstance(u, Register) and u.count == 1 and
                u.skip_comment is None and id(u) in self.raw_fields and not u.alternate and
                not any(o is not u and overlaps(u, o) for o in units)]
        runs_of = {id(r): register_runs(r.name, self.raw_fields[id(r)]) for r in regs}
        # the chains over the same registers are the spans of one register array
        groups = {}
        for key, chain in run_chains(regs, runs_of):
            groups.setdefault(tuple(id(r.reg) for r in chain), []).append((key, chain))
        used = set()
        names = {u.name for u in units}
        for group in sorted(groups.values(), key=lambda g: -sum(len(r.items) for r in g[0][1])):
            chain_regs = [r.reg for r in group[0][1]]
            if any(id(r) in used for r in chain_regs):
                continue
            regs_text = ", ".join(r.name for r in chain_regs)
            result = self.span_array(group, names)
            if isinstance(result, str):
                self.log(logging.INFO, "%s: registers %s could be a register array with bit field "
                         "spans, not merged: %s", self.context(), regs_text, result)
                continue
            array = result
            used.update(id(r) for r in chain_regs)
            names.add(array.name)
            merged += array.span_array.regs
            arrays.append(array)
            self.log(logging.INFO, "%s: registers %s merged into the register array %s, with the "
                     "bit field span%s %s", self.context(), regs_text, array.name,
                     "s" if len(array.span_array.spans) > 1 else "",
                     ", ".join(sp.field.name for sp in array.span_array.spans))
        if used:
            # the runs that continue in other registers are spans now, not sets to merge manually
            contexts = {self.context(r.name) for r in merged}
            self.messages = [m for m in self.messages
                             if not (m[1].startswith("%s: fields %s..%s could be a bit field set")
                                     and m[2][0] in contexts)]
            first = {id(a.span_array.regs[0]): a for a in arrays}
            units[:] = [first.get(id(u), u) for u in units
                        if id(u) not in used or id(u) in first]
        return merged, arrays

    def span_array(self, group, names):
        """The register array of the chains of runs over the same registers, or why not."""
        regs = sorted((r.reg for r in group[0][1]), key=lambda r: r.offset)
        size = regs[0].size
        accesses = {self.fields[id(r)][0] for r in regs}
        if len(accesses) > 1:
            return "different register access"
        access = accesses.pop()
        masks = [self.register_masks(r) for r in regs]
        # the masks apply to every register: ONE_TO bits of some registers only are allowed in
        # reserved bits of the others, which are then written as 0 (as zero-fill bits would be)
        one_to = zero_fill = 0
        for m in masks:
            one_to |= m[0]
        zero_fill = (1 << size) - 1
        for r, m in zip(regs, masks):
            covered = 0
            for f in self.raw_fields[id(r)]:
                covered |= f.mask
            extra = one_to & ~m[0]
            if extra and (extra & covered or self.options.preserve_reserved):
                return "different write-action bits"
            zero_fill &= m[2]
        if len({m[1] for m in masks}) > 1:
            return "different write-action bits"
        masks = (one_to, masks[0][1], zero_fill & ~(one_to | masks[0][1]))
        spans = []
        in_span = set()
        for (prefix, suffix), chain in group:
            first = chain[0]
            if first.first != 0:
                return f"the indexes start at {first.first}"
            reverse = chain[-1].reg.offset < first.reg.offset
            counts = [len(r.items) for r in chain]
            reg_items = counts[0]
            if reg_items < 2:
                return "a single item per register"
            if any(c != reg_items for c in counts[:-1]) or counts[-1] > reg_items:
                return "different numbers of items per register"
            item = first.items[0]
            if any(r.items[0].lsb != item.lsb for r in chain):
                return "the items start at different bits"
            strides = {r.stride for r in chain} - {None}
            if len(strides) > 1:
                return "different strides"
            stride = strides.pop() if strides else item.width
            items = [f for r in chain for f in r.items]
            if any(f.properties() != item.properties() or f.enum.key != item.enum.key or
                   f.enum.single != item.enum.single for f in items):
                return "items with different properties"
            action = WRITE_ACTIONS.get(item.mwv) and SVDAccessType.READ_ONLY not in \
                (access, item.access)
            if action and (reverse or stride != item.width):
                return "items with a write action must be adjacent and start in the first register"
            name = _set_name(prefix.replace("@", ""), suffix.replace("@", ""))
            spans.append(Span(dataclasses.replace(item, name=identifier(name) if name else "",
                                                  count=len(items),
                                                  comments=list(item.comments)),
                              reg_items, stride, reverse))
            in_span.update(id(f) for f in items)
        # the other fields: on the element type if every register has them, otherwise of one
        # register
        others = [group_bitfieldsets([f for f in self.raw_fields[id(r)] if id(f) not in in_span])
                  for r in regs]
        keys = [{field_key(f) for f in fields} for fields in others]
        common_keys = set.intersection(*keys)
        common = [f for f in others[0] if field_key(f) in common_keys]
        at = [(i, f) for i, fields in enumerate(others) for f in fields
              if field_key(f) not in common_keys]
        # names
        array_name = identifier(os.path.commonprefix([r.name for r in regs]).rstrip("0123456789_")
                                or regs[0].name)
        if array_name in names - {r.name for r in regs}:
            return f"the name {array_name} is taken"
        field_names = [f.name for f in common] + [f.name for _, f in at]
        for sp in spans:
            if not sp.field.name:
                sp.field.name = array_name  # the items are named after their register
            field_names.append(sp.field.name)
        clash = next((n for n in field_names if field_names.count(n) > 1 or
                      n in REGISTER_MEMBER_NAMES), None)
        if clash is not None:
            return f"the field name {clash} isn't unique"
        comments = [f"registers {', '.join(r.name for r in regs)}"]
        for r, m in zip(regs, [self.register_masks(r) for r in regs]):
            comments += [c for c in self.register_comments(r, m) if c not in comments]
        array = Register(array_name, regs[0].offset, size, regs[0].svd, registers=len(regs))
        array.span_array = SpanArray(regs, access, masks, comments, spans, common, at)
        self.fields[id(array)] = (access, [sp.field for sp in spans] + common +
                                  [f for _, f in at])
        return array

    def generate_span_array(self, array):
        """Return the register array type definition, with the type name as a placeholder,
        and the element register type's definition (None without one), with the placeholder
        @ELEM@."""
        sa = array.span_array
        regs = sa.regs
        size = array.size
        element = None
        if sa.common:
            # the fields of every register are on the element register type
            elem = Register(array.name, 0, size, regs[0].svd)
            self.fields[id(elem)] = (sa.access, sa.common)
            element = "\n".join(
                [f"struct @TYPE@ : {self.register_base(size, sa.access, sa.masks)} {{",
                 "    BF_COPY_SUPERCLASS(@TYPE@);"] + indent(self.field_lines(elem)) + ["}"])
            base = f"BF_REGARRAY(@ELEM@, {len(regs)})"
        elif any(sa.masks):
            one_to, zero_to, zero_fill = sa.masks
            literals = [hex_literal(one_to, size), hex_literal(zero_to, size)]
            if zero_fill:
                literals.append(hex_literal(zero_fill, size))
            base = (f"BF_MMREGARRAY_MODWRITE({register_int_type(size)}, "
                    f"{ACCESS_SPECIFIERS[sa.access]}, {len(regs)}, {', '.join(literals)})")
        else:
            base = (f"BF_MMREGARRAY({register_int_type(size)}, {ACCESS_SPECIFIERS[sa.access]}, "
                    f"{len(regs)})")
        fields = [sp.field for sp in sa.spans] + [f for _, f in sa.at]
        constants, constant_lines = self.single_constants(array, fields)
        lines = self.using_enums(array, fields, constants) + constant_lines
        for sp in sa.spans:
            reg = regs[-1] if sp.reverse else regs[0]
            lines += self.generate_field(reg, sa.access, sp.field, constants, span=sp)
        for i, f in sa.at:
            lines += self.generate_field(regs[i], sa.access, f, constants, reg_index=i)
        definition = "\n".join([f"struct @TYPE@ : {base} {{" + comment(sa.comments),
                                 "    BF_COPY_SUPERCLASS(@TYPE@);"] + indent(lines) + ["}"])
        return definition, element

    def one_register_views(self, comp):
        """The registers of a component, primary first, and their common masks, if they are
        views of one register: single registers at the same offset with the same size, whose
        masks are equal, and that are all write once or none."""
        if not all(isinstance(u, Register) and u.count == 1 and u.skip_comment is None and
                   u.definition is not None and self.fields[id(u)][1] for u in comp):
            return None
        if any(u.offset != comp[0].offset or u.size != comp[0].size for u in comp):
            return None
        regs = [view[0] for view in first_fit_views(comp)]
        # reserved bits are the bits that no field of any view covers
        covered = 0
        for u in regs:
            for f in self.fields[id(u)][1]:
                covered |= f.mask
        masks = {self.register_masks(u, covered) for u in regs}
        once = {self.fields[id(u)][0] in ONCE_ACCESS for u in regs}
        if len(masks) > 1 or len(once) > 1:
            self.log(logging.INFO, "%s: %s have different write masks or write once access, "
                     "generated as a union", self.context(), ", ".join(u.name for u in regs))
            return None
        return regs, masks.pop()

    # --- enums ---------------------------------------------------------------------------------

    def assign_enum_names(self, registers):
        """Name the enum types of the peripheral: after their (first) field, shared between
        fields with identical value sets, with an alias named after each other field."""
        items = [(reg, f) for reg in registers for f in self.fields[id(reg)][1] if f.enum.key]
        # a trailing index is dropped from the name, when all fields with the stem share the enum
        stems = {}
        for reg in registers:
            for f in self.fields[id(reg)][1]:
                if f.count == 1 and (m := re.fullmatch(r"(.*?)_?\d+", f.name)) and m.group(1):
                    stems.setdefault(m.group(1), set()).add(f.enum.key)

        def base_name(f):
            m = re.fullmatch(r"(.*?)_?\d+", f.name) if f.count == 1 else None
            if m and m.group(1) and len(stems[m.group(1)]) == 1:
                return m.group(1)
            return f.name

        self.enum_names = {}  # key -> enum type name
        taken = {}  # name -> key
        aliases = []
        definitions = []
        for reg, f in items:
            key = f.enum.key
            own = type_name(base_name(f)) + ENUM_SUFFIX
            if taken.get(own, key) != key:
                own = type_name(f"{reg.name}_{f.name}") + ENUM_SUFFIX
                n = 2
                while taken.get(own, key) != key:
                    own = type_name(f"{reg.name}_{f.name}_{n}") + ENUM_SUFFIX
                    n += 1
            if key not in self.enum_names:
                self.enum_names[key] = own
                definitions += enum_definition(own, key)
            elif own not in taken:
                aliases.append(f"using {own} = {self.enum_names[key]};")
            taken[own] = key
            f.enum_type = own
        self.enum_lines = definitions + aliases

    # --- layout --------------------------------------------------------------------------------

    def scope(self):
        if self._scope is None:
            units = svd_scope(self.peripheral.registers, 0, "", affixes(self.peripheral))
            prefixes = tuple(n + "_" for n in (self.peripheral.name, self.peripheral.group_name)
                             if n)
            for u in units:
                for prefix in prefixes:
                    u.name = u.name.removeprefix(prefix)
            self._scope = self.prepare_scope(resolve_scope(units))
        return self._scope

    def fit_register_sizes(self, units):
        """Registers of other sizes than 8, 16, 32 or 64 bits can't be accessed in one bus access
        (SVD size 24 usually means a 32-bit register with 24 used bits). Such a register is
        rounded up to the next of these sizes, when it stays aligned and doesn't overlap any
        other unit that it didn't overlap before. Otherwise it is skipped."""
        for u in units:
            if not isinstance(u, Register) or u.size in REGISTER_SIZES:
                continue
            size = next((s for s in REGISTER_SIZES if s >= u.size), None)
            ctx = self.context(u.name)
            if size is None:
                reason = f"{u.size}-bit register is wider than 64 bits"
            elif u.offset % (size // 8):
                reason = f"{u.size}-bit register isn't aligned for a {size}-bit access"
            else:
                rounded = dataclasses.replace(u, size=size)
                clash = next((o for o in units if o is not u and overlaps(rounded, o) and
                              not overlaps(u, o)), None)
                if clash is None:
                    self.log(logging.WARNING, "%s: %d-bit register rounded up to %d bits",
                             ctx, u.size, size)
                    u.size = size
                    continue
                reason = f"{u.size}-bit register would overlap {clash.name} as {size} bits"
            u.skip_comment = f"// {u.name} at offset {u.offset:#x}: {reason}, skipped"
            self.log(logging.WARNING, "%s: %s, skipped", ctx, reason)

    def prepare_scope(self, units):
        self.fit_register_sizes(units)
        units.sort(key=lambda u: (u.offset, -u.extent))
        units = merge_register_arrays(units)
        for u in units:
            if isinstance(u, Cluster):
                u.units = self.prepare_scope(u.units)
        # the members of anonymous unions are names in the enclosing scope: unique names
        names = {}
        for u in units:
            names.setdefault(u.name, []).append(u)
        taken = set(names)
        for name, same in names.items():
            for u in same[1:] if len(same) > 1 else []:
                new_name = None
                if u.alternate_group and f"{name}_{u.alternate_group}" not in taken:
                    new_name = identifier(f"{name}_{u.alternate_group}")
                if new_name is None:
                    new_name = f"{name}_{u.offset:X}"
                self.log(logging.INFO, "%s: duplicate register name at offset %#x, renamed to %s",
                         self.context(name), u.offset, new_name)
                u.name = new_name
                taken.add(new_name)
        return units

    def all_registers(self, units):
        for u in units:
            if isinstance(u, Cluster):
                yield from self.all_registers(u.units)
            elif u.skip_comment is None:
                yield u

    def size(self):
        return max((r.offset + r.extent for r in collect_registers(self.peripheral)), default=0)

    def body(self):
        """The definitions of the peripheral, independent of its type name and ops."""
        if self._body is not None:
            return self._body
        units = self.scope()
        registers = []
        for reg in self.all_registers(units):
            if reg.offset % (reg.size // 8):
                reg.skip_comment = f"// {reg.name} at offset {reg.offset:#x} is misaligned, skipped"
                self.log(logging.WARNING, "%s: offset %#x is misaligned, skipped",
                         self.context(reg.name), reg.offset)
                continue
            self.fields[id(reg)] = self.resolve_fields(reg)
            registers.append(reg)
        if getattr(self.options, "spans", True):
            merged, arrays = self.merge_spans(units)
            merged = {id(r) for r in merged}
            registers = [r for r in registers if id(r) not in merged] + arrays
        self.assign_enum_names(registers)
        for reg in registers:
            if reg.span_array is None:
                reg.definition = self.generate_register(reg)
            else:
                reg.definition, element = self.generate_span_array(reg)
                if element is not None:
                    reg.prelude = [element]
        reserved = {type_name(n) for n in (self.peripheral.name, self.peripheral.group_name) if n}
        lines, size, _ = self.generate_scope(units, reserved, "", 0)
        self._body = (self.enum_lines + lines, size)
        return self._body

    def generate_scope(self, units, reserved_types, path, base):
        """Generate the members of a scope (the peripheral or a cluster struct), whose members
        are accessed as path + member, at base + offset.
        Returns the lines, the size and the alignment of the scope."""
        types = {}  # definition -> type name, to reuse identical types
        used_types = set(reserved_types) | {u.name for u in units}
        member_names = {u.name for u in units}

        def alloc_type(name):
            tname = type_name(name)
            if tname in used_types:
                tname = type_name(name + "r")
            while tname in used_types:
                tname += "_"
            used_types.add(tname)
            return tname

        def define(unit, unit_path, enclosing=None):
            """Define the unit's type: returns its name and the definition lines
            (the last one is the closing brace). With an enclosing type name, the type is
            defined in that type (a view struct) instead of this scope."""
            if isinstance(unit, Cluster):
                element = "[0]" if unit.count > 1 else ""
                inner, size, align = self.generate_scope(unit.units, {type_name(unit.name)},
                                                         unit_path + element + ".",
                                                         base + unit.offset)
                unit.size, unit.align = size, align
                definition = "\n".join(["struct @TYPE@ {"] + indent(inner) + ["}"])
            else:
                definition = unit.definition
                self.layout.append((unit_path, base + unit.offset, unit))
            if enclosing is None:
                tname = alloc_type(unit.name)
                qualified = tname
            else:
                tname = type_name(unit.name)
                if tname == enclosing:
                    tname = type_name(unit.name + "r")
                qualified = f"{enclosing}::{tname}"
            reused = types.get(definition)
            if reused:
                return tname, [f"using {tname} = {reused}"]
            types[definition] = qualified
            return tname, definition.replace("@TYPE@", tname).split("\n")

        def member(unit):
            return f"{unit.name}[{unit.count}]" if unit.count > 1 else unit.name

        def view_register(comp):
            """Views of one register: a register with a view per unit, whose group templates
            are defined before it (the register's prelude). None if the units aren't views."""
            found = self.one_register_views(comp)
            if found is None:
                return None
            regs, masks = found
            primary = regs[0]
            names = view_names([u.name for u in regs])
            others = member_names - {u.name for u in comp}
            if names is not None and identifier(names[0]) not in others:
                name, views = identifier(names[0]), names[1]
            else:
                name, views = primary.name, [u.name for u in regs]
            views = [v + "_" if v in REGISTER_MEMBER_NAMES else v for v in views]
            groups = []
            for u in regs:
                lines = ["template <typename bf_ops>", "struct @TYPE@ {", "    BF_GROUP(@TYPE@);"]
                lines += indent(self.field_lines(u)) + ["};"]
                groups.append("\n".join(lines))
            accesses = [self.fields[id(u)][0] for u in regs]
            if len(set(zip(groups, accesses))) < len(groups):
                # identical views would have the same type, which [[no_unique_address]] can't
                # place at the same address
                self.log(logging.INFO, "%s: %s have identical views, generated as a union",
                         self.context(), ", ".join(u.name for u in regs))
                return None
            member_names.add(name)
            used_types.add(name)
            prelude = []
            view_lines = []
            for u, view, group, access in zip(regs, views, groups, accesses):
                gname = types.get(group)
                if gname is None:
                    gname = alloc_type(u.name)
                    types[group] = gname
                    prelude += group.replace("@TYPE@", gname).split("\n")
                comments = [] if u is primary else [
                    c for c in self.register_comments(u, masks) if not c.startswith("write once")]
                view_lines.append(f"BF_MMREGVIEW({gname}, {ACCESS_SPECIFIERS[access]}) {view};" +
                                  comment(comments))
            reg_access = combined_access(accesses)
            base = self.register_base(primary.size, reg_access, masks)
            lines = [f"struct @TYPE@ : {base} {{" + comment(self.register_comments(primary, masks)),
                     "    BF_COPY_SUPERCLASS(@TYPE@);"] + indent(view_lines) + ["}"]
            self.log(logging.INFO, "%s: %s are views of the register %s", self.context(),
                     ", ".join(u.name for u in regs), name)
            return Register(name, primary.offset, primary.size, primary.svd,
                            definition="\n".join(lines), prelude=prelude)

        def padded_size(unit):
            if isinstance(unit, Cluster):
                return unit.size * unit.count
            return unit.extent

        def unit_align(unit):
            return unit.align

        lines = []
        offset = 0
        align = 1

        def reserve(start, end, max_width):
            gap = end - start
            width = next(w for w in (max_width, 4, 2, 1)
                         if w <= max_width and gap % w == 0 and start % w == 0)
            return f"BF_MMREG_RESERVED({width}, {gap // width})"

        # components of overlapping units
        components = []
        end = -1
        for u in units:
            if u.skip_comment is not None:
                components.append([u])
                continue
            if components and components[-1][0].skip_comment is None and u.offset < end:
                components[-1].append(u)
                end = max(end, u.offset + u.extent)
            else:
                components.append([u])
                end = u.offset + u.extent

        items = []
        for comp in components:
            if len(comp) == 1:
                items.append(comp[0])
            elif (reg := view_register(comp)) is not None:
                items.append(reg)
            else:
                items.append(UnionComponent(min(u.offset for u in comp), comp))
        items = self.merge_indexed_registers(items, member_names)

        for item in items:
            if getattr(item, "skip_comment", None) is not None:
                lines.append(item.skip_comment)
                continue
            if isinstance(item, UnionComponent):
                start = item.offset
                union_lines, members, union_size, union_align = self.generate_union(
                    item.units, start, lambda u, view, enclosing=None: define(u, path + view + u.name, enclosing),
                    member,
                    padded_size, unit_align, reserve, alloc_type, member_names)
            else:
                start = item.offset
                if getattr(item, "span_array", None) is not None and item.prelude:
                    # the element register type of a register array, defined before it
                    ename = alloc_type(item.name + "_REG")
                    element = item.prelude[0].replace("@TYPE@", ename).split("\n")
                    item = dataclasses.replace(
                        item, prelude=[], definition=item.definition.replace("@ELEM@", ename))
                    union_lines = element[:-1] + [element[-1] + ";"]
                else:
                    union_lines = []
                tname, definition = define(item, path + item.name)
                union_lines += list(getattr(item, "prelude", []))
                if len(definition) == 1:  # alias of a reused type
                    union_lines += [definition[0] + ";", f"{tname} {member(item)};"]
                else:
                    union_lines += definition[:-1] + [definition[-1] + f" {member(item)};"]
                union_size, union_align = padded_size(item), unit_align(item)
            if start < offset:
                self.log(logging.WARNING, "%s: %s at offset %#x overlaps the padding of the "
                         "previous member", self.context(), getattr(item, "name", "union"), start)
            elif offset < start:
                lines.append(reserve(offset, start, union_align))
            if start % union_align:
                self.log(logging.WARNING, "%s: member at offset %#x is misaligned",
                         self.context(), start)
            lines += union_lines
            offset = start + union_size
            align = max(align, union_align)
        return lines, round_up(offset, align), align

    def generate_union(self, component, start, define, member, padded_size, unit_align, reserve,
                       alloc_type, member_names):
        """Generate the overlapping units of a component as an anonymous union of views."""
        definitions = []
        members = []
        size = 0
        align = 1
        for view in first_fit_views(component):
            first, last = view[0], view[-1]
            if len(view) == 1 and first.offset == start:
                tname, definition = define(first, "")
                definitions += definition[:-1] + [definition[-1] + ";"]
                members.append(f"{tname} {member(first)};")
                size = max(size, padded_size(first))
                align = max(align, unit_align(first))
                continue
            # a view of several units: a struct of them, with gaps relative to the start
            if len(view) == 1:
                # a single register after the start: named after the register, or split in two
                # when it starts with the name of another register of the union (CTRL, CTRLHU:
                # CTRL_HU with the register HU)
                prefixes = [u.name for u in component if u is not first and len(u.name) >= 2 and
                            first.name.startswith(u.name) and first.name[len(u.name):].strip("_")]
                split = bool(prefixes)
                if split:
                    prefix = max(prefixes, key=len)
                    inner = identifier(first.name[len(prefix):].lstrip("_"))
                    candidates = [f"{prefix}_{inner}"]
                    view = [dataclasses.replace(first, name=inner)]
                else:
                    candidates = [first.name]
                # the register's own name is free, it is only a member of the view
                taken = member_names - {first.name}
            else:
                candidates = [n for n in (shortened_view_name(first.name, last.name),
                                          f"{first.name}_{last.name}") if n]
                taken = member_names
                split = False
            name = next((n for n in candidates if n not in taken),
                        f"{candidates[-1]}_{start:X}")
            name = identifier(name)
            member_names.add(name)
            view_lines = []
            offset = start
            view_align = max(unit_align(u) for u in view)
            # the register of a split view is defined in the view, as its name is only a part
            # of the register's name (many views may have e.g. a HA register)
            vtype = alloc_type(name) if split else None
            for u in view:
                if offset < u.offset:
                    view_lines.append(reserve(offset - start, u.offset - start, unit_align(u)))
                tname, definition = define(u, name + ".", vtype)
                if split and len(definition) > 1:
                    view_lines += definition[:-1] + [definition[-1] + f" {member(u)};"]
                elif split:
                    view_lines += [definition[0] + ";", f"{tname} {member(u)};"]
                else:
                    definitions += definition[:-1] + [definition[-1] + ";"]
                    view_lines.append(f"{tname} {member(u)};")
                offset = u.offset + padded_size(u)
            if not split:
                vtype = alloc_type(name)
            definitions += [f"struct {vtype} {{"] + indent(view_lines) + ["};"]
            members.append(f"{vtype} {name};")
            size = max(size, round_up(offset - start, view_align))
            align = max(align, view_align)
        lines = definitions + ["union {"] + indent(members) + ["};"]
        return lines, members, round_up(size, align), align

    def merge_indexed_registers(self, items, names):
        """Merge registers named X0, X1, ... X(N-1) (the number may be anywhere in the name)
        into a register array X, when they are contiguous and have identical definitions."""
        candidates = [r for r in items if isinstance(r, Register) and r.definition is not None
                      and r.count == 1]
        runs = index_runs(candidates, lambda r: r.name,
                          lambda run, r: r.definition == run[0].definition and
                          r.offset == run[0].offset + len(run) * run[0].size // 8)

        def report(name, start, run):
            self.log(logging.INFO, "%s: registers %s..%s could be a register array %s with index "
                     "offset %d, consider merging them manually", self.context(), run[0].name,
                     run[-1].name, name, start)

        merged = {}
        used = set()
        for name, run in select_runs(runs, set(names), report):
            merged[id(run[0])] = dataclasses.replace(run[0], name=name, count=len(run))
            used.update(id(r) for r in run)
        return [merged.get(id(r), r) for r in items if id(r) in merged or id(r) not in used]

    def generate(self, name, ops=None, note=None, prelude=()):
        """The peripheral struct, with the bit field operations ops (none: the registers use
        the bf_mmr_ops of the enclosing namespace), after the prelude lines."""
        body, size = self.body()
        tname = type_name(name)
        header = []
        if self.peripheral.protection is not None:
            header.append(f"protection: {self.peripheral.protection.value}")
        if note:
            header.append(note)
        lines = list(prelude)
        lines.append(f"struct {tname} {{" + comment(header))
        if ops is not None:
            lines.append(f"    using bf_mmr_ops = {ops};")
        lines += indent(body)
        lines.append("};")
        lines.append(f"static_assert(sizeof({tname}) == {size:#x});")
        return "\n".join(lines)

def ops_macro_name(name):
    """The name of the macro of a type's bit field operations, with --ops-macro."""
    return f"BF_{type_name(name).rstrip('_').upper()}_MMR_OPS"


def in_bitband_region(generator):
    start = generator.peripheral.base_address
    end = start + generator.size()
    return BITBAND_PERIPH_BASE <= start and end <= BITBAND_PERIPH_BASE + BITBAND_REGION_SIZE


class DeviceGenerator:
    def __init__(self, device, options):
        self.device = device
        self.options = options
        self.peripherals = device.get_peripherals()
        self.bitband = options.bitband
        self.bitband_cpu = device.cpu is not None and device.cpu.name in BITBAND_CPUS
        self.generators = {}
        self.done = set()  # names of peripherals whose type has been generated
        self.type_names = set()
        self.instances_of = []  # (C++ type name, peripherals) of the generated types

    def generator(self, peripheral):
        gen = self.generators.get(peripheral.name)
        if gen is None:
            gen = self.generators[peripheral.name] = PeripheralGenerator(peripheral, self.options)
        return gen

    def instances(self, model):
        """All peripherals with the same register map as the model."""
        body = self.generator(model).body()
        return [p for p in self.peripherals if p is model or
                (p.name not in self.done and self.generator(p).body() == body)]

    def type_name(self, model, instances):
        """Name the type after the group, if all of its peripherals share the type."""
        group = model.group_name
        if group and group not in self.type_names and \
                all(p in instances for p in self.peripherals if p.group_name == group):
            return identifier(group)
        return identifier(model.name)

    def generate(self, model):
        """The generator of the model's type: a function of whether it is the only type of the
        header, which returns the type definition. None if the type has been generated."""
        if model.name in self.done:
            return None
        instances = self.instances(model)
        name = self.type_name(model, instances)
        self.type_names.add(name)
        self.done.update(p.name for p in instances)
        gen = self.generator(model)
        gen.flush_log()
        self.instances_of.append((type_name(name), instances))
        # bit-band is only usable when every instance of the type is in the bit-band region
        in_region = all(in_bitband_region(self.generator(p)) for p in instances)
        return lambda single: self.define(gen, name, in_region, single)

    def define(self, gen, name, in_region, single):
        """A type definition with its bit field operations: a macro with --ops-macro,
        bit-band with --bitband where possible, otherwise the base operations in a header of a
        single type, so that it doesn't depend on the bf_mmr_ops of the including code."""
        bitband_ops = f"::bitfilled::bitband<{hex_literal(BITBAND_PERIPH_BASE, 32)}>"
        bitband_able = in_region and not gen.has_read_action
        note = None
        prelude = ()
        if self.options.ops_macro:
            macro = ops_macro_name(name)
            choices = "::bitfilled::base"
            if bitband_able and self.bitband_cpu:
                choices += f" or {bitband_ops}"
            prelude = (f"#ifndef {macro}",
                       f'#error "define {macro}: the bit field operations of '
                       f'{type_name(name)} ({choices})"',
                       "#endif")
            ops = macro
        elif self.bitband and bitband_able:
            ops = bitband_ops
        else:
            if self.bitband and in_region:
                note = "has read side effects: no bit-band opt-in"
            ops = "::bitfilled::base" if single else None
        return gen.generate(name, ops, note, prelude)

    def instance_references(self):
        """References binding the peripheral instances to their addresses."""
        types = {t for t, _ in self.instances_of}
        lines = []
        for tname, instances in self.instances_of:
            for p in instances:
                name = identifier(p.name)
                if name in types:
                    log.warning("%s: instance named like a type, renamed to %s_", p.name, name)
                    name += "_"
                if p.base_address == 0:
                    # not memory mapped (e.g. lock bits), and a reference can't be bound to null
                    lines.append(f"// {name}: no reference at address 0")
                    continue
                lines.append(f"inline auto& {name} = "
                             f"*reinterpret_cast<volatile {tname}*>({hex_literal(p.base_address, 32)});")
        return lines

    def find(self, name):
        for p in self.peripherals:
            if p.name == name or p.group_name == name:
                return p
        raise SystemExit(f"Peripheral {name} not found in the SVD file")


def generate_header(device, peripheral_names, options):
    gen = DeviceGenerator(device, options)
    if peripheral_names:
        models = [gen.find(name) for name in peripheral_names]
    else:
        models = gen.peripherals
    namespace = options.namespace or type_name(device.name)
    parts = [
        f"// generated by svd2mmregmap.py from {device.name}",
        "#pragma once",
        "#include <bitfilled.hpp>",
        "#include <cstdint>",
        "",
        f"namespace {namespace}",
        "{",
    ]
    definitions = [d for d in (gen.generate(model) for model in models) if d is not None]
    for define in definitions:
        parts.append("")
        parts.append(define(len(definitions) == 1))
    parts.append("")
    parts.append("// peripheral instances")
    parts += gen.instance_references()
    parts.append("")
    parts.append(f"}} // namespace {namespace}")
    return "\n".join(parts) + "\n"


def main(argv=None):
    parser = argparse.ArgumentParser(
        description="Parse an SVD file and generate bitfilled register map for peripheral types."
    )
    parser.add_argument("path", type=pathlib.Path, help="Path to the input SVD file")
    parser.add_argument("peripherals", nargs="*", metavar="peripheral",
                        help="Name of the peripheral or peripheral group for code generation "
                             "(default: all peripherals)")
    parser.add_argument("-o", "--output", type=pathlib.Path,
                        help="Output header file (default: stdout)")
    parser.add_argument("--namespace",
                        help="Namespace of the generated types (default: the device name, "
                             "in lowercase)")
    ops = parser.add_mutually_exclusive_group()
    ops.add_argument("--bitband", action="store_true",
                     help="Opt in peripherals to bit-band access where possible (Cortex-M3/M4 and "
                          "SC300 devices that implement bit-band only)")
    ops.add_argument("--ops-macro", action="store_true",
                     help="Take the bit field operations of each peripheral type from a macro "
                          "(BF_<TYPE>_MMR_OPS, e.g. BF_GPIO_MMR_OPS), which must be defined "
                          "before including the header")
    parser.add_argument("--preserve-reserved", action="store_true",
                        help="Preserve the reserved bits of registers in field writes, "
                             "instead of writing them as 0 (when their reset value is 0)")
    parser.add_argument("--enums", action="store_true",
                        help="Generate enum class value types from enumeratedValues")
    parser.add_argument("--infer-write-actions", action="store_true",
                        help="Derive write actions (oneToClear, ...) of fields from a single "
                             "Clear/Set/Toggle value in their write value set")
    parser.add_argument("--no-spans", dest="spans", action="store_false",
                        help="Don't merge registers whose numbered fields continue from one "
                             "register to the next (e.g. AFSEL0..7 in AFRL, AFSEL8..15 in AFRH) "
                             "into a register array with bit field spans (BF_MMREGBITSPAN)")
    parser.add_argument("-v", "--verbose", action="store_true",
                        help="Also log access fallbacks, and register arrays and bit field sets "
                             "that could be merged manually")
    args = parser.parse_args(argv)
    logging.basicConfig(format="%(levelname)s: %(message)s",
                        level=logging.INFO if args.verbose else logging.WARNING)

    # the parser prints its warnings to stdout
    with contextlib.redirect_stdout(sys.stderr):
        device = SVDParser.for_xml_file(str(args.path)).get_device()
    if args.bitband:
        cpu = device.cpu.name if device.cpu is not None else None
        # the SVD's CPU may be missing or wrong (STM32F103 declares none, the RISC-V GD32VF103
        # declares a CM3), so the user's choice stands, with a warning
        if cpu is None:
            log.warning("--bitband: the SVD of %s doesn't declare its CPU, make sure that the "
                        "device implements bit-band", device.name)
        elif cpu not in BITBAND_CPUS:
            log.warning("--bitband: the CPU of %s is %s, not CM3, CM4 or SC300, which may "
                        "implement bit-band: make sure that the device does", device.name,
                        getattr(cpu, "value", cpu))

    header = generate_header(device, args.peripherals, args)
    if args.output:
        args.output.write_text(header)
    else:
        sys.stdout.write(header)


if __name__ == "__main__":
    main()
