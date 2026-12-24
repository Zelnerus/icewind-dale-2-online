"""IWD2 Online installer. Only the Tk thread updates controls and the clipboard."""

import ctypes
import os
import platform
import queue
import re
import threading
import tkinter as tk
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
from tkinter import filedialog

import customtkinter as ct

from theme import Menu, Text, Button, SKIN, IVORY, GOLD, GRAY, GREEN, SALMON
from check import plan
from install import install, destination, preflight

ct.set_appearance_mode("dark")
BG, WHITE, INK, MUTED, LINE, RED, ACCENT = (
    "#141412",
    "#25241e",
    IVORY,
    GRAY,
    "#847961",
    SALMON,
    "#644427",
)
STEPS = [
    ("Проверяем файлы игры", "Checking game files"),
    ("Загружаем и проверяем моды", "Downloading and verifying mods"),
    ("Копируем игру", "Copying the game"),
    ("Настраиваем графику", "Configuring graphics"),
    ("Проверяем интерфейс", "Checking the HUD"),
    ("Проверяем сетевой модуль", "Checking multiplayer"),
    ("Готово", "Ready"),
]
ERRORS = [
    (
        "IWD2.exe missing",
        "В папке нет IWD2.exe. Выберите папку, где лежит файл игры.",
        "No IWD2.exe here. Select the folder containing the game executable.",
    ),
    (
        "Unsupported build",
        "Версия игры не подходит или не хватает данных. Нужна сборка 2.01.101615 с папками Data и CD2\\Data.",
        "Unknown build or missing data. Use the supported 2.01.101615 build with Data and CD2\\Data.",
    ),
    (
        "Existing widescreen",
        "Найден другой Widescreen. Выберите исходную копию игры.",
        "Existing Widescreen folder. Select an unmodified copy.",
    ),
    (
        "Unknown dplayx",
        "Неизвестный dplayx.dll. Проверьте, какой сетевой мод уже установлен.",
        "Unrecognized dplayx.dll. Check which multiplayer mod is installed.",
    ),
    (
        "Unknown ddraw",
        "Неизвестный ddraw.dll. Проверьте, какой графический мод уже установлен.",
        "Unrecognized ddraw.dll. Check the installed graphics mod.",
    ),
    (
        "Unknown HUD",
        "Найден другой интерфейс. Выберите копию без стороннего оформления.",
        "Unknown HUD files. Select a copy without third-party interface mods.",
    ),
    (
        "Destination",
        "Копия -Online-1.5 уже есть. Выберите её через «Выбрать папку» и повторите проверку.",
        "An -Online-1.5 copy exists. Browse to it and check again.",
    ),
    (
        "Use a short",
        "Нужен короткий путь латиницей, например C:\\Games\\IWD2.",
        "Choose a short ASCII path such as C:\\Games\\IWD2.",
    ),
    (
        "Insufficient",
        "Недостаточно места для копии игры. Освободите место на этом диске.",
        "Not enough free space for the copy. Free up space on the game drive.",
    ),
    (
        "Linked folders",
        "В папке есть ссылки на другие файлы. Выберите обычную локальную копию.",
        "Linked files or folders detected. Select a local copy without links.",
    ),
    (
        "Duplicate INI",
        "В настройках есть повторяющиеся разделы или параметры. Проверьте файлы INI.",
        "Duplicate settings detected. Check the INI files for repeated sections or keys.",
    ),
    (
        "Unsupported INI",
        "Не удалось прочитать кодировку INI. Проверьте файлы настроек.",
        "Unsupported INI encoding. Check the settings files.",
    ),
    (
        "Game changed",
        "Файлы изменились после проверки. Проверьте папку ещё раз.",
        "Game files changed. Check the folder again.",
    ),
    (
        "Unsupported version",
        "Контрольная сумма файла не совпала. Проверьте версию и источник файлов.",
        "Checksum mismatch. Check the file version and source.",
    ),
]


def describe(exc, step):
    if isinstance(exc, SystemExit):
        for prefix, ru, en in ERRORS:
            if str(exc).startswith(prefix):
                return ru, en
    if isinstance(exc, PermissionError):
        return (
            "Нет доступа к файлу. Закройте игру и выберите папку с правом записи.",
            "Access denied. Close the game and use a writable folder.",
        )
    if isinstance(exc, FileNotFoundError) and step == 0:
        return (
            "Папка не найдена. Выберите её через «Выбрать папку».",
            "Folder not found. Select a folder again.",
        )
    if step == 1:
        return (
            "Не удалось загрузить моды. Проверьте подключение к GitHub.",
            "Download failed. Check your connection to GitHub.",
        )
    if step == 2:
        return (
            "Копирование прервано. Проверьте свободное место и права на папку.",
            "Copy failed. Check free space and folder permissions.",
        )
    if step in (3, 4):
        return (
            "Не удалось применить мод. Проверьте версию игры и другие установленные моды.",
            "Mod installation failed. Check the game version and other installed mods.",
        )
    return (
        "Проверка не завершена. Закройте игру и проверьте доступ к файлам.",
        "Check failed. Close the game and check file access.",
    )


def prompt(exc, step, log, lang):
    # Only allow known diagnostic fields. Never include raw exception text or paths.
    fields = [
        line
        for line in log.splitlines()
        if re.fullmatch(
            r"IWD2\.exe SHA-256: [a-f0-9]{64}|Bytes: [0-9]+|(?:icewind2\.ini|CHITIN\.KEY|dialog\.tlk|Data|CD2/Data) (?:OK|MISSING)",
            line,
        )
    ]
    code = (
        getattr(exc, "winerror", None)
        or getattr(exc, "returncode", None)
        or getattr(exc, "errno", None)
    )
    intro = (
        "Помоги разобраться с установкой Icewind Dale II Online. Объясни причину и предложи безопасные шаги. Не советуй отключать защиту, обходить проверку файлов или заменять EXE. Сохрани игру и сохранения.",
        "Help diagnose this Icewind Dale II Online installation. Suggest safe steps that preserve the game and saves. Do not disable security, bypass verification or replace the game executable.",
    )[lang]
    return "\n".join(
        [
            intro,
            "https://github.com/Zelnerus/icewind-dale-2-online",
            "v1.5  /  Windows " + platform.version(),
            STEPS[step][lang],
            describe(exc, step)[lang],
            type(exc).__name__ + (f" ({code})" if isinstance(code, int) else ""),
            *fields,
        ]
    )


def card(parent, color=WHITE, radius=2):
    return ct.CTkFrame(parent, fg_color=color, corner_radius=radius, border_width=0)


def txt(parent, text, size=14, color=INK, bold=False, **kw):
    return ct.CTkLabel(
        parent,
        text=text,
        text_color=color,
        font=("Georgia", size, "bold" if bold else "normal"),
        anchor="w",
        justify="left",
        height=size + 6,
        **kw,
    )


def btn(parent, text, cmd, width=126, color="#423d31", height=42):
    return ct.CTkButton(
        parent,
        text=text,
        command=cmd,
        width=width,
        height=height,
        corner_radius=2,
        border_color=LINE,
        border_width=1,
        font=("Georgia", 14, "bold"),
        text_color=IVORY,
        text_color_disabled="#dfdcd9",
        fg_color=color,
        hover_color="#706045",
    )


class Window:
    def __init__(self, root):
        self.root = root
        self.lang = (
            0 if ctypes.windll.kernel32.GetUserDefaultUILanguage() & 1023 == 25 else 1
        )
        self.events = queue.Queue()
        self.path = tk.StringVar()
        self.state = "idle"
        self.jobs = None
        self.game = None
        self.failure = None
        self.step = 0
        self.report = ""
        self.path.trace_add("write", self.reset)
        root.title("Icewind Dale II Online   /   1.5")
        root.configure(bg=BG)
        root.iconbitmap(str(SKIN / "icewind.ico"))
        root.resizable(False, False)
        root.protocol("WM_DELETE_WINDOW", self.close)
        self.draw()
        self.timer = root.after(65, self.poll)

    def tr(self, ru, en):
        return (ru, en)[self.lang]

    def close(self):
        if self.state == "busy":
            self.note.configure(
                text=self.tr(
                    "Дождитесь окончания операции.",
                    "Wait for the current operation to finish.",
                )
            )
            return
        self.root.after_cancel(self.timer)
        self.root.destroy()

    def draw(self):
        t = self.tr
        c = self.main = Menu(self.root)
        u = c.unit
        Text(c, 798, 101, t("Установка мода", "Mod installation"), 23, GOLD, bold=True)
        c.rule(127)
        Text(c, 798, 149, t("Папка игры", "Game folder"), 17)
        c.create_rectangle(
            u(624), u(167), u(972), u(202), fill="#0b0c0b", outline="#978969"
        )
        self.entry = tk.Entry(
            c,
            bd=0,
            highlightthickness=1,
            highlightbackground="#191b18",
            highlightcolor=GOLD,
            insertbackground=IVORY,
            fg=IVORY,
            bg="#0b0c0b",
            disabledbackground="#171711",
            disabledforeground=GRAY,
            selectbackground="#5c472e",
            font=("Segoe UI", -u(15)),
            textvariable=self.path,
        )
        c.create_window(u(798), u(184), window=self.entry, width=u(336), height=u(28))
        self.entry.bind(
            "<Return>", lambda _: self.action() if self.state != "ready" else None
        )
        self.browse = Button(
            c, 624, 211, 348, 39, t("Выбрать папку", "Browse for folder"), self.choose
        )
        c.rule(267)
        self.total = Text(c, 798, 288, "", 17, GOLD, bold=True)
        self.rows = {}
        for i, (k, name) in enumerate(
            zip(
                ("online", "graphics", "wide", "hud"),
                (
                    t("Сетевая игра", "Multiplayer"),
                    t("Графика", "Graphics") + " · cnc-ddraw",
                    "1920 × 1080",
                    t("Панель по центру", "Centered HUD"),
                ),
            )
        ):
            y = 320 + i * 30
            icon = Text(c, 634, y, "", 15, GRAY, family="Segoe UI Symbol")
            Text(c, 651, y, name, 16, IVORY, "w")
            status = Text(c, 969, y, "", 15, GRAY, "e")
            self.rows[k] = icon, status
        self.meter = c.progress()
        self.note = Text(c, 798, 477, "", 15, GRAY, width=348, family="Segoe UI")
        self.start = Button(c, 624, 517, 348, 45, "", self.action, True)
        self.langbtn = Button(
            c, 624, 572, 113, 39, t("English", "Русский"), self.toggle
        )
        self.helpbtn = Button(c, 744, 572, 228, 39, "", self.close)
        self.render()
        self.entry.xview_moveto(1)

    def toggle(self):
        self.lang = 1 - self.lang
        self.main.destroy()
        self.draw()

    def reset(self, *args):
        if self.state == "busy":
            return
        self.state = "idle"
        self.failure = self.jobs = self.game = None
        self.step = 0
        self.render()

    def choose(self):
        folder = filedialog.askdirectory(parent=self.root, mustexist=True)
        if folder:
            self.path.set(folder)
            self.entry.xview_moveto(1)

    def render(self):
        t = self.tr
        busy = self.state == "busy"
        for widget in (self.entry, self.browse, self.langbtn, self.start):
            widget.configure(state="disabled" if busy else "normal")
        self.helpbtn.configure(
            state="disabled" if busy else "normal",
            text=t("Выход", "Exit"),
            command=self.close,
        )
        known = self.jobs is not None
        changes = 0
        for key, (icon, status) in self.rows.items():
            needed = known and (
                key in self.jobs or (key == "graphics" and "settings" in self.jobs)
            )
            changes += int(needed)
            if not known:
                mark, word, color = "◇", "—", MUTED
            elif needed:
                repair = (key == "hud" and "wide" not in self.jobs) or (
                    key == "graphics" and key not in self.jobs
                )
                mark, word, color = (
                    "●",
                    t("Настроить", "Configure") if repair else t("Добавить", "Install"),
                    RED,
                )
            else:
                mark, word, color = "✓", t("Установлено", "Installed"), GREEN
            icon.configure(text=mark, text_color=color)
            status.configure(text=word, text_color=color)
        self.total.configure(
            text=t("Компоненты", "Components")
            + (f"   {4-changes} / 4" if known else "")
        )
        self.meter.set(self.step / 6)
        color = MUTED
        if busy:
            note = STEPS[self.step][self.lang] + "…"
            caption = t("Подождите…", "Working…")
        elif self.state == "error":
            caption = t("Проверить снова", "Check again")
            color = RED
            note = describe(self.failure, self.step)[self.lang]
            self.helpbtn.configure(
                text=t("Как спросить ChatGPT", "Ask ChatGPT for help"),
                command=self.help,
            )
        elif self.state == "ready":
            caption = t("Установить в копию", "Install in a copy")
            online = bool(self.jobs & {"wide", "graphics", "rebuild"})
            note = (
                t(
                    "Создадим копию рядом с игрой.",
                    "A copy will be created beside the game.",
                )
                + "\n"
                + (
                    t("Потребуется интернет.", "Internet required.")
                    if online
                    else t("Загрузка не нужна.", "No downloads needed.")
                )
            )
        elif self.state == "done":
            caption = t("Открыть папку", "Open folder")
            note = (
                t(
                    "Уже установлено. Файлы не изменены.",
                    "Already installed. No files changed.",
                )
                if self.game == self.source
                else t(
                    "Готово. Запустите IWD2.exe из новой папки.",
                    "Ready. Start IWD2.exe from the new folder.",
                )
            )
        else:
            caption = t("Проверить", "Check setup")
            note = t(
                "Выберите папку с IWD2.exe. Проверка не меняет файлы.",
                "Select the folder containing IWD2.exe. The check is read-only.",
            )
        self.note.configure(text=note, text_color=color)
        self.start.configure(text=caption)

    def action(self):
        if self.state == "busy":
            return
        if self.game:
            try:
                os.startfile(self.game)
            except OSError:
                self.note.configure(
                    text=self.tr(
                        "Не удалось открыть папку. Выберите её заново.",
                        "Cannot open folder. Select it again.",
                    )
                )
            return
        raw = self.path.get().strip().strip('"')
        if not raw:
            self.choose()
            return
        expected = self.jobs if self.state == "ready" else None
        self.source = Path(raw).absolute()
        self.state = "busy"
        self.step = 0
        self.render()
        threading.Thread(
            target=self.worker, args=(self.source, expected), daemon=True
        ).start()

    def worker(self, source, expected):
        out = StringIO()

        def step(i):
            self.events.put(("step", i))

        try:
            with redirect_stdout(out):
                if expected is None:
                    jobs = plan(source)
                    if jobs:
                        preflight(source, destination(source))
                    self.events.put(("ready", jobs) if jobs else ("done", source))
                else:
                    self.events.put(("done", install(source, step, expected)))
        except (SystemExit, Exception) as exc:
            self.events.put(("error", (exc, out.getvalue())))

    def poll(self):
        while not self.events.empty():
            kind, value = self.events.get()
            if kind == "step":
                self.step = value
            elif kind == "ready":
                self.state = "ready"
                self.jobs = value
                self.step = 1
            elif kind == "done":
                self.state = "done"
                self.game = value
                self.jobs = set()
                self.step = 6
            else:
                self.state = "error"
                self.failure, self.report = value
                self.jobs = None
            self.render()
        self.timer = self.root.after(70, self.poll)

    def help(self):
        t = self.tr
        pop = tk.Toplevel(self.root)
        pop.title(t("Помощь с ошибкой", "Error details"))
        pop.configure(bg=BG)
        pop.iconbitmap(str(SKIN / "icewind.ico"))
        pop.resizable(False, False)
        pop.transient(self.root)
        pop.grab_set()
        pop.bind("<Escape>", lambda _: pop.destroy())
        panel = card(pop)
        panel.pack(padx=16, pady=16)
        txt(panel, t("Как получить помощь", "How to get help"), 22, INK, True).pack(
            anchor="w", padx=20, pady=(18, 8)
        )
        txt(
            panel,
            t(
                "Скопируйте текст и вставьте его в ChatGPT или другую нейросеть. Она попробует подсказать решение. Установщик ничего не отправляет.",
                "Copy the text and paste it into ChatGPT or another AI assistant. It can suggest a fix. The installer sends nothing.",
            ),
            14,
            MUTED,
            wraplength=462,
        ).pack(anchor="w", padx=20, pady=(0, 14))
        area = ct.CTkTextbox(
            panel,
            width=476,
            height=206,
            fg_color=BG,
            text_color=INK,
            corner_radius=14,
            font=("Segoe UI", 14),
            wrap="word",
        )
        area.pack(padx=18)
        report = prompt(self.failure, self.step, self.report, self.lang)
        area.insert("1.0", report)
        area.configure(state="disabled")
        row = card(panel, WHITE, 0)
        row.pack(fill="x", padx=18, pady=18)
        btn(row, t("Закрыть", "Close"), pop.destroy, 100).pack(side="left")

        def copy():
            try:
                pop.clipboard_clear()
                pop.clipboard_append(report)
                action.configure(text=t("Скопировано ✓", "Copied ✓"))
            except tk.TclError:
                action.configure(text=t("Повторить копирование", "Retry copy"))

        action = btn(
            row, t("Скопировать для ChatGPT", "Copy for ChatGPT"), copy, 248, ACCENT
        )
        action.pack(side="right")
        return pop


if __name__ == "__main__":
    ctypes.windll.user32.SetProcessDPIAware()
    root = tk.Tk()
    window = Window(root)
    root.mainloop()
