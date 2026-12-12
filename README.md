# FO4 Loot Beams 1.0.0

Rarity beams for Fallout 4 AE 1.11.240 with F4SE and Address Library. Uses the vanilla renderer. The default setup marks world weapons, with optional armor, ammunition and valuable miscellaneous items.

[Install, upgrade and configure LOD](docs/INSTALL.md) · [Optional enemy drops](docs/death-drops.md) · [Builds](https://github.com/killeplays-web/fo4-lootbeams/actions/workflows/native.yml)

The Windows workflow generates the DLL, ESL-flagged ESP, meshes, textures, materials and MCM configuration. Download the LootBeams-AE-1.11.240 artifact from a successful build for the intended commit. The 1.0.0 build is pending gameplay validation.

## Tests

Run the portable C++20 suite with CMake and CTest. The native workflow uses pinned CommonLibF4 headers and xmake on Windows. The tests cover scoring, geometry, pose conversion, filtering, launch planning, layer selection and LOD hysteresis. Runtime validation steps are in the installation guide.
