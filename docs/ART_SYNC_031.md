# v0.3.1 — native art synchronization
Source: user-provided Fallout4.exe AE 1.11.240 and version-1-11-240-0.bin. Static PE RTTI and disassembly, no executable redistribution.
- ModelReferenceEffect primary vtable 0x254A458 (ID 833957).
- Get3D slot 0x2C, RVA 0xB8F450, ID 2226486: returns pointer at +0xC8.
- UpdatePosition slot 0x40, RVA 0xB8F840, ID 2226489: native update overwrites local rotation/translation. ModelReferenceEffect::Update calls this at 0xB8F64C.
- GetAttached slot 0x42, RVA 0xB906F0, ID 2226495: flags bit 0 at +0xD0.
- Art form pointer +0xB8; finished byte +0x40, target handle +0x38. Header comments disagree in places; C++ compiler layout may already account for some differences. Use verified getters and narrow runtime checks instead of assuming a comment proves a prior bug.
- Hook validates vtable targets, refuses to overwrite existing foreign hook; original function runs for every effect. Only registered LootBeams art effects on same task thread get a local-transform correction after native position calculation. Other threads pass through unchanged; no recursive scene Update in hook. Existing task updates remain.
- Anchor root-local coordinates now calculated via local transform chain (no asynchronous child-world/root-world subtraction); exclude our own art roots when searching.
- No additional dependencies, art records, assets or FormID changes. MCM prototype remains opt-in. Test on a spare save; collect LootBeams.log for native corrections, fallback, attachment status. A nonzero native correction count proves hook execution, not visual correctness. Hook stage may still precede Havok or scene propagation; other-thread calls are not corrected. Placed fallback is not hooked. No claim of in-game success.
