from pathlib import Path
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile

from hud import center
from settings import settings
from check import (
    inspect,
    expected_modded,
    hud_table,
    DLL,
    KNOWN_DDRAW,
    SHADER,
    SHADER_HASH,
    FULLHD_JOBS,
    ONLINE_JOBS,
    digest,
)

HERE = Path(__file__).resolve().parent


def verify(path, expected):
    if hashlib.sha256(path.read_bytes()).hexdigest() != expected:
        raise SystemExit(f"Unsupported version or checksum mismatch: {path}")


def download(tmp, url, checksum):
    file = tmp / url.split("/")[-1]
    subprocess.run(
        [
            str(Path(os.environ["SystemRoot"]) / "System32/curl.exe"),
            "--disable",
            "--connect-timeout",
            "15",
            "--max-time",
            "180",
            "-fSL",
            "--retry",
            "2",
            "--proto",
            "=https",
            "-o",
            str(file),
            "https://github.com/" + url,
        ],
        check=True,
        capture_output=True,
        creationflags=subprocess.CREATE_NO_WINDOW,
    )
    verify(file, checksum)
    with zipfile.ZipFile(file) as archive:
        archive.extractall(tmp)


def configure(game, tmp):
    if digest(game / "ddraw.dll") not in KNOWN_DDRAW:
        shutil.copyfile(tmp / "ddraw.dll", game / "ddraw.dll")
    if not (game / "cnc-ddraw config.exe").exists():
        shutil.copyfile(tmp / "cnc-ddraw config.exe", game / "cnc-ddraw config.exe")
    for shader in (tmp / "Shaders").rglob("*"):
        dest = game / shader.relative_to(tmp)
        if shader.is_file() and not dest.exists():
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(shader, dest)
    if digest(game / SHADER) != SHADER_HASH:
        shutil.copyfile(tmp / SHADER, game / SHADER)
    ini = (tmp / "ddraw.ini").read_bytes()
    for before, after in [
        (b"fullscreen=false", b"fullscreen=true"),
        (b"windowed=false", b"windowed=true"),
        (b"maintas=false", b"maintas=true"),
        (b"aspect_ratio=", b"aspect_ratio=16:9"),
        (b"catmull-rom-bilinear.glsl", b"lanczos2-sharp.glsl"),
        (b"inject_resolution=1070x602", b"inject_resolution=1920x1080"),
    ]:
        ini = ini.replace(before, after, 1)
    if not (game / "ddraw.ini").exists():
        (game / "ddraw.ini").write_bytes(ini)


def paths(game, target):
    import ctypes

    write = ctypes.windll.kernel32.WritePrivateProfileStringA
    path = str(game / "icewind2.ini").encode("mbcs", "strict")
    for section, key, value in [
        ("Alias", "HD0:", str(target) + "\\"),
        ("Alias", "CD1:", str(target / "Data") + "\\"),
        ("Alias", "CD2:", str(target / "CD2") + "\\"),
    ]:
        if not write(section.encode(), key.encode(), value.encode("mbcs"), path):
            raise OSError("Cannot update the copied icewind2.ini")


def patch_widescreen_core(core_path):
    """Wrap BCS decompile/compile in PATCH_TRY so IWD2EE/IEex custom scripts do not abort Widescreen."""
    txt = core_path.read_text(encoding="latin1")
    updated = re.sub(
        r"DECOMPILE_BCS_TO_BAF\s+REPLACE_TEXTUALLY[^\r\n]+\s+COMPILE_BAF_TO_BCS",
        lambda m: (
            "PATCH_TRY "
            + m.group(0)
            + " WITH DEFAULT PATCH_PRINT ~Skipping %SOURCE_RES%.BCS~ END"
        ),
        txt,
    )
    if updated != txt:
        core_path.write_text(updated, encoding="latin1")


def weidu(game):
    subprocess.run(
        [
            str(game / "setup-widescreen.exe"),
            "--noautoupdate",
            "--no-exit-pause",
            "--language",
            "0",
            "--force-install-list",
            "0",
        ],
        cwd=game,
        input=b"1920\n1080\ny\n",
        check=True,
        capture_output=True,
        creationflags=subprocess.CREATE_NO_WINDOW,
        timeout=240,
    )


def regenerate(game, tmp, profile):
    # Read unmodified resources via the copied INI aliases in an isolated WeiDU folder.
    for f in ("CHITIN.KEY", "IWD2.exe", "dialog.tlk", "icewind2.ini"):
        shutil.copyfile(game / f, tmp / f)
    (tmp / "Override").mkdir()
    core = tmp / "widescreen/core.tpa"
    script = core.read_bytes().split(b"INCLUDE ~widescreen/%lib%/get_dim")[0]
    core.write_bytes(
        script
        + b"""OUTER_SET x = 1920
OUTER_SET y = 1080
INCLUDE ~widescreen/lib/load_chu.tpa~
INCLUDE ~widescreen/lib/patch_chu.tpa~
INCLUDE ~widescreen/lib/patch_mos.tpa~
"""
    )
    weidu(tmp)
    (game / "Override").mkdir(exist_ok=True)
    table = hud_table(profile)
    for name, pair in table.items():
        dest = game / "Override" / name
        if not dest.exists():
            if profile != "unknown":
                verify(tmp / "Override" / name, pair[0])
            shutil.copyfile(tmp / "Override" / name, dest)


def destination(source):
    return source.with_name(source.name + "-Online-1.7")


def preflight(source, target):
    if os.path.lexists(target):
        raise SystemExit("Destination already exists")
    if not str(target).isascii() or len(str(target)) > 150:
        raise SystemExit("Use a short ASCII game path")
    size = 0
    for p in source.rglob("*"):
        info = p.lstat()
        if getattr(info, "st_file_attributes", 0) & 1024 or p.is_symlink():
            raise SystemExit("Linked folders or files")
        size += info.st_size
    if shutil.disk_usage(source.parent).free < size + 200_000_000:
        raise SystemExit("Insufficient disk space")
    return size


def filter_jobs(all_jobs, want_fullhd=True, want_online=True):
    allowed = set()
    if want_fullhd:
        allowed |= FULLHD_JOBS
    if want_online:
        allowed |= ONLINE_JOBS
    return all_jobs & allowed


def install(
    source,
    progress=lambda step: None,
    expected=None,
    want_fullhd=True,
    want_online=True,
    allow_unknown=True,
):
    progress(0)
    source = source.resolve(strict=True)
    info = inspect(source, allow_unknown=allow_unknown)
    jobs = filter_jobs(info.jobs, want_fullhd=want_fullhd, want_online=want_online)
    if expected is not None and jobs != expected:
        raise SystemExit("Game changed. Check again.")
    if not jobs:
        progress(6)
        return source
    if "online" in jobs:
        verify(HERE / "bin/dplayx.dll", DLL)
    target = destination(source)
    preflight(source, target)
    progress(1)
    with tempfile.TemporaryDirectory() as folder:
        tmp = Path(folder)
        if jobs & {"wide", "rebuild"}:
            download(
                tmp,
                "Gibberlings3/widescreen/releases/download/v3.08/widescreen-v3.08.zip",
                "698fa55405e7ed87732b8748bc03c42761eb5b5d7fbe3a798bc4f3dfa6acc05f",
            )
        if "graphics" in jobs:
            download(
                tmp,
                "FunkyFr3sh/cnc-ddraw/releases/download/v7.1.0.0/cnc-ddraw.zip",
                "0b13ab89a64c9918189b1dadd449ef6ed3cb3b7b19cabd96d8adbd95505bb908",
            )
        progress(2)
        with tempfile.TemporaryDirectory(prefix="iwd-", dir=source.parent) as stage:
            game = Path(stage) / "game"
            shutil.copytree(
                source,
                game,
                ignore=shutil.ignore_patterns(
                    "*.log", "*.zip", "cache", "temp", "tempsave"
                ),
            )
            progress(3)
            if "graphics" in jobs:
                configure(game, tmp)
            if want_fullhd:
                settings(game, apply=True)
            paths(game, game)
            if "wide" in jobs:
                ws_dst = game / "widescreen"
                if ws_dst.exists():
                    shutil.rmtree(ws_dst)
                shutil.copytree(tmp / "widescreen", ws_dst)
                if info.profile != "classic":
                    patch_widescreen_core(ws_dst / "core.tpa")
                shutil.copyfile(
                    tmp / "setup-widescreen.exe", game / "setup-widescreen.exe"
                )
                weidu(game)
            if want_fullhd and info.profile != "unknown":
                verify(game / "IWD2.exe", expected_modded(info.profile))
            progress(4)
            if "rebuild" in jobs:
                regenerate(game, tmp, info.profile)
            if "hud" in jobs:
                center(
                    game / "Override",
                    table=hud_table(info.profile) if info.profile != "unknown" else {},
                )
            progress(5)
            if "online" in jobs:
                shutil.copyfile(HERE / "bin/dplayx.dll", game / "dplayx.dll")
            post_info = inspect(game, allow_unknown=allow_unknown)
            remaining = filter_jobs(
                post_info.jobs, want_fullhd=want_fullhd, want_online=want_online
            )
            if info.profile == "unknown":
                remaining -= {"hud"}
            if remaining:
                raise RuntimeError("Incomplete installation")
            (game / "IWD2-Online-Version.txt").write_text(
                f"IWD2 Online v1.6 ({info.profile})\n", encoding="ascii"
            )
            if "online" in jobs:
                verify(game / "dplayx.dll", DLL)
            paths(game, target)
            if os.path.lexists(target):
                raise SystemExit("Destination already exists")
            game.rename(target)
    progress(6)
    return target


if __name__ == "__main__":
    install(
        Path(
            sys.argv[1]
            if len(sys.argv) > 1
            else input("IWD2 game folder: ").strip().strip('"')
        )
    )
