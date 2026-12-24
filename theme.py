"""Fixed-aspect menu with design coordinates scaled to the current monitor."""

from pathlib import Path
import tkinter as tk
from PIL import Image, ImageTk

SKIN = Path(__file__).resolve().parent / "skin"
IVORY = "#fff4d8"
GOLD = "#ebcc91"
GRAY = "#cdc6b5"
GREEN = "#99dda9"
SALMON = "#ffad87"


class Text:
    def __init__(
        self,
        canvas,
        x,
        y,
        text,
        size,
        color=IVORY,
        anchor="center",
        bold=False,
        width=0,
        family="Georgia",
    ):
        self.canvas = canvas
        s = canvas.unit
        params = dict(
            text=text,
            font=(family, -s(size), "bold" if bold else "normal"),
            anchor=anchor,
            justify="center",
            width=s(width),
        )
        self.shadow = canvas.create_text(s(x) + 1, s(y) + 1, fill="#020201", **params)
        self.id = canvas.create_text(s(x), s(y), fill=color, **params)

    def configure(self, text=None, text_color=None):
        if text is not None:
            for item in (self.shadow, self.id):
                self.canvas.itemconfigure(item, text=text)
        if text_color is not None:
            self.canvas.itemconfigure(self.id, fill=text_color)


class Menu(tk.Canvas):
    def __init__(self, root):
        self.scale = min(
            1.38,
            root.winfo_fpixels("1i") / 96,
            (root.winfo_screenheight() - 96) / 700,
            (root.winfo_screenwidth() - 60) / 1050,
        )
        s = self.unit
        super().__init__(
            root, width=s(1050), height=s(700), bg="#16222c", highlightthickness=0, bd=0
        )
        # Keep Tk image references alive for the lifetime of the scene.
        self.art = []
        for name, x, y, w, h in [
            ("valley", 0, 0, 1050, 700),
            ("panel", 574, 20, 448, 660),
        ]:
            with Image.open(SKIN / (name + ".png")) as im:
                self.art.append(
                    ImageTk.PhotoImage(
                        im.resize((s(w), s(h)), Image.Resampling.LANCZOS), master=self
                    )
                )
            self.create_image(s(x), s(y), image=self.art[-1], anchor="nw")
        self.pack()
        self.buttons = []

    def unit(self, n):
        return round(self.scale * n)

    def rule(self, y):
        s = self.unit
        for d in (-1, 1):
            self.create_line(
                s(798 + 10 * d), s(y), s(798 + 167 * d), s(y), fill="#958061"
            )
            self.create_line(
                s(798 + 10 * d), s(y + 1), s(798 + 167 * d), s(y + 1), fill="#080806"
            )
        self.create_polygon(
            s(798),
            s(y - 5),
            s(803),
            s(y),
            s(798),
            s(y + 5),
            s(793),
            s(y),
            fill="#68322a",
            outline="#d5b888",
        )

    def progress(self):
        s = self.unit
        self.create_rectangle(
            s(624), s(432), s(972), s(440), fill="#080909", outline="#968568"
        )
        self.bar = self.create_rectangle(
            s(626), s(434), s(626), s(438), fill="#65bfae", outline=""
        )
        return self

    def set(self, fraction):
        s = self.unit
        self.coords(self.bar, s(626), s(434), s(626 + 344 * fraction), s(438))


class Button(tk.Canvas):
    """A keyboard-focusable beveled game button with pressed and hover states."""

    def __init__(self, parent, x, y, w, h, text, cmd, primary=False):
        self.unit = parent.unit
        self.W, self.H = parent.unit(w), parent.unit(h)
        super().__init__(
            parent,
            width=self.W,
            height=self.H,
            bd=0,
            highlightthickness=0,
            takefocus=1,
            bg="#100f0b",
        )
        self.primary = primary
        self.caption = text
        self.command = cmd
        self.disabled = self.hot = self.down = False
        parent.create_window(parent.unit(x), parent.unit(y), anchor="nw", window=self)
        parent.buttons.append(self)
        self.bind("<Enter>", lambda e: self.hover(True))
        self.bind("<Leave>", lambda e: self.hover(False))
        self.bind("<FocusIn>", lambda e: self.paint())
        self.bind("<FocusOut>", lambda e: self.paint())
        self.bind("<ButtonPress-1>", self.press)
        self.bind("<ButtonRelease-1>", self.release)
        for event in ("<Return>", "<space>"):
            self.bind(event, lambda e: self.invoke())
        self.paint()

    def hover(self, hot):
        self.hot = hot
        self.paint()

    def press(self, event):
        if not self.disabled:
            self.focus_set()
            self.down = True
            self.paint()

    def release(self, event):
        armed = self.down
        self.down = False
        self.paint()
        if armed and 0 <= event.x < self.W and 0 <= event.y < self.H:
            self.invoke()

    def invoke(self):
        if not self.disabled:
            self.command()

    def configure(self, state=None, text=None, command=None, **kwargs):
        if state is not None:
            self.disabled = state == "disabled"
        if text is not None:
            self.caption = text
        if command is not None:
            self.command = command
        super().configure(
            cursor="arrow" if self.disabled else "hand2",
            takefocus=not self.disabled,
            **kwargs
        )
        self.paint()

    def paint(self):
        self.delete("all")
        w, h = self.W - 1, self.H - 1
        active = not self.disabled and (self.hot or self.focus_get() == self)
        glow = "#ffdf91" if active else "#baa674" if self.primary else "#99927b"
        high, low = (
            ((91, 61, 31), (42, 28, 17))
            if self.primary
            else ((57, 55, 43), (25, 25, 20))
        )
        for y in range(3, h - 2):
            mix = (y - 3) / (h - 5)
            shade = 13 if active else 0
            if self.down:
                shade -= 12
            rgb = [round(a * (1 - mix) + b * mix + shade) for a, b in zip(high, low)]
            self.create_line(3, y, w - 2, y, fill="#%02x%02x%02x" % tuple(rgb))
        self.create_rectangle(1, 1, w - 1, h - 1, outline=glow)
        self.create_rectangle(3, 3, w - 3, h - 3, outline="#100e0b")
        self.create_line(2, h - 2, 2, 2, w - 2, 2, fill="#71624a")
        for a, b in [(1, 1), (-1, 1), (1, -1), (-1, -1)]:
            x, y = (4 if a == 1 else w - 4), (4 if b == 1 else h - 4)
            self.create_line(
                x + a * 8,
                y,
                x + a * 6,
                y + b * 3,
                x + a * 3,
                y + b * 6,
                x,
                y + b * 8,
                fill=glow,
            )
        pos = h // 2 + int(self.down)
        font = (
            "Georgia",
            -self.unit(18 if self.primary else 16),
            "bold" if self.primary else "normal",
        )
        self.create_text(
            w // 2 + 1, pos + 1, text=self.caption, fill="black", font=font
        )
        self.fore = self.create_text(
            w // 2,
            pos,
            text=self.caption,
            fill="#9c9585" if self.disabled else "#ffe1a3" if active else IVORY,
            font=font,
        )


class Check(tk.Canvas):
    """A keyboard-focusable classic checkbox row with right-aligned status."""

    def __init__(self, parent, x, y, w, h, text, cmd, checked=True):
        self.unit = parent.unit
        self.W, self.H = parent.unit(w), parent.unit(h)
        super().__init__(
            parent,
            width=self.W,
            height=self.H,
            bd=0,
            highlightthickness=0,
            takefocus=1,
            bg="#151512",
            cursor="hand2",
        )
        self.caption = text
        self.status_text = "—"
        self.status_color = GRAY
        self.command = cmd
        self.checked = checked
        self.disabled = self.hot = False
        parent.create_window(parent.unit(x), parent.unit(y), anchor="nw", window=self)
        self.bind("<Enter>", lambda e: self._hover(True))
        self.bind("<Leave>", lambda e: self._hover(False))
        self.bind("<FocusIn>", lambda e: self.paint())
        self.bind("<FocusOut>", lambda e: self.paint())
        self.bind("<ButtonRelease-1>", self._click)
        for event in ("<Return>", "<space>"):
            self.bind(event, lambda e: self.toggle())
        self.paint()

    def _hover(self, hot):
        self.hot = hot
        self.paint()

    def _click(self, event):
        if not self.disabled and 0 <= event.x < self.W and 0 <= event.y < self.H:
            self.focus_set()
            self.toggle()

    def toggle(self):
        if not self.disabled:
            self.checked = not self.checked
            self.paint()
            if self.command:
                self.command()

    def get(self):
        return self.checked

    def configure(self, state=None, text=None, status=None, status_color=None, **kwargs):
        if state is not None:
            self.disabled = state == "disabled"
        if text is not None:
            self.caption = text
        if status is not None:
            self.status_text = status
        if status_color is not None:
            self.status_color = status_color
        super().configure(
            cursor="arrow" if self.disabled else "hand2",
            takefocus=not self.disabled,
            **kwargs
        )
        self.paint()

    def paint(self):
        self.delete("all")
        u = self.unit
        w, h = self.W - 1, self.H - 1
        active = not self.disabled and (self.hot or self.focus_get() == self)
        border = "#ffdf91" if active else "#7a6f57" if self.checked else "#554e3f"
        self.create_rectangle(
            0, 0, w, h,
            fill="#1f1e18" if active else "#151512",
            outline=border,
        )
        bx, by, bs = u(10), (h - u(18)) // 2, u(18)
        self.create_rectangle(
            bx, by, bx + bs, by + bs,
            fill="#0b0c0b",
            outline="#ebcc91" if self.checked and not self.disabled else "#847961",
        )
        if self.checked:
            self.create_text(
                bx + bs // 2,
                by + bs // 2,
                text="✓",
                fill="#99dda9" if not self.disabled else "#7f9984",
                font=("Segoe UI Symbol", -u(14), "bold"),
            )
        label_color = "#9c9585" if self.disabled else (IVORY if self.checked else GRAY)
        self.create_text(
            bx + bs + u(10),
            h // 2,
            text=self.caption,
            fill=label_color,
            anchor="w",
            font=("Georgia", -u(14), "bold" if self.checked else "normal"),
        )
        self.create_text(
            w - u(8),
            h // 2,
            text=self.status_text,
            fill="#7d776a" if self.disabled else self.status_color,
            anchor="e",
            font=("Segoe UI", -u(13)),
        )
