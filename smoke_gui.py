"""Run in a separate Python process with Tk and customtkinter on Windows."""

import time
from pathlib import Path
from unittest.mock import patch
import check
import setup_gui as gui


def smoke():
    root = gui.tk.Tk()
    root.withdraw()
    window = gui.Window(root)
    failures = []
    root.report_callback_exception = lambda *args: failures.append(str(args))

    def wait():
        end = time.monotonic() + 5
        while window.state == "busy" and time.monotonic() < end:
            root.update()
            time.sleep(0.015)
        root.update()
        assert not failures, failures
        assert window.state != "busy"

    def walk(widget):
        for child in widget.winfo_children():
            yield child
            yield from walk(child)

    for language in [0, 1]:
        if language != window.lang:
            window.toggle()
        window.path.set(str(Path.cwd()))
        info_rebuild = check.BuildInfo(
            profile="rebuild",
            sha=check.REBUILD_GAME,
            wide=False,
            jobs={"online", "wide", "hud", "settings"},
            risky=False,
            launcher="IWD2EE.exe",
        )
        with patch.object(gui, "inspect", return_value=info_rebuild), patch.object(
            gui, "preflight"
        ), patch.object(gui, "install", return_value=Path.cwd() / "copy") as inst:
            window.action()
            wait()
            assert window.state == "ready" and not inst.called
            # Toggle Full HD off -> only Online selected
            window.chk_fullhd.toggle()
            assert not window.want_fullhd and window.want_online
            assert window.selected_jobs() == {"online"}
            # Toggle Full HD back on
            window.chk_fullhd.toggle()
            assert window.want_fullhd and window.want_online
            window.action()
            wait()
            assert window.state == "done" and inst.call_count == 1

        # Verify unknown / risky build still allows install!
        window.path.set(str(Path.cwd()) + "_unknown")
        info_risky = check.BuildInfo(
            profile="unknown",
            sha="0" * 64,
            wide=False,
            jobs={"online", "wide", "hud"},
            risky=True,
            warnings=["unknown_exe"],
        )
        with patch.object(gui, "inspect", return_value=info_risky), patch.object(
            gui, "preflight"
        ):
            window.action()
            wait()
            assert window.state == "ready"
            assert window.info.risky

        # Verify error help dialog & opt-in clipboard copy
        window.path.set("unknown")
        with patch.object(gui.tk.Misc, "clipboard_clear") as clear, patch.object(
            gui.tk.Misc, "clipboard_append"
        ) as append, patch.object(
            gui, "inspect", side_effect=FileNotFoundError("sensitivePath")
        ):
            window.action()
            wait()
            assert window.state == "error"
            pop = window.help()
            root.update()
            assert not clear.called and not append.called
            button = next(
                w
                for w in walk(pop)
                if isinstance(w, gui.ct.CTkButton) and "ChatGPT" in w.cget("text")
            )
            button.invoke()
            assert append.call_count == clear.call_count == 1
            assert "sensitivePath" not in append.call_args.args[0]
            pop.destroy()
        window.toggle()
        window.toggle()
        window.path.set("")
        wait()
        assert window.state == "idle"
    window.close()
    print("GUI smoke test passed")


if __name__ == "__main__":
    smoke()
