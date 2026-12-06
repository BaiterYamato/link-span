## What is in this release

Link-Span OoT SDK 1.0.0 (`sdk-v1.0.0`) is the first stable SDK v1 release of the Link-Span modloader for Ship of
Harkinian (Shipwright) 9.3.0 (`ecd889c20`). It ships API `1.0.0`, Native Provider ABI `1.4`, and the portable MSVC x64
layout ID `25059b7c` (`25059b7ca99130c28e83f99f08db451a752ecee3d5a5bf0e2341b9ca18dc2ae1`).

By default the host runs the **upstream engine**: with zero mods (or only `engine = "upstream"` mods), gameplay and
save files match official Shipwright 9.3.0 (verified in automated 10+10 A/B comparison, `EXIT=0`). The **extended
engine** activates automatically only when an installed mod declares `engine = "extended"` (such as Not Enough Items).

| Download | What it is |
|---|---|
| OoT Overlay — Windows | Host `soh.exe`, `soh.o2r`, and `soh.symbols` with Link-Span API `1.0.0` (layout `25059b7c`) |
| OoT SDK | Headers, CMake package, `provider-example` template, and author guides for SDK `1.0.0` / ABI `1.4` |
| Mod Examples — ZIP | The 14 validated `sdk-v1.0.0` mods in `release-mods/` plus Lua examples; see `README.txt` and `CATALOG.json` |
| Source | Pinned `core`, `host`, and `examples` sources at the exact commits used, with licenses and `SOURCE-LOCK.json` |

### Validated mods in `release-mods/` (14 packages)

| Package | Mod ID | Version | Engine |
|---|---|---|---|
| `Detached-Leaves-0.2.0-sdkv1-api1-layout-25059b7c.shipmod` | `linkspan.detached_leaves` | 0.2.0 | `upstream` |
| `Fairy-Light-Color-0.2.1-layout-25059b7c.shipmod` | `linkspan.fairy_light_color` | 0.2.1 | `upstream` |
| `Fly-Camera-0.1.0-sdkv1-api1.shipmod` | `linkspan.tools.fly_camera` | 0.1.0 | `upstream` |
| `FogreMaster-0.33.8-sdkv1-api1-layout-25059b7c.shipmod` | `linkspan.fogremaster` | 0.33.8 | `upstream` |
| `Hat-Physics-0.2.0-sdkv1-api1-layout-25059b7c.shipmod` | `linkspan.hat_physics` | 0.2.0 | `upstream` |
| `Hyrule-Field-Dynamic-Vegetation-0.9.12-phase-v-sdkv1-api1-layout-25059b7c.shipmod` | `linkspan.hyrule_field_dynamic_vegetation` | 0.9.12 | `upstream` |
| `Impact-Decals-0.2.0-sdkv1-api1-layout-25059b7c.shipmod` | `linkspan.impact_decals` | 0.2.0 | `upstream` |
| `LabPBR-Kokiri-Pilot-0.1.0-sdkv1-api1-layout-25059b7c.shipmod` | `linkspan.labpbr_pilot` | 0.1.0 | `upstream` |
| `LinkSpan-NEI-0.3.26-layout-25059b7c.shipmod` | `linkspan.nei` | 0.3.26 | `extended` |
| `Persistent-Debris-0.2.0-sdkv1-api1-layout-25059b7c.shipmod` | `linkspan.persistent_debris` | 0.2.0 | `upstream` |
| `Policroma-0.9.0-sdkv1-api1-layout-25059b7c.shipmod` | `linkspan.policroma` | 0.9.0 | `upstream` |
| `Shaderpack-Examples-0.1.0-sdkv1-api1-layout-25059b7c.shipmod` | `linkspan.shaderpack_examples` | 0.1.0 | `upstream` |
| `Water-Ripple-0.2.0-sdkv1-api1-layout-25059b7c.shipmod` | `linkspan.water_ripple` | 0.2.0 | `upstream` |
| `World-Weather-0.2.0-sdkv1-api1-layout-25059b7c.shipmod` | `linkspan.world_weather` | 0.2.0 | `upstream` |

## Scope note (deferred to a follow-up release)

- **2Ship2Harkinian (Majora's Mask)** is not part of `sdk-v1.0.0` and will ship in its own follow-up slice.
- **Legacy RC10 mods and older demos** — Unbound Framework, Dynamic Movement Remake (DMR), Mic Ocarina, Wind Waker
  Style, Shovel Demo, and the older RC10 native demos (including `lua/native-dash`) — are not bundled in `sdk-v1.0.0`
  and will be updated to API `1.0.0` / layout `25059b7c` in a follow-up release.
- **Linux / cross-compiler layout portability** is out of scope for `sdk-v1.0.0`; this release targets Windows x64
  (MSVC).

## Install

1. Extract official **Shipwright 9.3.0** into a short folder path (for example `C:\Games\SoH`), generate `oot.o2r`
   from your own ROM, launch once, and close the game.
2. Back up the folder (at minimum `Save/`, `shipofharkinian.json`, `mods/`, and the original `soh.exe` and `soh.o2r`).
3. Extract `LinkSpan-Shipwright-9.3.0-Upstream-ecd889c20-layout-25059b7c-Win64-overlay.zip` into the game root. Keep
   `soh.exe`, `soh.o2r`, and `soh.symbols` together from the same build.
4. Extract `LinkSpan-Mod-Examples-sdk-v1.0.0-Win64.zip` **outside** the game folder. Copy only the `.shipmod` files you
   want from `release-mods/` into `mods/` without extracting them, then launch the game and check
   `logs/Ship of Harkinian.log`.

Never copy the entire Mod Examples ZIP or the SDK ZIP into `mods/`.

## Upgrading from RC10 (0.5.0)

- Close the game, back up `Save/` and `shipofharkinian.json`, extract the `sdk-v1.0.0` overlay over the game root, and
  replace old RC10 packages in `mods/`.
- Packages built for RC10 (`api = ">=0.5.0 <0.6.0"`, layout `ee6449e8`) are cleanly rejected by the `1.0.0` host
  without corrupting save files.

## For mod authors

Extract `LinkSpan-OoT-SDK-sdk-v1.0.0-layout-25059b7c-Win64.zip` outside the game folder and follow `AUTHOR-GUIDE.md`
(Portuguese: `AUTHOR-GUIDE.pt-BR.md`). Declare `api = ">=1.0.0 <2.0.0"`, `engine = "upstream"` (or `"extended"` only
when required), and Native Provider ABI `1.4` against portable layout ID `25059b7c`. More examples live in
[link-span-examples](https://github.com/BaiterYamato/link-span-examples).
