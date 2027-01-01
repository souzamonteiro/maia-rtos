"""Run the shipped MaiaScript sources, including their real RV32 callbacks."""
import io
import os
import subprocess
import tempfile
import tkinter as tk
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

from gallery import BUILD, Desktop, Session


def texts(batch):
    return [args[2] for op, args in batch if op == "draw_text"]


def targets(batch):
    return {args[4]: f"click 0 {args[0]} {args[1]}" for op, args in batch if op == "draw_button"}


class Apps(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.notes = Path(temp.name) / "notes.txt"

    def launch(self, app):
        session = Session(app, self.notes)
        self.addCleanup(session.close)
        return session, session.exchange()

    def test_console_protocol(self):
        session = Session.__new__(Session)
        data = "ready 999\nação\n"
        lines = ["console " + data.encode().hex() + "\n", "ready 50\n"]
        session.proc = SimpleNamespace(stdout=iter(lines))
        with patch("sys.stdout", new_callable=io.StringIO) as output:
            self.assertEqual(session.exchange(), [])
            self.assertEqual(output.getvalue(), data)
        self.assertEqual(session.tick, 50)

    def test_pointer_self_test(self):
        result = subprocess.run([BUILD / "runner", BUILD / "gallery.s", self.notes,
                                 "--pointer-test"], capture_output=True, text=True, timeout=5)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("Warm".encode().hex(), result.stdout.lower())

    def test_scaled_input(self):
        ui = Desktop.__new__(Desktop)
        ui.scale = 0.5
        ui.windows = [(140, 60, 1000, 600)]
        ui.contact = None
        ui.buttons = {(176, 125): (141, 32)}
        events = []
        ui.send = lambda *args: events.append(args)
        ui.click(SimpleNamespace(x=93, y=129))
        point = SimpleNamespace(x=400, y=200)
        ui.move(point)
        ui.move(point)
        ui.release()
        ui.move(point)
        ui.click(SimpleNamespace(x=100, y=70))
        ui.release()
        self.assertEqual(events, [("down", 186, 258), ("move", 800, 400),
                                  ("up", 800, 400), ("click", 176, 125)])

    def test_meters(self):
        session, batch = self.launch("meters")
        self.assertEqual(session.tick, 80)
        self.assertIn("65%", texts(batch))
        self.assertFalse(session.exchange("down 0 356 330"))
        self.assertFalse(session.exchange("move 0 356 220"))
        session.exchange("up 0 356 220")
        empty = session.exchange("down 0 278 408")
        self.assertIn("0%", texts(empty))
        self.assertIn(("fill_rect", [671, 330, 103, 1, 0]), empty)
        self.assertIn(("fill_rect", [197, 552, 7, 38, 0xfda3]), empty)
        mid = session.exchange("move 0 356 220")
        self.assertIn("50%", texts(mid))
        self.assertIn(("fill_rect", [637, 552, 7, 38, 0xfda3]), mid)
        self.assertFalse(session.exchange("move 0 356 219"))
        full = session.exchange("move 0 434 408")
        self.assertIn("100%", texts(full))
        self.assertIn(("fill_rect", [671, 330, 103, 1, 0x37f8]), full)
        self.assertIn(("fill_rect", [1077, 552, 7, 38, 0xfda3]), full)
        session.exchange("up 0 434 408")
        self.assertFalse(session.exchange("move 0 356 220"))

    def test_spinner(self):
        session, batch = self.launch("meters")
        spokes = [args for op, args in batch if op == "draw_line" and args[-1] == 7]
        self.assertEqual(len(spokes), 16)
        self.assertIn("Tap to resume", texts(session.exchange("down 0 995 330")))
        session.exchange("up 0 995 330")
        self.assertFalse(session.exchange("tick 80"))
        self.assertIn("Tap to pause", texts(session.exchange("down 90 995 330")))
        session.exchange("up 100 995 330")
        for step in range(1, 17):
            frame = session.exchange(f"tick {100+80*step}")
            lines = [args for op, args in frame if op == "draw_line"]
            self.assertEqual(len(lines), 16)
            self.assertEqual(lines[0][:4], spokes[step % 16][:4])
        self.assertEqual(lines, spokes)

    def test_meter_self_test(self):
        result = subprocess.run([BUILD / "runner", BUILD / "meters.s", self.notes,
                                 "--pointer-test"], capture_output=True, text=True, timeout=5)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("100%".encode().hex(), result.stdout.lower())

    def test_selectors(self):
        session, batch = self.launch("selectors")

        def tap(x, y):
            return session.exchange(f"down 0 {x} {y}") + session.exchange(f"up 0 {x} {y}")

        self.assertIn("Ocean", texts(batch))
        self.assertNotIn("December", texts(batch))
        self.assertIn("Orchid", texts(tap(210, 230)))
        self.assertNotIn("1", texts(tap(1060, 230)))
        tap(210, 230)
        self.assertIn("Amber", texts(tap(200, 310)))
        self.assertFalse(tap(900, 234))
        for i in range(1, 11):
            self.assertIn(str(-i), texts(tap(820, 230)))
        self.assertFalse(tap(820, 230))
        for i in range(-9, 11):
            self.assertIn(str(i), texts(tap(1060, 230)))
        self.assertFalse(tap(1060, 230))
        self.assertFalse(tap(520, 224))
        self.assertIn("February", texts(tap(520, 320)))
        session.exchange("down 0 520 320")
        end = session.exchange("move 0 520 -270")
        self.assertIn(("draw_text", [506, 264, "December", 65535, 0]), end)
        self.assertFalse(session.exchange("up 0 520 -270"))
        self.assertFalse(tap(520, 320))
        session.exchange("down 0 520 225")
        self.assertIn("January", texts(session.exchange("move 0 520 760")))
        session.exchange("up 0 520 760")
        self.assertFalse(tap(520, 224))

    def test_list_drag(self):
        session, _ = self.launch("selectors")
        self.assertFalse(session.exchange("down 0 530 530"))
        self.assertFalse(session.exchange("move 0 530 526"))
        end = session.exchange("move 0 530 220")
        self.assertEqual(texts(end), ["July", "August", "September", "October",
                                      "November", "December"])
        self.assertFalse(session.exchange("up 0 530 220"))
        self.assertFalse(session.exchange("down 0 530 418"))
        self.assertIn("July", texts(session.exchange("up 0 530 418")))
        self.assertFalse(session.exchange("down 0 530 418"))
        back = session.exchange("move 0 530 534")
        self.assertEqual(texts(back)[0], "February")
        self.assertIn(("fill_rect", [493, 528, 5, 20, 0x36d5]), back)
        self.assertFalse(session.exchange("up 0 530 534"))
        self.assertFalse(session.exchange("down 0 530 534"))
        self.assertFalse(session.exchange("up 0 530 534"))
        self.assertFalse(session.exchange("down 0 530 418"))
        self.assertIn("February", texts(session.exchange("up 0 530 418")))

    def test_selector_self_test(self):
        result = subprocess.run([BUILD / "runner", BUILD / "selectors.s", self.notes,
                                 "--pointer-test"], capture_output=True, text=True, timeout=5)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("July".encode().hex(), result.stdout.lower())

    def test_scientific_calculator(self):
        session, startup = self.launch("scicalc")
        buttons = targets(startup)
        for expr, expected in (("2+3*4", "= 14"), ("2^3", "= 8"), ("r9)", "= 3")):
            session.exchange(buttons["CLEAR"])
            for key in expr:
                session.exchange(f"key 0 {ord(key)}")
            self.assertIn(expected, texts(session.exchange(buttons["COMPUTE (=)"])))

    def test_keys(self):
        session, startup = self.launch("keys")
        self.assertFalse(targets(startup))  # 58 cells share one pointer callback.

        def tap(x, y):
            session.exchange(f"down 0 {x} {y}")
            return texts(session.exchange(f"up 0 {x} {y}"))

        self.assertFalse(tap(200, 320))  # horizontal gap
        self.assertFalse(tap(144, 344))  # vertical gap
        session.exchange("down 0 920 320")
        session.exchange("move 0 1010 320")
        self.assertFalse(session.exchange("up 0 920 320"))
        self.assertIn("7|", tap(920, 320))
        self.assertIn("7.|", tap(920, 490))
        self.assertIn("7|", tap(1100, 490))
        self.assertIn("|7", tap(390, 500))
        self.assertIn("Q", tap(170, 500))
        self.assertIn("Q|7", tap(150, 366))
        self.assertIn("Qq|7", tap(150, 366))
        self.assertIn("Qq7|", tap(655, 500))
        self.assertIn("Qq7 |", tap(540, 500))
        self.assertIn("Qq7 ", tap(810, 500))
        self.assertIn("A|", texts(session.exchange("key 0 65")))
        self.assertIn("Aa|", tap(150, 410))

    def test_symbol_page(self):
        session, _ = self.launch("keys")
        session.exchange("down 0 280 500")
        self.assertIn("ABC", texts(session.exchange("up 0 280 500")))
        punctuation = [chr(n) for n in range(33, 127) if not chr(n).isalnum()]
        expected = ""
        for i in range(40):
            if i == 29:
                continue
            point = f"0 {150 + (i % 10)*72} {320 + (i // 10)*46}"
            session.exchange("down " + point)
            batch = session.exchange("up " + point)
            typed = [args[2] for op, args in batch
                     if op == "draw_text" and args[:2] == [138, 182]]
            if i >= 33:
                self.assertFalse(typed)
                continue
            expected += punctuation[len(expected)]
            self.assertEqual(typed, [expected + "|"])

    def test_touch_notes(self):
        self.notes.write_text("ac")
        session, batch = self.launch("notes")
        buttons = targets(batch)
        self.assertFalse(session.exchange("down 0 310 466"))
        self.assertFalse(session.exchange("up 0 310 466"))
        self.assertNotIn(("dirty", [1]), session.exchange(buttons["Keys"]))

        def tap(x, y):
            session.exchange(f"down 0 {x} {y}")
            return session.exchange(f"up 0 {x} {y}")

        self.assertIn("a|c", texts(tap(550, 558)))
        edit = tap(595, 511)
        self.assertIn("ab|c", texts(edit))
        self.assertIn(("dirty", [1]), edit)
        self.assertIn(("dirty", [0]), tap(960, 466))
        tap(595, 511)
        tap(820, 558)
        tap(940, 558)
        self.assertIn("abc\n|", texts(session.exchange(buttons["Keys"])))
        self.assertIn(("dirty", [0]), session.exchange(buttons["Save"]))
        self.assertEqual(self.notes.read_text(), "abc\n")
        self.assertIn("abc\n|", texts(self.launch("notes")[1]))

    def test_notes_keyboard_paging(self):
        self.notes.write_text("first\nsecond\nthird\nfourth")
        session, batch = self.launch("notes")
        buttons = targets(batch)
        self.assertIn("fourth|", texts(session.exchange(buttons["Keys"])))
        self.assertIn("first\nsecond\nthird\nfourth|",
                      texts(session.exchange(buttons["Keys"])))
        session.exchange(buttons["Keys"])
        for _ in range(7):
            result = session.exchange("key 0 130")
            self.assertNotIn(("dirty", [1]), result)
        self.assertIn("first\nsecond\nthird|\n", texts(result))

    def test_touch_notes_full(self):
        self.notes.write_text("a" * 2048)
        session, batch = self.launch("notes")
        buttons = targets(batch)
        session.exchange(buttons["Keys"])
        session.exchange("down 0 310 466")
        self.assertIn("Note full (2048 bytes)", texts(session.exchange("up 0 310 466")))
        session.exchange(buttons["Save"])
        self.assertEqual(self.notes.read_text(), "a" * 2048)

    def test_keyboard_self_tests(self):
        self.notes.write_text("unchanged" * 300)
        for app in ("keys", "notes"):
            result = subprocess.run([BUILD / "runner", BUILD / (app + ".s"), self.notes,
                                     "--pointer-test"], capture_output=True, text=True, timeout=5)
            self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(self.notes.read_text(), "unchanged" * 300)

    def test_notes(self):
        session, batch = self.launch("notes")
        buttons = targets(batch)
        for key in (65, 66, 130, 67):
            session.exchange(f"key 0 {key}")
        session.exchange(buttons["Save"])
        session.exchange(buttons["Clear"])
        self.assertEqual(self.notes.read_text(), "ACB")
        self.assertIn("ACB|", texts(self.launch("notes")[1]))

    def test_oversized_notes(self):
        self.notes.write_text("x"*2049)
        with self.assertRaisesRegex(RuntimeError, "exited before app.run"):
            self.launch("notes")
        self.assertEqual(self.notes.stat().st_size, 2049)

    def test_alarm(self):
        session, startup = self.launch("alarm")
        self.assertEqual(session.tick, 500)
        session.exchange(targets(startup)["+10 SEC"])
        self.assertIn("TIMER: 00:08", texts(session.exchange("tick 2000")))
        self.assertIn("TIMER: 00:00", texts(session.exchange("tick 10000")))

    def test_gallery(self):
        session, batch = self.launch("gallery")
        buttons = targets(batch)
        self.assertIn("Window  /  ready", texts(batch))
        self.assertEqual(session.exchange("click 0 1 1"), [])
        self.assertIn("Slider  /  change", texts(session.exchange(buttons["Level +"])))
        self.assertIn("CheckBox  /  toggle", texts(session.exchange(buttons["Grid"])))
        self.assertIn("A", texts(session.exchange("key 0 65")))
        for label, result in (("No", "cancel"), ("Yes", "reset")):
            dialog = targets(session.exchange(buttons["Reset"]))
            self.assertIn("Dialog  /  " + result, texts(session.exchange(dialog[label])))

    def test_list_selection(self):
        session, batch = self.launch("gallery")
        buttons = targets(batch)

        def press(x, y):
            result = session.exchange(f"down 0 {x} {y}")
            session.exchange(f"up 0 {x} {y}")
            return result

        for point in [(662, 412), (700, 405), (700, 436), (1100, 412)]:
            self.assertFalse(press(*point))
        self.assertIn("1", texts(press(700, 412)))
        self.assertFalse(press(700, 412))
        session.exchange(buttons["Grid"])
        second = press(700, 436)
        self.assertIn(("fill_rect", [665, 406, 5, 20, 0x1082]), second)
        self.assertIn("2", texts(second))
        session.exchange(buttons["Clear"])
        self.assertFalse(press(700, 412))
        session.exchange(buttons["Grid"])
        session.exchange(buttons["Reset"])
        self.assertFalse(press(700, 412))

    def test_pointer_capture(self):
        session, batch = self.launch("gallery")
        buttons = targets(batch)
        self.assertFalse(session.exchange("down 0 150 250"))
        self.assertFalse(session.exchange("move 1 400 250"))
        session.exchange("up 2 400 250")
        low = session.exchange("down 3 186 258")
        self.assertIn(("draw_rect", [180, 248, 12, 20, 0]), low)
        self.assertFalse(session.exchange("move 4 187 258"))
        mid = session.exchange("move 5 390 258")
        self.assertIn(("fill_rect", [312, 364, 140, 12, 0x36d5]), mid)
        high = session.exchange("move 6 800 400")
        self.assertIn(("fill_rect", [312, 364, 280, 12, 0x36d5]), high)
        session.exchange("up 7 800 400")
        self.assertFalse(session.exchange("move 8 180 258"))
        self.assertIn("CheckBox  /  toggle", texts(session.exchange("down 9 225 300")))
        self.assertFalse(session.exchange("move 10 190 300"))
        session.exchange("up 11 190 300")
        self.assertIn("Switch  /  toggle", texts(session.exchange("down 12 441 300")))
        session.exchange("up 13 441 300")
        session.exchange(buttons["Reset"])
        self.assertFalse(session.exchange("down 14 441 300"))

    @unittest.skipUnless(os.getenv("MAIA_TK_TEST"), "Needs a graphical session")
    def test_window(self):
        root = tk.Tk()
        ui = Desktop(root, self.notes)
        self.addCleanup(root.destroy)
        self.addCleanup(ui.stop)

        def click(x, y):
            ui.click(SimpleNamespace(x=x*ui.scale, y=y*ui.scale))
            root.update()

        def visible():
            return [ui.canvas.itemcget(i, "text") for i in ui.canvas.find_all()
                    if ui.canvas.type(i) == "text"]

        root.update()
        click(186, 258)
        ui.move(SimpleNamespace(x=720*ui.scale, y=400*ui.scale))
        ui.release()
        self.assertEqual(visible().count("Slider  /  change"), 2)
        click(190, 305)
        self.assertIn("CheckBox  /  toggle", visible())
        click(452, 305)
        self.assertIn("Switch  /  toggle", visible())
        click(700, 412)
        self.assertIn("1", visible())
        click(700, 436)
        self.assertNotIn("1", visible())
        self.assertIn("2", visible())
        click(990, 140)
        self.assertIn("Confirmation", visible())
        click(490, 410)
        self.assertEqual(len(ui.windows), 1)
        self.assertIn("Dialog  /  reset", visible())
        ui.open("meters")
        self.assertIn("65%", visible())
        # Repainting a revolution must not accumulate hidden spokes.
        count = len(ui.canvas.find_all())
        for _ in range(16):
            ui.send("tick")
        self.assertEqual(len(ui.canvas.find_all()), count)
        click(356, 220)
        ui.release()
        self.assertIn("50%", visible())
        self.assertNotIn("65%", visible())
        click(995, 330)
        ui.release()
        self.assertIn("Tap to resume", visible())
        ui.open("selectors")
        self.assertIsNone(ui.timer)
        click(210, 230)
        self.assertIn("Mint", visible())
        click(200, 310)
        self.assertIn("Amber", visible())
        self.assertNotIn("Mint", visible())
        click(820, 230)
        self.assertIn("-1", visible())
        click(520, 530)
        ui.move(SimpleNamespace(x=520*ui.scale, y=250*ui.scale))
        ui.release()
        self.assertIn("December", visible())
        self.assertNotIn("June", visible())
        click(520, 418)
        ui.release()
        self.assertEqual(visible().count("July"), 2)
        ui.open("scicalc")
        for x, y in ((430, 396), (660, 442), (540, 396), (800, 442)):
            click(x, y)
        self.assertIn("= 5", visible())
        ui.open("alarm")
        click(330, 315)
        self.assertIn("TIMER: 00:10", visible())
        ui.open("keys")
        click(920, 320)
        ui.release()
        self.assertIn("7|", visible())
        ui.open("notes")
        click(560, 180)
        self.assertIn("Shift", visible())
        self.assertFalse(ui.dirty)
        click(310, 466)
        ui.release()
        self.assertTrue(ui.dirty)
        self.assertIn("a|", visible())
        click(960, 466)
        ui.release()
        self.assertFalse(ui.dirty)
        click(560, 180)
        self.assertNotIn("Shift", visible())
        ui.key(SimpleNamespace(keysym="x", char="x", state=0))
        self.assertTrue(ui.dirty)
        with patch("gallery.messagebox.askyesno", return_value=False):
            ui.open("alarm")
        self.assertEqual(ui.app, "notes")
        click(310, 180)
        self.assertFalse(ui.dirty)
        self.assertEqual(self.notes.read_text(), "x")
        self.assertIsNotNone(ui.session)


if __name__ == "__main__":
    unittest.main()
