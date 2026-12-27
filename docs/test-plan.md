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
- Enable debug logging. Before entering a fresh area, set a single category to 100%. Approach two containers, save and reload without looting. No actor or burst should appear. Check that the stored winners survive.
- Open one normally and take several items from the other with QuickLoot. Each can release one hostile. Verify locked and player-built sources, and that no existing Gunner changes size or behavior.
- Confirm `native pre-3D placement v2` in LootBeams.log. Test fresh trash cans outdoors and containers indoors. Match each released ID to one creation or cleanup. For a stall, check the last reported reason, cell attachment, model, process and both controllers. Check that a cancelled encounter leaves no actor after reload.
- With friendly Operators, try unopened mailboxes at 100% chance on a separate save. Check that a spawned Operator midget has a visible body when its name and burst appear, can move and attacks the player. Check faction standing, nearby allies and crime after killing it. Repeat after saving and loading during initialization.
- Revisit after ordinary travel, then after a true cell reset. The first visit preserves outcomes. Check that only reset references can roll again, including misses and old OPEN records.
- Test an elevated highway, a tight interior, an occupied doorway and a broken walkway. Expect safe placement or a skipped encounter. Check for leftover actors after failed name, hostility or controller checks and after changing areas.
- Compare 50% and 100% size on fresh sources. Verify stable movement and a single golden burst. Turn the burst off and test with beam particles on, then reverse both settings.
- On death, verify two Legendary, three Epic, and three Rare drops mixed across guns, melee and armor, two ammo stacks, and random mods that fit each item (more often and more valuable at higher tiers).
- Check that every spawned item is an actual Actor::DropObject result, keeps its weapon OMODs, lands in a spread pattern, and receives a verified upward impulse where its physics body supports it.
- Re-test the existing item-drop stack/attachment preservation and melee beam surface-centroid anchor behavior.
- Verify that a Loot Midget's active voice lines are pitched to 1.20×, including dialogue-menu lines, and that ordinary NPC/player voices remain unchanged. Check line duration and lip-sync for drift.


- Check difficulty multipliers at Very Easy, Easy, Normal, Hard, Very Hard, Survival, and True Survival. New midgets use health multipliers 0.75x, 0.90x, 1.00x, 1.25x, 1.50x, 1.75x, and 1.75x; additional midget attack multipliers 0.75x, 0.85x, 1.00x, 1.15x, 1.30x, 1.50x, and 1.50x respectively. Fallout 4's own enemy damage multiplier remains active and is not duplicated.
