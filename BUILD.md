# Build and verification

Use a Windows x64 machine with Python 3.11 and Tk. Run from the repository root in an isolated Python environment.

```bat
python -m pip install customtkinter==5.2.2 pillow==10.3.0 pyinstaller==6.22.3
python setup_gui.py
build-gui.cmd
```

The build writes a windowed one-file executable to `dist`. A Python-only preflight is available via `Check.cmd`. For a terminal installation use `Install.cmd`. Run either script outside the game directory. Neither requires the GUI library.

## Networking

With Tiny C Compiler for Windows on PATH and its x86 system import definitions available, run `src\build.cmd`. It produces `src\dplayx.dll` and the two-process test. Compare the DLL hash with the pinned value in `check.py`. The build does not overwrite the shipped DLL. Toolchain changes may change the hash.

Run `test_net_e2e.exe host` then `test_net_e2e.exe client` from two consoles in `src`. Both should exit with code 0. The test opens a listener and may write local configuration and logs. Run on a trusted network.

## Layout

- `check.py` gates installation on the known executable and local data folders.
- `install.py` pins both upstream ZIPs by SHA-256 and checks the resulting game executable.
- `hud.py` expects Widescreen 3.08 at 1920×1080. It moves the central artwork seven 64-pixel tiles and shifts controls by the same amount.
- `setup_gui.py` keeps installation work off the UI thread. Error prompts contain selected diagnostics and no raw logs.

Never commit the game directory, a patched game executable, saves or logs. Review all release artifacts before tagging.

## Regression checks

Run `python -m unittest test_install test_components` for file and component checks. On Windows, run `python smoke_gui.py` in a separate process to test the bilingual UI with a simulated installer and clipboard.
