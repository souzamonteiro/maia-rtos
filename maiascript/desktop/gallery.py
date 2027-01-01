"""Tk display and input adapter for the MaiaScript RV32 desktop runner."""
import subprocess
import sys
import time
import tkinter as tk
from tkinter import messagebox
from pathlib import Path

BUILD = Path(__file__).resolve().parents[1] / "build-ui"
APPS = {"gallery": "Widget Gallery", "selectors": "Selectors", "meters": "Meters", "keys": "Keys", "scicalc": "Calculator", "alarm": "Alarm", "notes": "Notes"}
KEYS = {"Left": 130, "Right": 131, "Return": 13, "KP_Enter": 13,
        "Escape": 27, "BackSpace": 8, "Delete": 127}


def color(value):
    r, g, b = value >> 11, (value >> 5) & 63, value & 31
    return f"#{r * 255 // 31:02x}{g * 255 // 63:02x}{b * 255 // 31:02x}"


def decode(line):
    op, *fields = line.rstrip("\n").split(" ")
    label = {"draw_window": 4, "draw_button": 4, "draw_text": 2}.get(op)
    return op, [bytes.fromhex(v).decode("utf-8", "replace") if i == label else int(v)
                for i, v in enumerate(fields)]


class Session:
    def __init__(self, app, notes):
        self.proc = subprocess.Popen([BUILD / "runner", BUILD / (app + ".s"), notes],
                                     stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                     stderr=subprocess.PIPE, text=True)
        self.tick = False

    def exchange(self, event=None):
        if event:
            self.proc.stdin.write(event + "\n")
            self.proc.stdin.flush()
        batch = []
        for line in self.proc.stdout:
            if line.startswith("console "):
                sys.stdout.write(bytes.fromhex(line[8:]).decode("utf-8", "replace"))
                sys.stdout.flush()
                continue
            op, args = decode(line)
            if op == "ready":
                self.tick = args[0]
                return batch
            batch.append((op, args))
        raise RuntimeError(self.proc.stderr.read().strip() or "Application exited")

    def close(self):
        try:
            self.proc.communicate(timeout=2)
        except subprocess.TimeoutExpired:
            self.proc.kill()
            self.proc.communicate()


class Desktop:
    def __init__(self, root, notes):
        self.root, self.notes = root, notes
        self.session = self.timer = None
        root.title("MaiaScript Studio")
        root.configure(bg="#111b2b")
        root.resizable(False, False)
        root.protocol("WM_DELETE_WINDOW", self.close)
        self.scale = min(1, (root.winfo_screenwidth()-40)/1280,
                         (root.winfo_screenheight()-180)/720)
        bar = tk.Frame(root, bg="#111b2b", padx=18, pady=12)
        bar.pack(fill="x")
        tk.Label(bar, text="MaiaScript", font=("Helvetica", 17, "bold"),
                 bg="#111b2b", fg="#63e4ce").pack(side="left", padx=(0, 22))
        self.tabs = {}
        for name, label in APPS.items():
            tab = tk.Label(bar, text=label, font=("Helvetica", 13, "bold"),
                           padx=10, pady=7, cursor="hand2")
            tab.pack(side="left", padx=2)
            tab.bind("<Button-1>", lambda _, app=name: self.open(app))
            self.tabs[name] = tab
        self.canvas = tk.Canvas(root, width=round(1280*self.scale), height=round(720*self.scale),
                                bg="#1b2b41", highlightthickness=0)
        self.canvas.pack()
        self.status = tk.Label(root, bg="#111b2b", fg="#a7bdd6", anchor="w",
                               padx=18, pady=8, font=("Helvetica", 12))
        self.status.pack(fill="x")
        root.bind("<KeyPress>", self.key)
        self.canvas.bind("<Button-1>", self.click)
        self.canvas.bind("<B1-Motion>", self.move)
        self.canvas.bind("<ButtonRelease-1>", self.release)
        root.bind("<FocusOut>", self.release)
        self.open("gallery")

    def stop(self):
        if self.timer is not None:
            self.root.after_cancel(self.timer)
            self.timer = None
        if self.session:
            self.session.close()
            self.session = None

    def discard_changes(self):
        return not getattr(self, "dirty", False) or messagebox.askyesno(
            "Unsaved note", "Discard unsaved changes to this note?", default="no", parent=self.root)

    def close(self):
        if not self.discard_changes():
            return
        self.stop()
        self.root.destroy()

    def open(self, name):
        if not self.discard_changes():
            return
        self.stop()
        self.dirty = False
        self.root.title("MaiaScript Studio")
        self.app = name
        self.canvas.delete("all")
        self.contact = None
        self.buttons = {}
        self.windows = []
        for key, tab in self.tabs.items():
            tab.configure(bg="#264e60" if key == name else "#111b2b",
                          fg="#ffffff" if key == name else "#a7bdd6")
        hint = {"gallery": "Drag the slider or click Show grid. Type to edit the sample text.",
                "selectors": "Tap a choice or drag the roller and the list. Click outside the menu to cancel.",
                "meters": "Drag the arc to change the LED and scale. Tap the spinner to pause or resume.",
                "keys": "Tap a key and release on the same key. Drag away to cancel. Enter submits a line.",
                "scicalc": "Use the keypad or type an expression and press Return.",
                "alarm": "Timers use the Mac clock. Tones appear as visual indicators.",
                "notes": "Keys toggles the touch keyboard. Local file: " + str(self.notes)}[name]
        self.status.configure(text="RV32   /   1280 × 720      " + hint)
        self.started = time.monotonic()
        self.session = Session(name, self.notes)
        self.send()
        self.canvas.focus_set()
        if self.session and self.session.tick:
            self.timer = self.root.after(self.session.tick, self.tick)

    def tick(self):
        self.timer = None
        self.send("tick")
        if self.session and self.session.tick:
            self.timer = self.root.after(self.session.tick, self.tick)

    def send(self, op=None, x=0, y=0):
        if not self.session:
            return
        ms = int(1000*(time.monotonic()-self.started))
        try:
            batch = self.session.exchange(f"{op} {ms} {x} {y}" if op else None)
            for cmd, args in batch:
                if cmd == "dirty":
                    self.dirty = bool(args[0])
                    continue
                self.draw(cmd, *args)
        except (RuntimeError, OSError, ValueError) as exc:
            self.stop()
            self.status.configure(text=str(exc))

    def key(self, event):
        if event.state & 4 or (self.root.tk.call("tk", "windowingsystem") == "aqua"
                               and event.state & 8):
            return
        code = KEYS.get(event.keysym)
        if code is None and len(event.char) == 1 and 32 <= ord(event.char) <= 126:
            code = ord(event.char)
        if code is not None:
            self.send("key", code)

    def move(self, event):
        if self.contact is None:
            return
        point = (round(event.x / self.scale), round(event.y / self.scale))
        if point != self.contact:
            self.contact = point
            self.send("move", *point)

    def release(self, event=None):
        if self.contact is not None:
            point, self.contact = self.contact, None
            self.send("up", *point)

    def click(self, event):
        self.release()
        x, y = event.x / self.scale, event.y / self.scale
        if not self.windows:
            return
        wx, wy, w, h = self.windows[-1]
        if wx+w-40 <= x < wx+w and wy <= y < wy+40:
            if len(self.windows) > 1:
                self.send("key", 27)
            elif self.app == "gallery":
                self.close()
            else:
                self.open("gallery")
            return
        if not (wx <= x < wx+w and wy <= y < wy+h):
            return
        for (bx, by), (bw, bh) in reversed(list(self.buttons.items())):
            if bx <= x < bx+bw and by <= y < by+bh:
                self.send("click", bx, by)
                return
        self.contact = (round(x), round(y))
        self.send("down", *self.contact)

    def label(self, x, y, text, fg, size, anchor="nw"):
        self.canvas.create_text(x*self.scale, y*self.scale, text=text, anchor=anchor,
                                fill=fg, font=("Menlo", -round(size*self.scale)))

    def box(self, x, y, w, h, fill="", edge=""):
        s = self.scale
        if fill:
            # Discard covered primitives so timer and editor redraws stay bounded.
            for item in self.canvas.find_enclosed(x*s-2, y*s-2, (x+w)*s+2, (y+h)*s+2):
                self.canvas.delete(item)
            for bx, by in list(self.buttons):
                if x <= bx < x+w and y <= by < y+h:
                    del self.buttons[bx, by]
            if len(self.windows) > 1:
                px, py, _, _ = self.windows[-1]
                if x <= px < x+w and y <= py < y+h:
                    self.windows.pop()
        self.canvas.create_rectangle(x*s, y*s, (x+w)*s, (y+h)*s, fill=fill, outline=edge)

    def draw(self, cmd, x, y, *args):
        if cmd == "draw_window":
            w, h, title, accent = args
            self.box(x, y, w, h, "#0e1826", color(accent))
            self.box(x+1, y+1, w-2, 39, "#22364d")
            self.label(x+15, y+9, title, "white", 19)
            self.label(x+w-22, y+19, "×", "#ff938a", 26, "center")
            self.windows.append((x, y, w, h))
        elif cmd == "draw_button":
            w, h, title, bg, fg, pressed = args
            self.box(x, y, w, h, color(0x04bf if pressed else bg), "#52758a")
            self.label(x+w/2, y+h/2, title, color(fg), 18, "center")
            self.buttons[x, y] = w, h
        elif cmd == "draw_text":
            text, fg, bg = args
            for i, line in enumerate(text.splitlines()):
                self.label(x, y+32*i, line, color(fg), 22)
        elif cmd == "draw_line":
            x2, y2, fg, width = args
            self.canvas.create_line(*(v*self.scale for v in (x, y, x2, y2)),
                                    fill=color(fg), width=max(1, width*self.scale))
        elif cmd in ("fill_rect", "draw_rect"):
            w, h, fg = args
            self.box(x, y, w, h, **{"fill" if cmd == "fill_rect" else "edge": color(fg)})
        elif cmd == "play_beep":
            self.root.title(f"MaiaScript Studio   ·   {x} Hz / {y} ms")


if __name__ == "__main__":
    data = Path.home() / ".maiascript"
    data.mkdir(exist_ok=True)
    window = tk.Tk()
    Desktop(window, data / "notes.txt")
    window.mainloop()
