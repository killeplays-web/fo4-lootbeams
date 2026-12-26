# Experimental Loot Midgets

Loot Midgets are an opt-in encounter variant. Keep the MCM switch off on a regular save until the feature has been tested in-game.

## Settings and behavior

- Enable **Loot Midgets** in MCM. Dressers, ammo, trash, mailboxes and other containers have independent chances. Each defaults to 5%. Set a category to 0 to suspend it.
- The plugin rolls placed containers within 3,000 units, probes positions for winners within 1,500, and prepares up to two nearby NPC choices within 600. No NPC exists before activation. Opening an unlocked source or taking something with QuickLoot consumes the same roll. Player-built and other runtime references are excluded.
- The F4SE co-save stores wins, misses and used sources. Existing OPEN records still count. A source becomes eligible again when Fallout 4 sends its reference reset during a cell reset or an explicit object reset. Leaving, returning or loading a save preserves the roll. Positive chance changes apply to new rolls.
- At interaction the plugin tries points 104 and 160 units from the source. It checks floor support, slope, overhead space, occupants and a short walkable route with physics rays. These are local checks and cannot guarantee a complete AI path. If all points fail, the encounter is skipped until reset.
- At a safe point the plugin creates a disabled actor, sets its name and scale, then enables it. It checks the resulting controller, 3D, scale and hostility before applying bonuses and starting the effect. A failed or timed-out pending actor is removed. Existing enemies are never selected for conversion.
- **New Loot Midget size** defaults to 50%. Choose 100% to skip rescaling. **Golden spawn burst** uses 24 legendary motes, a short warm flash and low wisps for 0.8 seconds. It has its own MCM switch and adds no persistent effect references.
- Set `bDebugLog=1` for source IDs, models, rolls and reset counts. Test on a separate save.
- Health and attack output receive additional difficulty-dependent multipliers. Fallout 4's own difficulty damage scaling remains active separately.
- On death, the midget attempts eight drops (two Legendary, three Epic, three Rare), each a gun, melee weapon or armor piece with equal chance, plus two ammo stacks. Higher tiers get random mods more often and favor more valuable ones.

## NPC voice pitch

The pitch adjustment is specific to the Loot Midget actor. The runtime checks that actor's high-process voice handle (voice slot 0), and applies a 1.20× frequency ratio only while that handle is valid and playing. A new line is handled when the engine assigns a new sound ID. No shared player voice category or other NPC's handle is modified.

Raising playback frequency also raises playback rate, so lines can finish sooner and lip-sync may drift slightly. In-game checks should compare several voice types and dialogue lines. Normal actors and player voices should sound unchanged.

## Validation

Test on a separate save. Confirm the midget spawn chance, actor modifiers, all loot tiers, OMOD retention, item tosses, and voice behavior. See [the gameplay test plan](test-plan.md).
