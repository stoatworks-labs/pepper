# pepper

Pepper's ghost for Resolume Arena/Avenue: a clear sheet at an angle reflecting
a hidden screen over the stage behind it, traced per pixel in linear light. It
ships as two FFGL plugins from one core, written in C++/GLSL, built with CMake
as MODULEs into two universal `.bundle`s (macOS). MIT. **Released v0.1.0
(2026-11-02), public at github.com/stoatworks-labs/pepper; v0.1.1 next** (the
Arena presets and the host fixes). v0.1.0 was loaded in Resolume Arena 7.27.1
on Windows (AGENTS.md, "What Pepper showed in Arena"); on macOS only SW Pepper
Feed has met Arena (v0.1.1 in 7.29, through REST: presets listed, recalled and
drawn as stills). The mixer has not been driven in Arena on macOS. v0.1.1 on
Windows: Arena 7.27.1 on win-lab (Mesa llvmpipe) loaded it with every control as declared and listed and recalled all 5 presets exactly; the gate passed 9 checks and failed none.

| | id | display name | bundle | type |
| --- | --- | --- | --- | --- |
| the pane, the foil and the pyramid, seen | `PG01` | `SW Pepper` | `Pepper.bundle`, `com.stoatworks.ffgl.pepper` | **mixer** |
| the cross layout a real pyramid is fed | `PG02` | `SW Pepper Feed` | `PepperFeed.bundle`, `com.stoatworks.ffgl.pepperfeed` | effect |

Read `AGENTS.md` before changing the optics, the harness's model or any
tolerance. Read `~/Projects/resolume/genlock/AGENTS.md`,
`~/Projects/resolume/relay/AGENTS.md` ("What Relay showed in Arena") and
lenticular's before touching `ProcessOpenGL`. The spec is
`~/Projects/resolume/specs/SPEC-pepper.md`.

## Commands (CMake)
- Configure: `cmake -B build -DCMAKE_BUILD_TYPE=Release`
- Fast dev build: add `-DCMAKE_OSX_ARCHITECTURES=arm64`
- Build: `cmake --build build -j8`
- Install into Arena: `cmake --install build`, which installs both bundles to
  `~/Documents/Resolume Arena/Extra Effects`. Mixers load from there too. Never
  run this from a shared session.
- Render a frame offline: `./build/pgtest --out /tmp/f.png --size 1280x720`
  - `--plugin feed` renders the feed.
  - `--time 1.25` is the foil mid-ripple.
- Choose the two inputs: `--input-a stage --input-b figure`.
  - a is **Dest**, the stage behind the glass.
  - b is **Src**, the hidden screen (and the feed's input).
  - The other cards are `video`, `graphic`, `quads-a`, `quads-b`, `bars`,
    `dots`, `black`, `white` and `flat`.
- Set anything by name, in host units (0..1) or by an option's element name:
  `--set "Rig=Pyramid" --set "Sheet=Float Glass" --set "Thickness=1"`.
  Unparsable values are refused.
- List parameters: `./build/pgtest --list` (`--plugin feed` for the feed's).
- Film through it:

  ```
  … | ./build/pgtest --pipe --size WxH [--pipe-src FILE_OR_FIFO] [--src-size WxH] [--fps N] [--script cues.txt] | …
  ```

  - stdin is Dest; `--pipe-src` is Src (without it, `--input-b` is held).
  - The clock runs at index / fps.
  - Cues are `frame Name value`. Standard parameters ramp; booleans and
    options step.
  - Frames are premultiplied RGBA, in and out, as Resolume's are.
  - SIGPIPE is ignored: a closed stdout is exit 1.
- Drive any check as Resolume does: `--repeat N` draws every frame N times at
  one host time; `--host-clock ms` sends the mixer milliseconds from
  88,113,550 with the unit left to the vote (its wall clock paced with the
  frames). Default `--host-clock s`. Neither changes what a check asserts.
- Remake the README's figures: `python3 tools/figures.py` (into `docs/`).

## Verify
- Everything: `tools/verify.sh`. It does a fresh universal build and runs every
  check below on the GPU **and** the software renderer, then the sweep, the
  pipe, the repeat draws, `nm`, `lipo`, the plists, ad-hoc signing, oxbow,
  the source greps and the Arena presets.
  - It takes about an hour, most of it the software renderer (19 suites on
    the GPU, 18 again on software).
  - `OXBOW=` points at an oxbow binary when
    `~/Projects/resolume/oxbow/build/oxbow` isn't built. Build one out of
    source, into a scratch dir.
- Names, ids, index 0 is Linear Light, the source's light is Opacity:
  `./build/pgtest --names`
- Two inputs, two sizes, two MaxUVs, the guards, no texture unit left bound:
  `--mixer`
- The ghost only adds light; the stage alone is T × Stage Level × its decoded
  light: `--additive`
- R + T = 1 per pixel, every sheet; a tint loses exactly its absorption:
  `--energy`
- Brewster's null where atan n puts it, each channel at its own index;
  R_p = R_s² at 45°; a source polarised at 45° and 135°: `--fresnel`
- A thick pane's images, weights and positions (Snell), and the colour fringe
  dispersion would add: `--double`
- A coat's interference against an independent thin-film model, from either
  side: `--coating`
- The screen's angular falloff: `--falloff`
- A polarised source through every face of the pyramid, against a 3D trace:
  `--polarised`
- Dots where the mirror puts them, and the keystone, screen below and above:
  `--geometry`
- The foil rings at its frame's mode frequencies, and the stage does not move:
  `--ripple`
- Opacity 0 is the black-Src picture to the bit; the ghost is linear in it:
  `--opacity`
- Each pyramid face shows the clip the right way round, apex down and apex
  up; from above, the feed: `--pyramid`
- The feed's arms are mirror images, where stated; the mixer agrees, below and
  above: `--feed`
- One character of the shipped GLSL fails `--double`: `--mutation`
- A keyed input is that input over black, in the Feed and both of the mixer's
  inputs; the mixer's output is premultiplied, alpha max(Dest's, the
  brightest channel): `--alpha`
- Resolume's clock (ms from 88,113,550, 60 fps): the unit settles, every frame
  steps 1/60 s, the hand-over's too; drawn three times, every repeat is the
  first draw to the byte: `--handover` (320x180 only)
- The host's GL state as found after InitGL, four draws and DeInitGL, on a
  default and a dirty host, and the same picture on both: `--glstate`
- The first constructors under 1 ms and no log folder until InitGL (through
  a path with a quote): `--construct`. Must be the process's first
  construction: run it alone
- verify.sh's "repeat draws" step: a fast foil filmed through `--pipe` with
  `--host-clock ms`, once and `--repeat 3`, the same bytes and within a level
  of the seconds clock; and `--ripple --host-clock ms --repeat 3`
- 25 one-character mutants of the GLSL and the C++, each caught:
  `tools/mutate.sh`
- The Arena presets are current: verify.sh's "Arena presets" step runs the
  kit's `arena_presets.py build . --check` (kit path overridable with
  `ARENA_PRESETS_KIT`; skipped loudly without the backend checkout)
- No dead control in either plugin: `python3 tools/sweep.py`
- The shaders through glslc: `tools/glslc.sh`
- ms/frame: `./build/pgtest --bench`. Never loop it at 4K on this shared
  machine.
- `PGTEST_RENDERER=software ./build/pgtest --ripple` runs any check on Apple's
  software renderer.
- The harness writes the plugin's log. Point `PEPPER_LOG_DIR` elsewhere before
  running it around an Arena session (verify.sh does).

Every numeric check runs at 640x360 and 320x180 (`--handover` at 320x180)
and every check but `--construct` carries its own negative control
(`SetFaultForTest`; bits in `Shaders.h`,
20-22 new in v0.1.1: `kFaultRepeatAdvance`, `kFaultCrossClock`,
`kFaultStraightAlpha`; `kFaultLeaveBound` also switches off `HostGLState`).

## Arena presets
- SW Pepper Feed (`presets/arena/Video Effects/SW Pepper Feed/`) has five, all
  Arena-only (there is no Preset control): Three-Sided, Apex Up, Three-Sided
  Apex Up, Small Top, Wide Top. Each sets Sides, Centre (host 0..1 = 0.1-0.6
  of the short side) and Mount. Ledger `PG02`
  (`arena_presets_embed(pepper_core … PG02)`). **The mixer has none**: the kit
  does not do mixers.
- **`presets/arena.json` is hand-written.** Edit it, then
  `python3 ~/Projects/infrastructure/stoatworks-backend/resolume-presets/arena_presets.py build <worktree>`
  for `presets/arena/**.xml`, compiled in by `cmake/ArenaPresets.cmake`. Commit
  both: the build only embeds the XML. Choices are by option NAME, looked up in
  `presets/arena-schema.json`.
- `keep`: Opacity (Arena's own). The About block is never carried.
- `presets/arena-schema.json` is `arena_presets.py harvest <worktree>` against a
  running Arena; redo it when a control changes. `check` and `shots` need Arena
  restarted on the new build.
- `source/ArenaPresets.{h,cpp}` and `cmake/ArenaPresets.cmake` are vendored by
  the kit's `sync.sh`; edit the master. The Feed's constructor calls
  `installBundled`, which writes only inside Arena/Avenue, once per process,
  and never deletes: keep preset names stable once shipped.

## Notes
- **SW Pepper is an `FF_MIXER`; SW Pepper Feed is an `FF_EFFECT`.** The type is
  the eighth argument of `CFFGLPluginInfo`, in `source/MixerEntry.cpp` and
  `source/FeedEntry.cpp`.
  - Each entry file is compiled into **its own bundle only**. `pepper_core` is
    an OBJECT library without them (vectrix's pattern). A registration in the
    core puts both plugins in both bundles.
  - `SetMinInputs`/`SetMaxInputs` are a separate declaration from the type.
- **`inputTextures[0]` is Dest (the stage), `[1]` is Src (the hidden screen).**
  - Each input has its own `MaxUV` and half-texel inset, applied once, in its
    own fetch.
  - The vertex shader passes UV through unscaled — never fold MaxUV into it.
  - The scoped bindings are declared interleaved.
- **Every position comes from `floor( uv * OutSize )`**, never from the
  interpolated `uv`.
- **Opacity is the source's light, and the name is load-bearing**: Arena binds
  a mixer parameter named Opacity to the layer fader.
  - Prune (the smallest ray worth tracing) comes from Source Level, **not**
    Source Level × Opacity. Otherwise Opacity 0 would not be the black-Src
    picture bit for bit.
- **Parameter 0 is sacrificial**: Arena hides a mixer's first parameter. It is
  `Linear Light`, on.
- **Dest is sampled once, at the pixel's centre.** A thin sheet does not deviate
  what is seen through it, so the view moves the glass, never the stage.
- **No time reaches the GPU.** Ripple phases are reduced in double on the CPU
  (`rig::Build`). The clock is relay's `Timing.h`: Arena's `SetTime` is in ms,
  and the unit is settled by voting.
- **Repeat draws:** Resolume draws every instant 2+ times at one SetTime. In
  `Clock::Tick`, before the vote, a step under `kRepeatSeconds` (0.0005; raw
  units until the unit is known) moves nothing, not the clock and not the
  vote's readings, for up to `kMaxRepeats` (8) in a row; more is a stopped
  clock.
- **The hand-over keeps the step:** on the frame the unit settles, the epoch
  moves by the difference of the two clocks' starting points, so that frame
  steps by the wall's own step, never across the two (~88,000 s on Resolume's
  clock). The harness's declared seconds never meet the vote: anything about
  it needs `--host-clock ms`.
- **Alpha is premultiplied in and out.** Dest, Src and the Feed's input are the
  picture over black as they come (never times alpha again); the mixer writes
  (shown, A), A = max(Dest's alpha, max(shown)). Dest premultiplied was
  measured on carousel; the output convention is the fleet's (wipe,
  lenticular), not measured in Arena.
- **`HostGLState` (`GLState.h`)** wraps InitGL, ProcessOpenGL and DeInitGL in
  both plugins: the host's state saved on entry and restored on every return,
  blend/depth/scissor/cull off, no unpack buffer and the default unpack layout
  for the draw. Declare it before any `Scoped*`.
- **Never call `diag::init` from a constructor.** InitGL calls it, and any line
  logged first opens the log the same way (mkdir(2), never a shell). The
  constructors do not touch the log; the Feed's does touch the disk inside
  Resolume, through the preset installer, whose logger calls `diag::init`
  itself.
- **Apple's software renderer is not bit-identical from one plugin instance to
  another** (`--opacity` at 640x360: 239-1,425 floats differ by up to 1.79e-7,
  on v0.1.0 too). `--opacity`'s float half allows `kSoftwareFloatNoise` on
  software only; `--handover` allows one level between its two instances.
- **macOS make compares timestamps to the second.** When swapping files in to
  test old code, delete the `.o`, or the old run is the new code.
- **A coat is a table on texture unit 2**, built in double by `Coating.cpp`.
  It is bound by hand around the draw and unbound after, because the scoped
  bindings only clear units 0 and 1. `--mixer` asserts every unit is clean.
- **Screen above is the Below rig seen in a mirror** (`rig::Build` reflects the
  camera). The harness predicts it in real space instead, never through the
  reflection.
- **Prune is `kPruneLight` (`Controls.h`) over the brightest light**, and the
  harness prunes each image the same way. A pixel within 1e-4 of the prune is
  not predicted.
- **Predictions are made from what the harness ASKED** (`asked()`, through
  `Controls.h`), never from `SetupForTest()`. The harness's optical model in
  `Harness.h` is its own, written from the spec, not from `Rig.cpp`.
- `SetParamInfo` clamps a STANDARD default into 0..1, so every ranged
  parameter is 0..1 and the mappings live in `Controls.cpp`.
  - An option's element value is its index; use `OptionIndex`.
- Override `SetTextParameter` to return `FF_SUCCESS` for the About block, or no
  host can instantiate the plugin.
- macOS build must be universal. Verify with `lipo`, never the build log.
- `kPepperFragment` is three adjacent raw strings, because MSVC caps one literal
  near 16 KB. `tools/glslc.sh` joins them as the compiler does.
- GLSL reserved words to avoid: `patch sample input output filter common active
  half layout flat packed smooth round`, `noise1`–`noise4`, and the rest of GLSL
  4.10's list. `verify.sh` greps declarations. MSVC: no `M_PI` (use `kPi`), and
  never `near`/`far`.
- `source/StoatworksAbout.h` and `ATTRIBUTIONS.md` are GENERATED by the
  backend's `sync-about.py` and `sync-attributions.py`: never hand-edit them.
  The About block's size is in `release.yml`'s `-Params` (31 and 8).
- The user guide is `docs/USER-GUIDE.md`, the only copy anyone edits;
  `docs/USER-GUIDE.pdf` and the site page are built from it by the website's
  `scripts/build_guides.py pepper`.

## Not done yet
- **In Resolume on macOS, only SW Pepper Feed, only through REST**: v0.1.1 loaded
  in Arena 7.29, all five presets listed and recalled exactly
  (`arena_presets.py check`) and drawn as stills (`shots`), never checked
  moving. **The mixer has not been driven in Arena on macOS.** On Windows
  (v0.1.0, Arena 7.27.1, llvmpipe) the Feed passed the Arena gate and the mixer
  was probed by REST and its log; no frame of the mixer's picture there has
  been captured. v0.1.1 on Windows: Arena 7.27.1 on win-lab (Mesa llvmpipe) loaded it with every control as declared and listed and recalled all 5 presets exactly; the gate passed 9 checks and failed none.
- What Arena expects of a mixer's output alpha is assumed (premultiplied, the
  fleet's convention), not measured.
- CI (`.github/workflows/ci.yml`) builds macOS and Windows on every push and
  runs the GL-free checks (`--list`, `--names`, glslc). The pixel checks need
  a GPU and run only in `verify.sh`. `release.yml` builds the four release
  assets; a dispatch builds without publishing.
- Not modelled (AGENTS.md says why):
  - haze, scattering and dust: it needs a blurred copy of each input, a pass
    the plugin does not have;
  - birefringent PET;
  - per-channel ray bending: a thick sheet's red and blue back images land
    together. The fringe this leaves out is printed by `--double`.

## Browser demo
- `demo/` is <https://pepper-demo.stoatworks-labs.com> (SW Pepper) and `/feed/`
  (SW Pepper Feed); `.github/workflows/deploy.yml` deploys it on a push to main
  (a route, not a custom domain: `wrangler.toml`).
- After a shader edit: `python3 demo/tools/check_shaders.py --write` (verify.sh
  fails on drift). It also fails if the `?:` on a struct in trace() that
  plugin.js's `forWebGL()` respells for WebGL changes.
- After a change to Controls, Rig, Coating or ProcessOpenGL: change the port in
  `demo/plugin.js` (between the PORT and FRAME markers) too.
- Locally: `python3 -m http.server -d demo`, or `npx wrangler dev` for the real
  `_headers`.
- Against the plugin: `python3 demo/tools/crosscheck/crosscheck.py` (needs
  `build-universal/pgtest`, Chrome and a GPU). AGENTS.md has the gaps and the
  last figures.

## Diagnostics

`source/Diag.{h,cpp}` is a log file only, with no crash handler (this runs
inside Resolume). It records:

- the host;
- the GL renderer;
- the first frame's input sizes;
- each guard, once;
- the first 400 changes of Opacity, which show what drove it.

The folder and file are made by InitGL (or the first line logged), never by a
constructor.

    ~/Library/Logs/pepper/pepper.YYYY-MM-DD.log
