"""Exercise the 36823 record reader without a game installation or save files."""
import importlib.util
import json
from pathlib import Path
import sys
from types import SimpleNamespace
import unittest
from unittest.mock import patch


def check(ok, msg="invalid"):
    if not ok:
        raise ValueError(msg)


path = Path(__file__).resolve().parents[1] / "data/bag23/carry.py"
spec = importlib.util.spec_from_file_location("inventory", path)
reader = importlib.util.module_from_spec(spec)
stub = SimpleNamespace(check=check, json=json, Save=None, save_folders=None,
                       atomic=None, sha=None, u=None, os=None, struct=None, datetime=None)
with patch.dict(sys.modules, engine=stub), patch.object(sys, "path", list(sys.path)):
    spec.loader.exec_module(reader)


def equipment(affixes, gems, weapon):
    head = bytes(23) + bytes([1, 8 * affixes + 2 if affixes else 4])
    mods = bytes(range(1, 13)) * affixes
    stones = bytes([8 * gems + 2 if gems else 4]) + bytes(range(1, 21)) * gems
    tail = bytes(27) + b"\1" + bytes(8)
    suffix = b"\1\x42" + bytes(92) if weapon else bytes(6)
    return head + mods + stones + tail + suffix


class Inventory(unittest.TestCase):
    def test_independent_counts(self):
        for affixes in range(6):
            for gems in range(5):
                for weapon in (False, True):
                    with self.subTest(affixes=affixes, gems=gems, weapon=weapon):
                        row = equipment(affixes, gems, weapon)
                        plain = equipment(0, 0, False)
                        buf = plain + row + plain
                        end = reader.record_end(buf, len(plain), 1)
                        self.assertEqual(end, len(plain) + len(row))
                        self.assertEqual(reader.record_end(buf, end, 2), len(buf))

    def test_reject_ambiguous_or_truncated_rows(self):
        row = equipment(5, 4, True)
        offset = 25 + 5 * 12
        for pos in range(len(row)):
            with self.assertRaises(ValueError):
                reader.record_end(row[:pos], 0, 0)
        for bad in (1, 3, 9, 42, 130, 255):
            with self.assertRaises(ValueError):
                reader.record_end(row[:offset] + bytes([bad]) + row[offset+1:], 0, 0)


if __name__ == "__main__":
    unittest.main()
