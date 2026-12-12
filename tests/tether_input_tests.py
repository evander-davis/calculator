"""Headless host-input and unchanged Tk geometry regression checks."""

import importlib.util
from pathlib import Path
import re
from types import SimpleNamespace
import unittest
from unittest.mock import patch


ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("tether_viewer", ROOT / "tools/tether_viewer.py")
tether = importlib.util.module_from_spec(spec)
spec.loader.exec_module(tether)


class IdleQueue:
    def __init__(self):
        self.pending = {}
        self.sequence = 0
        self.focus = None

    def after_idle(self, callback):
        self.sequence += 1
        self.pending[self.sequence] = callback
        return self.sequence

    def after_cancel(self, token):
        self.pending.pop(token, None)

    def run(self):
        pending, self.pending = self.pending, {}
        for callback in pending.values():
            callback()

    def focus_get(self):
        return self.focus

    def focus_set(self):
        pass


class WidgetRecorder:
    def __init__(self, kind, parent, **options):
        self.kind = kind
        self.parent = parent
        self.options = options
        self.grid_options = None
        self.bindings = {}
        self.rows = []
        self.columns = []

    def grid(self, **options):
        self.grid_options = options

    def pack(self, **options):
        self.pack_options = options

    def place(self, **options):
        self.place_options = options

    def bind(self, event, callback):
        self.bindings[event] = callback

    def grid_rowconfigure(self, index, **options):
        self.rows.append((index, options))

    def grid_columnconfigure(self, index, **options):
        self.columns.append((index, options))


class TetherInputTests(unittest.TestCase):
    def viewer(self):
        viewer = tether.Viewer.__new__(tether.Viewer)
        viewer.root = IdleQueue()
        viewer.pending_releases = {}
        viewer.screenshot_held = set()
        viewer.keycaps = {}
        viewer.windowing_system = "x11"
        viewer.packed_aqua_keys = False
        viewer.status = SimpleNamespace(set=lambda _message: None)
        viewer.frame_details = "Test frame metrics"
        viewer.hover_key = None
        viewer.hover_hint = None
        viewer.last_ppm = tether.PPM_HEADER + bytes(tether.RGB888_BYTES)
        viewer.packets = []
        viewer.ser = SimpleNamespace(write=viewer.packets.append)
        viewer.input = tether.KeyInput(viewer.send_key, viewer.refresh_keycaps)
        return viewer

    def event(self, keysym, keycode, char="", state=0):
        return SimpleNamespace(keysym=keysym, keycode=keycode, char=char, state=state)

    def test_protocol_and_host_key_self_tests(self):
        tether.run_protocol_self_test()
        tether.run_input_self_test()

    def test_enum_bytes_match_current_portable_api(self):
        header = (ROOT / "include/calc/calculator.hpp").read_text()
        body = re.search(r"enum class Key[^\{]*\{([^}]+)\}", header, re.S).group(1)
        names = [name.strip() for name in body.split(",") if name.strip()]
        for value, name in enumerate(names):
            with self.subTest(key=name):
                self.assertEqual(int(getattr(tether.CalcKey, "None_" if name == "None" else name)), value)

    def test_x11_repeat_pairs_do_not_toggle_second(self):
        viewer = self.viewer()
        event = self.event("Tab", 23, "\t")
        self.assertEqual(viewer.on_key(event), "break")
        viewer.on_key_release(event)
        viewer.on_key(event)  # X11 repeat press cancels pending release.
        viewer.root.run()
        self.assertEqual(viewer.packets, [b"K\x4b"])
        self.assertTrue(viewer.input.second)
        viewer.on_key_release(event)
        viewer.root.run()
        viewer.on_key(event)  # A real later tap toggles it off.
        self.assertEqual(viewer.packets, [b"K\x4b", b"K\x4b"])
        self.assertFalse(viewer.input.second)

    def test_one_shot_does_not_repeat_as_an_unshifted_digit(self):
        viewer = self.viewer()
        alpha = self.event("grave", 49, "`")
        digit = self.event("1", 10, "1")
        viewer.on_key(alpha)
        viewer.on_key_release(alpha)
        viewer.root.run()
        viewer.on_key(digit)
        viewer.on_key_release(digit)
        viewer.on_key(digit)
        self.assertEqual(viewer.packets, [b"K\x4c", b"K\x02"])
        viewer.on_key_release(digit)
        viewer.root.run()
        viewer.on_key(digit)
        viewer.on_key(digit)
        self.assertEqual(viewer.packets[-2:], [b"K\x02", b"K\x02"])

    def test_release_uses_physical_key_identity(self):
        viewer = self.viewer()
        viewer.on_key(self.event("plus", 21, "+", 1))
        viewer.on_key(self.event("3", 12, "3"))
        viewer.on_key_release(self.event("equal", 21, "="))
        viewer.root.run()
        self.assertFalse(viewer.input.pressed(tether.CalcKey.Add))
        self.assertTrue(viewer.input.pressed(tether.CalcKey.Digit3))
        self.assertEqual(viewer.packets, [b"K\x0c", b"K\x04"])

    def test_aqua_packing_is_gated_by_verified_runtime_version(self):
        self.assertTrue(tether.packed_aqua_keycodes("aqua", "8.6.18"))
        self.assertTrue(tether.packed_aqua_keycodes("aqua", "8.6.19"))
        for system, version in (("aqua", "8.6.17"), ("aqua", "8.5.9"),
                                ("x11", "8.6.18"), ("win32", "8.6.18"), ("aqua", "unknown")):
            with self.subTest(system=system, version=version):
                self.assertFalse(tether.packed_aqua_keycodes(system, version))
        self.assertEqual(tether.host_token(0x123456), ("host", 0x123456))

    def test_aqua_modifier_and_character_bits_do_not_change_physical_identity(self):
        viewer = self.viewer()
        viewer.windowing_system = "aqua"
        viewer.packed_aqua_keys = True
        # Virtual zero is a genuine physical key, even though the unshifted
        # packed event looks like a small ordinary character code.
        viewer.on_key(self.event("a", ord("a"), "a"))
        viewer.on_key_release(self.event("A", (1 << 22) | ord("A"), "A", 1))
        viewer.root.run()
        self.assertFalse(viewer.input.held)
        viewer.on_key(self.event("plus", (24 << 24) | (1 << 22) | ord("+"), "+", 1))
        viewer.on_key(self.event("3", (20 << 24) | ord("3"), "3"))
        viewer.on_key_release(self.event("equal", (24 << 24) | ord("="), "="))
        viewer.root.run()
        self.assertFalse(viewer.input.pressed(tether.CalcKey.Add))
        self.assertTrue(viewer.input.pressed(tether.CalcKey.Digit3))
        self.assertEqual(viewer.packets, [b"K\x31", b"K\x0c", b"K\x04"])

    def test_aqua_synthetic_text_without_release_is_a_tap(self):
        viewer = self.viewer()
        viewer.windowing_system = "aqua"
        viewer.packed_aqua_keys = True
        viewer.invoke_key(tether.CalcKey.Alpha)
        for virtual, letter in ((0x80, "a"), (0x81, "b")):
            event = self.event(letter, (virtual << 24) | ord(letter), letter)
            viewer.on_key(event)
            self.assertFalse(viewer.input.held)
            self.assertFalse(viewer.input.alpha)
            viewer.on_key_release(event)  # Ignore synthetic releases if supplied.
        self.assertFalse(viewer.pending_releases)
        self.assertEqual(viewer.packets, [b"K\x4c", b"K\x31", b"K\x32"])

    def test_aqua_option_translation_is_not_guessed_from_us_glyphs(self):
        self.assertEqual(tether.host_key("s", "", 16, "aqua"), tether.CalcKey.Sin)
        self.assertEqual(tether.host_key("S", "", 17, "aqua"), tether.CalcKey.ASin)
        self.assertIsNone(tether.host_key("ssharp", "ß", 16, "aqua"))
        self.assertEqual(tether.host_key("eacute", "2", 1, "aqua"), tether.CalcKey.Digit2)

    def test_focus_loss_clears_pending_repeat_and_mouse_without_wire_events(self):
        viewer = self.viewer()
        event = self.event("Tab", 23, "\t")
        viewer.on_key(event)
        viewer.on_key_release(event)
        before = list(viewer.packets)
        viewer.check_focus()
        self.assertFalse(viewer.pending_releases)
        self.assertFalse(viewer.input.held)
        self.assertTrue(viewer.input.second)  # Device still has this layer.
        self.assertEqual(viewer.packets, before)
        viewer.mouse_press(tether.CalcKey.Square)
        self.assertFalse(viewer.input.second)
        viewer.check_focus()
        self.assertFalse(viewer.input.held)
        self.assertEqual(viewer.packets[-1], b"K\x56")

    def test_child_focus_change_keeps_a_held_key(self):
        viewer = self.viewer()
        viewer.on_key(self.event("Left", 113))
        viewer.root.focus = SimpleNamespace(winfo_toplevel=lambda: viewer.root)
        viewer.check_focus()
        self.assertTrue(viewer.input.pressed(tether.CalcKey.Left))

    def test_accessibility_invocation_is_one_semantic_tap(self):
        viewer = self.viewer()
        viewer.invoke_key(tether.CalcKey.Second)
        self.assertTrue(viewer.input.second)
        self.assertFalse(viewer.input.held)
        viewer.invoke_key(tether.CalcKey.Sin)
        self.assertEqual(viewer.packets, [b"K\x4b", b"K\x24"])
        self.assertFalse(viewer.input.held)
        self.assertFalse(viewer.input.second)

    def test_screenshot_never_sends_key_or_repeats_on_hold(self):
        viewer = self.viewer()
        event = self.event("F12", 96)
        with patch.object(Path, "write_bytes") as write:
            viewer.on_key(event)
            viewer.on_key(event)
            self.assertEqual(write.call_count, 1)
            self.assertEqual(write.call_args.args[0], viewer.last_ppm)
            self.assertEqual(viewer.packets, [])

    def test_original_fifty_widget_rectangles_keep_their_geometry_contract(self):
        viewer = self.viewer()
        widgets = []

        def factory(kind):
            def create(parent, **options):
                widget = WidgetRecorder(kind, parent, **options)
                widgets.append(widget)
                return widget
            return create

        with patch.object(tether.tk, "Button", factory("button")), \
             patch.object(tether.tk, "Frame", factory("frame")), \
             patch.object(tether.tk, "Canvas", factory("canvas")):
            viewer.build_keypad()
        buttons = [widget for widget in widgets if widget.kind == "button"]
        self.assertEqual(len(buttons), 50)
        expected_keys = (
            "YEquals Window Zoom Trace Graph Second Fraction Delete Alpha X Stat Math Apps Program Vars Clear "
            "Power Sin Cos Tan FracDecimal Square Comma LParen RParen Divide Log Digit7 Digit8 Digit9 Multiply "
            "Ln Digit4 Digit5 Digit6 Subtract Store Digit1 Digit2 Digit3 Add On Digit0 Dot Negate Enter Up Left Right Down"
        ).split()
        self.assertEqual([key.name for key in viewer.keycaps], expected_keys)
        expected_regular = [(row, col) for row in range(10) for col in range(5)
                            if not (row in (1, 2) and col in (2, 3))]
        for widget, (row, col) in zip(buttons[:46], expected_regular):
            self.assertEqual(widget.grid_options, dict(row=row, column=col, padx=3, pady=3, sticky="nsew"))
            self.assertEqual({name: widget.options[name] for name in ("width", "height", "font", "bd")},
                             dict(width=14, height=2, font=("Segoe UI", 7), bd=2))
        for widget, (row, col) in zip(buttons[46:], ((0, 1), (1, 0), (1, 2), (2, 1))):
            self.assertEqual(widget.grid_options, dict(row=row, column=col, padx=2, pady=1, sticky="nsew"))
            self.assertEqual({name: widget.options[name] for name in ("width", "height", "font", "bd")},
                             dict(width=4, height=1, font=("Segoe UI Symbol", 9, "bold"), bd=2))
        frames = [widget for widget in widgets if widget.kind == "frame"]
        self.assertEqual(frames[0].options["padx"], 8)
        self.assertEqual(frames[0].options["pady"], 8)
        self.assertEqual(frames[1].grid_options, dict(row=1, column=2, rowspan=2, columnspan=2, padx=3, pady=3, sticky="nsew"))
        self.assertEqual(len([widget for widget in widgets if widget.kind == "canvas"]), 50)


if __name__ == "__main__":
    unittest.main()
