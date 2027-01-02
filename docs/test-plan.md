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
- Switch palettes and toggle legendary sound and lights independently. Reload and pick up the items. Check that the selected settings still apply.

## Experimental Loot Midgets

- Enable the feature and debug logging. Press **Test next container** once, then open the next eligible unused container. Confirm a single 100% test roll and exactly one queued spawn; verify normal category chances are unchanged. The request should remain armed when an ineligible, distant, already-used, or not-yet-ready container is encountered.
- Check registration of the HUD, lock-change and reset listeners. Set one category at a time to 100% and the others to 0%. Try a fresh dresser, ammo box, trash can, mailbox and safe.
- Approach nearby enemies, loot a corpse and unlock a door. None should trigger a roll. Aim at an eligible unlocked container. QuickLoot alone should trigger once, before any transfer. Repeat with an owned container in stealing mode.
- Inspect a locked safe, fail a pick and cancel. Confirm zero rolls. Successfully unlock it and check for a single roll even when QuickLoot appears immediately afterward. Repeat with a key. Locking a container must never trigger a roll.
- Scroll, take an item, reopen, change the chance and reload a save made after the roll. Confirm one logged result per reference, including a miss. Verify two different references of the same base roll independently and a real container reset permits another roll.
- Check a raised wall safe, a tight interior, an elevated walkway, blocked ground and an occupied doorway. Expect one nearby actor or a logged retry. Test a partition and a floor below a walkway. Check for an unobstructed route toward the player.
- Force a failed placement, reopen the same source and try a disabled category. The retry should stay queued. Save and reload. At the next eligible unused source, check for one claimed retry with no random draw. Fail again and repeat. After success the next source must use its configured chance. Also save during actor verification and confirm the same actor resumes without a second spawn.
- Confirm no existing enemy changes size, gear or faction. The new NPC should have a visible body, be hostile to the player and cause no faction penalty when killed. Check humanoids, feral ghouls, Assaultrons and Major Gutsies.
- For weapon-capable humanoid templates, verify a random eligible ranged or melee weapon is added and equipped. Ranged weapons must also get ammunition compatible with the selected weapon. Feral Ghouls, Assaultrons and Major Gutsies must retain their native attacks and must not receive a human weapon. If the game rejects a weapon equip, the midget should still spawn and log that it continues unarmed.
- Compare 20%, 50% and 100% size on fresh containers. Verify stable movement, the temporary 2× speed bonus and one golden burst. Turn the burst off and test with beam particles on, then reverse both settings.
- Verify the midget's active voice lines are pitched to 1.20×, including dialogue-menu lines, while ordinary NPC/player voices remain unchanged. Check line duration and lip-sync for drift.
- On death, verify two Legendary, three Epic and three Rare drops mixed across guns, melee and armor, two ammo stacks, and random mods that fit each item.
- Confirm each spawned item is an actual Actor::DropObject result, keeps weapon OMODs, lands in a spread pattern and receives a verified upward impulse where supported by its physics body.
- Re-test existing enemy weapon stack/attachment preservation and melee beam surface-centroid anchoring. With debug logging, drop a cane, bat and curved blade. Watch a bounds fallback for at least four seconds. Check for live triangles, NIF triangles or an explicit bounds-retained diagnostic, then move the weapon. Repeated probes must stop. Test mismatched attachment meshes and an explicit anchor too.
- Check difficulty multipliers at Very Easy, Easy, Normal, Hard, Very Hard, Survival and True Survival. Fallout 4's own enemy damage multiplier must not be duplicated.
