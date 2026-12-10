#!/usr/bin/env python3
"""Checks the key map file and the key-to-command logic. Needs no keypad
and no evdev: python3 tools/keypad/test_keymap.py"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import met_keypad

keymap = met_keypad.KeyMap(os.path.join(os.path.dirname(os.path.abspath(__file__)), "keymap.txt"))
failed = 0


def check(condition, what):
    global failed
    if not condition:
        failed += 1
        print("FAILED:", what)
    else:
        print("ok     ", what)


check(len(keymap.keys) == 16, "the key map has 16 keys (it has %d)" % len(keymap.keys))
check(len(set(k["command"] for k in keymap.keys.values())) == 16, "every key sends a different command")
check(all(k["label"] and k["plain"] for k in keymap.keys.values()), "every key has both label sets")
groups = set(k["group"] for k in keymap.keys.values())
check(groups == {"dynamics", "display", "layers", "reset"}, "keys fall into the four color groups")
check(sum(1 for k in keymap.keys.values() if k["group"] == "reset") == 1, "Reset is alone in its group")
repeating = sorted(k["command"] for k in keymap.keys.values() if k["repeat"])
check(repeating == ["frictionAngle down", "frictionAngle up", "latitude down", "latitude up"], "only the four step keys repeat")
check(met_keypad.commands_for(keymap, "KEY_KP7", 1) == "coriolis toggle", "a press sends the command")
check(met_keypad.commands_for(keymap, "KEY_KP7", 2) is None, "holding Coriolis does not repeat")
check(met_keypad.commands_for(keymap, "KEY_KP8", 2) == "latitude up", "holding Latitude + repeats")
check(met_keypad.commands_for(keymap, "KEY_KPASTERISK", 2) is None, "holding Colormap does not repeat")
check(met_keypad.commands_for(keymap, "KEY_KP8", 0) is None, "a release sends nothing")
check(met_keypad.commands_for(keymap, "KEY_A", 1) is None, "an unmapped key sends nothing")

# Held keys, such as rain: on while down, off when released
held = dict(keymap.keys)
keymap.keys["KEY_TEST"] = {"command": "rain", "label": "Rain", "plain": "Rain", "group": "layers", "repeat": False, "hold": True}
check(met_keypad.commands_for(keymap, "KEY_TEST", 1) == "rain on", "a hold key sends on when pressed")
check(met_keypad.commands_for(keymap, "KEY_TEST", 2) == "rain on", "and keeps sending on while held, to outlast the sandbox's time limit")
check(met_keypad.commands_for(keymap, "KEY_TEST", 0) == "rain off", "and off when released")
keymap.keys = held

# The setup tool: assigning keys, refusing a key twice, and writing a map the daemon can read
import tempfile

import setup_keymap

commands = [f[1] for f in setup_keymap.FUNCTIONS]
check(len(set(commands)) == len(commands), "the setup tool offers %d functions, each with its own command" % len(commands))
pad = setup_keymap.KeyAssignments(0x1234, 0xABCD, "Test pad")
check(pad.assign(0, "KEY_A") is None, "a free key is taken")
check(pad.assign(2, "KEY_A") == 0 and 2 not in pad.keys, "a key that already has a function is refused")
check(pad.assign(0, "KEY_A") is None, "pressing a function's own key again is fine")
pad.assign(2, "KEY_B")
pad.assign(commands.index("rain"), "KEY_C")
pad.assign(5, "KEY_D")
pad.clear(5)
with tempfile.TemporaryDirectory() as directory:
    path = os.path.join(directory, "sub", "keymap.txt")
    pad.write(path)
    made = met_keypad.KeyMap(path)
check(made.devices == [(0x1234, 0xABCD)], "the written map names the pad by its USB ID")
check(sorted(made.keys) == ["KEY_A", "KEY_B", "KEY_C"], "skipped and cleared functions are left out")
check(made.keys["KEY_A"]["command"] == "coriolis toggle" and made.keys["KEY_B"]["repeat"], "commands and the repeat option survive")
check(met_keypad.commands_for(made, "KEY_C", 1) == "rain on" and met_keypad.commands_for(made, "KEY_C", 0) == "rain off", "a rain key made by the tool holds")

print("%d failed" % failed)
sys.exit(1 if failed else 0)
