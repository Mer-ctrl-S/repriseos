# SPDX-License-Identifier: GPL-3.0-only
"""The export tables of the libraries the RVX runtime answers itself, from
rvx-sdk/core.toml and rvx-sdk/reprise.toml: the library's id hash as
<ID>_LIBRARY_HASH, then one <ID>_EXPORT(hash, name) line per export, sorted by
FNV-1a hash, for payload/rvx/package.c to include. The runtime holds no name
strings; it finds an import by its hash."""

import sys
from pathlib import Path

import tomllib

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "rvx-sdk"))
import manifest

SDK = Path(__file__).resolve().parents[1] / "rvx-sdk"
LIBRARIES = ("core", "reprise")


def include(library, sdk=SDK):
    document = tomllib.loads((Path(sdk) / f"{library}.toml").read_text())
    table = sorted((manifest.fnv1a(name), name) for name in manifest.exports(document))
    prefix = document["id"].upper()
    hashed = manifest.fnv1a(document["id"])
    return f"#define {prefix}_LIBRARY_HASH {hashed:#010x}u\n" + "".join(
        f"{prefix}_EXPORT({h:#010x}, {name})\n" for h, name in table
    )


def write(directory, sdk=SDK):
    """Writes rvx_<library>_exports.inc for each library, leaving an unchanged
    file alone."""
    for library in LIBRARIES:
        text = include(library, sdk)
        out = Path(directory) / f"rvx_{library}_exports.inc"
        if not out.exists() or out.read_text() != text:
            out.write_text(text)
