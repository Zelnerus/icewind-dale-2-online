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
| **Other `v2.01` / unlisted builds**<br>*(GOG, 1С, Акелла, репаки, сборки с модами)* | ⚠️ At your own risk<br>*(на свой страх и риск)* | Works on most `v2.01` editions — the installer warns you and builds a separate `-Online-1.7` copy without touching the original.<br>Обычно работает на большинстве сборок `v2.01` — установщик предупредит и соберёт отдельную копию `-Online-1.7`, не трогая оригинал. |

<details>
<summary><b>⚙️ Что значит «другая сборка» и как она ставится — технические детали (RU / EN)</b></summary>

<br>

**Русский** — Если `IWD2.exe` не совпадает с проверенными SHA-256 (`2.01.101615` или `ReBuild 19.07.26`), установщик помечает сборку **«на свой риск»** и всё равно собирает отдельную копию `-Online-1.7` (оригинальная папка не меняется):

- **Сетевая игра (`dplayx.dll`):** патчит точку вызова DirectPlay `CoCreateInstance` по адресу `0x007A4DEC` (`FF 15 9C 75 84 00` → прямой `CALL`-хук, чтобы не конфликтовать с IAT-хуком `cnc-ddraw`). Работает на большинстве сборок `v2.01` (GOG, 1С, Акелла, Фаргус, фанатские репаки) с тем же смещением. На старых `2.00` или пересобранных NoCD с другими байтами патч безопасно пропускается (видно в `iwd2_online.log`).
- **Full HD `1920×1080` (`Widescreen v3.08` + `cnc-ddraw`):** запускает Widescreen Mod `v3.08` с обёрткой `PATCH_TRY` вокруг перекомпиляции `.BCS`-скриптов, чтобы кастомные скрипты модов (например, IEex / `53IMPHRC.BCS`) не прерывали установку. Конфликт возможен, если в сборке уже стоит другой widescreen-мод или сторонний графический враппер вместо `cnc-ddraw`.
- **Центрирование панели (`hud.py`, +448 px):** сдвигает стандартные `.MOS`/`.CHU`-файлы нижней 800-пиксельной панели вместе с хитбоксами кнопок на `448 px` — работает независимо от языка и локализации. Не подойдёт только для сборок с полностью перерисованным сторонним GUI.

---

**English** — When `IWD2.exe` does not match a verified SHA-256 (`2.01.101615` or `ReBuild 19.07.26`), the installer flags the build as **at your own risk** and installs selected components into a separate `-Online-1.7` copy (your original folder is never modified):

- **Multiplayer (`dplayx.dll`):** patches the DirectPlay `CoCreateInstance` call site at `0x007A4DEC` (`FF 15 9C 75 84 00` → direct `CALL` hook, avoiding `cnc-ddraw` IAT hook conflicts). Works on most `v2.01` builds (GOG, localized editions, repacks) sharing this binary layout. If an older (`2.00`) or heavily altered NoCD EXE has different bytes at `0x007A4DEC`, the hook is skipped safely (visible in `iwd2_online.log`).
- **Full HD `1920×1080` (`Widescreen v3.08` + `cnc-ddraw`):** runs Widescreen Mod `v3.08` with a `PATCH_TRY` wrapper around `.BCS` script recompilation so custom mod scripts (e.g. IEex / `53IMPHRC.BCS`) do not abort patching. Conflicts are mainly possible if another widescreen mod or a non-`cnc-ddraw` graphics wrapper is already installed.
- **Centered HUD (`hud.py`, +448 px):** shifts standard 800 px bottom-bar `.MOS`/`.CHU` assets and click hitboxes together by `448 px`, independent of game language. Incompatible only with custom UI overhauls that replace the standard bottom panel layout.

</details>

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
