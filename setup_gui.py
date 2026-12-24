"""Windowed installer. The worker never touches Tk widgets."""

import ctypes
import os
import queue
import platform
import re
import threading
import tkinter as tk
import customtkinter as ct

ct.set_appearance_mode("dark")
from tkinter import filedialog
from pathlib import Path
from contextlib import redirect_stdout
from io import StringIO
from install import install
from check import plan

BG, PANEL, TEXT, DIM, ICE, GREEN, RED = (
    "#0c1826",
    "#16293b",
    "#edf6ff",
    "#a9bed1",
    "#83d8fa",
    "#7fe1b8",
    "#ff9f91",
)
RU = ctypes.windll.kernel32.GetUserDefaultUILanguage() & 1023 == 25


def tr(ru, en):
    return ru if RU else en


def label(parent, text, size=11, color=TEXT, bold=False, **kw):
    return tk.Label(
        parent,
        text=text,
        font=("Segoe UI", size, "bold" if bold else "normal"),
        fg=color,
        bg=parent["bg"],
        anchor="w",
        **kw,
    )


def button(parent, text, cmd, primary=False):
    compact = text in ("EN", "RU")
    return ct.CTkButton(
        parent,
        text=text,
        command=cmd,
        width=54 if compact else 132,
        height=32 if compact else 42,
        corner_radius=18 if compact else 15,
        font=("Segoe UI", 14, "bold"),
        text_color=BG if primary else TEXT,
        fg_color=ICE if primary else "#223c53",
        hover_color="#adf0ff" if primary else "#305673",
        text_color_disabled="#748ea4",
        border_spacing=9,
    )


class StepIcon(tk.Canvas):
    def __init__(self, parent, number):
        super().__init__(parent, width=28, height=28, bg=PANEL, highlightthickness=0)
        self.number = number
        self.paint("○", DIM)

    def paint(self, mark, color):
        self.delete("all")
        if mark == "○":
            self.create_oval(2, 2, 26, 26, fill="#213d54", outline="#365169")
            self.create_text(
                14,
                14,
                text=str(self.number),
                fill="#bad0e0",
                font=("Segoe UI", -12, "bold"),
            )
        elif mark == "●":
            self.create_oval(2, 2, 26, 26, fill="#164765", outline=ICE, width=2)
            self.create_oval(10, 10, 18, 18, fill=ICE, outline="")
        else:
            self.create_oval(2, 2, 26, 26, fill=color, outline="")
            if mark == "✓":
                self.create_line(
                    8,
                    14,
                    12,
                    18,
                    20,
                    10,
                    width=3,
                    capstyle="round",
                    joinstyle="round",
                    fill=BG,
                )
            else:
                for a, b in [(10, 18), (18, 10)]:
                    self.create_line(10, a, 18, b, width=3, capstyle="round", fill=BG)


class Window:
    def __init__(self, root):
        self.root = root
        self.busy = False
        self.game = None
        self.events = queue.Queue()
        self.report = ""
        self.auto = tk.BooleanVar(value=True)
        self.path = tk.StringVar()
        root.title("Icewind Dale II  ·  Online Setup")
        root.configure(bg=BG)
        root.resizable(False, False)
        root.protocol("WM_DELETE_WINDOW", lambda: None if self.busy else root.destroy())
        self.draw()
        root.after(100, self.poll)

    def draw(self):
        for widget in self.root.winfo_children():
            widget.destroy()
        frame = tk.Frame(self.root, bg=BG, padx=26, pady=16)
        frame.pack()
        head = tk.Frame(frame, bg=BG)
        head.pack(fill="x")
        label(head, "❄   ONLINE     /     v1.3", 10, ICE, True).pack(side="left")
        self.lang = button(head, tr("EN", "RU"), self.toggle)
        self.lang.pack(side="right")
        label(frame, "Icewind Dale II", 25, TEXT, True).pack(fill="x")
        label(
            frame,
            tr(
                "Сетевая игра   •   1920 × 1080   •   Интерфейс по центру",
                "Online co-op   •   1920 × 1080   •   Centered HUD",
            ),
            11,
            DIM,
        ).pack(fill="x", pady=(0, 12))
        label(
            frame,
            tr("Папка игры с IWD2.exe", "Game folder containing IWD2.exe"),
            10,
            TEXT,
            True,
        ).pack(fill="x")
        bar = tk.Frame(frame, bg=BG)
        bar.pack(fill="x", pady=(6, 12))
        self.entry = ct.CTkEntry(
            bar,
            textvariable=self.path,
            width=395,
            height=42,
            corner_radius=14,
            fg_color=PANEL,
            text_color=TEXT,
            border_color="#29465e",
            border_width=1,
            font=("Segoe UI", 14),
        )
        self.entry.pack(side="left", expand=True, fill="both")
        self.browse = button(bar, tr("Обзор…", "Browse…"), self.choose)
        self.browse.pack(side="right", padx=(8, 0))
        shell = ct.CTkFrame(frame, fg_color=PANEL, corner_radius=20)
        shell.pack(fill="x")
        box = tk.Frame(shell, bg=PANEL)
        box.pack_configure(padx=18, pady=12)
        top = tk.Frame(box, bg=PANEL)
        top.pack(fill="x", pady=(0, 5))
        label(top, tr("ЭТАПЫ УСТАНОВКИ", "INSTALLATION STEPS"), 9, ICE, True).pack(
            side="left"
        )
        self.counter = label(top, "0 / 6", 9, DIM, True)
        self.counter.pack(side="right")
        self.meter = ct.CTkProgressBar(
            box, height=5, corner_radius=3, fg_color="#2b465e", progress_color=GREEN
        )
        self.meter.set(0)
        self.meter.pack(fill="x", pady=(0, 8))
        box.pack(fill="x")
        self.rows = []
        for title in tr(
            [
                "Проверка версии и компонентов",
                "Подготовка нужных файлов",
                "Отдельная копия игры",
                "Широкий экран и графика",
                "Центровка нижних панелей",
                "Проверка сетевого модуля",
            ],
            [
                "Game version and components",
                "Prepare required files",
                "Create a separate game copy",
                "Configure widescreen and graphics",
                "Center the bottom panels",
                "Verify multiplayer module",
            ],
        ):
            line = tk.Frame(box, bg=PANEL)
            line.pack(fill="x", pady=2)
            icon = StepIcon(line, len(self.rows) + 1)
            icon.pack(side="left", padx=(0, 12))
            title = label(line, title, 11, DIM)
            title.pack(side="left")
            self.rows.append((icon, title))
        self.opt = ct.CTkCheckBox(
            frame,
            text=tr(
                "При ошибке скопировать запрос для ИИ в буфер обмена",
                "Copy an AI support prompt to the clipboard on error",
            ),
            variable=self.auto,
            font=("Segoe UI", 13),
            text_color=TEXT,
            fg_color=ICE,
            hover_color="#55b5de",
            checkmark_color=BG,
            checkbox_width=21,
            checkbox_height=21,
            corner_radius=7,
            border_width=2,
        )
        self.opt.pack(anchor="w", pady=(9, 0))
        self.status = label(
            frame,
            tr(
                "Сначала проверим установленные компоненты.\nИзменения применяются только к отдельной копии.",
                "Check existing components first.\nChanges are applied only to a separate copy.",
            ),
            10,
            DIM,
            justify="left",
            height=2,
            wraplength=550,
        )
        self.status.pack(fill="x", pady=6)
        foot = tk.Frame(frame, bg=BG)
        foot.pack(fill="x")
        self.copy = button(
            foot, tr("Скопировать отчёт", "Copy report"), self.copy_report
        )
        self.copy.pack(side="left")
        self.copy.configure(state="disabled")
        self.start = button(foot, tr("Проверить", "Check setup"), self.begin, True)
        self.start.pack(side="right")
        self.controls = [self.start, self.entry, self.browse, self.lang, self.opt]

    def toggle(self):
        global RU
        RU = not RU
        self.draw()

    def choose(self):
        path = filedialog.askdirectory(parent=self.root, mustexist=True)
        if path:
            self.path.set(path)

    def help_window(self):
        pop = tk.Toplevel(self.root)
        pop.title(tr("Помощь при установке", "Setup help"))
        pop.configure(bg=BG, padx=22, pady=20)
        pop.transient(self.root)
        pop.resizable(False, False)
        pop.grab_set()
        pop.bind("<Escape>", lambda event: pop.destroy())
        label(
            pop,
            tr("Как попросить помощи у ИИ", "How to ask AI for help"),
            18,
            ICE,
            True,
        ).pack(fill="x")
        label(
            pop, self.status.cget("text"), 10, RED, wraplength=485, justify="left"
        ).pack(fill="x", pady=(8, 10))
        label(
            pop,
            tr(
                "1. Скопируйте запрос ниже.\n2. Откройте ChatGPT или другую нейросеть.\n3. Вставьте запрос (Ctrl + V) и отправьте его в чат.",
                "1. Copy the prompt below.\n2. Open ChatGPT or another AI assistant.\n3. Paste it with Ctrl + V and send it in the chat.",
            ),
            11,
            TEXT,
            justify="left",
        ).pack(fill="x")
        label(
            pop,
            tr(
                "ИИ попробует найти причину и подсказать, как исправить ошибку. Результат не гарантирован. Установщик сам ничего в чат не отправляет.",
                "AI can try to diagnose the problem and suggest a fix. Success is not guaranteed. The installer sends nothing to a chat.",
            ),
            10,
            DIM,
            wraplength=485,
            justify="left",
        ).pack(fill="x", pady=12)
        area = tk.Text(
            pop,
            width=58,
            height=8,
            font=("Segoe UI", 10),
            bg=PANEL,
            fg=TEXT,
            relief="flat",
            wrap="word",
            padx=10,
            pady=8,
        )
        area.insert("1.0", self.report)
        area.configure(state="disabled")
        area.pack(fill="x")
        row = tk.Frame(pop, bg=BG)
        row.pack(fill="x", pady=(14, 0))
        action = button(
            row, tr("Копировать запрос", "Copy prompt"), lambda: copy_again(), True
        )
        action.pack(side="left")

        def copy_again():
            if self.copy_report():
                action.configure(text=tr("Скопировано ✓", "Copied ✓"))
            else:
                action.configure(text=tr("Повторить копирование", "Retry copy"))

        if self.auto.get():
            copy_again()
        button(row, tr("Закрыть", "Close"), pop.destroy).pack(side="right")

    def copy_report(self):
        try:
            self.root.clipboard_clear()
            self.root.clipboard_append(self.report)
        except tk.TclError:
            self.copy.configure(text=tr("Повторить копирование", "Retry copy"))
            return
        self.copy.configure(
            text=(
                tr("Помощь ИИ", "AI help")
                if self.result != "OK"
                else tr("Скопировано", "Copied")
            )
        )

        return True

    def preview(self, source, jobs):
        pop = tk.Toplevel(self.root)
        pop.title(tr("Проверка компонентов", "Component check"))
        pop.configure(bg=BG, padx=22, pady=20)
        pop.resizable(False, False)
        pop.transient(self.root)
        pop.grab_set()
        pop.bind("<Escape>", lambda event: pop.destroy())
        label(pop, tr("Что изменится", "Planned changes"), 17, ICE, True).pack(
            fill="x", pady=(0, 12)
        )
        for key, title in [
            ("online", tr("Сетевой модуль", "Multiplayer")),
            ("graphics", "cnc-ddraw"),
            ("wide", "Full HD 1920 × 1080"),
            ("hud", tr("Интерфейс по центру", "Centered HUD")),
        ]:
            line = tk.Frame(pop, bg=PANEL, padx=10, pady=7)
            line.pack(fill="x", pady=2)
            label(line, title, 11, TEXT).pack(side="left")
            change = key in jobs
            action = (
                tr("Добавить", "Install") if change else tr("✓ Уже есть", "✓ Installed")
            )
            if key == "hud" and change and "wide" not in jobs:
                action = tr("Исправить", "Repair")
            label(line, action, 10, ICE if change else GREEN, True).pack(
                side="right", padx=(24, 0)
            )
        note = (
            tr("Потребуется интернет.", "Internet required.")
            if jobs & {"graphics", "rebuild", "wide"}
            else tr("Загрузка не нужна.", "No downloads required.")
        )
        label(
            pop,
            note
            + "\n"
            + tr("Новая копия", "New copy")
            + " → "
            + source.name
            + "-Online-1.3",
            10,
            DIM,
            wraplength=430,
            justify="left",
        ).pack(fill="x", pady=14)
        row = tk.Frame(pop, bg=BG)
        row.pack(fill="x")
        button(row, tr("Отмена", "Cancel"), pop.destroy).pack(side="left")

        def apply():
            pop.destroy()
            self.begin(jobs)

        button(row, tr("Установить", "Install"), apply, True).pack(
            side="right", padx=(30, 0)
        )

    def begin(self, expected=None):
        if self.game:
            os.startfile(self.game)
            return
        if not self.path.get().strip():
            self.choose()
        if not self.path.get().strip():
            return
        source = Path(self.path.get().strip().strip('"'))
        self.busy = True
        for widget in self.controls + [self.copy]:
            widget.configure(state="disabled")
        self.copy.configure(
            text=tr("Скопировать отчёт", "Copy report"), command=self.copy_report
        )
        self.start.configure(
            text=(
                tr("Установка…", "Installing…")
                if expected
                else tr("Проверка…", "Checking…")
            )
        )
        threading.Thread(
            target=self.worker, args=(source, expected), daemon=True
        ).start()

    def worker(self, source, expected):
        output = StringIO()

        def step(i):
            self.step = i
            self.events.put(("step", i))

        step(0)
        jobs = None
        try:
            with redirect_stdout(output):
                if expected is None:
                    jobs = plan(source)
                    if jobs:
                        self.events.put(("preview", (source, jobs)))
                        return
                    game = source
                    step(6)
                else:
                    game = install(source, step, expected)
            self.events.put(("done", game))
        except (Exception, SystemExit) as exc:
            self.events.put(("error", exc))
        finally:
            if expected is not None or not jobs:
                self.events.put(("report", output.getvalue().split("Copying game")[0]))

    def poll(self):
        while not self.events.empty():
            kind, value = self.events.get()
            if kind == "step":
                self.current = value
                self.counter.configure(text=f"{value} / 6")
                self.meter.set(value / 6)
                for j, (icon, title) in enumerate(self.rows):
                    color = GREEN if j < value else ICE if j == value else DIM
                    icon.paint("✓" if j < value else "●" if j == value else "○", color)
                    title.configure(fg=TEXT if j < value else color)
                self.status.configure(
                    text=tr(
                        "Идёт установка. Дождитесь окончания.",
                        "Installing. Please keep this window open.",
                    ),
                    fg=ICE,
                )
            elif kind == "preview":
                self.busy = False
                for widget in self.controls:
                    widget.configure(state="normal")
                self.start.configure(text=tr("Проверить", "Check setup"))
                self.rows[0][0].paint("✓", GREEN)
                self.meter.set(1 / 6)
                self.counter.configure(text="1 / 6")
                self.status.configure(
                    text=tr(
                        "Проверка завершена. Исходная игра не изменена.",
                        "Check complete. No changes made.",
                    ),
                    fg=GREEN,
                )
                self.preview(*value)
            elif kind == "report":
                self.report = "IWD2 Online v1.3\n" + value + self.result
                self.copy.configure(state="normal")
                if self.result != "OK":
                    details = [
                        line
                        for line in value.splitlines()
                        if re.fullmatch(
                            r"IWD2\.exe SHA-256: [a-f0-9]{64}|Bytes: [0-9]+|(?:icewind2\.ini|CHITIN\.KEY|dialog\.tlk|Data|CD2/Data) (?:OK|MISSING)",
                            line,
                        )
                    ]
                    self.report = (
                        tr(
                            "Помоги исправить ошибку установки мода Icewind Dale II Online. Объясни вероятную причину и дай пошаговые безопасные проверки на русском. Сохрани оригинал игры и сохранения. Не предлагай отключать защиту, обходить проверку хеша или скачивать чужой EXE. Если сборка не поддерживается, объясни, что сообщить разработчику.",
                            "Help troubleshoot this Icewind Dale II Online installation. Explain likely causes and safe steps. Preserve the game and saves. Do not bypass hash checks, disable security or suggest replacement game executables. For an unsupported build, explain what to report.",
                        )
                        + "\nhttps://github.com/Zelnerus/icewind-dale-2-online\nIWD2 Online v1.3 | Windows "
                        + platform.version()
                        + "\n"
                        + self.rows[self.current][1].cget("text")
                        + "\n"
                        + self.result
                        + "\n"
                        + "\n".join(details)
                    )
                    self.copy.configure(
                        text=tr("Помощь ИИ", "AI help"), command=self.help_window
                    )
                    self.help_window()
            else:
                self.busy = False
                self.start.configure(state="normal")
                if kind == "done":
                    self.game = value
                    self.result = "OK"
                    already = value == Path(self.path.get().strip().strip(chr(34)))
                    self.start.configure(text=tr("Открыть папку", "Open folder"))
                    self.status.configure(
                        text=(
                            tr(
                                "Готово! Запустите IWD2.exe из новой папки.",
                                "Ready! Launch IWD2.exe from the new folder.",
                            )
                            if not already
                            else tr(
                                "Все компоненты уже установлены. Изменения не нужны.",
                                "All components already installed. No changes needed.",
                            )
                        ),
                        fg=GREEN,
                    )
                else:
                    for widget in self.controls:
                        widget.configure(state="normal")
                    self.rows[self.current][0].paint("×", RED)
                    self.start.configure(text=tr("Повторить", "Retry"))
                    msg = str(value)
                    hints = {
                        "Unknown dplayx": "Неизвестный сетевой модуль. Замена отменена.",
                        "Unknown ddraw": "Другой графический модуль. Замена отменена.",
                        "Unknown HUD": "Обнаружены другие файлы интерфейса. Замена отменена.",
                        "Unsupported build": "Неизвестная версия или неполные данные игры.",
                        "Widescreen EXE": "Full HD уже установлен. Выберите исходную игру.",
                        "IWD2.exe missing": "Не найден IWD2.exe. Выберите папку игры.",
                        "Destination": "Копия -Online-1.3 уже есть. Выберите её через «Обзор» и повторите проверку.",
                        "Use a short": "Нужен короткий путь латиницей, например C:\\Games\\IWD2.",
                        "Insufficient": "Недостаточно места для копии игры.",
                        "Existing widescreen": "Найдена папка Widescreen. Выберите исходную игру.",
                    }
                    hint = next(
                        (v for k, v in hints.items() if msg.startswith(k)), None
                    )
                    if self.current == 1:
                        msg = tr(
                            "Не удалось загрузить или проверить моды. Проверьте доступ к GitHub.",
                            "Download or verification failed. Check access to GitHub.",
                        )
                    elif self.current >= 2:
                        msg = tr(
                            "Установка прервана. Копия может быть неполной. Исходная игра сохранена.",
                            "Installation stopped. The copy may be incomplete. Original game preserved.",
                        )
                    elif RU and hint:
                        msg = hint
                    self.result = (
                        f"Step {self.current+1}: {type(value).__name__} "
                        + str(value).split(":")[0][:70]
                        if isinstance(value, SystemExit)
                        else f"Step {self.current+1}: {type(value).__name__} code {getattr(value,'returncode',getattr(value,'winerror','-'))}"
                    )
                    self.status.configure(text=msg[:155], fg=RED)
        self.root.after(100, self.poll)


if __name__ == "__main__":
    ctypes.windll.user32.SetProcessDPIAware()
    root = tk.Tk()
    Window(root)
    root.mainloop()
