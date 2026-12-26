# In-game checks

Use a separate save on Fallout 4 AE 1.11.240.

- Drop, rotate, pick up, and drop a weapon again. Check alignment, color, and light removal.
- Walk across the draw limit in both directions. Try each detail preset, change the palette, and disable the core.
- Enter an interior and reload a save. Check for stray beams, duplicate sounds, and lights left behind.
- Compare the same crowded scene with lights off and on. Set `bDebugLog=1` for task and render timing in `LootBeams.log`. These measurements exclude GPU work.
- With enemy drops enabled, compare inventory counts, custom names, modifications, and legendary effects before and after pickup. Include an equipped minigun, a stack count greater than one, two stacks sharing a base form but carrying different OMODs, a two-handed weapon, a melee weapon, and repeated death notifications. Confirm only the game handles the equipped copy. Pick it up and check that a second copy is unavailable. A spare sharing its base stays on the body. If the hand weapon is unknown, all spares stay on the body.
- Equip a different weapon and give the actor a quest-bound and a normal spare of the same base weapon. With a known hand weapon, only the quest-bound stack should remain. Verify each returned world reference represents one selected stack, and that inventory count decreases exactly once by that stack's count.


## Experimental Loot Midgets
- Keep the MCM switch off by default; test with a separate save.
- Confirm that only hostile groups with at least two supported humanoid archetypes are rolled, and that the chance slider accepts 0–100%.
- Load a save from before the encounter. Enable the feature with two ordinary hostile Gunners already nearby. Set chance to 100% and size to 100%. Verify names, movement and attacks, then reload the original save and repeat at 50%. Compare the logged actor IDs and controller status.
- Set chance to 0%, then 100% in the same encounter. Check that the group becomes eligible and reloading or changing size does not stack buffs on existing midgets.
- On death, verify two Legendary, three Epic, and three Rare drops mixed across guns, melee and armor, two ammo stacks, and random mods that fit each item (more often and more valuable at higher tiers).
- Check that every spawned item is an actual Actor::DropObject result, keeps its weapon OMODs, lands in a spread pattern, and receives a verified upward impulse where its physics body supports it.
- Re-test the existing item-drop stack/attachment preservation and melee beam surface-centroid anchor behavior.
- Verify that a Loot Midget's active voice lines are pitched to 1.20×, including dialogue-menu lines, and that ordinary NPC/player voices remain unchanged. Check line duration and lip-sync for drift.


- Check difficulty multipliers at Very Easy, Easy, Normal, Hard, Very Hard, Survival, and True Survival. New midgets use health multipliers 0.75x, 0.90x, 1.00x, 1.25x, 1.50x, 1.75x, and 1.75x; additional midget attack multipliers 0.75x, 0.85x, 1.00x, 1.15x, 1.30x, 1.50x, and 1.50x respectively. Fallout 4's own enemy damage multiplier remains active and is not duplicated.
