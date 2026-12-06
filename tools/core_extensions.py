"""Resolve the former built-in features for the firmware bundle."""

import hashlib
import json
import urllib.request
from pathlib import Path

PINS = Path(__file__).resolve().parents[1] / "firmware/core-extensions.json"


def resolve(directory, local=None):
    files = {}
    for package_id, pin in json.loads(PINS.read_text()).items():
        filename = f"{package_id}.rvx"
        if local is None:
            tag = f"{package_id}/v{pin['version']}"
            url = f"https://github.com/RepriseOS/extensions/releases/download/{tag}/{filename}"
            path = directory / filename
            with urllib.request.urlopen(url, timeout=60) as response:
                data = response.read(16 * 1024 * 1024 + 1)
            path.write_bytes(data)
        else:
            path = local / filename
            data = path.read_bytes()
        if hashlib.sha256(data).hexdigest() != pin["sha256"]:
            raise ValueError(
                f"{filename} differs from the pinned {pin['version']} package"
            )
        files[package_id.replace("-", "_")] = str(path.resolve())
    return {"format": "reprise-core-extensions-v1", "files": files}
