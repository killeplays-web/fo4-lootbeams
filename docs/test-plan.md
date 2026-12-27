# In-game checks

Use a separate save on Fallout 4 AE 1.11.240.

- Drop, rotate, pick up, and drop a weapon again. Check alignment, color, and light removal.
- Walk across the draw limit in both directions. Try each detail preset, change the palette, and disable the core.
- Enter an interior and reload a save. Check for stray beams, duplicate sounds, and lights left behind.
- Compare the same crowded scene with lights off and on. Set `bDebugLog=1` for task and render timing in `LootBeams.log`. These measurements exclude GPU work.
- With enemy drops enabled, compare inventory counts, custom names, modifications, and legendary effects before and after pickup. Include an equipped minigun, a stack count greater than one, two stacks sharing a base form but carrying different OMODs, a two-handed weapon, a melee weapon, and repeated death notifications. Confirm only the game handles the equipped copy. Pick it up and check that a second copy is unavailable. If the exact hand identity is unknown, protect that equipped/ambiguous base while still allowing unrelated, independently eligible unequipped stacks to drop.
- With enemy drops on, give a hostile bloodbug or radroach a Kneecapper Shishkebab. Check the dropped weapon retains the effect and leaves the inventory exactly once. Repeat with a humanoid whose equipped identity cannot be confirmed, an unrelated spare weapon and a quest stack: the unrelated spare may drop, while the ambiguous/equipped base and quest stack remain protected.
- Give a hostile three identical rifles in one equipped stack. Stay nearby for a second before killing them. Confirm exactly two spare copies drop and that the combined recoverable total is three. Repeat with a single equipped rifle, then with an additional legendary variant. Compare inventory counts, not just the number of world objects.
- Take one of the matching rifles through QuickLoot during the delay. Check that the plugin leaves the matching base alone. Try an immediate kill before a live observation, a last-moment weapon switch and repeated notifications.
- Equip a different weapon and give the actor a quest-bound and a normal spare of the same base weapon. With a known hand weapon, only the quest-bound stack should remain. Verify each returned world reference represents one selected stack, and that inventory count decreases exactly once by that stack's count.


## Loot filters

- Toggle each category with loose pickups in view. Check Detour's catalog, Everyday Chef, Nuka-Boy bobbleheads, a recipe and a holo game. Ordinary notes, burnt magazines and loose weapon mods should stay dark.
- Check Stimpaks and food share health red while Jet gets deep crimson. Try a plugin-relative sCollectibles entry and then blacklist it.
- With Armor enabled, compare legendary items just below and at each threshold. Verify a normal upgrade alone never qualifies. Check pink and tall cyan remain in Legendary only, and collectibles have the same cyan with a shorter beam.
- Switch palettes, enable Loot Shine, reload and pick up the items. Check for duplicate sound or lights, especially on promoted gear.

## Experimental Loot Midgets
- Keep the MCM switch off by default; test with a separate save.
- Enable debug logging. Set every enemy chance to 0 except Raiders at 100%. Enter a fresh hostile Raider encounter and approach within 600 units. Confirm the scanner reports nearby candidates, one group roll, a queued placement, and one created midget. The other Raiders must remain unchanged.
- Confirm one midget maximum for a connected group even when it contains several Raiders. Let additional group members enter scan range after the first roll; they must join the saved group state without causing another midget. A separate nearby group beyond the 560-unit clustering radius should receive its own roll. Test Forged and Nuka-World gang groups within 560 units; the shared DLC chance must still produce separate faction-family rolls.
- Test an isolated Raider, Gunner, Brotherhood soldier, Synth, Super Mutant and Feral Ghoul. Set one corresponding chance to 100% at a time and all others to 0%. Verify each uses a matching NPC family and receives the hostile faction isolation.
- Test Forged, Nuka-World Disciple/Operator/Pack, Rust Devil and Children of Atom encounters under the DLC humanoid chance. Also test supported DLC NPCs in interiors and exteriors.
- Set all category chances to 0%, then 100%, and confirm zero prevents new rolls and 100% guarantees fresh group wins. Previously considered NPC references must not reroll when a chance is changed.
- Save and reload after both a winning and a missed encounter. Revisit the area and confirm no duplicate roll or midget appears for the same NPC references. Confirm a genuinely reset enemy reference becomes eligible again.
- Test enemy groups across an elevated highway, a tight interior, an occupied doorway and a broken walkway. Expect safe placement or a logged skip; never accept a spawn embedded in geometry or directly on top of an existing actor.
- Test the anchor dying or leaving the nearby area before placement. The plan should be discarded safely, and no unrelated actor should be moved or changed.
- Compare 20%, 50% and 100% size on fresh encounters. Verify stable movement, the temporary 2× speed bonus and one golden burst. Turn the burst off and test with beam particles on, then reverse both settings.
- Verify the midget's active voice lines are pitched to 1.20×, including dialogue-menu lines, while ordinary NPC/player voices remain unchanged. Check line duration and lip-sync for drift.
- On death, verify two Legendary, three Epic and three Rare drops mixed across guns, melee and armor, two ammo stacks, and random mods that fit each item (more often and more valuable at higher tiers).
- Check that each spawned item is an actual Actor::DropObject result, keeps weapon OMODs, lands in a spread pattern and receives a verified upward impulse where supported by its physics body.
- Re-test the existing enemy weapon stack/attachment preservation and melee beam surface-centroid anchor behavior.
- Check difficulty multipliers at Very Easy, Easy, Normal, Hard, Very Hard, Survival and True Survival. Fallout 4's own enemy damage multiplier must not be duplicated.
