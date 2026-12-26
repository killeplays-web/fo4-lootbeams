# Experimental Loot Midgets

Loot Midgets are an opt-in encounter variant. Keep the MCM switch off on a regular save until the feature has been tested in-game.

## Settings and behavior

- Enable **Loot Midgets** in MCM and set the spawn chance from 0–100%.
- Only supported hostile humanoid groups are considered; the feature waits until at least two nearby eligible hostile actors are present.
- The plugin converts existing enemies. It checks active actors every 750 ms, including actors already present when you enable the switch. Each actor has a fixed roll based on its reference ID.
- A new conversion needs stable 3D and a character controller for 1.5 seconds. The plugin confirms the name and applies a temporary SpeedMult bonus. Existing named midgets are not resized again.
- **New Loot Midget size** defaults to 50%. Choose 100% to skip the scale change for testing, or 20% for the original size. Changing this setting does not repair actors already saved. Enable `bDebugLog=1` to log group counts.
- Health and attack output receive additional difficulty-dependent multipliers. Fallout 4's own difficulty damage scaling remains active separately.
- On death, the midget attempts eight drops (two Legendary, three Epic, three Rare), each a gun, melee weapon or armor piece with equal chance, plus two ammo stacks. Higher tiers get random mods more often and favor more valuable ones.

## NPC voice pitch

The pitch adjustment is specific to the Loot Midget actor. The runtime checks that actor's high-process voice handle (voice slot 0), and applies a 1.20× frequency ratio only while that handle is valid and playing. A new line is handled when the engine assigns a new sound ID. No shared player voice category or other NPC's handle is modified.

Raising playback frequency also raises playback rate, so lines can finish sooner and lip-sync may drift slightly. In-game checks should compare several voice types and dialogue lines. Normal actors and player voices should sound unchanged.

## Validation

Test on a separate save. Confirm the midget spawn chance, actor modifiers, all loot tiers, OMOD retention, item tosses, and voice behavior. See [the gameplay test plan](test-plan.md).
