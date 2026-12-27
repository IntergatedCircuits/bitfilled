#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Amalgamate the bitfilled headers into a single header.

    pip install -r tools/requirements-single-header.txt
    tools/single_header.py -o bitfilled.hpp

The result is published on the gh-pages branch (.github/workflows/gh-pages.yml), where Compiler
Explorer can include it by URL, and compiled by the tests (test/CMakeLists.txt), so a header that
doesn't amalgamate cleanly fails CI before it is published. bitfield_traits.hpp isn't
included, as bitfilled.hpp doesn't include it either.
"""

import argparse
import io
import re
import subprocess
import sys
from pathlib import Path

from quom import Quom

ROOT = Path(__file__).resolve().parent.parent
INCLUDE_DIR = ROOT / "bitfilled"
MAIN_HEADER = INCLUDE_DIR / "bitfilled.hpp"
URL = "https://github.com/IntergatedCircuits/bitfilled"

# the export markers of bitfilled.hpp are meaningless once the exported headers are inlined
IWYU_EXPORTS = re.compile(r"^// IWYU pragma: (?:begin|end)_exports\n", re.M)


def project_version():
    cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    match = re.search(r"project\(\s*bitfilled\b[^)]*?\bVERSION\s+([0-9.]+)", cmake)
    if not match:
        sys.exit("tools/single_header.py: no VERSION in the project() of CMakeLists.txt")
    return match.group(1)


def git_revision():
    try:
        return subprocess.run(
            ["git", "describe", "--tags", "--always", "--dirty"],
            cwd=ROOT,
            capture_output=True,
            text=True,
            check=True,
        ).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return "an unknown revision"


def amalgamate(revision):
    body = io.StringIO()
    Quom(MAIN_HEADER, body, include_directories=[INCLUDE_DIR])
    # quom drops the `#pragma once` of the inlined headers, and bitfilled.hpp has none:
    # the single header gets its own
    banner = (
        f"// bitfilled {project_version()}, single header: {URL}\n"
        f"// Generated from {revision} by tools/single_header.py, don't edit.\n"
        "// SPDX-License-Identifier: MPL-2.0\n"
        "#pragma once\n"
    )
    return banner + IWYU_EXPORTS.sub("", body.getvalue())


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("-o", "--output", type=Path, required=True, help="the single header to write")
    parser.add_argument(
        "--revision", help="the source revision named in the header (default: git describe)"
    )
    args = parser.parse_args()

    header = amalgamate(args.revision or git_revision())
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with open(args.output, "w", encoding="utf-8", newline="\n") as out:
        out.write(header)


if __name__ == "__main__":
    main()
