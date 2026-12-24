from dataclasses import dataclass, field
import hashlib
from pathlib import Path
import sys

from settings import settings

# Classic Icewind Dale II 2.01.101615
GAME = "d5a2e6347af30c7d7a87f341aae78a3302614fd25075827b9eadd2f07aacc878"
MODDED = "6025d05932ca33e93a82d79a52cb23dafbbe82d72429c3d00a071a8ec6c35020"

# Icewind Dale II ReBuild (19.07.26 / GOG LAA + IWD2EE 3.4.2)
REBUILD_GAME = "d3c3c0609400b605ac635bdedd43c41423a009724922a030ae8c9f8f5e41b770"
REBUILD_MODDED = "f54ca54c486252c1affb4bde3fe6c659a2688fdd1974418cbb8e4a33c5bdf6b0"

HUD = {
    "GACTN118.mos": (
        "1d12f0fc552d5e5d91f3fbbd7d16f19963ab58b99a98bc7f173d733638bc05c9",
        "baeac00e4972cf9101dd102da569b14e073982d47eade1ca675377e8baafc04a",
    ),
    "GCOMM118.mos": (
        "7ce51c00a148d9f145c54a9747cf590e60630320fc1a4160cb125591f5164dc3",
        "ae70ecfda8216aee694a781590f1985536705996802bb4db7414a0f62b703451",
    ),
    "GCOMM128.mos": (
        "8d524107be116885ffeed0b592c5a44d9dede6179592606e7779708620b31360",
        "15e14853e3f6a8d51946137be5b200cfbac07a32ad6c99c9bc92fb5e2a69077d",
    ),
    "GMWDMMB0.mos": (
        "2404a9b40d656ca40dfe35714725a900ca73be4610641507c074c0d36ce77351",
        "e1d7c13a4a5fd9b978f027affecccb8ed051a0d8d6f3892de6cf01c3942a02e7",
    ),
    "GMWDSLB0.mos": (
        "90dcf7f0d28da5e277fbb80c751e5fa8484f037769197528dd96b2b99d327c75",
        "d04583186bd1b54048ff668aae63ee2524640914fcfb42c4c3be242cc02ae1bb",
    ),
    "GUCONTB0.mos": (
        "ef1fff14fb9b494687413078e5e9891266e50263afd40b86c03c7a78ddacd0d4",
        "4d74779777a3fee959341f048685788b2606df7fe2df5e13f45a0c71c6fd2987",
    ),
    "GUDEATH0.mos": (
        "df82f0e6f4550ae1f73c675ff9e4d5842400e1793e02792f53cad84d001edb93",
        "4e4f59f7a1f47d94134227b521f26c2e759b0b6aa6695cf266d72e119a205ed9",
    ),
    "guiw10.chu": (
        "413da16f02e5a0850b8019d12bc149bf95c591422eb753093ad7ac126a5f9946",
        "0e1aae6c1a9ee9dac5c51edd2c20b896c07012ba3cd8fb25f25315e1143ffc7a",
    ),
    "GUWBTP30.mos": (
        "8489450a1ee3a2fd9e93543f0609194b24e976bdd86dd8bd77b87ec2d4d540e1",
        "c86fbf4d7a8fa021b2ddfdfbf1aa7a5f2337cf368424788b49b4e41b93439324",
    ),
}

REBUILD_PRE_WIDE_HUD = {
    "GCOMM118.mos": "ef5e42114f0e009c4360bd0c7c14591c0dcb7190944e7a4b5c5a9e15b31e2143",
    "GCOMM128.mos": "72ac5ed94b2237a9348cd1bfb0f3c680e5f87d50f1c20b7cf4202d7787a6d439",
}

REBUILD_HUD = {
    **HUD,
    "GCOMM118.mos": (
        "60204ecfbb9d3988ac895ac4ee06b8e246489c55786b2c6116aab7f743243103",
        "d1a2c1021669c02b3be35c57735c2a6a65337067bbbfd63b062e06073feb1315",
    ),
    "GCOMM128.mos": (
        "ff7161b36a6c6be78d4a5dd054e8ce9b763b7854c129a9a2571c02d0a9e61b9a",
        "919272566312cf879801c66c4e6846e0556ec95373cc72aafd45e69b7395f765",
    ),
}

DLL = "b4e66216c880d450d64907389b1fd83bc9e6e6447a841340fb70cf9e8a0f8a48"
DDRAW = "85e0f7d530dfda134793a57cb3e76b0287dcc96892ee57162dd68f47283b03a9"
REBUILD_DDRAW = "7fa0770e930f21640241c0f375bf8f422cb5303d2e06a30e9162ef0dad955d77"
KNOWN_DDRAW = (DDRAW, REBUILD_DDRAW)
SHADER = "Shaders/interpolation/lanczos2-sharp.glsl"
SHADER_HASH = "31ce41ff6aea6269a36d0b805f651a95646dceb2462b5212e366d39b2d9a8a3d"

FULLHD_JOBS = frozenset({"graphics", "settings", "wide", "rebuild", "hud"})
ONLINE_JOBS = frozenset({"online"})


@dataclass
class BuildInfo:
    profile: str  # "classic" | "rebuild" | "unknown"
    sha: str
    wide: bool
    jobs: set = field(default_factory=set)
    risky: bool = False
    warnings: list = field(default_factory=list)
    launcher: str = "IWD2.exe"


def digest(path):
    if not path.is_file():
        return None
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def hud_table(profile):
    return REBUILD_HUD if profile == "rebuild" else HUD


def expected_modded(profile):
    if profile == "classic":
        return MODDED
    if profile == "rebuild":
        return REBUILD_MODDED
    return None


def check(source, allow_unknown=False):
    exe = source / "IWD2.exe"
    if not exe.is_file():
        raise SystemExit("IWD2.exe missing. Select the game folder.")
    sha = digest(exe)
    print("IWD2.exe SHA-256:", sha)
    print("Bytes:", exe.stat().st_size)
    missing = []
    for name in ("icewind2.ini", "CHITIN.KEY", "dialog.tlk", "Data", "CD2/Data"):
        path = source / name
        ok = any(path.glob("*.bif")) if name.endswith("Data") else path.is_file()
        print(name, "OK" if ok else "MISSING")
        if not ok:
            missing.append(name)
    if missing:
        raise SystemExit("Unsupported build or missing data. No changes made.")
    known = sha in (GAME, MODDED, REBUILD_GAME, REBUILD_MODDED)
    if not known and not allow_unknown:
        raise SystemExit("Unsupported build or missing data. No changes made.")
    if sha in (GAME, REBUILD_GAME) and (source / "widescreen").exists():
        if not allow_unknown:
            raise SystemExit("Existing widescreen folder. Use a fresh game copy.")
    return sha


def inspect(source, allow_unknown=True):
    sha = check(source, allow_unknown=allow_unknown)
    warnings = []
    launcher = "IWD2EE.exe" if (source / "IWD2EE.exe").is_file() else "IWD2.exe"

    if sha in (GAME, MODDED):
        profile = "classic"
        wide = sha == MODDED
    elif sha in (REBUILD_GAME, REBUILD_MODDED):
        profile = "rebuild"
        wide = sha == REBUILD_MODDED
    else:
        profile = "unknown"
        wide = (source / "widescreen").exists() or (source / "Override" / "guiw10.chu").is_file()
        warnings.append("unknown_exe")

    if sha in (GAME, REBUILD_GAME) and (source / "widescreen").exists():
        warnings.append("existing_widescreen")

    network = digest(source / "dplayx.dll")
    if network not in (DLL, None):
        if not allow_unknown:
            raise SystemExit("Unknown dplayx.dll. Check installed networking mods.")
        warnings.append("unknown_dplayx")

    renderer = digest(source / "ddraw.dll")
    if renderer not in (*KNOWN_DDRAW, None):
        if not allow_unknown:
            raise SystemExit("Unknown ddraw.dll. Check installed graphics mods.")
        warnings.append("unknown_ddraw")

    jobs = set()
    if network != DLL:
        jobs.add("online")
    if (
        renderer not in KNOWN_DDRAW
        or not (source / "ddraw.ini").is_file()
        or digest(source / SHADER) != SHADER_HASH
    ):
        jobs.add("graphics")
    if settings(source):
        jobs.add("settings")
    if not wide:
        jobs.update(("wide", "hud"))

    table = hud_table(profile)
    pre_allowed = REBUILD_PRE_WIDE_HUD if profile == "rebuild" else {}
    for name, (old, new) in table.items():
        current = digest(source / "Override" / name)
        if current is None:
            if wide:
                jobs.update(("rebuild", "hud"))
        elif not wide:
            if current != pre_allowed.get(name):
                if not allow_unknown:
                    raise SystemExit(
                        "Unknown HUD files. Other interface mods may be installed."
                    )
                if "unknown_hud" not in warnings:
                    warnings.append("unknown_hud")
        elif current not in (old, new):
            if not allow_unknown:
                raise SystemExit(
                    "Unknown HUD files. Other interface mods may be installed."
                )
            if "unknown_hud" not in warnings:
                warnings.append("unknown_hud")
            jobs.add("hud")
        elif current == old:
            jobs.add("hud")

    risky = profile == "unknown" or bool(warnings)
    print("Profile:", profile, "(risky)" if risky else "(verified)")
    print("Required:", ", ".join(sorted(jobs)) or "none")
    return BuildInfo(
        profile=profile,
        sha=sha,
        wide=wide,
        jobs=jobs,
        risky=risky,
        warnings=warnings,
        launcher=launcher,
    )


def plan(source, allow_unknown=False):
    return inspect(source, allow_unknown=allow_unknown).jobs


if __name__ == "__main__":
    inspect(
        Path(
            sys.argv[1]
            if len(sys.argv) > 1
            else input("IWD2 game folder: ").strip().strip('"')
        )
    )
