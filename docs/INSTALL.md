# Loot Beams 1.0.1

Requires Fallout 4 AE 1.11.240, the matching F4SE build, and Address Library. MCM is optional.

## Installation

1. Back up your save and previous mod package before upgrading.
2. Install the entire package with Data as the content root. Replace older files, including the ESP, meshes, materials, textures, and MCM defaults.
3. Enable LootBeams.esp (ESL flagged) and launch Fallout 4 through F4SE.

Keep your personal Data/MCM/Settings/LootBeams.ini. It overrides Data/F4SE/Plugins/LootBeams.ini, which overrides MCM defaults. Changes take effect when you close the pause menu. Restart the game after changing render-synchronized follow.

## Performance

Start with Balanced, 1800 draw distance, 32 beams, four lights, and particles off. For busy areas on Steam Deck, try Performance, 16 beams, and two lights.

Full detail keeps all layers in range. Balanced removes the halo and particles at about 35% of draw distance and the glow at 65%. Performance uses 25% and 48%. Moving loot keeps mesh tracking in every mode.

Each rarity has eight beam slots, with up to 40 beams overall. The light limit is 64. Reduce it if lights flicker, or set it to zero to keep only beams.

## Loot filters

Use MCM → Loot filters. Weapons, collectibles and aid are on by default. Armor and ammunition are optional. The old miscellaneous value switch and minimum price are ignored. The minimum rarity setting applies to gear and ammo. Legendary only hides all pickups except legendary gear.

- Magazines, bobbleheads, recipes and other collectibles each have a switch. They share Pearlescent cyan (#00FFFF) with a shorter beam.
- Stimpaks and medicine have a separate switch from food and drinks. Both use health red (#CF4747). Drugs and chems use deep crimson (#A41028).
- Clothing and armor use the higher tier from value or protection, including upgrades. Uncommon starts at 25 caps or 5 protection, rare at 250 or 20, epic at 1000 or 50. Legendary gear keeps its existing promotion rules.

Collectibles use keywords, models and names across plugins. Other collectibles include game tapes and tagged collectibles. For unrecognized items, add base forms to sCollectibles under [Main] in Data/F4SE/Plugins/LootBeams.ini. For example, sCollectibles=MyMod.esp|000801,Example.esl|802. These use the Other collectibles switch. The blacklist takes priority.

## Legendary rolls

An active legendary attachment starts at orange. Seraph pink (#FF9AB8) starts at +25% over base damage or protection. Pearlescent cyan starts at +50%. Adjust both percentages in Loot filters. The effective Pearlescent threshold is at least one percentage point above Seraph.

The comparison uses the dropped instance against its own base form, including typed damage or resistances. Installed upgrades count. Player perks and conditional effects outside these stats do not count. Missing instance data or a zero base keeps the orange beam. These colors do not change item stats or drop odds.

Color reference for health, Seraph and Pearlescent is the [BL2 community rarity table](https://github.com/BLCM/BLCMods/blob/master/Borderlands%202%20mods/Greem/Resources/BL2/Rarity%20Colours.txt). Deep crimson is a custom shade.

## Exclusions and compatibility

To exclude base items, set sBlacklist under [Main] in Data/F4SE/Plugins/LootBeams.ini. For example, sBlacklist=MyMod.esp|000801,FE123AAA. Plugin-relative IDs survive load order changes.

Loot Beams uses its own legendary sound and light settings. Disable overlapping effects in other mods if necessary.

## Updating Loot Midgets

Replace `Data/F4SE/Plugins/LootBeams.dll` and both files in `Data/MCM/Config/LootBeams/` (`config.json` and `settings.ini`). Merge the new container chances into `Data/F4SE/Plugins/LootBeams.ini` if using standalone settings. Keep your personal MCM settings. See [container triggers](loot-midgets.md).

## Enemy weapon drops

This experimental option changes inventories and runs independently of the visual settings. Leave it off for visual effects only. Test on a separate save before enabling it in regular play. Set iDropImpulse to 0 to disable the toss.

Open MCM → Loot Beams → Gameplay. Enemy weapon drops is off by default. When enabled, each extra weapon is dropped separately and linked to the body through Fallout’s dropped-item list. Taking a linked weapon from either location should collect it once. If registration fails the weapon remains on the ground. Uncertain copies stay on the body. The existing limit of 32 drop operations per corpse still applies.

Enable Armor Drops defaults to on under Enemy weapon drops. Turn it off to leave legendary armor on the body. This setting does not change Loot Midget rewards or armor beam visibility.

To roll back, restore the previous package and your backup save.
