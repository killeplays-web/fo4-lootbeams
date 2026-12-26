#!/usr/bin/env python3
import configparser
import json
from pathlib import Path

root = Path(__file__).resolve().parents[1]
folder = root / "res/MCM/Config/LootBeams"
cfg = json.loads((folder / "config.json").read_text())
defaults = configparser.ConfigParser()
defaults.read(folder / "settings.ini")
legacy = configparser.ConfigParser()
legacy.read(root / "res/F4SE/Plugins/LootBeams.ini")
assert cfg["modName"] == folder.name
seen = set()
for ctl in cfg["content"] + [c for page in cfg["pages"] for c in page["content"]]:
    if "id" not in ctl:
        continue
    key, section = ctl["id"].split(":")
    assert ctl["id"].lower() not in seen
    seen.add(ctl["id"].lower())
    val = defaults.getint(section, key)
    assert legacy.getint(section, key) == val
    opt = ctl["valueOptions"]
    assert opt["sourceType"] in ("ModSettingBool", "ModSettingInt")
    if ctl["id"] == "iMaxLights:Main":
        assert opt["max"] == 64 and val == 4
    if ctl["type"] == "slider":
        assert opt["min"] <= val <= opt["max"] and opt["step"] > 0
    elif ctl["type"] == "stepper":
        assert 0 <= val < len(opt["options"])
    elif ctl["type"] == "switcher":
        assert val in (0, 1)
    else:
        raise AssertionError(ctl)
assert len(seen) == 31
assert legacy.getint("Main", "bDebugLog") == 0
assert defaults.getint("Main", "iHeightPercent") == 75
assert defaults.getint("Main", "iWidthPercent") == 90
assert defaults.getint("Main", "iColorPalette") == 0
assert defaults.getint("DeathDrops", "bDropEnemyWeapons") == 0
assert defaults.getint("LootMidget", "bLootMidgets") == 0
assert defaults.getint("LootMidget", "iLootMidgetChance") == 5
assert defaults.getint("LootMidget", "iLootMidgetSize") == 50
midget_size = next(c for c in cfg["pages"][1]["content"] if c.get("id") == "iLootMidgetSize:LootMidget")
assert (midget_size["valueOptions"]["min"], midget_size["valueOptions"]["max"]) == (20, 100)
midget_chance = next(c for c in cfg["pages"][1]["content"] if c.get("id") == "iLootMidgetChance:LootMidget")
assert midget_chance["valueOptions"]["min"] == 0
assert midget_chance["valueOptions"]["max"] == 100
assert midget_chance["valueOptions"]["step"] == 1
assert not (root / "res/MCM/Settings").exists()
print(f"Validated {len(seen)} MCM controls, defaults and legacy overrides.")
