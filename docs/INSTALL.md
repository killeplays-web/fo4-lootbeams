# Loot Beams 1.0.0

For Fallout 4 AE 1.11.240, matching F4SE and Address Library. Uses the vanilla renderer. MCM is optional. This build needs in-game validation, especially for enemy drops.

## Install or upgrade from 0.3.6

1. Keep your existing package and a separate pre-upgrade save.
2. Extract the GitHub Actions download. Install the inner LootBeams-AE-1.11.240.zip with Data as the content root. Replace the whole previous package, including meshes, materials, textures and MCM defaults. Enable the ESL-flagged LootBeams.esp. Launch via F4SE.
3. Keep your personal Data/MCM/Settings/LootBeams.ini. It takes priority over Data/F4SE/Plugins/LootBeams.ini, which overrides MCM defaults. MCM changes apply after leaving the pause menu. Restart Fallout 4 to install or fully remove the render hook.
4. For rollback, restore the previous package and your pre-upgrade save. The ESP keeps the 0.3.6 form IDs. Old attachment effects are retired on load.

## Steam Deck and distance LOD

Start with Balanced, draw distance 1800, four lights, 32 beams and particles off. For a crowded location try Performance with two lights and 16 beams. Keep Smooth follow and Render-synchronized follow enabled for moving loot. The options below apply to the default placed beam backend.

| iLOD | Full beam | Core and glow | Core only | Light cutoff |
| --- | --- | --- | --- | --- |
| 0 Full detail | Entire range | — | — | 850 |
| 1 Balanced | First 35% | 35–65% | Last 35% | 850 |
| 2 Performance | First 25% | 25–48% | Last 52% | 600 |

Thresholds use camera distance and a 3.5% margin on each side to reduce switching. At 1800 units, Balanced changes at approximately 630 and 1170 units. Full detail includes the ground halo and optional rising particles. If the core is disabled, the next enabled main layer remains visible at distance. Lights fade across the final 40% of their range. Visibility priority uses the camera frustum, so walls can still hide an item. Up to 64 lights are available, subject to vanilla lighting limits. Reduce the count if lighting flickers. Eight beam references exist per rarity, with up to 40 beams overall.

Moving items retain mesh tracking at every distance. Idle beams skip unchanged pose writes, while nearby animated glow updates at up to 10 Hz. New drops can pulse for half a second. Object load and inventory events update tracking alongside a five-second reconciliation and refreshes on cell and settings changes. References without an event may take until the next reconciliation to appear.

## Loot settings

Only world weapons are enabled by default. Opt into loose armor, ammunition and valuable miscellaneous items separately. Non-weapon tiers use individual base prices with uncommon at 50, rare at 250 and epic at 1000 caps. Active legendary attachment mods override the price rule for gear. Legendary only and Minimum rarity filter visuals before selection. The optional legendary cue uses the item's pickup sound if present. It requires a new drop event with a reference ID or a verified enemy drop. Loot Shine compatibility leaves legendary sound and lighting to the loaded LootShine plugin while keeping beams.

To exclude base forms from visuals, edit sBlacklist in the Main section of Data/F4SE/Plugins/LootBeams.ini. Use comma-separated plugin names with hexadecimal local IDs or full hexadecimal IDs, for example MyMod.esp|000801,FE123AAA. Prefer plugin-relative IDs when changing load order. These filters do not alter inventories or enemy drop rules.

Enemy weapon drops are a separate opt-in gameplay setting and can operate even with visuals disabled. Test on a spare save. Only original eligible weapon stacks are requested from the engine. Armor and ammo stay on corpses. A mismatched base, inventory delta or active modification list stops further drops for that corpse without spawning a replacement. This check does not verify custom names or every instance property. Set iDropImpulse to 0 to disable launches.

## Runtime checks

- Drop, rotate, pick up and re-drop several differently shaped items. Compare the render follow switch on and off after restarting. Check for beam drift and lights left behind.
- Move across LOD thresholds in both directions, change palettes, travel into an interior and reload several saves. Confirm each item keeps its color and no stale effects remain.
- Compare the same scene with each preset at a 45 FPS cap. With bDebugLog=1, LootBeams.log reports average and peak task elapsed milliseconds and render-hook microseconds for the last completed 225 active passes. These timings exclude GPU work and frame generation.
- For enemy drops verify the original count, legendary effect, name and modifications after pickup. Inspect the log for OMOD mismatches and applied, skipped, timed out or unconfirmed impulses. Build tests cannot establish Havok behavior in game.
