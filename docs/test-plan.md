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
- Enable debug logging. Set every enemy chance to 0 except Raiders at 100%. Enter a fresh hostile Raider encounter and approach within 600 units. Confirm the scanner reports nearby candidates, exactly one group roll, a queued placement and one created midget. Existing Raiders must remain unchanged.
- Verify one roll per connected group, not per NPC. Let extra group members enter scan range after the first roll; they must join the saved group state without producing a second midget. A separate nearby group beyond the 560-unit clustering radius should receive its own roll.
- Test isolated Raider, Gunner, Brotherhood, Synth, Super Mutant and Feral Ghoul encounters. Set one matching category to 100% at a time, others to 0%, and confirm the triggering group is correctly categorized.
- Test Forged, Nuka-World Disciple/Operator/Pack, Rust Devil and Children of Atom encounters under the shared DLC humanoid chance. They must still be separate exact faction-family groups. Test both interiors and exteriors.
- Test Assaultron and Major Gutsy groups using the new Robots chance. Include a lone Assaultron, a group of several Assaultrons, and a Major Gutsy. Confirm each receives one group roll and that other robot variants do not get misclassified as DLC humanoids.
- With a chance win, verify that the spawned midget's faction/race family is selected uniformly from the full eligible template catalog, independently of the faction that triggered the roll. Repeated tests should not weight a family merely because it has more NPC base records. Confirm the NPC template is randomly selected from the chosen family.
- For weapon-capable humanoid templates, verify a random eligible ranged or melee weapon is added and equipped. Ranged weapons must also get ammunition compatible with the selected weapon. Feral Ghouls, Assaultrons and Major Gutsies must retain their native attacks and must not receive a human weapon. If the game rejects a weapon equip, the midget should still spawn and log that it continues unarmed.
- Set all category chances to 0%, then 100%, and confirm 0 prevents fresh rolls and 100% guarantees fresh group wins. Previously considered NPC references must not reroll when a chance is changed.
- Save and reload after both a winning and missed encounter. Revisit the area and confirm no duplicate roll or midget appears for the same NPC references. Confirm a genuinely reset NPC reference becomes eligible again.
- Test groups across an elevated highway, a tight interior, an occupied doorway and a broken walkway. Expect safe placement or a logged skip; never accept a spawn embedded in geometry or directly on an existing actor.
- Test the anchor dying or leaving the area before placement. The plan should be discarded safely, without changing unrelated actors.
- Compare 20%, 50% and 100% size on fresh encounters. Verify stable movement, the temporary 2× speed bonus and one golden burst. Turn the burst off and test with beam particles on, then reverse both settings.
- Verify the midget's active voice lines are pitched to 1.20×, including dialogue-menu lines, while ordinary NPC/player voices remain unchanged. Check line duration and lip-sync for drift.
- On death, verify two Legendary, three Epic and three Rare drops mixed across guns, melee and armor, two ammo stacks, and random mods that fit each item.
- Confirm each spawned item is an actual Actor::DropObject result, keeps weapon OMODs, lands in a spread pattern and receives a verified upward impulse where supported by its physics body.
- Re-test existing enemy weapon stack/attachment preservation and melee beam surface-centroid anchoring.
- Check difficulty multipliers at Very Easy, Easy, Normal, Hard, Very Hard, Survival and True Survival. Fallout 4's own enemy damage multiplier must not be duplicated.
