<div align="center">

# ❄ Icewind Dale II Online · v1.8

[![Download Installer v1.8](https://img.shields.io/badge/⬇_Download_Installer-v1.8_Windows_x64-1f6feb?style=for-the-badge)](https://github.com/Zelnerus/icewind-dale-2-online/raw/refs/tags/v1.8/download/IWD2-Online-v1.8-Setup.exe)
&nbsp;
[![VirusTotal](https://img.shields.io/badge/VirusTotal-Scan_v1.8-394EFF?style=for-the-badge&logo=virustotal&logoColor=white)](https://www.virustotal.com/gui/file/c4aab5623b2c68215c03f23333d6fd6026d89acc2994ea324fc82febb48ac9a8/detection)

[![Main Page](https://img.shields.io/badge/🏠_Main_Page-Главная-245680?style=for-the-badge)](README.md)
&nbsp;
[![Инструкция на русском](https://img.shields.io/badge/🇷🇺_Инструкция-Русский-2ea44f?style=for-the-badge)](README.ru.md)
&nbsp;
[![Telegram](https://img.shields.io/badge/Telegram-@z1rk3r-26A5E4?style=for-the-badge&logo=telegram&logoColor=white)](https://t.me/z1rk3r)

[Changelog](CHANGELOG.md) · [Verify SHA-256](SHA256SUMS.txt) · [Build from source](BUILD.md) · [Third-party notices](NOTICES.txt)

</div>

---

Host a TCP/IP co-op game on Windows 10/11 over a LAN or a shared Radmin VPN network without legacy DirectPlay issues. The installer creates a separate copy of Icewind Dale II with a native 1920×1080 widescreen viewport, a centered bottom interface, and/or single-port online multiplayer (`dplayx.dll`). Your original installation stays untouched.

<p align="center">
  <img src="docs/screenshots/installer-en.png" alt="Icewind Dale II Online installer (English UI)" width="760" />
</p>

> **Bring your own game.** This unofficial mod contains no game executable, maps or saves. The Windows installer is unsigned. [Verify its SHA-256](SHA256SUMS.txt) or [run from source](BUILD.md).

## Start a party

1. Close the game. Each player downloads the same installer and prepares a short writable ASCII path such as `C:\Games\IWD2`. Allow space for a second copy and an internet connection for the two external mods.
2. Run `IWD2-Online-v1.8-Setup.exe` and click **Browse for folder** to select the folder containing `IWD2.exe`. The installer **checks your build automatically** right after selection:
   - `✓ Build 2.01.101615` — verified classic build.
   - `✓ ReBuild (19.07.26)` — verified ReBuild build.
   - `⚠ Unknown build (at your own risk)` — unlisted build; you can still try installing into a separate copy without touching the original.
3. Choose which components to install (**Full HD + centered HUD** and/or **Online multiplayer**) and click **Install in a copy** *(or **Install (at own risk)**)*. When setup finishes, click **Open folder** and start `IWD2.exe` (or `IWD2EE.exe` on ReBuild) from the new `-Online-1.8` folder.
4. Join the same trusted LAN or private VPN. In the game, choose **Game mode → Protocol → TCP/IP**.

| Host | Joining player |
| --- | --- |
| Choose **Create / Load Game → New Game**. Wait in the lobby. | Enter the host’s LAN or VPN IPv4 address under **Server Address** and select **Join**. Try `0` for automatic discovery. |

Use the same game build and mods on every PC. Keep sessions on trusted networks. This transport does not encrypt game traffic. The installer does not change firewall rules. If necessary, allow the new game executable on the trusted network for TCP and UDP port **27272**. No public port forwarding is needed for a shared LAN.

## Already have a partial setup?

Select your active game folder. The installer recognizes the v1.0 networking module and keeps its settings. On a known 1080p build it checks HUD files individually. Old panels are centered once, missing panels are regenerated from local resources, and a missing network module can be installed without repatching graphics. If the installed files and key video settings match, no files are copied or downloaded.

The check covers known files and selected video settings. The destination appears only after verification, so a failed copy does not block a retry. It does not test connectivity, firewall rules or every INI setting.

## Compatibility

| Input | Installer behavior |
| --- | --- |
| Tested Russian `2.01.101615` EXE and local `Data` + `CD2\Data` | Verified build — installs selected components into a sibling copy |
| Tested `ReBuild (19.07.26)` build (`iwd2.exe` + `IWD2EE.exe`) | Verified build — supports both Online and 1920×1080 centered HUD |
| Matching v1.0 online setup | Uses the same process, no intermediate patch required |
| Recognized widescreen executable | Keeps the EXE intact and checks each HUD resource and the network module |
| Different executable or other installed mods | Marked as unknown (**at your own risk**), still installable into a separate copy without touching the original |

The [checker](check.py) lists the exact accepted SHA-256 hashes. A match does not guarantee that other mods are compatible. Artwork and fonts retain their original pixel sizes. For rollback, launch the original game. Copy any new saves you want to keep before removing a modded folder.

### Technical notes on unlisted / custom builds

When `IWD2.exe` is not in the verified SHA-256 table, the installer still builds a separate `-Online-1.8` copy without touching your original installation:

- **Multiplayer (`dplayx.dll`):** patches the DirectPlay `CoCreateInstance` call site at `0x007A4DEC` (`FF 15 9C 75 84 00` → direct `CALL` hook, avoiding `cnc-ddraw` IAT hook conflicts). Works on most `v2.01` builds (GOG, localized editions, repacks) sharing this layout; if an older (`2.00`) or heavily altered NoCD EXE has different bytes, the hook is skipped safely.
- **Full HD `1920×1080` (`Widescreen v3.08` + `cnc-ddraw`):** wraps `.BCS` script recompilation in `PATCH_TRY` so custom mod scripts (e.g. IEex / `53IMPHRC.BCS`) do not abort patching. Conflicts are mainly possible if another widescreen mod or non-`cnc-ddraw` wrapper is already installed.
- **Centered HUD (`hud.py`, +448 px):** shifts standard 800 px bottom-bar `.MOS`/`.CHU` resources and hitboxes by `448 px` regardless of game language; incompatible only with custom UI overhauls that redesign the bottom bar.

## When something goes wrong

- **Installation failed** — read the message below the components. **Ask ChatGPT for help** opens a preview. Only **Copy for ChatGPT** changes the clipboard. Paste the text into a chat yourself if you want help. No report is sent automatically. AI suggestions may be wrong.
- **No lobby** — try the direct VPN address. Look in `iwd2_online.log` on both PCs for `Patched IWD2.exe call site`, then `HOST started session` or `Client successfully joined`. Redact IPs, player names and session names before sharing excerpts.
- **Different edition** — [open an issue](https://github.com/Zelnerus/icewind-dale-2-online/issues/new) with the hash, file size, language, distribution and failed step. Do not upload game files, keys or full logs.

## Credits & scope

The installer uses an illustrated background and a custom menu frame. The Windows icon comes from the original Icewind Dale II game. The game and its trademarks belong to their respective owners. This is an unofficial fan project.

The installer downloads verified releases of [Gibberlings Three Widescreen v3.08](https://github.com/Gibberlings3/widescreen/releases/tag/v3.08) and [cnc-ddraw v7.1.0.0](https://github.com/FunkyFr3sh/cnc-ddraw/releases/tag/v7.1.0.0). [The HUD script](hud.py) shifts the original panels and hitboxes together by 448 pixels. [The network module](src/iwd2_dplayx.c) implements the DirectPlay calls used by this build.

Online play was reported working on the original v1.0 setup. Local installation and generated files were verified on both classic `2.01.101615` and `ReBuild (19.07.26)`.

[Build instructions](BUILD.md) · [Third-party notices](NOTICES.txt)
