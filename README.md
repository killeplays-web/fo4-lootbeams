# FO4 Loot Beams

Borderlands 2-inspired world-space rarity beams for dropped weapon instances in Fallout 4.
Target: Fallout 4 1.11.240 / F4SE 0.7.9, Windows and Proton. No Community Shaders dependency.

## Status
Development foundation, not an installable game mod. Engine-independent scoring, selection and visual parameters precede the native engine adapter. No runtime offsets are assumed verified solely from another plugin.

## Design
- Loaded world weapon references only, not inventories, actors, or containers. Exclude disabled/deleted and unloaded objects; ownership/quest item policy configurable later.
- Score effective instance stats against category-specific reference distributions, not against the player's current equipment or nearby loot. Do not reroll rarity.
- Compare damage and value, meaningful functional upgrades and secondary stats. Exclude cosmetic paints and skins from the attachment count. Legendary status supplies a rarity floor; do not identify legendary items by name strings.
- Five standard tiers, optional special sixth tier. Colors are configurable later.
- World-space vertical beam with camera-facing axial billboard, soft edges, tapered top, bright base halo, subtle animated motes. Keep upright independently of weapon rotation. Use depth testing, conservative bounds and a robust directly-above-camera fallback.
- No edits to weapon meshes, precombines or previs; do not mutate shared materials.
- Use a fixed pool of non-shadow-casting engine lights (maximum four active by default); prioritize nearest important loot and use hysteresis/fading. Vanilla lighting can still flicker on saturated geometry. Validate on target runtime before enabling any native light adapter.
- Main-thread scene operations only; handle-based tracking, no retained raw reference pointers. Clear on load/new game, cell unload and pickup. Re-resolve before each update.
- No dynamic persistent spawns; if ESL-backed lights are needed, use finite preplaced references and explicitly reset them after load.

## Acceptance
Test outdoors and indoors, day/night, 1P/3P, looking directly down, behind walls, at frustum edges, while physics moves weapons, during cell transitions, saving/loading and picking up. Check large piles and modded firearms, melee, energy and explosive weapons. Measure frametimes on Deck and test alongside Loot Shine. No in-game fidelity or stability claims until tested.
