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

    def scan(self, allow_unknown=False):
        with patch.object(check, "check", return_value=self.exe), patch.object(
            check, "digest", side_effect=lambda p: self.files.get(p.name)
        ), patch.object(check, "settings", return_value=False), patch.object(
            Path,
            "is_file",
            autospec=True,
            side_effect=lambda self_p: self_p.name in self.files or self_p.name == "ddraw.ini",
        ):
            return check.inspect(Path("sample"), allow_unknown=allow_unknown)

    def test_complete_classic(self):
        info = self.scan()
        self.assertEqual(info.profile, "classic")
        self.assertFalse(info.risky)
        self.assertEqual(info.jobs, set())

    def test_partial_hud(self):
        self.files["guiw10.chu"] = check.HUD["guiw10.chu"][0]
        self.assertEqual(self.scan().jobs, {"hud"})
        del self.files["GCOMM118.mos"]
        self.assertEqual(self.scan().jobs, {"hud", "rebuild"})

    def test_only_network_missing(self):
        del self.files["dplayx.dll"]
        self.assertEqual(self.scan().jobs, {"online"})

    def test_online_only(self):
        self.exe = check.GAME
        for name in check.HUD:
            del self.files[name]
        self.assertEqual(self.scan().jobs, {"wide", "hud"})

    def test_unknown_mod_strict_rejects(self):
        for name in ("dplayx.dll", "ddraw.dll", "guiw10.chu"):
            with patch.dict(self.files, {name: "unknown"}), self.assertRaises(
                SystemExit
            ):
                self.scan(allow_unknown=False)

    def test_unknown_build_risky_allowed(self):
        self.exe = "deadbeef" * 8
        for name in check.HUD:
            del self.files[name]
        del self.files["dplayx.dll"]
        info = self.scan(allow_unknown=True)
        self.assertEqual(info.profile, "unknown")
        self.assertTrue(info.risky)
        self.assertIn("unknown_exe", info.warnings)
        self.assertIn("online", info.jobs)
        self.assertIn("wide", info.jobs)

    def test_rebuild_fresh_detected(self):
        self.exe = check.REBUILD_GAME
        self.files = {
            "ddraw.dll": check.REBUILD_DDRAW,
            Path(check.SHADER).name: check.SHADER_HASH,
            **check.REBUILD_PRE_WIDE_HUD,
        }
        with patch.object(check, "check", return_value=self.exe), patch.object(
            check, "digest", side_effect=lambda p: self.files.get(p.name)
        ), patch.object(check, "settings", return_value=True), patch.object(
            Path, "is_file", return_value=True
        ):
            info = check.inspect(Path("sample"), allow_unknown=True)
        self.assertEqual(info.profile, "rebuild")
        self.assertFalse(info.risky)
        self.assertEqual(info.launcher, "IWD2EE.exe")
        self.assertEqual(info.jobs, {"online", "settings", "wide", "hud"})

    def test_rebuild_complete_detected(self):
        self.exe = check.REBUILD_MODDED
        self.files = {name: pair[1] for name, pair in check.REBUILD_HUD.items()}
        self.files.update(
            {
                "dplayx.dll": check.DLL,
                "ddraw.dll": check.REBUILD_DDRAW,
                Path(check.SHADER).name: check.SHADER_HASH,
            }
        )
        with patch.object(check, "check", return_value=self.exe), patch.object(
            check, "digest", side_effect=lambda p: self.files.get(p.name)
        ), patch.object(check, "settings", return_value=False), patch.object(
            Path, "is_file", return_value=True
        ):
            info = check.inspect(Path("sample"), allow_unknown=True)
        self.assertEqual(info.profile, "rebuild")
        self.assertFalse(info.risky)
        self.assertEqual(info.jobs, set())
