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
print("%d failed" % failed)
sys.exit(1 if failed else 0)
