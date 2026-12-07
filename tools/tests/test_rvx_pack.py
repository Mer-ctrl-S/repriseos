# SPDX-License-Identifier: GPL-3.0-only

import sys
import tempfile
import unittest
from pathlib import Path

import tomllib

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "rvx-sdk"))
import manifest
import rvx

MANIFEST = """id = "probe"
name = "Probe"
description = "d"
version = "1"
author = "a"
license = "GPL-3.0-only"
repository = "https://github.com/RepriseOS/repriseos"
category = "other"
api = "{api}"

[[module]]
name = "main"
trigger = "always"
"""


class PackTests(unittest.TestCase):
    def pack(self, api):
        with tempfile.TemporaryDirectory() as directory:
            toml = Path(directory) / "probe" / "manifest.toml"
            toml.parent.mkdir()
            toml.write_text(MANIFEST.format(api=api))
            rvx.pack(
                "", Path(directory) / "probe.rvx", toml, [], manifest.OLDEST_API, None
            )

    def test_refuses_a_manifest_below_the_layout_floor(self):
        with self.assertRaisesRegex(ValueError, 'set api = "2.5" or newer'):
            self.pack("1.101")

    def test_accepts_a_manifest_at_the_layout_floor(self):
        # Past the API checks the packer wants an ELF per module.
        with self.assertRaisesRegex(
            ValueError, "the manifest's modules are main, in that order"
        ):
            self.pack("2.5")


class RepositoryTests(unittest.TestCase):
    def compile(self, repository):
        document = tomllib.loads(MANIFEST.format(api="2.5"))
        if repository is None:
            del document["repository"]
        else:
            document["repository"] = repository
        return manifest.compile_manifest(document)

    def test_accepts_an_https_url_up_to_the_report_limit(self):
        self.compile("https://" + "a" * 159)

    def test_refuses_other_repositories(self):
        for value in (
            None,
            "",
            "http://example.org",
            "https://",
            "https://" + "a" * 160,
        ):
            with self.subTest(value), self.assertRaisesRegex(ValueError, "repository"):
                self.compile(value)


if __name__ == "__main__":
    unittest.main()
