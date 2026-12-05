# pepper — orientation for another LLM (or a newcomer)

**What it is:** Pepper's ghost — a clear sheet at an angle reflecting a hidden
screen over the stage behind it — as two FFGL 2.1 plugins for Resolume
Arena/Avenue, built from one core. They are written in C++17 and GLSL 4.10,
built with CMake into two universal macOS `.bundle`s. MIT.

| | id | display name | bundle | type |
| --- | --- | --- | --- | --- |
| the pane, the foil and the pyramid, seen | `PG01` | `SW Pepper` | `Pepper.bundle` | **mixer**, 2 inputs |
| the cross layout a real pyramid is fed | `PG02` | `SW Pepper Feed` | `PepperFeed.bundle` | effect, 1 input |

**Status:** v0.1.0 released 2026-11-02 on Allan's go-ahead ("Yes, release
Pepper"), public at https://github.com/stoatworks-labs/pepper. **v0.1.1**
(next) adds five Arena-native presets for SW Pepper Feed ("Arena-native
presets", below) and the fixes under "Resolume's habits, found for v0.1.1" in
the traps: premultiplied alpha, the repeat guard and the clock hand-over,
`HostGLState`, constructors that leave the log alone.

- **On macOS Resolume has only driven SW Pepper Feed, through its REST API**
  (v0.1.1 in Arena 7.29: loaded, every preset listed, recalled exactly and
  drawn as a still). The mixer has not been driven in Arena on macOS. On
  Windows, a CI build of v0.1.0 was loaded into Resolume Arena 7.27.1 on
  win-lab (software rendering, no GPU): the Feed passed the fleet's Arena gate
  twice, and the mixer was probed by hand ("What Pepper showed in Arena").
  v0.1.1 on Windows: Arena 7.27.1 on win-lab (Mesa llvmpipe) loaded it with every control as declared and listed and recalled all 5 presets exactly; the gate passed 9 checks and failed none.
- It started in tranche four, from IDEAS.md. The spec is
  `~/Projects/resolume/specs/SPEC-pepper.md`.

`CLAUDE.md` is the command reference. This file is the *why*:

- the decision between effect and mixer;
- every number in the harness and where it comes from;
- the traps this build actually hit;
- what is verified and what is assumed;
- the decisions taken without asking.

For how an FFGL mixer behaves at the ABI and in Arena, read genlock's
`AGENTS.md`, relay's "What Relay showed in Arena" and lenticular's "What
Lenticular showed in Arena". That covers:

- the type is one argument, and the input count is a separate declaration;
- index 0 is hidden;
- `Opacity` is bound to the layer fader and ramped by transitions.

Nothing here contradicts them, and all three were measured again on this
plugin, on Windows ("What Pepper showed in Arena").

---

## The one idea

A clear sheet at an angle splits every ray into a reflected and a transmitted
part, in the proportions Fresnel gives for that angle. SW Pepper traces that,
per pixel, in linear light:

1. A camera ray meets a sheet.
2. Its transmitted part goes on, to the stage (Dest) or to the next sheet.
3. Its reflected part goes to the hidden screen (Src), or to the dark around it.

Everything the README lists — the ghost is additive, the stage is dimmed,
Brewster's null, the double image of a thick pane, the tint applied twice, a
coat's interference, the foil's swim, the keystone, the pyramid's faces, the
screen above or below — falls out of that one model.
None of it is a separate effect. The spec has the geometry in full, and
`source/Rig.h` has it as code.

## Effect or mixer — decided

**The rig is a mixer; the feed is an effect; two bundles, one core.**

- The pane needs two pictures on two light paths: the stage **dimmed** by T and
  the screen **added** at R, per pixel, in linear light.
  - An effect has one input.
  - No host blend of an effect's output does both. An alpha layer would need
    alpha 1 − T and colour R·L / (1 − T). For a clear sheet R + T = 1, so that
    colour is the screen's own light L, which is over white whenever the screen
    is brighter than the stage — as it must be for a ghost to read (Source
    Level +2.5 stops by default).
  - A host also blends in gamma space, with one alpha for three channels,
    where a tinted sheet dims each channel differently.

  So SW Pepper is the hologram layer's **Blend Mode**: Dest is the stage below,
  Src is the hidden screen. Resolume's own Add is this with T = 1 and R = 1, in
  gamma space, and `Linear Light` off gives the gamma half of that for
  comparison.
- **Opacity is the source's light**, not a crossfade. Arena binds a mixer
  parameter named `Opacity` to the layer fader, so fading the layer up is
  bringing the lamp up on the Victorian actor. At 0 the glass is still there,
  dimming the stage, and `--opacity` asserts that to the bit.
- The pyramid **viewer** is the same mixer under `Rig = Pyramid`.
- The pyramid **feed** has one input and must work on a clip, a layer or the
  composition — whatever a pyramid output is fed from. A mixer can be none of
  those, so it is an effect. It is built from **the same GLSL function**
  (`feedLookup` in `kCommon`) that the mixer's screen uses under
  `Screen = Feed`, so the feed sent to a real pyramid is the one the simulator
  looked into. `--feed` asserts the two agree.

## How the plugins are wired

- **One OBJECT core, two entry files** (vectrix's pattern).
  - `pepper_core` holds everything except the registrations.
  - `source/MixerEntry.cpp` and `source/FeedEntry.cpp` each hold one
    `CFFGLPluginInfo` and are compiled only into their own bundle.
  - A registration in the core would put both plugins in both bundles. The
    oxbow step of `verify.sh` asserts each bundle reads as its own.
  - `pgtest` links the core without either entry file and instantiates both
    classes directly.
- **Mixer inputs:** `inputTextures[0]` is Dest and `[1]` is Src.
  - Each has its own `MaxUV` and half-texel inset, applied once, in its own
    fetch in the fragment shader.
  - The vertex shader passes UV through unscaled. `FoldMaxUV` exists only for
    the genlock-trap negative control.
  - The scoped bindings are declared interleaved — activate(0), bind(0),
    activate(1), bind(1) — because each one clears to 0 on exit rather than
    restoring.
- **`HostGLState` (`source/GLState.h`, the fleet's) wraps InitGL,
  ProcessOpenGL and DeInitGL in both plugins** (v0.1.1). It saves the host's
  viewport, clear colour, blend (enable, functions, equations), depth, cull
  and scissor, program, vertex array, array and unpack buffers, both
  framebuffers, the unpack layout, the active unit and units 0 to 2; it sets
  blend, depth, scissor and cull off, no unpack buffer and the default unpack
  layout for the draw; and it puts everything back on every return. Declare
  it **before** any `Scoped*`, so it is destroyed after them and has the last
  word. `kFaultLeaveBound` switches it off.
- **Guards** return `FF_FAIL` for each of these:
  - a null array;
  - fewer than two inputs;
  - a null Dest or a null Src;
  - a zero-sized input;
  - a zero viewport.

  Each input guard is logged once; a zero viewport is refused silently. The
  Feed guards a missing or null input.
- **The CPU does the geometry in double, once a frame** (`rig::Build`):
  - the faces, the camera, the feed's arm size;
  - the ripple's six mode heights per face, with phases reduced to one turn in
    double (`fmod`) before they meet the phase offset. No time reaches the GPU,
    so an hours-long session is as exact as its first second.
- **The clock** is relay's `Timing.h`:
  - `SetTime` arrives in ms in Arena; the unit is settled by voting;
  - the epoch is the first reading;
  - a host that never calls `SetTime` gets a steady clock;
  - **the repeat guard** (v0.1.1, the fleet's): a draw whose host time moved
    by less than `kRepeatSeconds` (0.0005 s, in the host's raw unit until the
    unit is known) and not backwards returns the last result, and the vote's
    readings stay where the instant's first draw left them, for up to
    `kMaxRepeats` (8) in a row; more is a stopped host clock, and every draw
    counts again;
  - **the hand-over** (v0.1.1): until the unit is settled the clock runs on
    the wall. On the frame it settles, the epoch moves by the difference of
    the two clocks' starting points (`epoch_ += seconds − wallElapsed`), so
    that frame steps by the wall's own step. It used to step across the two,
    about 88,000 s on Resolume's clock, and the ripple jumped once.
  - The Feed has no clock.
- **The shader is a small ray tree.** Per pixel, four rotated-grid subsamples
  each trace a camera ray **backwards from the eye** through an explicit stack:
  16 deep, at most 64 rays.
  - At each sheet the ray splits into one transmitted ray and the reflected
    images. A film has one; a thick pane has three plus the lumped rest of the
    series.
  - Each ray carries **Q**, per channel a 2×2 Hermitian matrix: how the eye
    sees a field arriving down it, E^H Q E. It starts as the identity. Each
    interaction turns Q into its own s and p (p = s × k, Born & Wolf, both
    sides) and applies Q' = J^H Q J, J = diag(x_s, x_p), where x is a summed
    Coef: |x_s|², |x_p|² and conj(x_s) x_p, which carries the phase. At the
    screen a polarised source's field E is seen as E^H Q E, an unpolarised one
    as tr Q / 2. So a polarisation is carried through every face, not just the
    last (v0.1.0's approximation, now `kFaultLastOnly`).
  - A ray is pushed only if Q's larger eigenvalue — the most it could still
    contribute, whatever the light it meets — exceeds `Prune` =
    `kPruneLight` (1/8192, `Controls.h`) divided by the brightest light in the
    scene: max(Source Level's gain, Spill, Stage Level). That is computed from
    Source Level, **not** Source Level × Opacity: otherwise the set of rays
    followed would change with the fader, and Opacity 0 would not be the
    black-Src picture bit for bit.
- **A coat is a table.** `Coating.cpp` sums the layer's Airy series in double,
  per channel, over 1024 values of cos(incidence): R and the s-p product from
  the air, the same from inside the sheet, and T, 12 rows in all. It is
  uploaded as RGBA32F when Sheet, Coating or Coat Thickness changes, bound by
  hand on texture unit 2 around the draw, and unbound after: the scoped
  bindings clear units 0 and 1 only. `--mixer` asserts all three units are
  empty, and unit 0 active, after a coated frame.
- **Screen above is the Below rig seen in a mirror.** `rig::Build` reflects the
  camera about the rig's centre height and flips the screen picture's mapping,
  so the shader has one geometry. The harness does not: it predicts Above in
  real space, the screen overhead facing down (`worldFor`).
- **Each channel has its own index** (`kChannelNm`: 611.3, 549.1, 464.3 nm,
  the BT.709 primaries' dominant wavelengths) for Fresnel, the coat and the
  tint's path. The rays themselves bend by green's (`kRayChannel`); see
  "Dispersion" below.
- **Dest is sampled once, at the pixel's own centre**, and multiplied by the
  summed weight of the rays that reached the stage. A thin sheet does not
  deviate what is seen through it, and that is what makes the stage stand
  still while the foil ripples.
  - The consequence, decided: the stage is **what the camera sees**. Distance,
    Elevation and Azimuth move the glass, the screen and the ghost, not the
    stage picture.
- **Alpha is premultiplied, in and out** (v0.1.1). Resolume hands every FFGL
  input premultiplied (a mixer's Dest measured on carousel), so Dest, Src and
  the Feed's input are each the picture over black **as they come**: never
  multiplied by alpha again (v0.1.0 did, and a keyed edge went dark;
  `kFaultStraightAlpha`).
- **Output alpha:** `A = max(α_dest, max(shown))`, written premultiplied as
  **(shown, A)**: every channel is at most A. That is opaque wherever the
  stage is, and over black it is exactly the shown signal. v0.1.0 wrote
  straight colour, rgb = shown / A, which a premultiplied pipeline brightens to
  full white over transparency. The output convention follows the fleet's
  other mixers (wipe, lenticular); **what Arena expects of a mixer's output
  has not been measured.**
  The Feed is opaque everywhere, black outside the arms.

## Every number in the harness

Every numeric check runs at **640×360 and 320×180**, on this Mac's GPU **and**
on Apple's software renderer (`PGTEST_RENDERER=software`). Light levels are
read through a float framebuffer. Predictions come from the harness's own
double-precision model in `tools/pgtest/Harness.h`:

- `worldFor`, `paneRay`, `mirror`, `project`, `fresnelAt`, `filmR`/`filmT` and
  `feedPoint`;
- for a coat, a Macleod characteristic matrix (`macleodAt`), in Macleod's own
  sign convention (N = n − ik), carried into Born & Wolf's for comparison:
  conjugated, r_p → −conj(r_p), t_p from tangential to full fields, and t
  normalised by the power each side carries;
- the slab's incoherent series (`slabR`, `slabT`) in Coefs of their own;
- a 3D coherency tracer through the pyramid (`pyramidLight`): world-space 3×3
  matrices, M' = J^H M J with J = x_s s sᵀ + x_p p_out p_inᵀ, pruned as the
  plugin prunes, so it shares no basis and no code with the shader's 2×2 Q;
- written from the spec's geometry, not from `rig::Build` or the shader;
- fed what the harness **asked for**, through `asked()`, which reads the
  parameters back through `Controls.h`. They are never fed `SetupForTest()`,
  which would follow a fault instead of catching it.

**Inputs are premultiplied on the way in** (v0.1.1): the cards are drawn in
straight colour and `upload()` premultiplies them to the byte, as Resolume
hands them. `--pipe` frames (stdin's Dest, `--pipe-src`'s Src) are taken as
premultiplied already and go in raw (`UploadDestRaw`/`UploadSrcRaw`); its
output is premultiplied too.

**Two options change how any check drives the plugin** (v0.1.1), and nothing
a check asserts: `--repeat N` draws every frame N times at one host time, as
Resolume draws an instant for the preview, the output and the thumbnails, and
`--host-clock s|ms` (default `s`) picks how the mixer is sent time. Under `ms`
it is Resolume's: milliseconds from `kHostOriginMs` (88,113,550, Arena 7.29 on
a Mac a minute after launch), the unit left to the vote, and the vote's wall
clock fed the frame's own seconds through `SetWallClockForTest`, each repeat
`kRepeatWallStep` (4 ms) later. The harness renders far faster than real
time, so against the real wall the vote would never agree.

### The tolerance-source list

| Check | The number | Where it comes from |
|---|---|---|
| light levels, everywhere | **1e-4** in linear light (`kLightTol`) | A stated budget of 128 float operations at 3 ULP each — GLSL lets division and `sqrt` be that loose — is 2.3e-5 (`kLightBound`), and the tolerance is asserted (`static_assert`) to be at least three times it. A budget, not a count; measured worst everywhere is 1e-7 to 3e-7, two orders under. |
| `--mixer` sentinel | **135** in summed channel difference | genlock's: half the distance from the magenta padding to the nearest card colour. Each picture is first divided by its own all-white render, so the glass's Fresnel weights cancel and what is left is what was sampled. |
| `--mixer` quadrants | `kLightTol` | Only pixels whose every subsample, through the harness's own pane model, lands two texels clear of any boundary. |
| `--mixer` markers | **one Dest texel**; for Src, **one Src texel's mirrored projection + 0.375 px** | The sampling's own blur; 0.375 is three times Euler–Maclaurin's 1/8 px bound on a sampled shape's centroid. |
| `--additive` | **0 bytes** on the black half; `kLightTol` elsewhere | A black Src adds exactly 0 light — a branch-free sum of zero weights — so the left half, over black, must be bitwise the black-Src picture. |
| `--energy` | `kLightTol` | R and T from two renders each (white Src over black Dest, and the reverse), divided out per pixel. |
| `--fresnel` Brewster row | **0.1 px** | A stated margin, not a derived bound. Near the null, p is quadratic in the angle, so a parabola through three rows is exact but for the cubic term. Measured 0.001 px. |
| `--fresnel` p/s at the null | **1e-4**, asserted ≥ 3 × the model's own p/s for that pixel | The harness's model of the same pixel, with its subsamples up to 7/8 px off the null and its two columns off centre, gives the depth a real null can reach. That is 3e-6, and the measured value is 3e-6. |
| `--fresnel` Abelès | **3e-5**, asserted ≥ 3 × the float bound | Each film value is good to `kLightBound` relative; that is propagated through R = R_f / (2 − R_f) and R_s². Bisected so that pixel (W/2, H/2) meets the sheet at exactly 45°. |
| `--double` weights | **1e-3 relative** | The subsample spread is second order (< 1e-4); W2, the smallest, is a difference of two floats near 0.1 known to 1e-7, about 1e-4 relative. Measured 1.5e-7 and 8.3e-5. |
| `--double` edges | **0.5 px** | The step's half-level crossing: the pixel whose centre ray puts image k on the Src edge, bracketed on pixel centres and bisected in the model. Then the measured crossing, linearly interpolated between two rows. Measured 0.02 px. |
| `--geometry`, `--pyramid` dots | **0.375 px + 2 × the projective shift** per dot | The centroid of a sampled trapezoid is within 1/8 px of the true one (Euler–Maclaurin), three times that, plus twice how far the projective map moves a dot's centroid off its projected centre (computed per dot from its corners). Every dot the model puts in view must be found. |
| `--geometry` keystone | the ratio's own propagated dot tolerances | The four corners' tolerances, carried through the ratio of top to bottom width. |
| `--ripple` Dest marker | **0.01 px** | An argued margin: the marker's centroid can move only as T varies across it, which is smooth and a fraction of a percent of its light. Measured 0.0002–0.0004 px. |
| `--ripple` spectrum | ≥ 4 of 6 modes found; the strongest within a bin of a mode; nothing else ≥ 5 % | 256 frames at 8 fps is 1/32 Hz a bin. The closest modes (1.708, 1.811 Hz) are three bins apart, and the Hann window's sidelobes are under 3 %. |
| `--opacity` | **0 bytes, 0 floats** at Opacity 0 on a GPU; on the software renderer 0 bytes and floats within `kSoftwareFloatNoise`; `kLightTol` for linearity | Opacity multiplies the source's gain and nothing else, Prune included (above). `kSoftwareFloatNoise` is `kLightBound`, 2.3e-5: Apple's software renderer is not bit-identical from one plugin instance to another (see the traps). |
| `--feed` dots | **0.375 px** | As for the dots above, in the feed's own pixels. The arms are axis-aligned at four sides, so there is no projective shift. |
| `--feed` mixer agreement | the feed's 0.375 px, seen through the mixer's camera | The mixer's pyramid screen from 60° up, against the feed's **measured** points, not its predicted ones. |
| `--fresnel` per channel | as above, for each of red, green and blue at its own index | Each channel's null sits where atan n for that channel puts it: 4 px apart, red to blue, for PET at 640×360. |
| `--fresnel` 45° and 135° | `kLightTol` per pixel; the mirror pair to `kLightTol` | R for the field at that angle, projected onto each pixel's own s and p. |
| `--coating` model | **1e-12** for identities; **1e-4** for titanium dioxide's R + T | A zero-thickness layer is the bare surface; reciprocity; quarter and half waves; bulk aluminium; the plugin's Airy sum against the harness's matrix and its cross terms. All exact in double, 1e-15 measured. Titanium dioxide is not lossless: Siefke's k is 5.4e-6 in blue, which makes R + T short by 5e-5. |
| `--coating` picture | `kLightTol`; the absorption **2 × `kLightTol`** | Absorption is 1 − R − T, two measurements. Pixels whose image weight is within 1e-4 of the prune are not predicted (below). |
| `--coating` table | measured lerp error ≤ **a third of the tolerance** | The plugin's 1024-entry table against the exact coat, at every predicted pixel's incidence: 1e-7 worst. |
| `--falloff` | `kLightTol` | The film's R × cos^p off the screen's normal, with p from the Viewing Angle through `Controls.h`. |
| `--polarised` | `kLightTol` | An 80×45 grid of pixels over the frame, against the 3D tracer, for None, Horizontal, Vertical, 45 and 135. A pixel is skipped, and counted, when a subsample passes within 1e-4 rig sizes (about 0.05 px) of a face's edge, or an image's weight is within 1e-4 of the prune: float and double may disagree there. |
| `--mixer` units | **0** | Texture units 0, 1 and 2 bound to nothing, unit 0 active. |
| `--alpha` (v0.1.1) | `kLightTol` | A card keyed in four bands (alpha 0, 64, 128, 255, each band a different straight colour, so a second multiplication shows in all but the opaque one), fed premultiplied, against the same card over black (its premultiplied bytes, opaque): through the Feed, as the mixer's Src and as its Dest. The mixer's output: no channel over alpha, and alpha = max(Dest's alpha, the brightest channel). At least 100 pixels of ghost over the clear band must be seen. Measured worst 0, and 3e-8 on the alpha. |
| `--handover` (v0.1.1) | the unit settled on ms; every step 1/60 s within **1e-6 s**; repeats **0 bytes**; the three-times run the once run, seconds exactly and pictures within **one level** | 24 frames at 60 fps, `--host-clock ms`, Ripple and Ripple Speed at 1 so the foil's phase shows. 1e-6 s is a stated margin, not a derived bound (measured 1.84e-11). The level is two plugin instances on the software renderer (the traps); on the GPU it is 0. At 320×180 only. |
| `--glstate` (v0.1.1) | **0** items changed; **0** bytes between the dirty and the default host's pictures | Both plugins through InitGL, four draws (the mixer with a coat whose thickness changes every frame, so the table is uploaded under the host's unpack state) and DeInitGL, on a default host and on a dirty one: a program, a vertex array, array and unpack buffers, a texture on all 16 units, unit 2 active, blend and scissor on with their own function and box, a clear colour, a read framebuffer, an unpack layout of its own. |
| `--construct` (v0.1.1) | each first constructor under **1 ms**; no log folder until InitGL | A shell's fork and exec is several ms; the parameter table is µs. `PEPPER_LOG_DIR` under a path with a quote and a space. Must be the first construction in the process, so it runs alone. Measured 17 µs (mixer) and 2 µs (Feed). |
| `--bench` | not asserted | There is no threshold worth asserting on a shared machine. |

**Negative controls live in the shipping class.**
`Pepper::SetFaultForTest` takes a bitmask of `pepper::Fault`, as does
`Feed::SetFaultForTest`. The shipped plugins carry 0, and nothing but the
harness sets it. Each fault builds the wrong answer into the real shader or the
real `rig::Build`:

| Fault | Check | What it does |
|---|---|---|
| `kFaultFoldedMaxUV` | `--mixer` | Dest's MaxUV folded into the varying (the genlock trap). Fails 4 assertions. |
| `kFaultAlphaOver` | `--additive` | The ghost laid over the stage, so a dark source darkens it. Fails 3. |
| *(Linear Light off)* | `--additive` | The add done in gamma space. Fails superposition and the decoded stage, 2. |
| `kFaultOneSurface` | `--energy` | Transmission through one surface, 1 − R. |
| `kFaultRpCosSwap` | `--fresnel` | r_p with cos i and cos t swapped: no null where Brewster says. Fails 8. |
| `kFaultSwapSP` | `--fresnel` | s and p exchanged. Fails 8. |
| `kFaultOnePass` | `--double` | The back image traced through half the sheet. Fails 4. |
| `kFaultTintOnce` | `--double` | A back image tinted once, not twice. Fails 3. |
| `kFaultFixed45` | `--geometry` | The mirror at 45° whatever Sheet Angle says. Fails 2 (the keystones). |
| `kFaultMirrored` | `--geometry` | The screen's picture mirrored left to right. Fails 1. |
| `kFaultModesLocked` | `--ripple` | Every mode at the fundamental's frequency (CPU). Fails 1. |
| `kFaultCrossfade` | `--opacity` | Opacity as a crossfade to the bare stage. Fails 2. |
| `kFaultRotatedArms` | `--pyramid`, `--feed` | The common layout: arms as rotated copies, not reflections. Fails 17 and 9. |
| `kFaultLastOnly` | `--polarised` | The polarisation forgotten at every interaction but the last (v0.1.0). Fails 2. |
| `kFaultCoatSymmetric` | `--coating` | A metal coat reflecting the same from inside as from the air. Fails 2. |
| `kFaultCoatIncoherent` | `--coating` | The coat's two faces added in intensity, not amplitude (CPU, the table). Fails 2. |
| `kFaultOneIndex` | `--fresnel` | One index for all three channels: no dispersion (CPU). Fails 10. |
| `kFaultFalloffOff` | `--falloff` | Every screen Lambertian, whatever Viewing Angle says. Fails 2. |
| `kFaultAboveAsBelow` | `--geometry`, `--pyramid`, `--feed` | Screen Above with Below's picture maps and feed (CPU). Fails 1, 9 and 5. |
| `kFaultClockwise` | `--fresnel` | The polarisation angle taken clockwise: 45 and 135 swapped (CPU). Fails 2. |
| `kFaultLeaveBound` | `--mixer`, `--glstate` | The coat's table left bound on unit 2, and unit 2 left active (CPU); from v0.1.1 it also switches off `HostGLState` in both plugins, the plugin as v0.1.0 shipped it. Fails 1 and 4. |
| `kFaultRepeatAdvance` (bit 20, v0.1.1) | `--handover` | The clock steps on every draw, a repeat of the same instant too (CPU). Fails 1. |
| `kFaultCrossClock` (bit 21, v0.1.1) | `--handover` | The wall-to-host hand-over stepped across the two clocks (CPU). Fails 1. |
| `kFaultStraightAlpha` (bit 22, v0.1.1) | `--alpha` | Inputs multiplied by alpha again and the output straight (v0.1.0). Fails 5. |

### Would this hold on another rasteriser, at another raster?

- **Light levels** (`--additive`, `--energy`, `--opacity`, `--mixer`'s
  quadrants): yes. Every position comes from `floor( uv * OutSize )`, an integer
  pixel, never from the interpolated `uv`. Every weight is arithmetic on
  uniforms the CPU computed in double, and the tolerance is a float budget, not
  a raster count. The software renderer gives the same numbers to the printed
  digit.
- **`--additive`'s bitwise half**: yes on any rasteriser. A black Src
  contributes `0 × weight`, and the two renders run the same shader on the same
  uniforms.
- **`--fresnel`**: the Brewster row is the centre row at both rasters by
  construction (the sheet angle is chosen so that the level ray meets it at
  atan n). The parabola is fitted in rows, so it scales.
- **`--double`**: the edges are bracketed on this raster's own pixel centres.
  The 0.5 px margin is in this raster's pixels at both.
- **`--geometry`, `--pyramid`, `--feed`**: each tolerance is computed per dot,
  from that raster's projection. At 320×180 the pyramid's dots are within 0.30
  of tolerance, against 0.06 at 640×360. Smaller dots, same bound.
- **`--ripple`**: no raster dependence in the frequencies. The ghost's swing
  halves with the raster (7.7 to 3.8 px), and its floor, 0.5 px, is under both.
- **v0.1.1's checks**: `--alpha` and `--glstate` run at both rasters;
  `--handover` at 320×180 (the clock is raster-free; the picture is only
  compared with itself); `--construct` draws nothing. State restoration is
  API, not raster.
- Two rasterisers have run all of it: this Mac's GPU and Apple's software
  renderer, at both rasters. llvmpipe and other GPUs have not.

### The mutation

**Shipped (`--mutation`, run by `verify.sh`):** in the shader,
`vec3 tau  = pow( Tint, vec3( 1.0 / max( cost, 1e-4 ) ) );` → `cosi`. One
character: the tint's path length taken from the angle of incidence instead of
refraction.

- It fails **3** `--double` assertions.
- The shipped text, compiled through the same hook, renders the default path's
  bytes.

**`tools/mutate.sh`** copies the tree once and builds arm64-only. Then, for
each of **25** one-character mutants, it recompiles the one file and runs the
named check. **25 of 25 are caught** (v0.1.1; v0.1.0 had 22, and its unit-2
mutant, `+ 1` → `+ 2` on the `glActiveTexture` after the coat's table, is gone,
replaced by four):

| Mutant | Check that catches it |
|---|---|
| r_p's numerator `-` → `+` | `--fresnel` |
| a polarised source seen with Q's s-p cross term negated | `--polarised` |
| a sheet's internal echoes summed as an alternating series, `( 1.0 - b.s )` → `+` | `--energy` |
| Q turned into the next face's s and p with its new cross term signed wrong, `( qp - qs )` → `+` | `--polarised` |
| the screen's falloff measured off its back, `-r.d.y` → `+` | `--falloff` |
| the coat's table interpolated toward the wrong neighbour, `i + 1` → `i - 1` | `--coating` |
| the back image walked the wrong way along the pane | `--double` |
| the pane's screen picture shifted, `P.x - r.x` → `+` | `--geometry` |
| every feed arm sampled half a clip to one side | `--feed` |
| sRGB decoded at exponent 2.5 | `--additive` |
| the pyramid camera aimed at the wrong height (C++) | `--pyramid` |
| every mode's frequency over the wrong fundamental (C++) | `--ripple` |
| a feed arm's depth `w / aspect` → `w * aspect` (C++) | `--feed` |
| arm 0 pointing up the picture (C++) | `--feed` |
| the Above rig's camera not reflected about the rig's centre (C++) | `--geometry` |
| every channel given green's index, `c` → `1` (C++) | `--fresnel` |
| the polarisation angle taken clockwise, `+ py` → `- py` (C++) | `--fresnel` |
| Airy's denominator for s with the echo signed wrong (C++, `Coating.cpp`) | `--coating` |
| the coat seen from inside without r' = −r (C++, `Coating.cpp`) | `--coating` |
| Src's MaxUV square, `maxSrc.t` → `maxSrc.s` (C++) | `--mixer` |
| the host's texture on unit 0 never put back, `unit >= 0` → `unit >= 1` (C++, `GLState.h`) | `--glstate` |
| every real frame taken for a repeat and every repeat for a frame, `<` → `>` (C++, `Timing.cpp`) | `--handover` |
| the hand-over's epoch moved the wrong way, `+=` → `-=` (C++, `Timing.cpp`) | `--handover` |
| the Feed's premultiplied input multiplied by alpha again, `!=` → `==` (GLSL) | `--alpha` |
| Opacity dividing the source's light (C++) | `--opacity` |

**A blind spot, measured.** Q's turn into a new face's s and p has two
cross terms in its new diagonal, ±2 c sn qr. qr is zero until a ray has turned
between two planes of incidence, so those terms reach the picture only at a
**third** face. Flipping one moved no measured pixel by as much as 3e-7, in
any `--polarised` rig. No check can see them, and `mutate.sh` carries none.
They are the rotation as derived, and the harness's tracer has them in its
own form.

`Controls.cpp` has no mutants, on purpose. The harness reads what it asked for
back through `Controls.h`, so a wrong mapping moves the plugin and the
prediction together. The mappings' ends and inverses are pinned by `--names`
and by the sweep.

---

## The traps

These are the ones this build actually hit, in the order they were found.

**The sRGB decode was pinned by nothing.** `--additive`'s superposition test
decodes the plugin's own output with the harness's decode. That holds for **any**
decode the plugin uses, as long as its encode inverts it: L(stage, screen) =
L(stage, 0) + L(0, screen) whatever the curve is.

- The physics suites run with Linear Light off (`physics()`), so none of them
  saw it either.
- `tools/mutate.sh`'s exponent mutant (2.4 → 2.5) survived every check.
- Fixed by predicting the stage alone, in light, from the card:
  T × Stage Level × decode(card). The gamma-space negative control now fails
  that assertion too.

**`--geometry`'s mirrored-screen negative control passed.**

- The four corner dots are symmetric under a left–right mirror, so a mirrored
  screen puts four dots where four dots were predicted.
- The fifth, asymmetric dot went missing, and a missing dot was simply not
  counted.
- Every dot the model puts in view must now be **found** as well as placed.

**Four sides from a level seat failed `--pyramid` at every azimuth**, by 4 to 6
times the tolerance. Three sides passed.

- From a level seat, the far arm of the screen is seen **directly through the
  pyramid**, squashed, across the lower part of the near face's ghost.
- That is real, and the figure shows it. But it sits under the bottom dots'
  windows.
- The pyramid's dots are now in the clip's upper part (`kHighTriangle`),
  clear of it. The direct view is documented, not hidden.

**The plugin clock's epoch is its first reading.**

- So a render at a fixed `--time` was always at elapsed 0, and the foil never
  moved in a still.
- `MixRig::Render` now primes the clock at 0 before the first real time.

**Prune depended on Opacity.**

- The smallest ray weight worth following was computed from Source Level ×
  Opacity, so dimming the fader changed which rays were traced.
- As a result, Opacity 0 was not bitwise the black-Src picture.
- It now comes from Source Level alone.

**`--mixer`'s Src marker was counted in the wrong place.**

- Its colour, (A0, FF, 00), is within half the marker-to-quadrant-0 distance
  of Src's quadrant 1 (B4, B4, 00).
- So quadrant 1 was counted as marker, and the centroid sat 100 px off.
- Each pixel is now classified by the nearest colour.

**Abelès' tolerance was first written against the absolute light bound.**

- The residual is a difference of R_p and R_s², both near 0.01–0.02, inverted
  from film values.
- Its float bound has to be propagated through that inversion, which is what
  `floatBound` does.

**`--double`'s step search crossed rows that miss the pane.**

- Bisecting over the whole column found a "step" where the frame ended.
- It now brackets on pixel centres inside the pane first.

**The software renderer is slow on a ray tracer.**

- `--ripple`'s 256 full frames per raster took over 20 minutes there.
- The Dest marker now sits beside the ghost dot, and each frame is scissored to
  the two measurement windows. Fragments inside are shaded exactly as before.
- 36 s.
- `verify.sh` still takes a while: about an hour by v0.1.1, most of it the
  software renderer (`--fresnel`'s bisection and `--additive` among the
  slowest).

**The thick coated pane was off by 2–7e-5, which looked like a model error.**

- It was the prune. A back image of aluminium-coated glass, seen from
  inside, falls near 1/8192 of the brightest light, and the plugin rightly
  stopped following it.
- `kPruneLight` moved to `Controls.h`, and the harness prunes each image as
  the plugin does: the image's weight, at its brightest channel and
  polarisation, against the prune.
- A pixel whose image is within 1e-4 of the prune either way is not
  predicted: float and double may fall on different sides of it.

**Titanium dioxide is not lossless.** The self-check that R + T = 1 for a
clear coat failed by 5e-5. Siefke's k is 5.4e-6 in blue, and over a quarter
wave that is real absorption. The bound is now 1e-4 with that reason, and
the picture compares R + T against the model's own absorption.

**The apex-up pyramid failed from azimuth ±90 and with three sides.** Two
harness errors, not the plugin's:

- Overhead, face j reflects arm (n − j) mod n, not arm j: the mirror is the
  other way up (`armUnder`).
- The far arm, seen directly through the pyramid, overlapped the upper dots
  as the lower ones overlap it apex down. Apex up, the dots are in the
  clip's lower part (`kLowTriangle`).
- From 15° below, the overhead screen is seen directly through the faces,
  across the ghost. The view is from 10° up instead.

**`kPepperFragment` outgrew two raw strings.** Each piece is under MSVC's
16 KB literal cap; there are now three, and `glslc.sh` joins any number.

**Azimuth looked dead to the sweep.** −180° and +180° are the same seat. The
sweep moves it from 0° to 90°. Coat Thickness is dead with no coat, so it is
swept with Coating = Aluminium.

**oxbow's selftest cannot drive a mixer.** It is an effect host, so it hands
the plugin one input. That makes it a useful assertion: the mixer must
**refuse** it (`FF_FAIL` on frame 0). The Feed is selftested normally.

### Resolume's habits, found for v0.1.1

Each was a real defect, and each has a check that fails on v0.1.0's code.

**Every input was multiplied by alpha a second time, and the mixer wrote
straight colour.** Resolume hands every FFGL input premultiplied (a mixer's
Dest measured on carousel). The Feed and the mixer's screen and stage took
`rgb × a` as the picture over black, so a keyed or soft edge went dark; and
the output was rgb = shown / A, which a premultiplied compositor brightens to
full white over transparency. **Inputs are taken as they come and the output
is (shown, A)** (`Shaders.cpp`). `--alpha` caught v0.1.0 out by 0.23 in the
Feed, 0.04 in the screen and 1.0 in the stage and its alpha. The output
convention is the fleet's (wipe, lenticular), **not measured in Arena**.

**A repeat draw moved the clock until the unit was settled.** Resolume draws
each instant two or more times at one SetTime. Until the vote settles the
clock runs on the wall, which moves between those draws, so the preview's
foil and the output's disagreed: 58,300 bytes differed in `--handover`. **The
repeat guard is in `Clock::Tick`, before the vote** (above, `kRepeatSeconds`,
`kMaxRepeats`).

**The hand-over stepped across the two clocks.** On the frame the vote
settled, `seconds` switched from wall-elapsed to host time, but the epoch was
still the wall's first reading, so that frame stepped by the host's origin:
88,100 s in `--handover`, and the ripple jumped once. **The epoch moves by the
difference of the two clocks' starting points on that frame.** The harness's
own declared seconds never ran the vote at all, which is why nothing saw it:
`--host-clock ms` exists for that.

**The host's GL state was left as the draw left it.** The `Scoped*` helpers
reset to 0. On a dirty host, InitGL left the mixer's vertex array, array
buffer and unit 2 changed, and each draw its program, active unit and units 0
and 1 (7 items; the Feed 5); and the host's blend, scissor and unpack layout
reached the draw, so the dirty host's picture differed (920,852 bytes at
640×360). **`HostGLState` wraps InitGL, ProcessOpenGL and DeInitGL.**

**The constructors made the log folder.** Each called `diag::init()`, which
made the folder and wrote the build line on the process's first instance
(451 µs for the first mixer, and a folder on disk before InitGL). Arena 7.29
deinitialises one instance on another thread while it instantiates the next,
and deletes the SDK's prototype mid-instantiateGL behind a slow constructor.
**Never call `diag::init` from a constructor**: InitGL calls it, and any line
logged first opens the log the same way. `--construct` now measures 17 µs and
2 µs. The one thing a constructor still does that may touch the disk is the
Feed's `installBundled` (the presets), only inside Arena or Avenue, and its
logger (`presetLog`) calls `diag::init` itself so the line isn't lost. Don't
write that the constructors touch no disk.

**Apple's software renderer is not bit-identical from one plugin instance to
another.** `--opacity`'s float half compares two instances' pictures; at
640×360 239 to 1,425 floats differ by up to 1.79e-7, on v0.1.0's code too (the
GPU: none). The float half allows `kSoftwareFloatNoise` (= `kLightBound`,
2.3e-5) **on the software renderer only**; the 8-bit half and the GPU stay
exact. `--handover` compares two instances too, and allows one level.

**macOS make compares timestamps to the second.** When swapping source files
in to test old code against a new check, delete the `.o` (or touch the file a
second later), or make builds nothing and the old run is the new code.

**The software suites take about an hour.** `verify.sh` runs every suite again
on Apple's software renderer. Run single suites with `PGTEST_RENDERER=software` while
working.

---

## Shape of the code

| File | What |
|---|---|
| `source/Pepper.{h,cpp}` | the mixer: parameters, guards, the clock, `rig::Build`, uniforms |
| `source/Feed.{h,cpp}` | the feed effect |
| `source/MixerEntry.cpp`, `source/FeedEntry.cpp` | one registration each, compiled into their own bundle only |
| `source/Names.h` | ids and display names, shared with the harness |
| `source/Rig.{h,cpp}` | the geometry, in double: faces, screen, camera, feed arms, ripple modes |
| `source/Controls.{h,cpp}` | every host 0..1 ↔ physical mapping, the sheets' and coats' indices per channel, option names |
| `source/Coating.{h,cpp}` | the coat: one layer's Airy sum, in double, and the table the shader reads |
| `source/Shaders.{h,cpp}` | `kVersion`, `kVertex`, `kCommon` (sRGB, the feed lookup, fault bits), `kFeedFragment`, `kPepperFragment` (three adjacent raw strings — MSVC's 16 KB literal cap) |
| `source/Timing.{h,cpp}` | relay's host clock; from v0.1.1 the repeat guard, the hand-over, and `SetWallForTest` for `--host-clock ms` |
| `source/GLState.h` | `HostGLState`: the host's GL state saved and put back around InitGL, ProcessOpenGL and DeInitGL, both plugins (v0.1.1) |
| `source/ArenaPresets.{h,cpp}` | the fleet kit's preset installer, vendored: Resolume's preset folder, once per process, only inside Arena or Avenue; called from the Feed's constructor (v0.1.1) |
| `presets/arena.json` | the five Arena presets for SW Pepper Feed, written by hand (there is no Preset control) |
| `presets/arena/`, `presets/arena-schema.json` | the preset XML, built by the kit from `arena.json`, committed and compiled in by `cmake/ArenaPresets.cmake` (`arena_presets_embed(pepper_core … PG02)`); the control list harvested from Arena 7.29 |
| `source/Diag.{h,cpp}` | the log, `~/Library/Logs/pepper/`, or `PEPPER_LOG_DIR`; the folder (mkdir(2)) and file opened by InitGL or the first line logged, never by a constructor |
| `source/StoatworksAbout*.h` | the About block (generated by the backend's `sync-about.py`) |
| `tools/pgtest/` | the harness: `Harness.h` (rigs, cards, the optical model, measurement) and `main.cpp` (the checks) |
| `tools/verify.sh`, `glslc.sh`, `mutate.sh`, `sweep.py`, `figures.py` | see CLAUDE.md |

## Decisions taken without asking

- **Two plugins, a mixer and an effect**, for the reasons above. Plugin ids
  `PG01` and `PG02`, checked free across every `*/source` on 2026-11-02 and
  recorded in the session notes. Bundle ids `com.stoatworks.ffgl.pepper` and
  `…pepperfeed`.
- **Index 0 is `Linear Light`**, a boolean, on. Arena hides a mixer's first
  parameter, so index 0 holds a control whose default is right for ever. Off
  is the gamma-space add, for comparison with Resolume's Add.
- **The pane's screen is hidden from direct view.** A ray that was never
  reflected sees the stage, as a stage front hides the screen in every real
  rig.
- **The pyramid's screen is an object in the room.**
  - It occludes the stage behind it.
  - It is seen directly, bright, from any seat that can see it.
  - Source Level +2.5 stops makes the ghost read well and makes the directly
    seen screen clip. That is roughly a phone at full brightness, and it is
    what a real pyramid looks like from a seat a little above.
- **Polarisation is carried through every interaction** (above). The source
  is None, Horizontal, Vertical, 45 Degrees or 135 Degrees, relative to the
  screen's picture, counter-clockwise from its horizontal as the picture is
  seen face on.
  - For the pane, Vertical is p and vanishes at Brewster.
  - At 45° and 135° each pixel's s and p shares differ across the ghost, so
    each is lopsided (up to 0.169 at 640×360) and the two are mirror images.
  - In the pyramid, light reaching the eye through two faces has turned
    between two planes of incidence, and Horizontal and Vertical differ by
    0.18 to 0.51 there. v0.1.0's last-interaction approximation had that
    wrong; it is the negative control.
- **The sheets' indices** are dispersion fits, evaluated at each channel's
  wavelength. At the d line (587.6 nm) they are PET 1.65, float glass 1.523,
  acrylic 1.491 and polycarbonate 1.585. The sources are in `Controls.cpp`.
  At green's 549 nm, which the rays bend by, they are 1.655, 1.525, 1.493
  and 1.589.
- **Dispersion.** Fresnel, the coat and the tint's path use each channel's
  index. The rays bend by green's, so a thick sheet's back images land in one
  place for all three channels. Tracing each channel's rays would triple
  them. What that leaves out is measured, not argued: `--double` prints it.
  The red and blue back images would be **0.05 px** apart at 640×360 for 4 %
  float glass, 0.7 % of the image's 8 px offset. For polycarbonate and PET the
  ratio is 1.7 %. It scales with the raster: at 4K, full thickness, about
  0.3 px for glass and 0.8 px for polycarbonate. A film has no fringe: its
  images coincide. A real 12 mm plate under a 1.8 m ghost is a sixth of the
  full thickness.
- **Coatings** are one layer on the side the declared normal points to — the
  screen's side, the audience's — interfering (Airy), because a coat is thin
  next to the light's coherence length. The sheet under it stays incoherent.
  - **Aluminium**, 0 to 10 nm, from Rakić's bulk fit. 5 nm reflects about
    0.47 from the air, 0.39 from inside, and absorbs 0.14–0.20. A real
    evaporated film a few nm thick, with its oxide skin, differs. Treat the
    thickness as the control it is, not a recipe.
  - **Titanium dioxide**, 0 to 2 quarter waves at 549 nm (0.5 is one, 56.3 nm),
    from Siefke's ALD film. Clear, so it reflects the same from either side.
  - Musion-style foils are coated, and the coat is what makes the ghost bright
    enough: a bare PET film reflects 13 % at 45°.
- **The screen's falloff** is the generalised Lambertian: L ∝ cos^p off its
  normal, with p chosen so L halves at half the Viewing Angle. 180° is
  Lambertian (p = 0), the default. An LED tile is typically 120°–160°. A
  real panel's curve is not a power of cos; this is the one-number model.
- **Screen above** hangs the pane from the screen, or stands the pyramid apex
  up under it. Seen from the audience the picture is a mirror image of the
  Below case: the overhead screen's picture is laid out mirrored, top away
  from the audience, and the feed's arms point top inward. `--geometry`,
  `--pyramid` and `--feed` predict all of it in real space. The keystone
  inverts: at 40° the ghost is narrower at the top (0.9577), where Below it
  is wider (1.0442).
- **Ripple is a membrane**, rather than noise. Each face's bounding rectangle,
  fixed at its edges, rings in six modes: (1,1), (2,1), (1,2), (2,2), (3,1) and
  (1,3).
  - Amplitudes fall as 1/(m² + n²), with a hashed sign.
  - They are scaled so the sum of every mode's steepest slope is tan(Ripple).
  - Frequencies are in proportion to √((m/W)² + (n/L)²).
  - The pyramid's faces are trapezoids; the rectangle is an approximation there.
- **Spill** is a constant: the light a reflected ray finds when it misses the
  screen (the pit, the room).
- **The camera** is a 30° pinhole (about a 45 mm lens on full frame) orbiting
  the ghost's centre. The rig size is the ghost's height for the pane, and
  0.6 of the top's width for the pyramid.
- **The feed's arms are reflections of the clip**, not the common four rotated
  copies.
  - A face's mirror keeps left–right and turns the arm's outward direction into
    up.
  - So a rotated copy reads **mirrored** in a pyramid, and an arm drawn as a
    reflection reads the right way round.
  - The harness derives this independently (`feedPoint` and the face mirror),
    and the rotated layout is the negative control. Text in a rotated-copies
    feed should read backwards in a real pyramid. That is worth checking against
    one (Open questions).
- **Not modelled**, stated in the README, with why:
  - **Haze, scattering and dust.** Haze is light the sheet scatters forward
    and back into a wide cone. A fraction h of the light meeting the sheet
    (typically under 0.5 % for float glass, 0.5–3 % for PET film) becomes a veil, which is a
    blur of the screen and the stage over a large part of the frame. A
    per-pixel ray tracer cannot see its neighbours. It would need a blurred
    copy of each input: a mip chain or a separable blur in passes of its own.
    That is a second render target and a pipeline the plugin does not have.
    A host's own texture cannot be mipmapped in place, and a uniform veil from
    the mean picture would still need that mean. A follow-up, if wanted.
  - **Birefringent PET.** Drawn polyester is biaxial: about 1.64 to 1.67 in
    the plane, and its axes turn across a roll. A 12 µm film is then a
    waveplate of half a wave or more, varying with angle and position. That
    changes the polarisation of the back surface's light, and shows as
    coloured fringes only through a polariser. Modelling it needs the film's
    retardance and axis at every point, which nobody has for their foil. The
    in-plane index is used.
  - **A stage with depth**: Dest is a picture, not a 3D set.
- **CI runs only what needs no GL.** The macOS runner cannot make an
  accelerated context, so `ci.yml` runs `pgtest --list`, `--names` and glslc,
  and builds Windows. `verify.sh` is the release check, run locally.
  `tools/wincheck.ps1` (throw's, with a mixer kind and the input caps) loads
  each shipped DLL in the release workflow.
- **The Feed's `SetTimeSupported`** is left at the SDK default (true). It has no
  clock and ignores the time.

## What is genuinely verified, and what is assumed

**Verified by measurement**, on an Apple M4 Max, macOS 26.4.1, 2026-11-02,
at both rasters, on GPU and software, every check with its negative control.
These are the README's Status table, from `pgtest`, `tools/mutate.sh`,
`tools/sweep.py` and `tools/verify.sh`:

- the bundles' host metadata through `oxbow probe`;
- universality through `lipo`;
- ad-hoc signing;
- the Feed rendering in oxbow's selftest.

**Added for v0.1.1** (same machine, December 2026): `tools/verify.sh` green on a
fresh universal build, 19 suites on the GPU and 18 again on the software
renderer, the oxbow steps, the "repeat draws" step and the "Arena presets"
step included.

- **Alpha.** A keyed card is the card over black, worst 0, through the Feed and
  both of the mixer's inputs; the output is valid premultiplied colour, alpha
  to 3e-8 (v0.1.0: out by up to 1.0).
- **Resolume's clock.** The unit settles on frame 4; every frame steps 1/60 s
  within 1.84e-11 s (v0.1.0: 88,100 s at the hand-over); repeats 0 bytes
  (v0.1.0: 58,300).
- **Repeat draws** (verify.sh): 30 frames of a fast foil through `--pipe` at
  Resolume's clock, drawn once and three times, the same bytes, and the frames
  a seconds clock films (worst 0); `--ripple --host-clock ms --repeat 3` passes.
- **GL state.** 0 items changed on either host, 0 bytes between the pictures
  (v0.1.0: 7 and 5 items; 920,852 bytes).
- **Constructors.** 17 µs and 2 µs, no folder until InitGL (v0.1.0: 451 µs and
  a folder).
- **Mutation.** 25 of 25.
- **Arena presets.** The compiled-in XML is what `presets/arena.json` says.
- **In Arena 7.29 on macOS**, through its REST API: SW Pepper Feed loaded, all
  five presets listed and each recalled exactly (`arena_presets.py check`), and
  each drawn there as a still on a test picture (`arena_presets.py shots`).
  None was checked moving. **The mixer was not driven in Arena this round.**

**Assumed, not measured here:**

- **The mixer in Resolume on macOS, and any picture of it in Resolume.** On
  Windows, Arena 7.27.1 loads both plugins (v0.1.0), offers SW Pepper as a
  Blend Mode, hides Linear Light and drives Opacity from the fader ("What
  Pepper showed in Arena"). On macOS only the Feed has met Arena (v0.1.1,
  REST). No frame of SW Pepper's output in Arena was captured. v0.1.1 on
  Windows: Arena 7.27.1 on win-lab (Mesa llvmpipe) loaded it with every control as declared and listed and recalled all 5 presets exactly; the gate passed 9 checks and failed none.
- **The v0.1.1 fixes in Resolume.** The repeat guard, the hand-over,
  `HostGLState`, the alpha and the quiet constructors are proven by the
  harness against what Arena is known to do, not watched in Arena. **What
  Arena expects of a mixer's output alpha is assumed** (the fleet's
  convention); its Dest arriving premultiplied was measured on carousel.
- **The optics, as stated.** The harness proves that the plugin computes the
  model correctly, not that the model is the world:
  - the indices;
  - an isotropic sheet;
  - a coat as one uniform layer with bulk or ALD-film indices;
  - Fresnel for a smooth surface;
  - the membrane modes;
  - a screen's falloff as a power of cos.
- That an LCD's output is polarised along one of four directions in its
  picture: horizontal, vertical, 45° or 135°. Those cover the common panels;
  another angle cannot be expressed.
- That the generated cards stand for real footage. The figures are the
  harness's cards, not Resolume's demo media.

## What Pepper showed in Arena

A CI build of v0.1.0's source (release.yml dispatched on main at 40d3a05, run
41527099652) in **Resolume Arena 7.27.1** (build 15990) on win-lab — Windows
x64, Mesa llvmpipe 26.2.0, no GPU — on 2026-11-02.

- **Both load from Extra Effects.** Arena's log registers `'SW Pepper' uid: PG01
  category: 2` and `'SW Pepper Feed' uid: PG02 category: 1`, then `Created
  Pepper mixer` and `Created Pepper Feed effect`. The diag log shows `host=Resolume
  Arena version=7.27.1 15990`, `GL vendor=Mesa renderer=llvmpipe ... 4.5 (Core
  Profile)` and `initialised`, so both shaders compiled on Mesa. No error line
  from either plugin in either log.
- **SW Pepper Feed passed the fleet's Arena gate twice, 9 of 9**
  (plugin-bench `arena/expect/pepper.json`): its 9 controls as declared (Arena's
  Opacity, Sides, Centre, Mount, the About block), the names complete, a picture
  that is not its input (57,598 pixels of the still 79.7 levels away at the
  defaults), and all 4 controls moving it.
- **SW Pepper can't be gated** (the gate mounts effects and sources only), so it
  was probed by hand over REST, relay's recipe: the carrier still on layer 2 and
  on layer 3, both connected, SW Pepper as layer 3's Blend Mode. The answers:
  1. **Offered as a Blend Mode and as a transition**, by name, among 61.
  2. **Linear Light (index 0) is hidden. Five mixers for five.** The mixer's
     REST panel carries 30 of the 31 declared parameters (Tint as its three
     channels), and the missing one is Linear Light, parked there on purpose.
  3. **Opacity is the layer's fader, from inside the plugin.** Layer opacity
     0.2, 0.85, 0.5 and 1.0 read back as the mixer's Opacity, and the diag log
     recorded `Opacity 0.200000 at frame 8`, `0.850000 at frame 17`, `0.500000
     at frame 27`, `1.000000 at frame 37` (instance #2). A REST write of 0.15 to
     the mixer's own Opacity reached the plugin for exactly one frame (`0.150000
     at frame 47`, then `1.000000 at frame 48`) and read back 1.0, the fader's.
  4. **Its own controls take writes.** Rig, Sheet, Polarisation and Sheet Angle,
     written over REST, read back as written.
  5. **A layer transition ramps Opacity.** With SW Pepper as layer 3's
     transition blend mode and duration 2 s, connecting another clip made a
     separate instance (#3, its own `Created Pepper mixer` line) whose Opacity
     went 0.042, then (a second connect restarting it) 0.003, 0.252, 0.512,
     0.769, at llvmpipe's 2 fps or so. Arena never sent 1.0. So a transition
     through SW Pepper brings the new clip in as a ghost over the old one,
     brightening, and then cuts to the plain new clip: the old clip, the
     "stage", vanishes at the end in one frame. Inferred from the numbers, not
     seen.
- Both inputs arrive padded, `Dest 1280x720 of 1280x768, Src 1280x720 of
  1280x768, out 1280x720`, as genlock measured; each is fetched through its own
  MaxUV (`--mixer`).
- **Not established:** no frame of SW Pepper's output in Arena was captured
  (the composition snapshot, `/composition/monitors/1/snapshot.jpg`, does show a
  mixer's picture: proven on penumbra; not yet done here), so a correct ghost in
  Resolume is not claimed; the harness's pictures are. Only SW Pepper Feed has run
  in Resolume on a GPU (Arena 7.29 on the Mac, through REST).

**macOS, v0.1.1, Resolume Arena 7.29** (December 2026): SW Pepper Feed only,
through the preset kit over REST. It loaded; `arena_presets.py check` listed
all five presets under SW Pepper Feed and recalled each exactly ("all presets
listed and applied exactly"); `arena_presets.py shots` drew each as a still on
a test picture into a contact sheet. `arena_presets.py harvest` read the
control list into `presets/arena-schema.json` (Arena's Opacity, Sides, Centre,
Mount). Nothing was watched moving, and **SW Pepper, the mixer, was not driven**
in this round. v0.1.1 on Windows: Arena 7.27.1 on win-lab (Mesa llvmpipe) loaded it with every control as declared and listed and recalled all 5 presets exactly; the gate passed 9 checks and failed none.

## The browser demo (2026-11-02)

`demo/` is <https://pepper-demo.stoatworks-labs.com> (SW Pepper) and `/feed/` (SW Pepper
Feed), one `plugin.js` picked by `<body data-plugin>`, built to the fleet's `resolume-demo`
kit rules (`~/Projects/resolume/specs/DEMO-BRIEF.md`), from throw's. What a reader of it must
know:

- **The shaders are the plugin's**: kVersion, kVertex, kCommon, kFeedFragment and
  kPepperFragment (its three raw strings joined), spliced by `demo/tools/check_shaders.py
  --write` into `demo/shaders.js` and compared character for character, with the JOIN on
  both sides (AssembleVertex, AssembleFragment, both InitGLs, plugin.js's copy), and every
  uniform any piece declares named in plugin.js. `tools/verify.sh` runs the check.
- **One expression is respelled, and only one.** WebGL refuses `?:` on a struct (ANGLE:
  "ternary operator is not allowed for structures in ESSL 1.0 and webgl"); desktop GL and
  plain ES 3.00 allow it, and trace() hands a thick sheet's back images
  `k < 3 ? W : cOver( W, echo )`. `forWebGL()` in plugin.js adds `demoPickCoef( c, a, b )`
  before trace() and calls it there instead: the same operand is picked, the other (cOver
  is pure) is computed and discarded. The page refuses to run unless each text occurs once,
  and check_shaders.py fails if either stops matching Shaders.cpp. The page's disclosure
  and banner say so. Without it SW Pepper does not compile in any browser; the Feed needs
  nothing.
- **The CPU half is a port**, in double where the C++ is double and `Math.fround` where it
  is float, parameters in a Float32Array: Controls.cpp, Rig.cpp (PCG hash in uint32) and
  Coating.cpp (the Airy sum with libc++'s complex `sqrt`/`exp` formulas) between the PORT
  markers in `demo/plugin.js`, and the CPU half of Pepper.cpp and Feed.cpp (constructors,
  SetFloatParameter, every uniform ProcessOpenGL sets, the coat table on unit 2) between the
  FRAME markers. Change those and change the port too. Before the page existed, the port was
  run in node against the C++ (a throwaway harness linking Controls/Rig/Coating): every rig
  and default value float-identical over 13 cases, 149,085 numbers; the coat table within
  2.2e-16. That harness is not in the repo. Not ported: the clock's unit vote (Timing.cpp;
  the page hands over its own seconds), the log, the About block, the Fault uniform (0).
- **Two inputs from a kit made for one.** The kit's Clip picker is the Screen (Src), so
  "Use my own…" makes the visitor's picture the ghost; a second copy of the kit's clip
  generator renders the Stage (Dest), picked by a dropdown the kit calls a variant. Every
  stage clip is opaque. Opacity is a slider, and the disclosure says Arena binds it to the
  layer fader. Linear Light (parameter 0, hidden in Arena) is shown.
- **The page's own `differences` list says all of this on the page.** Keep it true.
- **v0.1.1:** the alpha change is in the shaders, so `demo/shaders.js` was
  regenerated and the page's two alpha lines rewritten (the kit's clips are
  premultiplied and are now taken as they come, as in the plugin). The repeat
  guard and the hand-over are in `Timing.cpp`, which the page never ported (it
  hands over its own seconds and draws each frame once, so neither can arise);
  `HostGLState`, the log and the Arena presets are Resolume's side, not the
  page's. The crosscheck figures below are v0.1.0's and were not re-run.

How it was verified, and how to again (it needs this Mac's GPU and Chrome, so verify.sh does
not run it):

- `demo/tools/crosscheck/crosscheck.py [--size 1280x720]` (after verify.sh, or
  `cmake --build build-universal --target pgtest`). SW Pepper: a stage and a screen the
  script draws, fed to `pgtest --pipe` (Dest on stdin, Src from `--pipe-src`) and to the
  page through `window.pepperDemo.renderCase` (a fresh instance) in headless Chrome; a case
  with a time is the second frame at 1 / time fps. SW Pepper Feed: `pgtest --plugin feed
  --out` on the harness's quads-b or bars card, which the script rebuilds bit for bit.
  First, both tables of controls against `pgtest --list`. 27 cases: the defaults at t 0 and
  1.25, the screen above, a steep near pane, float glass at Thickness 1 and 0.6 (the
  respelled line), aluminium and a titania coat on thick acrylic, Vertical and 45° sources, both
  pyramids, the pyramid apex up under a 135° source, the view moved, gamma-space with every
  gain, a tinted polycarbonate, a strong ripple at 0.7 s, Opacity 0.5, a partly transparent
  screen, a 4:3 screen and a portrait one into the pyramid; the feed at its defaults, three
  sides, above, Centre 0 and 1, and bars at 4:3. A case passes when no pixel is more than one
  level of 255 apart and 99% are identical. 2 November 2026, M4 Max, Chrome 156 through
  ANGLE on Metal: all 26 + 3 controls agree, every uniform set; every case within one level
  everywhere at 640 × 360 and 1280 × 720, **99.997% to 100% identical** (the feed 100%).
  Negative controls, each caught: Sheet Angle one slider step (0.001) off is 93.5%
  identical and 13 levels out, Distance one step 78% and 88 levels, Source Level one step
  77%, Coat Thickness one step 86%, Thickness one step 3 levels out, the clock one 60 Hz
  frame late 71% and 150 levels, the feed's Centre one step 116 levels out at an arm's edge.
  Other GPUs and browsers are not compared.

## Arena-native presets (v0.1.1)

Five presets for **SW Pepper Feed** in Resolume's own preset menu, written by
the fleet kit (`~/Projects/infrastructure/stoatworks-backend/resolume-presets/`).
Each is a pyramid rig and sets Sides, Centre and Mount; Centre is in host units,
0..1 mapped to 0.1–0.6 of the short side (`kCentreMin`, `kCentreMax`), so 0.4 is
the default 0.3:

| Preset | Sides | Centre (host → short side) | Mount |
| --- | --- | --- | --- |
| Three-Sided | Three | 0.4 → 0.3 | Screen Below |
| Apex Up | Four | 0.4 → 0.3 | Screen Above |
| Three-Sided Apex Up | Three | 0.4 → 0.3 | Screen Above |
| Small Top | Four | 0.1 → 0.15 | Screen Below |
| Wide Top | Four | 0.8 → 0.5 | Screen Below |

Ledger keyed `PG02`. **The mixer has none: the kit does not do mixers.**

- **There is no Preset control, so every preset is Arena-only and
  `presets/arena.json` is written by hand.** Edit it, then run
  `python3 ~/Projects/infrastructure/stoatworks-backend/resolume-presets/arena_presets.py build <worktree>`,
  which writes `presets/arena/**.xml`. `cmake/ArenaPresets.cmake`
  (`arena_presets_embed(pepper_core … PG02)`) compiles that in, so commit both:
  the build needs nothing but CMake. verify.sh's "Arena presets" step runs the
  kit's `build . --check` and fails if the XML is stale; it is skipped loudly
  when the kit is missing (`ARENA_PRESETS_KIT` overrides the path).
- **Choices are written by option NAME** ("Three", "Screen Above"), looked up in
  `presets/arena-schema.json`'s stored values, never by position.
- **`keep` (no preset touches it):** Opacity, which for an effect is Arena's
  own. The About block is text and buttons: never carried.
- **Against a running Arena:** `arena_presets.py harvest <worktree>` re-reads the
  control list into `presets/arena-schema.json` (redo it when a control
  changes); `check` and `shots` need Arena restarted on the new build, because
  it reads the preset folder once, at startup.
- **The install:** the Feed's constructor calls `installBundled` once per
  process, only inside Arena or Avenue (the mixer's constructor does not). It
  replaces only a preset it wrote and the user hasn't edited, and never deletes
  one, so a renamed or dropped preset stays on users' disks: keep the names
  stable. `STOATWORKS_ARENA_PRESETS=off` stops it. `source/ArenaPresets.{h,cpp}`
  and `cmake/ArenaPresets.cmake` are vendored by the kit's `sync.sh`: fix the
  master, never here.
- Names are file names: Arena drops commas from a listed name, and the kit's
  `build` refuses one.
- In Arena 7.29 on macOS all five were listed, recalled exactly and drawn as
  stills, never watched moving.

---

## Open questions

- **Does a rotated-copies feed read mirrored in a real pyramid?** The geometry
  says yes, and SW Pepper Feed draws reflections for that reason. A phone and a
  pyramid with some text in the clip would settle it in a minute.
- **What is in a real foil?** Coating now offers aluminium and titanium
  dioxide, from published indices. Does a real Musion-style foil reflect what
  either gives at some thickness? A measured reflectance at 45° would pin it.
- **Haze**: worth the second pass it would take (Not modelled, above)?
- **What does Arena expect of a mixer's output alpha?** v0.1.1 writes
  premultiplied, as wipe and lenticular do. A ghost over a transparent layer,
  with a layer above it, watched in Arena would settle it.
- **A transition's last frame.** Arena never handed a transition's SW Pepper
  1.0 (0.769 was its last, "What Pepper showed in Arena"), and then the layer
  shows the new clip without the mixer: the stage vanishes in one frame. Fine
  for a blend mode, which is what Pepper is for; worth a line in the guide, or
  an end stop, if anyone uses it as a transition.

## Notes

- Bundle ids `com.stoatworks.ffgl.pepper` and `com.stoatworks.ffgl.pepperfeed`.
  Plugin ids `PG01` and `PG02`. Display names `SW Pepper` and `SW Pepper Feed`.
- **Generated.** `source/StoatworksAbout.h` and `ATTRIBUTIONS.md` are written
  by the backend's `sync-about.py` and `sync-attributions.py` (Pepper is in
  their lists since the release). Never hand-edit them: change the website's
  projects.json or the backend's `attributions/derived.json` and re-sync.
