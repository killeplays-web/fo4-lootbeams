Loot Beams — experimental first full-featured build
====================================================
Requires Fallout 4 1.11.240, F4SE and corresponding Address Library.
No Community Shaders requirement.
Merge Data with the game's Data folder, or install with a mod manager using Data as the content root. Enable LootBeams.esp (ESL flagged) for four pooled point lights. Do not use the previous diagnostic artifact.
INI: Data/F4SE/Plugins/LootBeams.ini. Reload a save after changes.
Set iMaxLights=0 if vanilla lights flicker. Set bDropEnemyWeapons=1 to opt into experimental original-stack weapon drops. Use a disposable test save first.
Rendering, light movement and weapon drops require gameplay validation on the exact runtime. Beam width/height, distance and particle timing are initial original tuning; no extracted BL2 assets. Static tier colors; distance fade is geometry scale easing, not alpha. No MCM yet. Lights are limited and non-shadow-casting; vanilla engine may still limit overlapping illumination. Remove only after disabling lights and saving, preferably revert to a save made before installing; light refs can be persisted by engine.

0.1.2: install Materials as well as Meshes and Textures. Default attachment uses existing item render branch; bWorldRootBackend=1 selects the previous experimental world-root path. bDebugLog=1 reports effect texture bindings. Use a test save. No ESP FormID changes.

0.1.3: replace ESP too (old light IDs unchanged, new beam references appended). Engine-managed movable static beam pool is default; 8 per tier, total configured limit. Four crossed planes and halo, no collision, no extra spawned references, no particle animation in this backend. bNativeBeamRefs=0 restores old attachment backend. New persistent refs mean use a test save and do not downgrade this save to an earlier ESP. Logs indicate whether the engine actually loaded 3D, not whether it drew pixels.

If native beam objects remain invisible, set bSolidBeamProbe=1 and iMaxLights=0 in the INI and reload a test save. Tier 5 is reserved for opaque probe panels in this backend (special rarity remains disabled). Test a weapon dropped indoors on a flat surface. If even opaque panels are invisible while engine 3D is loaded, the failure is not isolated to additive transparency. Restore bSolidBeamProbe=0 after the test.

0.1.4: replaces the crossed placed-beam mesh with a single camera-facing colored beam, halo and animated motes. Bakes rarity RGB into DDS textures and uses standard alpha on the core, additive halo/motes. Frame-task scene updates for loaded beams; same-cell reference position updates at up to 20 Hz instead of repeating MoveTo. Scans at 250 ms with early weapon/range filtering. Light intensity and range increased, same-cell movement does not disable/re-enable. bSmoothFollow=0 is a diagnostic fallback (fixed plane). ESP FormIDs unchanged; replace assets/DLL/INI, preserve desired death drop setting. Actual runtime fidelity and new update path not verified.
