# Experimental Loot Midgets

Loot Midgets are an opt-in **QuickLoot container** surprise. Keep the MCM switch off on a regular save until the feature has been tested in-game.

## Trigger and container chances

- Enable **Loot Midgets** in MCM. Dressers, desks/cabinets, ammo boxes, trash cans/dumpsters, mailboxes and other containers have independent 0–100% chances. Each defaults to 5%. Set a category to 0 to disable it.
- The only spawn trigger is Fallout 4's `OpenContainerMenuEventData`: the exact event the `HUDQuickContainerDataModel` consumes to queue the QuickLoot (`QContainerMenu`) HUD. The event carries the container reference. Loot and steal-mode container opens are accepted; pickpocket mode is ignored.
- Generic world activation, ordinary container opening without the QuickLoot HUD, and item-transfer / inventory-change notifications do **not** trigger a roll. The plugin reacts to the QuickLoot panel opening, not when an item is taken.
- Each container reference gets one persisted roll. A win queues one additional NPC; misses and successful outcomes remain saved across leaving, returning and loading a save. Fallout 4 reference-reset events make a source eligible again.
- Runtime and player-built references are excluded. Locked containers are ignored. A winning container must be within 600 units of the player when the QuickLoot event is handled. The queue is bounded so one busy menu cannot grow unbounded work.

## Random midget and weapon selection

- Each winning container chooses an eligible faction/race group uniformly, then chooses one NPC template uniformly within that group. Faction groups include Raiders, Gunners, Brotherhood, Synths, Super Mutants, Feral Ghouls, Assaultrons (standard, Invader, Dominator and Gunner variants), Major Gutsies and supported DLC humanoids (Forged, Nuka-World gangs, Rust Devils and Children of Atom where their forms are available). A faction with many NPC records does not get a higher chance solely because it has more records.
- Weapon-capable humanoid groups receive one randomly selected eligible weapon from LootBeams' ranged/melee catalog. Ranged weapons also receive ammunition. Feral Ghouls, Assaultrons and Major Gutsies retain their native attacks and do not receive a human weapon. If the catalog is empty or the game rejects an equip, the midget still spawns and is left unarmed.
- Fallout 4 creates the actor once at a safe nearby position. Before its 3D attaches, the plugin sets its scale, removes inherited faction memberships on that reference, clears its crime faction and adds PlayerEnemyFaction. Existing containers and NPCs are not converted or modified.
- The placement probe checks floor support, slope, clearance, nearby actors and a short route. It tries at most 12 candidates, one physics-heavy probe per frame. This is a local safety test, not a guarantee of a complete AI path.
- The plugin verifies an attached visible skinned mesh, stable controllers, the requested scale, isolated factions and hostility before assigning the Loot Midget name, equipping its random weapon, applying bonuses and starting the burst. An initialization attempt has up to 15 seconds of active gameplay. Failed actors are removed. Pending state and reason are logged.
- **New Loot Midget size** defaults to 20%. Choose 100% to skip rescaling. The temporary speed boost and difficulty-based health/damage multipliers remain active.
- **Golden spawn burst** uses 24 legendary motes, a short warm flash and low wisps for 0.8 seconds. It has its own MCM switch and adds no persistent effect references.
- Set `bDebugLog=1` for container IDs, model paths, category rolls, faction/template choice, weapon selection, listener registration and placement/initialization diagnostics.

## NPC voice pitch and death drops

The pitch adjustment is specific to the Loot Midget actor. The runtime checks that actor's high-process voice handle (voice slot 0), and applies a 1.20× frequency ratio only while that handle is valid and playing. No shared player voice category or other NPC's handle is modified. Raising frequency also raises playback rate, so lines can finish sooner and lip-sync may drift slightly.

On death, the midget attempts eight drops (two Legendary, three Epic, three Rare), each a gun, melee weapon or armor piece with equal chance, plus two ammo stacks. Higher tiers get random mods more often and favor more valuable ones.

## Validation

Test on a separate save. Confirm QuickLoot HUD opening is the only trigger, one roll per container, random faction distribution, random weapon/ammo equips, safe positioning, initialization, difficulty scaling, voice behavior, all loot tiers, OMOD retention and item tosses. See [the gameplay test plan](test-plan.md).
