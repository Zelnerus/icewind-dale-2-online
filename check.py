import sys
from settings import settings
import hashlib
from pathlib import Path

GAME = "d5a2e6347af30c7d7a87f341aae78a3302614fd25075827b9eadd2f07aacc878"
MODDED = "6025d05932ca33e93a82d79a52cb23dafbbe82d72429c3d00a071a8ec6c35020"


def check(source):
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
    if sha not in (GAME, MODDED) or missing:
        raise SystemExit("Unsupported build or missing data. No changes made.")
    if sha == GAME and (source / "widescreen").exists():
        raise SystemExit("Existing widescreen folder. Use a fresh game copy.")
    return sha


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
DLL = "b4e66216c880d450d64907389b1fd83bc9e6e6447a841340fb70cf9e8a0f8a48"
DDRAW = "85e0f7d530dfda134793a57cb3e76b0287dcc96892ee57162dd68f47283b03a9"
SHADER = "Shaders/interpolation/lanczos2-sharp.glsl"
SHADER_HASH = "31ce41ff6aea6269a36d0b805f651a95646dceb2462b5212e366d39b2d9a8a3d"


def digest(path):
    if not path.is_file():
        return None
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def plan(source):
    wide = check(source) == MODDED
    network = digest(source / "dplayx.dll")
    if network not in (DLL, None):
        raise SystemExit("Unknown dplayx.dll. Check installed networking mods.")
    renderer = digest(source / "ddraw.dll")
    if renderer not in (DDRAW, None):
        raise SystemExit("Unknown ddraw.dll. Check installed graphics mods.")
    jobs = set()
    if not network:
        jobs.add("online")
    if (
        not renderer
        or not (source / "ddraw.ini").is_file()
        or digest(source / SHADER) != SHADER_HASH
    ):
        jobs.add("graphics")
    if settings(source):
        jobs.add("settings")
    if not wide:
        jobs.update(("wide", "hud"))
    for name, (old, new) in HUD.items():
        current = digest(source / "Override" / name)
        if current is None:
            if wide:
                jobs.update(("rebuild", "hud"))
        elif not wide or current not in (old, new):
            raise SystemExit(
                "Unknown HUD files. Other interface mods may be installed."
            )
        elif current == old:
            jobs.add("hud")
    print("Required:", ", ".join(sorted(jobs)) or "none")
    return jobs


if __name__ == "__main__":
    plan(
        Path(
            sys.argv[1]
            if len(sys.argv) > 1
            else input("IWD2 game folder: ").strip().strip('"')
        )
    )
