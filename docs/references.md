# Research references
- F4SE PapyrusInstanceData.cpp: https://github.com/ianpatt/f4se/blob/master/f4se/PapyrusInstanceData.cpp — instance vs base data and numeric properties. The scanner avoids the mutating clone fallback.
- Pinned CommonLibF4: https://github.com/libxse/commonlibf4/tree/7c8c6f8a349ac85abf6fc8a7e5a71732d9339954 — TESObjectWEAP, ExtraInstanceData, BGSMod, F4SE interfaces; build pin matches Loot Shine.
- https://github.com/Zzyxz/RobCo-Patcher/blob/main/gameforms.cpp — vanilla weapon type keyword examples.
- https://blstats.com/gbx_forum/t/1172637.html — BL2 rarity colors and expansion-specific tiers. The six-tier palette is an adaptation; special tier stays off by default.
- Sibling Loot Shine repository: world scanner, handle resolution, ap_Legendary slot lookup, existing point-light experiment. Native adapter written separately; no copied assets.

## Diagnostic limits
No render nodes, lights, save data, inventory changes or custom offsets. Base-form calibration includes modded forms and is frozen for a session; base distributions can contain non-playable records or duplicate templates and must be refined using a real load-order audit. Functional upgrade proxy uses observed stat changes, not individual OMOD property analysis; ignores cosmetic-only changes but misses utility-only effects. Legendary uses enabled ap_Legendary attachments, not scripted effects on custom slots. Effective damage is a raw component sum, not player-perk DPS. No pickup hook yet: scan snapshots are refreshed every 500 ms and not used for rendering. The diagnostic binary, if built, is only for collecting logs.
