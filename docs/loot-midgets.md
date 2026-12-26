# Experimental Loot Midgets

Loot Midgets are an opt-in encounter variant. Keep the MCM switch off on a regular save until the feature has been tested in-game.

## Settings and behavior

- Enable **Loot Midgets** in MCM. Each container source (dressers and cabinets, ammo boxes, trash, mailboxes, other) has its own 0-100% chance.
- The roll happens the first time you open a container or take something from it. Used containers are stored in the F4SE co-save. Locked containers count once unlocked. Player-built storage is ignored.
- A success spawns a hostile humanoid from the supported factions at your position. It is converted after 1.5 seconds of stable 3D. Actors in power armor are never converted.
- Sources are matched by model path. Set `bDebugLog=1` to log each container's model and source.
- **New Loot Midget size** defaults to 50%. Choose 100% to skip the scale change for testing, or 20% for the original size. Changing this setting does not repair actors already saved. Enable `bDebugLog=1` to log group counts.
- Health and attack output receive additional difficulty-dependent multipliers. Fallout 4's own difficulty damage scaling remains active separately.
- On death, the midget attempts eight drops (two Legendary, three Epic, three Rare), each a gun, melee weapon or armor piece with equal chance, plus two ammo stacks. Higher tiers get random mods more often and favor more valuable ones.

## NPC voice pitch

The pitch adjustment is specific to the Loot Midget actor. The runtime checks that actor's high-process voice handle (voice slot 0), and applies a 1.20× frequency ratio only while that handle is valid and playing. A new line is handled when the engine assigns a new sound ID. No shared player voice category or other NPC's handle is modified.

Raising playback frequency also raises playback rate, so lines can finish sooner and lip-sync may drift slightly. In-game checks should compare several voice types and dialogue lines. Normal actors and player voices should sound unchanged.

## Validation

Test on a separate save. Confirm the midget spawn chance, actor modifiers, all loot tiers, OMOD retention, item tosses, and voice behavior. See [the gameplay test plan](test-plan.md).
