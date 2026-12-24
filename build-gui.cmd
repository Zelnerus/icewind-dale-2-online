@echo off
cd /d "%~dp0"
python -m PyInstaller --clean --exclude-module numpy --exclude-module PIL --collect-data customtkinter --noconfirm --onefile --windowed --name IWD2-Online-v1.2-Setup --add-data "bin/dplayx.dll:bin" setup_gui.py
