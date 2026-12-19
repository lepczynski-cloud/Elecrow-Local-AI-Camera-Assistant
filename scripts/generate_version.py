#!/usr/bin/env python3
"""Generate the firmware version header from the repository VERSION file."""
from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
VERSION_FILE = ROOT / "VERSION"
HEADER = ROOT / "include" / "generated_version.h"
VERSION_RE = re.compile(r"^[0-9]+\.[0-9]+\.[0-9]+(?:[-+][0-9A-Za-z.-]+)?$")


def main() -> int:
    version = VERSION_FILE.read_text(encoding="utf-8").strip()
    if not VERSION_RE.fullmatch(version):
        raise SystemExit(f"Invalid VERSION value: {version!r}")
    content = (
        "#pragma once\n\n"
        "// Generated from the repository VERSION file by scripts/generate_version.py.\n"
        f'#define LOCAL_VISION_VERSION "{version}"\n'
    )
    if not HEADER.exists() or HEADER.read_text(encoding="utf-8") != content:
        HEADER.write_text(content, encoding="utf-8", newline="\n")
        print(f"Generated {HEADER.relative_to(ROOT)} for v{version}")
    return 0


try:
    Import("env")  # type: ignore[name-defined]  # PlatformIO/SCons injects this.
except NameError:
    if __name__ == "__main__":
        raise SystemExit(main())
else:
    main()
