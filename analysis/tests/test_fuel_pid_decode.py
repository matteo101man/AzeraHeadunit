"""Meaningful captured-data tests; no adapter or vehicle I/O."""
import importlib.util
from pathlib import Path
import unittest

spec = importlib.util.spec_from_file_location("fuel_pid_decode", Path(__file__).parents[1] / "capabilities" / "fuel_pid_decode.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


def reply(payload, ecu="7E8"):
    return {"ecu": ecu, "payload": payload}


class FuelDecoderTests(unittest.TestCase):
    def test_supported_value(self):
        result = module.decode([reply("410000000001"), reply("412000020000"), reply("412F80")])[0]
        self.assertEqual(result["status"], "valid_captured_fuel")
        self.assertAlmostEqual(result["fuel_percent"], 50.1960784314)

    def test_empty_is_valid_zero(self):
        result = module.decode([reply("410000000001"), reply("412000020000"), reply("412F00")])[0]
        self.assertEqual(result["fuel_percent"], 0)

    def test_block_absent(self):
        result = module.decode([reply("410000000000"), reply("412F80")])[0]
        self.assertIsNone(result["fuel_percent"])
        self.assertEqual(result["status"], "next_block_not_advertised")

    def test_fuel_absent(self):
        result = module.decode([reply("410000000001"), reply("412000000000")])[0]
        self.assertEqual(result["fuel_pid_advertised"], False)
        self.assertIsNone(result["next_read"])

    def test_missing_value_not_zero(self):
        result = module.decode([reply("410000000001"), reply("412000020000")])[0]
        self.assertIsNone(result["fuel_percent"])
        self.assertEqual(result["next_read"], "012F")

    def test_separate_ecus(self):
        result = module.decode([reply("410000000001"), reply("412000020000", "7E9"), reply("412F80", "7E9")])
        self.assertTrue(all(item["fuel_percent"] is None for item in result))
        self.assertEqual(result[0]["next_read"], "0120")

    def test_malformed_or_negative_rejected(self):
        for payload in ("NO DATA", "412F", "412F8000", "7F0112", "7E8 03 41 2F 80", "412F8G"):
            with self.subTest(payload=payload), self.assertRaises(ValueError):
                module.decode([reply(payload)])

    def test_conflicting_snapshot(self):
        with self.assertRaises(ValueError):
            module.decode([reply("412F00"), reply("412FFF")])


if __name__ == "__main__":
    unittest.main()
