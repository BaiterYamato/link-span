> English translation of [rfcs/0034-grade-fina-da-nevoa.md](0034-grade-fina-da-nevoa.md). The Portuguese document remains the canonical project record.

# RFC 0034 — Nested detail grid in the fog service (`linkspan.oot.fog`)

Status: draft as of 2026-11-14 (GFX-UNIFY-001, FogreMaster 0.29.4). Awaiting maintainer approval. There is an
uncommitted local prototype; it does not constitute a contract until this RFC is approved.

## Motivation

The service accepts one uniform grid per frame, with at most 32×32 cells (`LINKSPAN_OOT_FOG_MAX_SIDE`). The mod
has to choose between coverage and resolution:

- In Kokiri Forest, the maintainer requested fog across the entire field. The rendering grid ended up at 80 u per
  cell (2480 u per side), with the fluid simulation (25×25 at 40 u) applied only near Link.
- The sword strike has a radius of ~90 u. At 80 u per cell, it spans two cells: the gap appears, but the piled-up
  rim and the swirl produced by the simulation do not reach the screen. The original request is a clean hole
  with a curled rim, produced by the simulation rather than drawn by hand.
- The simulation at 40 u is also too coarse for this. A ring 180 u in diameter needs about eight cells, or
  ~20 u per cell.

Reducing the cell size of the single grid brings back the previous problem (fog confined to a disk around Link).
What is missing is host support for two resolutions in the same frame.

## Proposal

A second, optional grid, small and fine, submitted alongside the current grid. The current grid becomes the
"main grid"; the new one is the "detail grid". Where the detail grid provides coverage, the host uses its density
and velocity; outside it, those of the main grid; in a band along the detail grid's edge, it blends the two.

### Contract (additive, ABI-compatible)

New capability and flag bit:

```c
/* The flow carries a finer grid nested inside the main one. */
#define LINKSPAN_OOT_FOG_FLOW_DETAIL_GRID 1024u
```

New structure and new pointer at the tail of `ShipOotFogFlowV2` (the struct is already versioned by `size`):

```c
typedef struct ShipOotFogDetailCellV1 {
    float density;                /* same unit as ShipOotFogCellV1.density */
    float velocity_x, velocity_z; /* u/s, used by the flow map */
} ShipOotFogDetailCellV1;

typedef struct ShipOotFogDetailV1 {
    uint32_t size;
    uint32_t width, depth;        /* 2..LINKSPAN_OOT_FOG_MAX_SIDE */
    float x_min, x_max, z_min, z_max;
    float blend;                  /* u: width of the band, inside the bounds, where it fades to the main grid */
    const ShipOotFogDetailCellV1* cells; /* row-major [z][x] */
} ShipOotFogDetailV1;

/* tail of ShipOotFogFlowV2 */
const ShipOotFogDetailV1* detail; /* read only with LINKSPAN_OOT_FOG_FLOW_DETAIL_GRID */
```

Rules:

1. The detail grid carries only density and velocity. Ground, thickness, color, extinction, the elevated layer
   and upper support still come from the main grid. This keeps the detail grid from creating a second source
   of truth for terrain.
2. The detail bounds must lie within the main grid's bounds. Otherwise, the host returns
   `SHIP_NATIVE_INVALID_ARGUMENT` and does not render the frame with detail.
3. `blend` must be greater than zero and less than half the shorter side. The detail weight goes from 0 at the
   edge to 1 at `blend` units inward, following a smooth curve.
4. The host copies the cells, as it already does for the main grid.
5. Host without the bit in `features`: the mod does not send the pointer, and behavior remains unchanged. Old
   mod on a new host: `size` is smaller than the field offset, so the host does not read it.
6. Only valid with `LINKSPAN_OOT_FOG_FLOW_CPU_FIELD`. The GPU field (host compute) does not gain detail in this RFC.

### Host

- One additional 32×32 texture (RGBA float: density, X velocity, Z velocity, unused) and a constant block with
  the bounds and `blend`.
- In the compact path of `March()`: one extra sample per step, only when the point lies within the detail
  bounds. Density and velocity become `lerp(larga, detalhe, peso)`. The existing density-based bank height,
  compression and flow map then pick up the piled-up rim.
- Ray-marching steps: inside the detail grid, the minimum step size is halved (the ring is ~20 u thick), limited
  to the ray segment crossing the bounds. Estimated cost: below 0.3 ms at half resolution; measure with
  `PackGpuTimings`.
- No new virtual method in `GfxRenderingAPI` and no class layout change: the data enters through the structures
  already used for fog submission. (A new virtual method has already broken unrecompiled TUs in this build.)
- When no detail is submitted, the shader follows the current path without an extra sample.

### Mod (FogreMaster)

- In the village, the simulation changes from 40 u to 20 u per cell, with the side length increasing from 25 to
  32 cells (620 u around Link). CPU cost rises from 625 to 1024 cells per tick.
- The detail grid is the simulation grid itself. It carries the filtered rest state plus the simulated
  deviation, the same calculation that 0.29.4 already uses for the main grid.
- The main grid stays at 80 u, carrying only the rest state (the banks) and the ground.
- Strike parameters currently expressed in cells (`ShallowBladeCells`, damping per tick) need to be reassessed
  at 20 u; the swirl and gap tests measure this.

## Rejected alternatives

- **A single grid larger than 32×32.** Changes `FAST_FOG_GRID_SIDE`, libultraship class layouts and submission
  cost in every scene; provides resolution where nobody is looking closely.
- **A nonuniform grid.** The shader loses direct bilinear texture sampling, and host compute no longer applies.
- **Sharpening the rim in the shader from the 80 u grid.** This would draw the rim by hand, which the maintainer
  already rejected on November 12.
- **Particles for the rim.** GPU particles follow the velocity field of the same coarse grid.

## Risks

- A seam between the two grids as Link walks: the `blend` band must be wider than the domain's translation
  step (one fine cell).
- Simulation at 20 u with the same time step: the gravity wave (`ShallowWaveSpeed` 90 u/s) gives
  c·dt/Δx = 0.225 at 20 Hz, at the limit of what the scheme can handle. It may require two substeps.
- The detail grid only helps near Link. Distant enemy strikes remain on the main grid.

## Acceptance criteria

1. A strike inside a bank, viewed from above at 300 u: a gap with a rim denser than the surrounding bank,
   visible as a ring, and perceptible swirl over the following 2 s. Also measured through `stats` (`swirl`,
   `gap`, `rims`).
2. Walk 600 u in a straight line: no density jump at the detail boundary (frames at the same game tick).
3. Free camera rotating and rising: no stripes or waviness, as in 0.29.3.
4. Fog GPU cost increases by no more than 0.5 ms at p50 relative to executable `8B9C4FA2`.
5. Host without the bit: the mod runs as in 0.29.4. Mod 0.29.4 on the new host: identical image.

## Local prototype results (2026-11-14)

Uncommitted prototype: executable `2CDD7A2F` and FogreMaster 0.30.0 (`EF4ADC5D`). Details in the `GFX-UNIFY-001`
handoff, November 14 sections.

| Criterion | Status |
|---|---|
| 1. Ring and swirl on a strike | Partial, improved since November 14 at 15:20: with the blade calibrated to the sword's actual trajectory (`ShallowBladeCells` 3.4), an in-game strike produces `swirl` of 50 u/s at the peak and 21 u/s at 2 s (previously ~5), and the fog returns in curved wisps. A clear spiral in a still frame is not yet present. Earlier record: a clean hole of ~130–150 u; a visibly denser rim in the normal camera; in the 40 u simulation, the rim reaches 0.94 against a rest density of 0.60. Swirl unconfirmed: in the overhead sequence (0.3 to 5.5 s), there is no rotation, and that strike recorded `swirl=0`. |
| 2. Walking without a boundary jump | Met in still frames: 600 u in a straight line, from (100,330) to (680,330), with captures every 200 u and no seam. No continuous video was recorded. |
| 3. No stripes with the free camera | Met in still frames: free camera at 12°, 35° and 4° (grazing angle), distances from 120 to 380 u, and the ramp (-31,-80,820), with no stripes. Fog near the camera at 35° looks stepped in the reduced image; enlarged, it is smooth. |
| 4. GPU cost | Met in the measured view: march 2.2 ms and upscale 4.2–4.4 ms with and without the detail grid (two consecutive sessions). |
| 5. Compatibility | Met in one view: mod 0.29.4 on executable `2CDD7A2F` and mod 0.30.0 on executable `8B9C4FA2` load and render fog on the ramp (-31,-80,820) with the same appearance. Pixel-by-pixel "identical image" was not measured. |

What the prototype taught us and what should be included in the contract revision:

- **Blocked cells in the detail grid.** Setting density to zero where the simulation has a blocked cell opens
  holes with jagged edges (40 u). The rule that worked: the detail grid carries the rest state in those cells,
  and the main grid's mask handles blocking. This should be documented as a recommendation to the mod.
- **Density ceiling of 1.5 with the bit.** Proposed contract: with `LINKSPAN_OOT_FOG_FLOW_DETAIL_GRID`, the host
  accepts density in [0, 1.5] in both main and detail grid cells (1.5 is the limit already applied by the shader).
  Without the bit, `submit` and `submit_flow` remain in [0, 1], as do the elevated layers (`upper`). In the
  prototype (November 14 at 15:40, executable `00A0F4DE`), the simulation began storing values up to 1.5. In the
  sweep using the actual strike, the rim inside a bank reaches 1.04–1.20. With the 1.0 ceiling, it stalled at
  0.998 and lost mass: 253.06 → 253.03 versus 253.06 → 253.06. In-game, all 1391 submissions were accepted.
  The image barely changes, because above ~0.9 the bank is already almost opaque. The benefit is that displaced
  fog no longer disappears. The shader began raising fog above 1 (`+1,2·smoothstep(1,0; 1,3)` in the bank height,
  executable `F00C3EC1`). This makes the mound pushed up by the strike visible from the side. The bank at rest
  does not change, because it stays below 0.9.
- **Ground only in the main grid.** At the top of an embankment, a fog-free band of 80–150 u remains, the width
  of one main grid cell, and the detail grid cannot narrow it. Carrying ground in the detail grid would solve
  this, at the cost of the two grids potentially disagreeing about the terrain, which this RFC deliberately
  avoided. Mod-side mitigation, without a new contract (November 14 at 16:35): the mod recalculates the floor
  rendered by the host (density-weighted bilinear average) and blocks a fine cell only where that floor lies
  above the cell's own ground, that is, where the fog would be suspended. The band shrinks to the terrace
  triangle beside the edge. This serves as a recommendation to the mod: the main grid's mask need not apply
  to the detail grid where the rendered floor agrees with the terrain.
- **Total velocity with the bit.** Without the detail grid, the shader adds a fixed drift of ~37 u/s in a single
  direction to the cells, 3 to 5 times Kokiri's actual wind, making the fog look accelerated. In the prototype,
  a sender that sets the bit sends total surface velocity (including scene wind), and the host does not add
  drift. This becomes a contract rule: with `LINKSPAN_OOT_FOG_FLOW_DETAIL_GRID`, `velocity_x/z` in both grids
  are total velocities. With the bit, the host also lengthens the flow map cycle from 1.8 to 3.6 s and limits
  displacement per cycle to 120 u. Measured: resting fog changes 2 to 4 times less per second (handoff,
  November 14 at 15:00).
- **Measurement.** The host stops recording fog GPU timings after `FogReportLimit` reports; an A/B comparison
  in the same session must fit within the first few seconds of gameplay.

## Out of scope

- Fog brightness in a dark scene (Lost Woods): requires another RFC. A November 14 prototype (handoff,
  15:55 section) modulated the color by the luminance of the image behind the fog, and that signal does not
  distinguish Lost Woods from Kokiri. For now, the mod handles this with scene-specific brightness:
  `FogreLostWoods` 60%, `FogreGraveyard` 45% and `FogreShadow` 45%. At night, there is a scene signal: sun height
  (`envCtx.sunPos.y`). In a scene with a sky, the mod reduces brightness to `FogreNight` 55% when the sun is below
  the horizon. The stronger of this adjustment and the scene adjustment applies (`min`), because both correct
  the same issue. Another RFC only makes sense once there is a scene signal rather than a pixel signal.
- Detail in the host's GPU field and in 2Ship.

## Amendment 1 (2026-11-22): detail grid up to 128

Amendment status: proposed (uncommitted local prototype). GFX-UNIFY-001, FogreMaster 0.33.0. It does not constitute
a contract until the maintainer approves it. All rules above remain in effect except the detail grid's side-length
ceiling.

### Motivation

The detail grid inherited the main grid's ceiling (`LINKSPAN_OOT_FOG_MAX_SIDE`, 32). With 32 cells, the finest
useful cell size is around 20 u, which works for a cellular field but not for an incompressible solver.
FogreMaster 0.33.0 runs Stable Fluids (Stam 1999, MAC grid, pressure projection, vorticity confinement) on 96×96
cells of 10 u (a 960 u window around Link); 128 per side is the ceiling measured on the CPU. Reducing 96 to 32
before submission discards the curled rim and the sword strike's wake (~90 u radius), which are precisely what
the solver exists to produce. The main grid stays at 32: it carries floor, thickness, color and extinction, which
do not need the resolution, and its side length is embedded in `FAST_FOG_GRID_SIDE` and the `FastFogVolume` layout.

### ABI change

Only constants and a capability bit in `oot_fog.h`; no struct changes layout or `size`.

```c
#define LINKSPAN_OOT_FOG_DETAIL_MAX_SIDE 128u   /* detail grid side-length ceiling (the main grid stays at 32) */
#define LINKSPAN_OOT_FOG_FLOW_DETAIL_WIDE 2048u /* ShipOotFogV2::features bit: the host accepts detail > 32 */
```

- `ShipOotFogDetailV1.width/depth` change from `2..LINKSPAN_OOT_FOG_MAX_SIDE` to `2..LINKSPAN_OOT_FOG_DETAIL_MAX_SIDE`
  when the bit is present. `ShipOotFogDetailCellV1`, `ShipOotFogFlowV2` and `LINKSPAN_OOT_FOG_FLOW_DETAIL_GRID`
  (1024) remain unchanged; no new version.
- The host advertises `LINKSPAN_OOT_FOG_FLOW_DETAIL_WIDE` in `ShipOotFogV2::features`. A host predating the amendment
  validates `width/depth > LINKSPAN_OOT_FOG_MAX_SIDE` and returns `SHIP_NATIVE_INVALID_ARGUMENT`, and the entire
  `submit_flow` call fails; the bit exists so the mod never reaches that point. This closes the gap in the draft
  (the `DETAIL_GRID` bit alone does not say whether the host accepts more than 32).
- The rest of RFC 0034's rules are unchanged: bounds within the main grid, `0 < blend <=` half the shorter side,
  density in `[0, 1.5]`, velocities in `[-180, 180]` u/s, CPU field only.

### Compatibility rule

- Without the `DETAIL_WIDE` bit: the mod keeps detail `width` and `depth` `<= LINKSPAN_OOT_FOG_MAX_SIDE` (32).
- With the bit: up to `LINKSPAN_OOT_FOG_DETAIL_MAX_SIDE` (128).
- Mod ≤ 0.32 (detail ≤ 32) on a new host: identical behavior. Mod 0.33 on an old host: runs as 0.32, without
  rejection or dropped frames.
- 2Ship and the host's GPU field still do not receive detail.

### Host (prototype)

- Fine cells use a host channel outside `FastFogVolume` (`libultraship/include/fast/fog_detail.h`:
  `FAST_FOG_DETAIL_SIDE` = 128, `gFastFogDetailCells`), to avoid changing the layout of a struct already compiled
  in other TUs. `FastFogVolume` retains `detailBounds` and `detailGrid`.
- A 128×128 `RGBA32F` detail texture (256 KB); only the used `width × depth` rectangle is uploaded. A
  `static_assert` ties `LINKSPAN_OOT_FOG_DETAIL_MAX_SIDE` to `FAST_FOG_DETAIL_SIDE`. No new virtual method in
  `GfxRenderingAPI`.

### Cost

| Item | Before | After |
|---|---|---|
| Detail texture (GPU) | 32×32×16 B = 16 KB | 128×128×16 B = 256 KB (fixed) |
| Upload per frame | up to 16 KB | `width×depth×16 B`: 96² = 144 KB, 128² = 256 KB |
| Host CPU statics | 3 × 16 KB | 5 × 256 KB = 1.25 MB |
| Ray marching | 1 extra sample per step | unchanged (same number of samples) |

Ray-marching GPU cost needs to be measured again (`PackGpuTimings`); the acceptance requirement in §4 applies
(up to +0.5 ms at p50).

### Bounded flow map

The host flow map now limits displacement to **1/4 of a fine cell per cycle**. Reason: with high-frequency
velocities (e.g., ambient curl-noise), displacement of up to 12 cells caused cracking artifacts in dense fog
(A/B comparison on 2026-11-22). Consequence: rendering no longer follows high velocities instantaneously;
transport now comes from the mod's simulation rather than the host's warp.

### How to test

1. Host contract: `submit_flow` with `width = depth = 128` and the bit advertised is accepted; 129 and 1 return
   `SHIP_NATIVE_INVALID_ARGUMENT`; without the bit, 33 is rejected; density 1.5 passes and 1.51 fails.
2. Mod with a host without the bit: detail stays at ≤ 32 and no frames are dropped.
3. In-game A/B, same scene and same tick: `gDeveloperTools.FogreStable` 0 versus 1 (0 = the cellular field from
   0.32; 1 = Stable Fluids at 96²). With 1, a clearly curled rim and no stripes or seam in the blend band; with
   0, identical to 0.32.
4. Bounded flow A/B: `gDeveloperTools.FogreStableCurl` 0 versus 12 with dense fog. At 12, there must be no cracking
   artifacts; without the 1/4-cell limit, cracking occurred.
5. GPU: march and upscale up to +0.5 ms at p50 over the RFC 0034 prototype at 96².
6. Mod: Stable Fluids tests (`fog_stable_tests.cpp`) pass; post-projection divergence is reported.

Rejected alternatives: raising `LINKSPAN_OOT_FOG_MAX_SIDE` to 128 (changes `FAST_FOG_GRID_SIDE` and the upload for
every scene), placing the cells inside `FastFogVolume` (changes the shared layout) and reducing to 32 in the mod
(loses the rim).
