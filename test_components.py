"""Run python -m unittest test_components on any machine. No game files required."""

import unittest
from pathlib import Path
from unittest.mock import patch
import check


class Components(unittest.TestCase):
    def setUp(self):
        self.files = {name: pair[1] for name, pair in check.HUD.items()}
        self.files.update(
            {
                "dplayx.dll": check.DLL,
                "ddraw.dll": check.DDRAW,
                Path(check.SHADER).name: check.SHADER_HASH,
            }
        )
        self.exe = check.MODDED

    def scan(self):
        with patch.object(check, "check", return_value=self.exe), patch.object(
            check, "digest", side_effect=lambda p: self.files.get(p.name)
        ), patch.object(check, "settings", return_value=False), patch.object(
            Path, "is_file", return_value=True
        ):
            return check.plan(Path("sample"))

    def test_complete(self):
        self.assertEqual(self.scan(), set())

    def test_partial_hud(self):
        self.files["guiw10.chu"] = check.HUD["guiw10.chu"][0]
        self.assertEqual(self.scan(), {"hud"})
        del self.files["GCOMM118.mos"]
        self.assertEqual(self.scan(), {"hud", "rebuild"})

    def test_only_network_missing(self):
        del self.files["dplayx.dll"]
        self.assertEqual(self.scan(), {"online"})

    def test_online_only(self):
        self.exe = check.GAME
        for name in check.HUD:
            del self.files[name]
        self.assertEqual(self.scan(), {"wide", "hud"})

    def test_unknown_mod(self):
        for name in ("dplayx.dll", "ddraw.dll", "guiw10.chu"):
            with patch.dict(self.files, {name: "unknown"}), self.assertRaises(
                SystemExit
            ):
                self.scan()
