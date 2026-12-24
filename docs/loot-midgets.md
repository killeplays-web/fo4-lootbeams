# Experimental Loot Midgets

Loot Midgets are an opt-in encounter variant. Keep the MCM switch off on a regular save until the feature has been tested in-game.

## Settings and behavior

- Enable **Loot Midgets** in MCM and set the spawn chance from 0–100%.
- Only supported hostile humanoid groups are considered; the feature waits until at least two nearby eligible hostile actors are present.
- A selected actor is renamed, scaled to 20%, and receives a temporary +100 SpeedMult modifier.
- Health and attack output receive additional difficulty-dependent multipliers. Fallout 4's own difficulty damage scaling remains active separately.
- On death, the midget attempts to produce two Legendary, three Epic, and three Rare weapons, with optional armor/melee extras and a reduced ammo-stack budget. The generated drops use the actor inventory/drop path so stack counts and weapon OMODs can be checked.

## NPC voice pitch

The pitch adjustment is specific to the Loot Midget actor. The runtime checks that actor's high-process voice handle (voice slot 0), and applies a 1.20× frequency ratio only while that handle is valid and playing. A new line is handled when the engine assigns a new sound ID. No shared player voice category or other NPC's handle is modified.

Raising playback frequency also raises playback rate, so lines can finish sooner and lip-sync may drift slightly. In-game checks should compare several voice types and dialogue lines. Normal actors and player voices should sound unchanged.

## Validation

Test on a separate save. Confirm the midget spawn chance, actor modifiers, all loot tiers, OMOD retention, item tosses, and voice behavior. See [the gameplay test plan](test-plan.md).
