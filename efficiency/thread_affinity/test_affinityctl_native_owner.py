#!/usr/bin/env python3
"""Exercise the native-owner wire contract with ordinary temporary files."""

import json
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest


HERE = Path(__file__).resolve().parent
OWNER = b"com.example.NativeOwner"
OWNER_ROW = OWNER + b" 10042 0 /data/user/0/com.example.NativeOwner default none\n"
ROWS = b"com.example.other 10301 0 /data/user/0/com.example.other default none\n" + OWNER_ROW
NATIVE_DIRECTIVE = b"?native\t10042\t" + OWNER + b"\n"
RULE = b"native:gta5.exe{GTA5.exe}=6-7\n"
CAPABILITY = b"rules=0\nprofile_wire=1\nnative_payload_v1=1\n"


@unittest.skipUnless(os.name == "posix", "requires a POSIX host compiler")
class NativeOwnerTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = TemporaryDirectory(prefix="affinityctl-native-owner-")
        cls.addClassCleanup(cls.temp.cleanup)
        cls.root = Path(cls.temp.name)
        cls.device = cls.root / "policy"
        cls.packages = cls.root / "packages.list"
        cls.client = cls.root / "affinityctl"
        stub = cls.root / "watch.c"
        stub.write_text(
            "int watch_context(const char *a, const char *b, const char *c)\n"
            "{ (void)a; (void)b; (void)c; return 1; }\n",
            encoding="ascii",
        )
        subprocess.run(
            [
                os.environ.get("CC", "cc"),
                "-std=gnu11",
                "-O2",
                "-Wall",
                "-Wextra",
                "-Werror",
                "-DDEVICE=" + json.dumps(str(cls.device)),
                "-DPACKAGES_LIST=" + json.dumps(str(cls.packages)),
                str(HERE / "affinityctl.c"),
                str(stub),
                "-o",
                str(cls.client),
            ],
            check=True,
            timeout=30,
        )

    def setUp(self):
        self.rules = self.root / self._testMethodName
        self.rules.mkdir()
        self.owner_file = self.rules / "native-owner.prop"
        self.owner_file.write_bytes(OWNER + b"\n")
        (self.rules / "applist.prop").write_bytes(RULE)
        self.packages.write_bytes(ROWS)
        self.device.write_bytes(CAPABILITY)

    def run_client(self, action, *args):
        return subprocess.run(
            [self.client, action, self.rules, *args], capture_output=True, timeout=3
        )

    def assert_closed(self, action="load", message=None):
        old = self.device.read_bytes()
        result = self.run_client(action)
        self.assertNotEqual(result.returncode, 0, result)
        self.assertEqual(old, self.device.read_bytes(), result)
        if message:
            self.assertIn(message, result.stderr)

    def test_wire_order(self):
        for action, prefix, args in (
            ("check", b"?check\n", ()),
            ("load", b"", ()),
            ("adapt-load", b"?adapt\t*\n", ()),
            ("adapt-load", b"?adapt\tcom.example.*\n", ("com.example.*",)),
        ):
            with self.subTest(action=action, prefix=prefix):
                self.device.write_bytes(CAPABILITY)
                result = self.run_client(action, *args)
                self.assertEqual(result.returncode, 0, result.stderr)
                expected = prefix + NATIVE_DIRECTIVE + b"4\t" + RULE
                self.assertEqual(self.device.read_bytes()[: len(expected)], expected)

    def test_dump_preserves_rule_only_abi(self):
        self.packages.unlink()
        for action in ("dump", "dump-compact"):
            with self.subTest(action=action):
                result = self.run_client(action)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual(result.stdout, b"4\t" + RULE)
        self.assertEqual(self.device.read_bytes(), CAPABILITY)

    def test_no_owner_preserves_legacy_shape(self):
        self.owner_file.unlink()
        self.packages.unlink()
        (self.rules / "applist.prop").write_bytes(OWNER + b"=0-7\n")
        self.device.write_bytes(b"rules=0\nprofile_wire=1\n")
        result = self.run_client("load")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(self.device.read_bytes(), b"4\t" + OWNER + b"=0-7\n")

    def test_native_rule_requires_owner(self):
        self.owner_file.unlink()
        self.assert_closed(message=b"Native selector requires native-owner.prop")

    def test_native_shared_profile_requires_owner(self):
        self.owner_file.unlink()
        (self.rules / "applist.prop").write_bytes(OWNER + b"=0-7\n")
        (self.rules / "app_profile_rules.profiles").write_bytes(
            b"@profile 1\n{GTA5.exe}=6-7\n@use 1 native:gta5.exe\n"
        )
        self.assert_closed(message=b"Native selector requires native-owner.prop")

    def test_capability_must_be_exact_complete_line(self):
        for capability in (
            b"profile_wire=1\n",
            b"other_native_payload_v1=1\n",
            b"native_payload_v1=10\n",
            b"native_payload_v1=1",
        ):
            for action in ("check", "load", "adapt-load"):
                with self.subTest(capability=capability, action=action):
                    self.device.write_bytes(capability)
                    self.assert_closed(action, b"lacks native_payload_v1=1")

    def test_shared_duplicate_missing_or_wrong_uid(self):
        for rows in (
            ROWS + b"com.example.shared 10042 other fields\n",
            b"com.example.shared 10042 other fields\n" + ROWS,
            ROWS + OWNER_ROW,
            OWNER_ROW.replace(b"10042", b"1000"),
            OWNER_ROW.replace(b"10042", b"-10042"),
            OWNER_ROW.replace(b"10042", b"4294967296"),
            ROWS.replace(OWNER_ROW, b""),
            ROWS + b"com.example.malformed invalid_uid\n",
        ):
            with self.subTest(rows=rows):
                self.packages.write_bytes(rows)
                self.assert_closed(message=b"Cannot resolve a unique app UID")

    def test_strict_owner_file(self):
        for owner in (
            b"",
            b"com.example\ncom.example.other\n",
            OWNER + b"\t10042\n",
            b"com..example\n",
            b"com.9example\n",
            b"com.example\0\n",
        ):
            with self.subTest(owner=owner):
                self.owner_file.write_bytes(owner)
                self.assert_closed(message=b"exactly one Android package name")

    def test_crlf_owner_file(self):
        self.owner_file.write_bytes(OWNER + b"\r\n")
        result = self.run_client("load")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertTrue(self.device.read_bytes().startswith(NATIVE_DIRECTIVE))

    def test_owner_symlink_fails_closed(self):
        self.owner_file.unlink()
        self.owner_file.symlink_to(self.rules / "not-present")
        self.assert_closed(message=b"native-owner.prop")

    def test_no_rules_with_owner(self):
        (self.rules / "applist.prop").write_bytes(b"# empty\n")
        self.assert_closed(message=b"No rules")


if __name__ == "__main__":
    unittest.main()
