<div align="center">

# ❄ Icewind Dale II Online

**DirectPlay multiplayer fix (LAN / Radmin VPN) & 1920×1080 widescreen centered HUD for Windows 10/11**
<br>
**Игра по сети и кооператив (DirectPlay / Radmin VPN) + широкоформатный мод Full HD 1920×1080 для Windows 10/11**

![Windows](https://img.shields.io/badge/Windows-10%20%2F%2011%20x64-245680) ![Classic](https://img.shields.io/badge/2.01.101615-Verified-2ea44f) ![ReBuild](https://img.shields.io/badge/ReBuild_19.07.26-Verified-2ea44f) ![Other](https://img.shields.io/badge/Other_builds-At_your_own_risk-b86b27) ![HUD](https://img.shields.io/badge/1920×1080-Centered_HUD-177767)

<br>

[![Download Installer v1.7](https://img.shields.io/badge/⬇_Download_Installer-v1.7_Windows_x64-1f6feb?style=for-the-badge)](https://github.com/Zelnerus/icewind-dale-2-online/raw/refs/tags/v1.7/download/IWD2-Online-v1.7-Setup.exe)
&nbsp;
[![VirusTotal](https://img.shields.io/badge/VirusTotal-Scan_v1.7-394EFF?style=for-the-badge&logo=virustotal&logoColor=white)](https://www.virustotal.com/gui/file/f84029777b8fd9b700f1308ebae302e32eda200cea09fa19f866617ad5007fb8/detection)

[![Инструкция целиком · Русский](https://img.shields.io/badge/🇷🇺_Инструкция_целиком-Русский-2ea44f?style=for-the-badge)](README.ru.md)
&nbsp;
[![Full Guide · English](https://img.shields.io/badge/🇬🇧_Full_Guide-English-365372?style=for-the-badge)](README.en.md)
&nbsp;
[![Telegram](https://img.shields.io/badge/Telegram-@z1rk3r-26A5E4?style=for-the-badge&logo=telegram&logoColor=white)](https://t.me/z1rk3r)

[Changelog](CHANGELOG.md) · [SHA-256](SHA256SUMS.txt) · [Build from source](BUILD.md) · [Third-party notices](NOTICES.txt)

</div>

---

### Installer preview / Скриншоты установщика

<table>
  <tr>
    <td align="center" width="50%">
      <img src="docs/screenshots/installer-ru.png" alt="Icewind Dale II Online installer — Russian UI (2.01.101615)" />
      <br><sub><b>Русский интерфейс</b> · Классическая сборка 2.01.101615</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/screenshots/installer-en.png" alt="Icewind Dale II Online installer — English UI (ReBuild 19.07.26)" />
      <br><sub><b>English UI</b> · ReBuild (19.07.26)</sub>
    </td>
  </tr>
</table>

### Supported builds / Поддерживаемые сборки

| Build / Сборка | Status / Статус | Notes / Примечание |
| --- | --- | --- |
| **Classic `2.01.101615`** | ✅ Verified / Проверено | Full HD 1920×1080 + centered HUD + Online multiplayer (`IWD2.exe`) |
| **`ReBuild (19.07.26)`** | ✅ Verified / Проверено | Full HD 1920×1080 + centered HUD + Online multiplayer (`IWD2EE.exe`) |
| **Other / unknown IWD2 build**<br>*(другая или неуказанная версия)* | ⚠️ At your own risk<br>*(на свой страх и риск)* | You can still try installing — the installer warns you and creates a separate `-Online-1.7` copy without touching your original game.<br>Можно попробовать поставить и без совпадения версии — установщик предупредит и соберёт отдельную копию `-Online-1.7`, не трогая оригинал. |

> **Bring your own game / Нужна своя копия игры.** This unofficial fan mod contains no game files, maps or saves. The Windows installer is unsigned — [verify its SHA-256](SHA256SUMS.txt) or [build from source](BUILD.md).

---

<details>
<summary><b>🇷🇺 Краткая инструкция на русском: Icewind Dale 2 по сети (Radmin VPN / LAN) и Full HD 1920×1080</b></summary>

<br>

**Что ставит установщик:** на выбор двумя галочками — **Full HD + панель по центру** (широкоформатный мод `1920×1080`, `cnc-ddraw`, сдвиг нижней панели по центру экрана) и **Интернет (сетевая игра)** (фикс DirectPlay `dplayx.dll` для кооператива на Windows 10/11, один порт `27272` TCP/UDP). Оригинальная папка игры не меняется.

#### Установка (3 шага)

1. Закройте игру. Используйте короткий путь латиницей, например `C:\Games\IWD2`, и оставьте место для копии игры.
2. Запустите `IWD2-Online-v1.7-Setup.exe` и нажмите **Выбрать папку** (где лежит `IWD2.exe`). Установщик **сразу сам определит сборку** (`2.01.101615`, `ReBuild 19.07.26` или неизвестную версию на свой риск).
3. Отметьте нужные галочки (**Full HD + панель по центру** и/или **Интернет**) и нажмите **Установить в копию** *(или **Установить (на свой риск)**)*. После завершения нажмите **Открыть папку** и запускайте `IWD2.exe` (или `IWD2EE.exe` для ReBuild) из новой папки `-Online-1.7`.

#### Как играть в кооперативе по сети

Объединитесь в общую локальную сеть или Radmin VPN. В игре: **Режим игры → Протокол → tcp/ip**.

| Кто | Что делать |
| --- | --- |
| **Хост** | **Создать / Загрузить игру → Новая игра** и ждать друзей в лобби. |
| **Игроки** | Ввести IPv4 хоста из Radmin VPN / LAN в **Адрес сервера** → **Присоединиться** (для автопоиска можно `0`). |

- У всех игроков должна быть одинаковая сборка и одинаковые моды.
- Если не пускает в лобби, разрешите новый `IWD2.exe` в брандмауэре для частной сети по **TCP и UDP 27272**.

👉 [Открыть полную инструкцию на русском целиком →](README.ru.md)

</details>

<details>
<summary><b>🇬🇧 Quick guide in English: Icewind Dale 2 Multiplayer (DirectPlay Fix) & 1920×1080 Widescreen</b></summary>

<br>

**What it installs:** pick either or both checkboxes — **Full HD + centered HUD** (`1920×1080` widescreen mod, `cnc-ddraw`, 448px centered bottom panel) and **Online multiplayer** (custom `dplayx.dll` DirectPlay fix for Windows 10/11 over a single TCP/UDP port `27272`). Your original game folder is never modified.

#### Installation (3 steps)

1. Close the game. Use a short writable ASCII path such as `C:\Games\IWD2` and leave disk space for a second copy.
2. Run `IWD2-Online-v1.7-Setup.exe` and click **Browse for folder** (select the folder containing `IWD2.exe`). The installer **automatically detects your build** (`2.01.101615`, `ReBuild 19.07.26`, or an unknown build at your own risk).
3. Choose the checkboxes (**Full HD + centered HUD** and/or **Online multiplayer**) and click **Install in a copy** *(or **Install (at own risk)**)*. When done, click **Open folder** and launch `IWD2.exe` (or `IWD2EE.exe` on ReBuild) from the new `-Online-1.7` folder.

#### Multiplayer setup (LAN / Radmin VPN)

Join the same trusted LAN or private Radmin VPN. In the game: **Game mode → Protocol → TCP/IP**.

| Role | Steps |
| --- | --- |
| **Host** | **Create / Load Game → New Game** and wait in the lobby. |
| **Joining player** | Enter the host’s LAN/VPN IPv4 under **Server Address** → **Join** (try `0` for auto-discovery). |

- Use the same game build and mods on every PC.
- If needed, allow the new game executable through your firewall on trusted networks for **TCP and UDP port 27272**.

👉 [Open the full English guide →](README.en.md)

</details>
