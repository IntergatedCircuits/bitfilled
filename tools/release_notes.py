#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Print the CHANGELOG.md section of a release, for the GitHub release notes.

    tools/release_notes.py v0.1.0

Fails if the tag isn't the version of CMakeLists.txt, or if the changelog has no such section.
Used by .github/workflows/release.yml.
"""

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("tag", help="the release tag, vX.Y.Z")
    version = parser.parse_args().tag.removeprefix("v")

    cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    project = re.search(r"project\(\s*bitfilled\b[^)]*?\bVERSION\s+([0-9.]+)", cmake)
    if not project or project.group(1) != version:
        sys.exit(f"release_notes.py: {version} isn't the project() version of CMakeLists.txt")

    changelog = (ROOT / "CHANGELOG.md").read_text(encoding="utf-8")
    section = re.search(rf"^## \[{re.escape(version)}\][^\n]*\n(.*?)(?=^## |^\[[^\]\n]+\]: |\Z)",
                        changelog, re.M | re.S)
    if not section or not section.group(1).strip():
        sys.exit(f"release_notes.py: CHANGELOG.md has no section for {version}")
    print(section.group(1).strip())


if __name__ == "__main__":
    main()
