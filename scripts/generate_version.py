#!/usr/bin/env python3
"""Generate the firmware version header from the repository VERSION file."""
from __future__ import annotations

import re
from pathlib import Path

VERSION_RE = re.compile(r"^[0-9]+\.[0-9]+\.[0-9]+(?:[-+][0-9A-Za-z.-]+)?$")


def main(root: Path) -> int:
    version = (root / "VERSION").read_text(encoding="utf-8").strip()
    header = root / "include" / "generated_version.h"
    if not VERSION_RE.fullmatch(version):
        raise SystemExit(f"Invalid VERSION value: {version!r}")
    content = (
        "#pragma once\n\n"
        "// Generated from the repository VERSION file by scripts/generate_version.py.\n"
        f'#define LOCAL_VISION_VERSION "{version}"\n'
    )
    if not header.exists() or header.read_text(encoding="utf-8") != content:
        header.parent.mkdir(parents=True, exist_ok=True)
        header.write_text(content, encoding="utf-8", newline="\n")
        print(f"Generated {header.relative_to(root)} for v{version}")
    return 0


if "Import" in globals():
    # SCons does not guarantee __file__; use the PlatformIO project directory.
    Import("env")  # type: ignore[name-defined]
    main(Path(env.subst("$PROJECT_DIR")).resolve())  # type: ignore[name-defined]
elif __name__ == "__main__":
    # Direct Python invocation, including scripts/build_site.sh.
    raise SystemExit(main(Path(__file__).resolve().parents[1]))
