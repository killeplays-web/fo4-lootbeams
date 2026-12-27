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
- Enable debug logging. Set all five container categories to 0 except one at 100%. Walk up to a matching container and open the QuickLoot HUD. Confirm exactly one category roll is logged, followed by one queued placement and at most one spawned midget.
- Verify that generic activation without the QuickLoot HUD does not spawn anything. Verify that opening a normal non-QuickLoot container menu does not spawn anything. Verify that taking items from an already open HUD does not produce a second roll or another midget.
- Test both loot and steal-mode QuickLoot HUD opens. Pickpocket mode must not trigger a midget. Test a locked container and confirm no spawn.
- Test dressers/desks/cabinets, ammo boxes, trash cans/dumpsters, mailboxes and other containers. Ensure model-path categorization selects the correct MCM chance. 0% prevents a new roll; 100% guarantees a fresh container wins.
- Save and reload after a winning and a missed container. Reopening either same reference must not reroll. A genuine cell/reference reset should make that same container eligible again.
- Confirm the exact container reference in the log is the one whose HUD opened. Rapidly open multiple containers and verify queue bounds and no cross-container mix-up.
- With each category at 100%, open fresh containers repeatedly and record the selected NPC faction. Faction groups should be sampled evenly, not weighted by the number of NPC base records. Verify Raider, Gunner, Brotherhood, Synth, Super Mutant, Feral Ghoul, Forged, Nuka-World Disciple/Operator/Pack, Rust Devil, Children of Atom, standard/Invader/Dominator/Gunner Assaultron variants and Major Gutsy groups where loaded.
- Confirm each new midget uses a random NPC template from the selected faction group. Existing actors must never be converted, resized, re-factioned or have their weapons changed.
- For Raiders, Gunners, Brotherhood, Synths, Super Mutants and DLC humanoids, verify a random eligible ranged or melee weapon is added and equipped. Ranged weapons must also receive ammunition. Feral Ghouls, Assaultrons and Major Gutsies must retain their native attacks; no human weapon is added. If an equip is rejected, the midget should still initialize and log that it remains unarmed.
- Test the spawn position beside containers on an elevated highway, in a tight interior, by an occupied doorway and on a broken walkway. Expect safe placement or a logged skip; never accept a spawn embedded in geometry or on top of another actor.
- Compare 20%, 50% and 100% size on fresh containers. Verify stable movement, the temporary speed bonus and one golden burst. Turn the burst off and test with beam particles on, then reverse both settings.
- Verify the midget's active voice lines are pitched to 1.20× while ordinary NPC/player voices remain unchanged. Check line duration and lip-sync for drift.
- On death, verify two Legendary, three Epic and three Rare drops mixed across guns, melee and armor, two ammo stacks, random mods that fit each item, retained weapon OMODs and the expected item-drop behavior.
- Check difficulty multipliers at Very Easy, Easy, Normal, Hard, Very Hard, Survival and True Survival. Fallout 4's own enemy damage multiplier must not be duplicated.
