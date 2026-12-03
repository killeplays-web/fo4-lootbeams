# Loot Beams 0.1.6 visual specification
Source: six user-provided Borderlands 2 screenshots. They establish a thin straight shaft, saturated hue, soft edges, translucency, upper fade and a small contact glow, not exact numeric game parameters. Values below are original Fallout 4 tuning, not extracted BL2 data.

## Geometry
Native BSFadeNode uses Column (three 0/60/120-degree vertical cards in one BSTriShape), Aura (same angles, 2.4x full width, one BSTriShape), horizontal Halo, Mote0, Mote1. Each core/glow shape is 12 vertices and 6 triangles. No radial tube, cone or caps. Two-sided, z-test on, z-write off, alpha test off. Mesh base positioned 2 game units above weapon 3D center. Fixed world-up rotation; no dependency on camera yaw. Conservative bounds encompass every card. A 360-angle projection test ensures at least 86.5% face-on width for one card at any azimuth. Near-vertical view still foreshortens the shaft naturally.

## Per-rarity defaults
Widths are full card width, not FWHM. Core effective half-maximum width ~35% of the full card; shell softer. Opacity is maximum per card, not combined three-card opacity.
| Rarity | RGB normalized | Height | Core width | Glow width | Core peak alpha | Glow peak alpha | Halo radius |
|---|---|---:|---:|---:|---:|---:|---:|
| Common | .92,.94,1 | 140 | 5 | 12 | .38 | .055 | 8 |
| Uncommon | .20,1,.20 | 150 | 5.2 | 12.48 | .40 | .060 | 9 |
| Rare | .18,.45,1 | 160 | 5.4 | 12.96 | .42 | .065 | 10 |
| Epic | .67,.24,1 | 170 | 5.6 | 13.44 | .44 | .070 | 11 |
| Legendary | 1,.49,.08 | 180 | 6 | 14.4 | .46 | .080 | 12 |
| Special | .18,1,.86 | 180 | 6 | 14.4 | .46 | .080 | 12 |
Special placed tier remains reserved for opaque diagnostic probe in current build; normal rarity calculation does not emit it.

## Texture equations
64x256 RGBA DDS per core/glow, full mip chain. u spans [-1,1] horizontally; z spans [0,1] vertically from item to tip. t=clamp((z-.66)/.34,0,1). vertical=(1-smoothstep(t))*(.82+.18*exp(-7*z)).
Core alpha=peak*vertical*exp(-(u/.42)^2)*clamp(8*(1-abs(u)),0,1). RGB mixed 18% toward white at center using exp(-(u/.18)^2). Aura alpha=peak*vertical*exp(-(u/.52)^2)*clamp(5*(1-abs(u)),0,1); pure rarity RGB. Base halo 128x128 radial, alpha=.48*exp(-4*r^2)*max(0,1-r)^1.5. Optional motes 32x32, two only, alpha peak .55.
Core BGEM standard blend (1,6,7), NiAlphaProperty 0x10ED; glow/halo/motes additive (1,6,0), 0x100D. Texture RGB baked, material white. Three overlapping standard-alpha core cards can reach 1-(1-a)^3 peak in the worst case (not a single opaque tube). Additive aura only ~0.055–0.08 per card. No extracted assets.

## Runtime
Existing native placed references, same ESP IDs, same 250 ms discovery and ~16 ms task target, 50 ms reference sync, no repeated MoveTo within same cell. bParticles=0 default; bNativeBeamRefs=1, bSmoothFollow=1, bSolidBeamProbe=0. Distance scale floor .85; actual alpha distance/pickup fades are not yet implemented because shared shader mutation is unsafe. Lighting unchanged. No Community Shaders. Tests: actual DDS pixel profile and 360 azimuth width; NIF structural read-back and BGEM layout validation. Gameplay acceptance: compare close/daylight/night, walk around beam, aim downward, drop/pick up weapons, check walls and floor, confirm color and no hard edges. Workflow build does not prove actual appearance.
