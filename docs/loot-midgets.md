# Experimental Loot Midgets

Enable **Loot Midgets** in MCM on a test save. The switch is off by default. Dressers and cabinets, ammo containers, trash, mailboxes and other containers each start at 5%. Set a category to 0% to disable it.

## Container triggers

- An eligible unlocked container rolls when its QuickLoot panel appears, including the stealing panel. You can leave all items inside.
- A locked container waits until the game reports a lock change and the lock is open. Failed picks and cancellations leave its roll available. The lock event carries no actor ID, so a nearby scripted unlock can also qualify.
- Both events use the same placed container reference. A win or miss is saved in the F4SE co-save until the game resets that container. Scrolling, reopening the panel and changing a chance never repeat the roll.
- The plugin checks for a live, attached container in the player's area. It ignores corpses, NPCs, doors and temporary references. The 600-unit limit filters distant lock events and cancels stale placements. Walking near a container or entering combat does not trigger a roll.
- A win queues one new hostile NPC beside the container. The plugin chooses a faction or race family uniformly, then a random template within that family. Existing enemies stay unchanged. Only the spawned actor gets the faction and crime overrides.
- Once gameplay resumes, the plugin tests up to 80 positions across five rings. Each candidate needs floor support near the player's elevation, body clearance, a supported path and two clear rays toward the player. These checks filter walls, gaps and lower floors. They do not calculate a navmesh path.
- Each source gets at most one actor creation attempt. The new reference gets its name and EncTypeLegendary keyword at release. The burst still requires a visible body, stable controller, correct scale and hostility. A kill during verification pays once and consumes the roll. Verification times out after 15 seconds.
- A failed placement or initialization carries one guaranteed attempt to the next eligible unused container. It replaces that container's normal draw. Further failures merge into the same retry until an actor passes verification. Reopening the spent source or visiting a disabled category cannot use the retry. An explicit MCM test can still force a disabled category and merges with a waiting retry.
- The F4SE co-save retains a waiting retry. If saved during the search for a spot, unplaced wins become one retry on load. If an actor is already being checked, the plugin resumes that check before awarding another attempt for it.
- With `bDebugLog=1`, check `LootBeams.log` for HUD, lock-change and reset listener registration, the container ID, trigger, category, chance and outcome. A win logs the chosen NPC, placement result and any failure during initialization.

## Midget behavior

- **New Loot Midget size** defaults to 20%. Set 100% to leave the chosen NPC template's scale unchanged.
- **Movement** receives a temporary +100 speed modifier (2× the base movement multiplier), without repeatedly stacking the bonus.
- **Voice pitch** is adjusted only through that Loot Midget actor's own high-process voice handle (voice slot 0), using a 1.20× frequency ratio while the sound is playing. Other actors and player voice playback are not modified. Raising frequency also raises playback rate, so lines can finish sooner and lip-sync may drift.
- **Golden spawn burst** follows the verified actor for 2.1 seconds by default. It flashes twice, with 24 camera-facing sparks that spread around the body. The existing size and duration sliders still apply. Death, unloading and disabling the effect stop it early. With debug logging enabled, the burst reports travel and tracking error at the start, halfway through and near the end. These measure placement, not screen visibility.
- Health and attack output receive additional difficulty-dependent multipliers. Fallout 4's own difficulty damage scaling remains active separately.
- The default pack requests two Legendary, three Epic and three Rare items plus two ammo stacks. Legendary armor is opt-in. If an epic weapon category is empty, the same weapon category gets first chance at a rare base with epic upgrade odds. Each pack can include only one grade of the Railroad armored coat. Its actual stats determine the displayed rarity. The game rolls legendary effects one at a time and can reject an incompatible effect.
- Generated rewards eject from the kill position roughly a quarter-second apart. Each plays its own pickup sound there, with the lunchbox fanfare replacing it for a confirmed Legendary, Seraph or Pearlescent item. This launch audio is independent of the normal enemy drop sound setting. Drop Force and Spin still control the motion. Complex physics bodies can stay on the ground.
- Let the sequence finish before saving and reloading. Outstanding world spawns and effect requests are session-local.

## Reward eligibility

The catalog normally requires two distinct eligible leveled lists, script injection or an entry in `sAdditionalBases`. Repeated entries in one list count once. A single eligible list is enough for approved official weapons and specific ordinary armor records, including Pack, Operators, Disciples and Trapper gear. Spawn weapons come from this catalog with a further restriction. Fat Man weapons, their templates, and launchers identified by the Fat Man keywords or vanilla mini nuke ammo are excluded. A generated actor that inherits one during setup is rejected and the encounter can retry at the next eligible container. This restriction applies only to spawn loadouts.

Exclusions, playability, quest and unique checks still apply. Pre-enchanted bases are rejected except for the exact stock effects on the Flamer, Railway Rifle, Radium Rifle and Harpoon Gun. The finished roll is still checked for existing legendary mods.

Use `bDebugLog=1` to see accepted form IDs when the catalog is built. Catalog membership does not guarantee a drop. Legendary armor requires a nonzero `iLegendaryArmor` and a compatible slot. Rare and Epic armor use the same value or protection criteria as beams. The default Rare thresholds are 250 caps or 20 protection, and Epic starts at 1,000 caps or 50 protection. Debug logging includes each selected reward base and the requested tier (0 Legendary, 1 Epic, 2 Rare).

Each pack has a 10% chance to allow up to one power armor piece across all rolls, including fallback rolls. This does not guarantee a piece. Only standard Raider, T-45, T-51, T-60 and X-01 pieces qualify as power armor. X-02 and Black Devil are explicitly excluded. These checks control generated gear and do not delete existing items or edit NPC templates.

Creation Club equipment bases are excluded by source file, including reusable ones. Fallout 4 and official DLC weapons use a list of ordinary base forms. The Service Rifle Redux and M1 Garand pools exclude named variants. Other mod-added weapons still go through the distribution and metadata checks. Unknown mods can have unmarked unique items. Use `sExcludedBases` for those. This filter applies to new bases, not the list of compatible legendary effects.

## Validation

Follow the [gameplay checks](test-plan.md) on a separate save. Use a fresh container for each test.
