# Diagnostic validation
Do not treat a successful CI build as gameplay verification.
- Compare stock and modified versions of the same pistol and rifle; use the log to confirm damage/value percentiles and rarity.
- Compare cosmetic-only and functional attachments; record expected differences in value separately.
- Verify legendary slot on vanilla and mod-added weapons. Custom scripted effects remain a known unsupported case.
- Check dropped weapons, enemy death drops, static loose loot, weapon piles, unloaded cells, pickup, save/load, pause and main menu.
- Check categories for missing or contradictory mod keywords, templates and non-playable base forms.
- Validate runtime guard before any use of the Address Library.
- Once rendering exists: record top-down/side views, wall occlusion, depth, frustum and physics movement; test vanilla light budget in cluttered interiors and compare against actual BL2 footage.
