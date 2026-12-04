# Loot Beams 0.2.0 — anchor stage
- Traverse visible weapon scene geometry once per loaded model, bounded to 256 nodes/depth 12.
- Score receiver/body/housing names, nearby ancestor names, root-local centrality and radius; penalize accessories. Explicit named LootBeamAnchor, LootAnchor or LB_Anchor nodes take priority.
- Resolve a cached ordinal path to the chosen node every update, validate identity without dereferencing a stale pointer, and multiply the point by its current world transform. No world-space lag filter. Retain a root-local fallback during transient invalid transforms. Rediscover on model or hierarchy identity change, not movement.
- Cache out-of-view entries up to 60 seconds, clear on load, log the first 80 selected shapes. No new dependencies, ESP records or MCM settings. No changes to appearance or launch force.
- Portable tests cover rifles, heavy weapons, grenades, generic meshes, explicit anchors, and rigid-rotation invariance of ranking.
- Native build and in-game testing required: large weapons spinning, models with modifications, save/load, pickup and drops, palette changes. Verify Mesh anchor log entries.
- Limitations: shape bounds do not prove triangle-interior placement; CPU/GPU buffer access and post-physics hook still require validation. The existing F4SE task cadence is retained. No direct Havok writes or GPU readback.
