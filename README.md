# Fallout 4 Loot Beams

Beams mark loose gear, collectibles and aid. Strong legendary rolls get pink Seraph or cyan Pearlescent beams. Collectibles share Pearlescent cyan. Medicine and food use red, and chems use deep crimson. Adjust each category and the roll thresholds in **MCM → Loot filters**.

**Requires Fallout 4 AE 1.11.240, matching F4SE, and Address Library.** MCM is optional. Uses the vanilla renderer.

## Install

1. Download **LootBeams-AE-1.11.240** from a [successful Loot Midgets build](https://github.com/killeplays-web/fo4-lootbeams/actions/workflows/native.yml?query=branch%3Aexperimental%2Floot-midgets).
2. Extract the download and install the inner ZIP with your mod manager. Enable `LootBeams.esp`.
3. Launch through F4SE. Adjust filters, colors, and performance in MCM or the [INI](res/F4SE/Plugins/LootBeams.ini).

Enemy weapon drops and Loot Midgets are experimental and off by default. [Setup and upgrades](docs/INSTALL.md) · [Enemy drops](docs/death-drops.md) · [Loot Midgets](docs/loot-midgets.md) · [Gameplay checks](docs/test-plan.md)

## Development

The [Windows workflow](.github/workflows/native.yml) builds the DLL with xmake and pinned CommonLibF4, generates the assets, and packages the mod. Run the portable C++20 tests locally with CMake 3.20 or newer.

```sh
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

[Technical references](docs/references.md)
