"""Regression tests. No game files or downloads required."""

import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
import check
import install
from settings import normalize, OPTIONS


class Settings(unittest.TestCase):
    def test_patch_preserves_unrelated_bytes(self):
        data = b";\xe0\r\n[ddraw]\r\ncustom=42\r\n[iwd2]\r\nInject_Resolution =1070x602 ; note\r\n[other]\r\nfullscreen=false\r\n"
        out = normalize(data, OPTIONS["ddraw.ini"])
        self.assertIn(b"Inject_Resolution =1920x1080 ; note\r\n", out)
        self.assertIn(b"custom=42\r\n", out)
        self.assertTrue(out.startswith(b";\xe0\r\n"))
        self.assertTrue(out.endswith(b"[other]\r\nfullscreen=false\r\n"))
        self.assertEqual(normalize(out, OPTIONS["ddraw.ini"]), out)

    def test_bad_ini(self):
        for data in (
            b"[ddraw]\nfullscreen=1\nFullScreen=0",
            b"[iwd2]\n[iwd2]\n",
            b"\x00bad",
        ):
            with self.assertRaises(SystemExit):
                normalize(data, OPTIONS["ddraw.ini"])


class Transactions(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.game = Path(folder.name) / "IWD2"
        self.game.mkdir()
        (self.game / "sample").write_bytes(b"untouched")

    def _info(self, jobs, profile="classic", risky=False):
        return check.BuildInfo(
            profile=profile, sha=check.GAME, wide=False, jobs=set(jobs), risky=risky
        )

    def test_failure_does_not_block_retry(self):
        with patch.object(
            install, "inspect", return_value=self._info({"online"})
        ), patch.object(install, "paths", side_effect=RuntimeError("test")):
            for _ in range(2):
                with self.assertRaisesRegex(RuntimeError, "test"):
                    install.install(self.game, want_fullhd=False, want_online=True)
                self.assertEqual(list(self.game.parent.iterdir()), [self.game])
                self.assertEqual((self.game / "sample").read_bytes(), b"untouched")

    def test_existing_folder_never_merged(self):
        dest = install.destination(self.game)
        dest.mkdir()
        with self.assertRaisesRegex(SystemExit, "Destination"):
            install.preflight(self.game, dest)

    def test_change_after_review(self):
        with patch.object(
            install, "inspect", return_value=self._info({"wide"})
        ), self.assertRaisesRegex(SystemExit, "Game changed"):
            install.install(self.game, expected={"online"})

    def test_noop_does_not_require_download(self):
        with patch.object(
            install, "inspect", return_value=self._info(set())
        ), patch.object(install, "download") as fetch:
            self.assertEqual(install.install(self.game), self.game.resolve())
            fetch.assert_not_called()

    def test_filter_jobs_checkboxes(self):
        all_j = {"online", "graphics", "settings", "wide", "hud"}
        self.assertEqual(install.filter_jobs(all_j, True, False), {"graphics", "settings", "wide", "hud"})
        self.assertEqual(install.filter_jobs(all_j, False, True), {"online"})
        self.assertEqual(install.filter_jobs(all_j, False, False), set())
