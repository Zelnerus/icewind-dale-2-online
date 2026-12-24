# Changelog / История изменений

All notable changes to **Icewind Dale II Online** are documented in this file.

---

## [v1.8] — Custom 3D RPG buttons & UI polish

### 🇷🇺 Русский
- **Новые текстурные 3D-кнопки в стиле Icewind Dale II:** собственные HD-спрайты (кованая бронза с заклёпками для главной кнопки и тёмный резной камень/железо для остальных) без выдирания оригинальных ассетов игры.
- **Объёмное 3D-нажатие и ховер:** отдельные нажатые 3D-спрайты с глубокой внутренней тенью и перевёрнутым бликом грани, тёплая золотая подсветка при наведении и 3-slice масштабирование без искажения резных уголков.
- **Аккуратная типографика RU/EN:** уменьшен кегль текста на кнопках (~10%) и добавлена контрастная тень, чтобы русские и английские подписи свободно сидели внутри металлической рамки.

### 🇬🇧 English
- **Custom 3D RPG button textures:** original high-detail hammered bronze & dark carved stone/iron button sprites matching the Icewind Dale II menu frame (zero extracted game assets).
- **Tactile 3D pressed & hover states:** dedicated recessed 3D pressed sprites with deep inward cast shadows and inverted bevel catchlights, warm golden hover rim, and 3-slice scaling so ornate corners stay sharp at any width.
- **Refined RU/EN typography:** ~10% tighter button font sizing with crisp drop shadow so both Russian and English labels sit comfortably inside the carved metal rim.

---

## [v1.7] — One-click auto-check & bilingual docs

### 🇷🇺 Русский
- **Автопроверка в один клик:** после выбора папки через «Выбрать папку» сборка проверяется сразу автоматически — лишний второй клик убран.
- **Компактный бейдж неизвестной сборки:** предупреждение `⚠ Неизвестная версия (на свой риск)` ровно помещается в одну строку.
- **Обновлённая документация на GitHub:** двуязычная главная страница с раскрывашками RU/EN, полные инструкции на русском и английском, чистые скриншоты установщика, бейдж VirusTotal и кнопка Telegram.

### 🇬🇧 English
- **One-click auto-check:** selecting a game folder via **Browse for folder** automatically inspects the build and enables installation immediately.
- **Cleaner unknown-build badge:** tightened `⚠ Unknown build (at your own risk)` to fit cleanly on one line.
- **Redesigned GitHub documentation:** bilingual main page with collapsible RU/EN quick guides, full standalone Russian & English guides, clean installer screenshots, VirusTotal badge, and Telegram link.

---

## [v1.6] — ReBuild (19.07.26), unknown builds & component checkboxes

### 🇷🇺 Русский
- **Поддержка `ReBuild (19.07.26)`:** автоопределение сборки (`iwd2.exe` + `IWD2EE.exe`), поддержка `1920×1080` с центрированием панели (включая `GCOMM118.mos` / `GCOMM128.mos`) и сетевого модуля `dplayx.dll`.
- **Патч совместимости Widescreen Mod 3.08:** обёртка `PATCH_TRY` для корректной установки на сборки с кастомными скриптами (например, `53IMPHRC.BCS`).
- **Установка на неизвестные сборки:** если `IWD2.exe` не совпал с известными хешами, установщик предупреждает об установке **на свой страх и риск**, но позволяет собрать отдельную копию, не трогая оригинал.
- **Выбор компонентов двумя галочками:** **Full HD + панель по центру** и **Интернет (сетевая игра)** — можно поставить любой пункт отдельно или оба сразу.

### 🇬🇧 English
- **`ReBuild (19.07.26)` support:** automatic detection (`iwd2.exe` + `IWD2EE.exe`), full `1920×1080` centered HUD support (including `GCOMM118.mos` / `GCOMM128.mos`), and online multiplayer (`dplayx.dll`).
- **Widescreen Mod 3.08 compatibility patch:** wraps script recompilation in `PATCH_TRY` so custom scripts (such as `53IMPHRC.BCS`) do not abort installation.
- **Unknown build mode:** unrecognized `IWD2.exe` builds are flagged as **at your own risk** while still allowing safe installation into a separate sibling copy.
- **Selective component checkboxes:** install **Full HD + centered HUD**, **Online multiplayer**, or both.

---

## [v1.5] — Classic Icewind Dale II menu theme

### 🇷🇺 Русский
- **Оформление в стиле оригинальной игры:** иллюстрированный фон, резная рамка меню, классические кнопки, индикатор прогресса и иконка Icewind Dale II.
- **Двуязычный интерфейс (RU / EN):** мгновенное переключение языка прямо в окне установщика.

### 🇬🇧 English
- **Classic Icewind Dale II UI:** illustrated background, custom beveled menu frame, classic buttons, progress bar, and original game icon.
- **Bilingual UI (RU / EN):** instant language switching inside the installer window.

---

## [v1.4] — Inline review, safer installs & opt-in diagnostics

### 🇷🇺 Русский
- **Встроенный просмотр изменений:** список компонентов и статус отображаются прямо в основном окне.
- **Атомарная установка в копию:** папка копии появляется только после проверки, поэтому прерванная установка не мешает повторить попытку.
- **Диагностика для ChatGPT строго по кнопке:** без автоматической отправки логов и без скрытого доступа к буферу обмена (только по нажатию «Скопировать для ChatGPT», без личных путей).

### 🇬🇧 English
- **Inline component review:** component status is shown directly in the main window.
- **Recoverable staged installs:** the output copy is finalized only after verification, so interrupted runs do not block retries.
- **Opt-in ChatGPT troubleshooting:** no automatic telemetry or clipboard writes; diagnostic text excludes personal paths and is copied only when explicitly clicked.

---

## [v1.3] — Partial setup detection & HUD repair

### 🇷🇺 Русский
- **Умная проверка уже установленных модов:** распознаёт сетевой модуль `v1.0` и сохраняет его настройки.
- **Пофайловая проверка HUD:** проверяет элементы интерфейса по отдельности, центрирует старые панели один раз и восстанавливает удалённые ресурсы из игры.
- **Установка без лишних скачиваний:** если графика уже настроена, добавляет только сетевой модуль (и наоборот).

### 🇬🇧 English
- **Smart partial-setup detection:** recognizes existing `v1.0` multiplayer installs and preserves their settings.
- **Per-file HUD verification:** checks each HUD resource individually, centers legacy panels once, and regenerates missing panels from local game resources.
- **Minimal downloads:** skips already-installed components and avoids redundant patching.

---

## [v1.2] — Initial Windows GUI installer

### 🇷🇺 Русский
- **Первый Windows-установщик с GUI:** автоматическая сборка отдельной копии игры рядом с оригиналом.
- **Сетевая игра (`dplayx.dll`):** замена устаревшего DirectPlay на один порт `27272` (TCP/UDP) для LAN и Radmin VPN на Windows 10/11.
- **Full HD `1920×1080` + центрирование HUD:** интеграция Widescreen Mod `v3.08`, `cnc-ddraw v7.1.0.0` и сдвига нижней панели на 448 пикселей с проверкой SHA-256.

### 🇬🇧 English
- **First Windows GUI installer:** builds a clean sibling copy without touching the original installation.
- **Single-port multiplayer (`dplayx.dll`):** replaces legacy DirectPlay with a single `27272` TCP/UDP transport for LAN and Radmin VPN on Windows 10/11.
- **Full HD `1920×1080` + centered HUD:** integrates SHA-256 verified Widescreen Mod `v3.08`, `cnc-ddraw v7.1.0.0`, and 448px bottom HUD centering.
