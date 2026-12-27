# Experimental Loot Midgets

Loot Midgets are an opt-in **enemy encounter** variant. Keep the MCM switch off on a regular save until the feature has been tested in-game.

## Encounter detection and rolls

- Enable **Loot Midgets** in MCM. Set independent 0–100% chances for Raiders, Gunners, Brotherhood of Steel, Synths, Super Mutants, Feral Ghouls, DLC humanoid groups and robots (Assaultrons and Major Gutsies). Each defaults to 5%; the default size is 20%.
- The native scanner runs every 750 ms and queries loaded references within 3,000 game units. It keeps living, hostile, supported NPCs in the same loaded space, then clusters actors of the same exact faction/race family when connected within 560 units. Separate DLC factions share the DLC chance slider but remain separate encounters. Assaultron and Major Gutsy groups use the Robots chance slider. A lone eligible enemy is a valid one-member encounter.
- A group gets **one roll**, not one roll per enemy. The nearest member anchors the decision and placement. A group is not rolled until its nearest member is within 1,500 units. A winning group is queued; once its anchor is within 600 units, the plugin tries one placement candidate per frame, with at most 12 full-size collision checks.
- On a win, LootBeams spawns **one additional hostile NPC** beside the group, 168 or 240 units from the anchor. It does not convert, resize, remove or replace any existing enemy. After a group wins its chance roll, the spawned NPC’s faction/race family is selected uniformly from all eligible families, independently of the triggering group. A random NPC template is then picked from that family, so families with many base records do not receive extra weight. The spawned reference alone receives PlayerEnemyFaction and the cleared crime-faction override; the source encounter's factions and the player's standing are not edited.
- The scanner ignores the player, already-named Loot Midgets, dead/disabled actors, unique/essential/protected/ghost/invulnerable NPC bases, non-hostile actors, unattached cells and references outside the current loaded space.
- The plugin verifies the new actor's attached visible skinned body, controllers, hostility, scale and isolated faction state before publishing the Loot Midget name or starting the burst. An initialization attempt has 15 seconds. Failed actors are removed. A group with no safe location after 12 attempts is skipped.
- Wins and misses are saved against every NPC reference in the group. They survive save/load and cell travel, so changing a chance does not reroll an already-seen group. Newly encountered companion references join an already-seen group without causing a duplicate. A genuine reference reset clears that reference's saved roll state so the reset encounter can be considered again.
- If the template catalog is unavailable when the feature starts, the runtime retries building it every five seconds. With `bDebugLog=1`, `LootBeams.log` reports scan totals, hostile candidates, group rolls, chance outcomes, queue status, placement failures and actor initialization state.

## Midget behavior

- **New Loot Midget size** defaults to 20%. Set 100% to leave the chosen NPC template's scale unchanged.
- **Movement** receives a temporary +100 speed modifier (2× the base movement multiplier), without repeatedly stacking the bonus.
- **Voice pitch** is adjusted only through that Loot Midget actor's own high-process voice handle (voice slot 0), using a 1.20× frequency ratio while the sound is playing. Other actors and player voice playback are not modified. Raising frequency also raises playback rate, so lines can finish sooner and lip-sync may drift.
- **Golden spawn burst** uses 24 legendary motes, a short warm flash and low wisps for 0.8 seconds. It has its own MCM switch and adds no persistent effect references.
- Health and attack output receive additional difficulty-dependent multipliers. Fallout 4's own difficulty damage scaling remains active separately.
- On death, the midget attempts eight drops (two Legendary, three Epic, three Rare), each a gun, melee weapon or armor piece with equal chance, plus two ammo stacks. Higher tiers get random mods more often and favor more valuable ones.

## Validation

Test on a separate save. Confirm one roll per group, no group-member conversion, faction isolation, safe positioning, actor initialization, difficulty scaling, voice behavior, all loot tiers, OMOD retention and item tosses. See [the gameplay test plan](test-plan.md).
