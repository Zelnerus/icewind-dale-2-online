@echo off
cd /d "%~dp0"
tcc -m32 -shared iwd2_dplayx.c -o dplayx_raw.dll -lws2_32 -lole32 -luser32 || exit /b 1
python fix_dplay_ordinals.py || exit /b 1
tcc -m32 test_net_e2e.c dplayx.dll -lole32 -o test_net_e2e.exe || exit /b 1
certutil -hashfile dplayx.dll SHA256
