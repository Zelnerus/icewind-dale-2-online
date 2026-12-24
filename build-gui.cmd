@echo off
cd /d "%~dp0"
python -m PyInstaller --clean --exclude-module numpy --icon skin/icewind.ico --add-data "skin:skin" --collect-data customtkinter --noconfirm --onefile --windowed --name IWD2-Online-v1.5-Setup --add-data "bin/dplayx.dll:bin" setup_gui.py
