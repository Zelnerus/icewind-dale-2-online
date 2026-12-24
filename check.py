import sys
import hashlib
from pathlib import Path

GAME = "d5a2e6347af30c7d7a87f341aae78a3302614fd25075827b9eadd2f07aacc878"
MODDED = "6025d05932ca33e93a82d79a52cb23dafbbe82d72429c3d00a071a8ec6c35020"


def check(source):
    exe = source / "IWD2.exe"
    if not exe.is_file():
        raise SystemExit("IWD2.exe missing. Select the game folder.")
    sha = hashlib.sha256(exe.read_bytes()).hexdigest()
    print("IWD2.exe SHA-256:", sha)
    print("Bytes:", exe.stat().st_size)
    missing = []
    for name in ("icewind2.ini", "CHITIN.KEY", "dialog.tlk", "Data", "CD2/Data"):
        path = source / name
        ok = any(path.glob("*.bif")) if name.endswith("Data") else path.is_file()
        print(name, "OK" if ok else "MISSING")
        if not ok:
            missing.append(name)
    if sha == MODDED:
        raise SystemExit("Widescreen EXE detected. Do not patch twice.")
    if sha != GAME or missing:
        raise SystemExit("Unsupported build or missing data. No changes made.")
    if (source / "widescreen").exists():
        raise SystemExit("Existing widescreen folder. Use a fresh game copy.")
    print("Supported EXE and layout. Other mods have not been checked.")


if __name__ == "__main__":
    check(
        Path(
            sys.argv[1]
            if len(sys.argv) > 1
            else input("IWD2 game folder: ").strip().strip('"')
        )
    )
