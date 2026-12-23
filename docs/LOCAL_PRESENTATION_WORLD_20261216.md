# Local presentation in Halo 2 multiplayer

16 December 2026 · Native TU1.5 simulation · MCC map data · Vulkan

This report covers the first private-world build. The [subsequent preparation pipeline and Zanzibar measurements](LOCAL_PREPARATION_PIPELINE_20261216.md) cover concurrent host packet construction, listener handoff and model and shadow reuse.

An eligible local match now has two native worlds. The simulation completes a command and publishes its result. Presentation installs the sampled pose, updates spatial membership, prepares the main view and collects lights and shadows in a separate world. Each split screen sees the same completed command. Another display of that command samples the same endpoints at a new fraction and advances display history.

The practical change is **which world receives the temporary writes**. A renderer that only reads interpolated matrices would miss the spatial changes, child attachments, visited flags, late node completion and render-cache effects that TU1.5 uses. We kept those native operations and moved them behind a publication boundary.

This path applies to offline multiplayer with MCC cache data, local authority, independent command effects and one matching native model and particle owner. Online, System Link, Theater, editor, recorded-executor and observer-driven paths retain their existing scheduling. A local game with a saved Forge layout can still qualify. The `HALO2_VERIFY_LOCAL_PRESENTATION_WORLD` switch refuses an ineligible run unless the serial control is explicitly selected.

## Zanzibar frame rate for the first private-world build

The private world averaged **115.75 FPS** on the moving route with the mixer active and Vulkan immediate presentation. The shared-world control averaged **126.26 FPS**. The private path took 0.72 ms more per frame and ran 8.3% slower in this comparison. Both paths ran near 58 FPS with the default FIFO setting on this hidden X11 surface.

| One local player, Original at 1920 × 1080 | Private FPS | Shared FPS | Private mean interval | Private GPU time | Private swapchain acquisition |
| --- | ---: | ---: | ---: | ---: | ---: |
| [Movement with audio, default FIFO](../build/test-results/zanzibar-world-clock-20261214/status420-fifo-audio-motion-1080.json) | 57.73 | 57.85 | 17.32 ms | 0.72 ms | 6.767 ms |
| [Movement with audio, immediate](../build/test-results/zanzibar-world-clock-20261214/status420-audio-motion-1080.json) | 115.75 | 126.26 | 8.64 ms | 0.68 ms | 0.012 ms |
| [Movement muted, immediate](../build/test-results/zanzibar-world-clock-20261214/status420-motion-1080.json) | 129.95 | 141.39 | 7.70 ms | 0.69 ms | 0.012 ms |
| [Stationary muted, immediate](../build/test-results/zanzibar-world-clock-20261214/status420-still-1080.json) | 212.05 | 226.03 | 4.72 ms | 0.64 ms | 0.011 ms |

**Presentation accounts for a large difference on this surface.** The [default swapchain](../include/halo2/pstencil/capture_presentation.hpp) uses FIFO. With the same script and mixer, the [acquisition phase](../src/rendering/renderer/renderer.cpp) around `vkAcquireNextImageKHR` averaged 6.77 ms in FIFO and 0.012 ms with immediate presentation. GPU execution changed by just 0.04 ms. The release default remains FIFO. A visible window, a different compositor or a different refresh rate can give different results.

**The 600 FPS budget is 1.67 ms.** With immediate presentation and audio, 1,732 frames with no match step averaged 5.19 ms. The other 583 averaged 18.89 ms and spent an average of 8.00 ms in match steps. Across all 2,315 frames the host reported 4.22 ms before drawing, including 1.63 ms for model collection and 0.67 ms for shadow roots in the view. Host preparation grew by 0.34 ms relative to the shared path. Frames with no match step still spent 1.56 ms collecting models and 0.64 ms on shadow roots. The split still requires CPU collection and validated feedback before advancing another command. The timings overlap and cannot be summed to assign a cost to individual changes.

### Timing method

I ran the [timing series](../build/test-results/zanzibar-world-clock-20261214/status420-summary.json) after the [architecture checks](../build/test-results/zanzibar-world-clock-20261214/evidence420.json), on a Ryzen 7 9800X3D and RTX 5080 with driver 620.85.02. For each row the order was shared, private, private, shared in the same Release executable. There were 20,579 timed frames with GPU timestamps across 16 runs. Each run passed on the first attempt. No competing game, compiler or test process was observed by the monitor. Host utilization ranged from 10.70% to 12.43%. FPS is the combined frame count divided by combined elapsed time between starts of successive renderer calls. With immediate presentation and audio the [first private run](../build/test-results/zanzibar-world-clock-20261214/status420-audio-motion-1080-optimized-a.json) averaged 114.37 FPS and the [second](../build/test-results/zanzibar-world-clock-20261214/status420-audio-motion-1080-optimized-b.json) averaged 117.14 FPS. Their 95th-percentile intervals were 21.49 and 21.51 ms.

The live clock runs at 30 Hz. Movement uses the same 380-command walking, turning and jumping script with periodic actions. The measured window includes ticks 60 through 359. The capture at tick 380 falls outside that window. The stationary route runs for 2,450 frames and discards the first 450. Audio runs use the game mixer with SDL dummy output. The hidden X11 window uses the immediate capture override only on the rows marked immediate. The timing runs omit command recording, publication counters and full verification. They measure the port's render loop. There was no matched MCC timing, original Xbox framebuffer comparison or physical display measurement in this test.

## What came from the MCC investigation

The [MCC frame trace](MCC_HALO2_ZANZIBAR_FRAME_PATH_20261215.md#clock-history-and-object-selection) identifies two histories and a separate interpolation destination at `722FA0`, a swap at `723520`, recording at `723380` and identity checks at `723230`. On the observed x64 route, `708D90` reads object bounds before `7E4970` selects nodes and `7EC531` reaches the palette builder. The port uses the same separation of completed endpoints from the sampled output. It keeps TU1.5's 30 Hz clock, authored transforms, interpolation and first-person rules.

The [model and shadow investigation](MCC_HALO2_MODEL_COLLECTION_SHADOWS_20261215.md#which-shadows-get-through) found a retained main prefix and a new collection for each admitted secondary view. Four is a preference in the observed MCC priority update. It gives no license to drop a fifth fading shadow. The port retains the TU1.5 order, per-view history, caster and receiver filtering, and generation and application passes. A repeated descriptor does not establish that the projection, active geometry, palette or pixels can be reused. No MCC code or binary data is linked into the renderer.

## Lifecycle of a local frame

| Boundary | Owner and invariants |
| --- | --- |
| Complete a command | The match owns physics, effects simulation, 30 Hz camera updates and the two endpoints. [LocalPresentationScene](../src/gameplay/multiplayer/local_presentation_world.hpp) captures player state, WORLD history, placements, devices, selected prop regions, door portals, moving and broken Forge pieces, first-person bindings, clock origins and the relevant action clips. Its generation can change at the same tick. |
| Choose a sample | [LocalRenderPublication](../src/gameplay/multiplayer/local_render_publication.hpp) retains the scene ahead of every reference and handle index. A sampled node frame retains its endpoint leases. Admission, attachment resolution and palette requests still use full identities. Parent materialization for an attachment cannot admit a new draw by itself. |
| Publish | The command owner drains changes since the last promoted generation. Catch-up may skip intermediate displays. Field deltas, command visibility writes, ordered texture work and lens retirements are closed together. A second sample of one generation omits the command delta. The geometry calls made since the preceding handoff form a separate packet on every publication. |
| Begin | A private native recipient consumes that publication. The view pins its scene and has a separate display serial. [RenderSceneInputs](../src/gameplay/multiplayer/local_presentation_world.hpp) binds native memory, objects, devices, regions and state as one selection. The local binding leaves the optional `Simulation` pointer null. |
| Collect | All viewports share one generation. The native recipient holds presented transforms, spatial links, visit epochs, fog, light receiver searches, main and secondary command banks, particle visibility and lens records. The existing display adapters keep their own histories. The first listener sees the incoming weather intensity. Every screen sees the same completed intensity and elapsed time. |
| Hand off sound | Ambience may use the auxiliary stream first. [LocalWeatherRandom](../src/gameplay/multiplayer/local_display_feedback.hpp) takes that word, visits the viewports in order and returns its final value only if the original word still matches. The command executor must be unchanged and every observer must have published. Object audio then runs in its original command context. |
| Seal and accept | The display restores temporary poses and seals a typed receipt. The command owner checks the generation, activation, command mutation counters and destination identities before applying changes. Accepted fields also update the projection's baseline so a later gameplay write back to the older value survives. |
| Submit and finish | Only sealed draw inputs are eligible for asynchronous Vulkan submission. The next command can run during that draw. The prior view remains pinned. After the renderer returns, lens commit or rollback resolves against the display owner. Only a successful lens submission advances the command-side frame stamp. |

The [frame loop](../src/gameplay/multiplayer/multiplayer_runtime.cpp) owns this order. The [presentation owner](../src/gameplay/multiplayer/local_presentation_world.cpp) rejects stale or replaced commands, missing views, invalid phase changes and cross-activation feedback. The publication is one-deep. In this first implementation the command waited for CPU collection. The [display executor](LOCAL_PREPARATION_PIPELINE_20261216.md) now releases the command as soon as the native observations are sealed.

## Which command can be displayed

The command owner creates each scene with `capture`. It retains a weak reference to the issued scene separately from the one the GPU is finishing. [SourceMatchAuthority](../src/runtime/source_match_authority.cpp) checks the native tick, roster, view ownership and variant and records four mutation counters. These cover the match, simulation, native writes and mutating bridge calls. A higher generation number alone cannot authorize a scene. Publication checks both the issued object and its execution boundary before advancing weather.

Two operations can finish between samples without a new gameplay tick. The match drains queued sounds and advances sound classes on the wall clock. The renderer may finish its preceding lens submission. Each operation checks the staged boundary before it begins. It can acknowledge its own changes only for a scene that was still current. A newer command that has yet to publish stays ineligible for display.

The [two-player ownership test](../tests/local_presentation_world_tests.cpp) steps the match before retiring an accepted sample and checks that the pinned view still contains the old state. It also changes the live camera after publication. The display reads the published position and refuses to return camera feedback over the newer command. Other cases reject a foreign scene, incomplete or duplicate observers, a repeated submission stamp and a stale same-tick replacement.

Sound requests have a separate replay rule. The native call at `18CEFC` passes the original admission result through unchanged. The [match](../src/gameplay/multiplayer/multiplayer.cpp) owns deterministic world and zoom sound journals, including on a muted host. [Public tracing callbacks](../src/physics/physics_live_world_tu15.cpp) run in a read-only execution scope. Installing a trace cannot replace a match journal. The [Backwash replay test](../tests/source_execution_particle_native_tests.cpp) checks both a rejected unrecorded operation in a trace and a successful replay without that trace on the recipient. It compares the full coupled archives after each 24-frame batch.

## Native memory and feedback

[Activation](../src/gameplay/multiplayer/local_presentation_world.cpp) finishes before the live command clock starts. `1E0F0` constructs three related buffers. `1E4C0` can use the primary pointer while collecting particles before the first shadow view. A first attempt at moving activation earlier let a display see a new pointer at `101A5000` without its allocation. Both executors now start from the same validated [transparent storage layout](../src/rendering/renderer/source_transparent_storage_tu15.hpp). Admission checks every span for writable backing and overlap, including the buffer and hash that the constructor's return byte cannot vouch for. An empty tuple runs the native constructor directly. A warm tuple keeps its storage. A partial tuple fails before publication. This operation does not execute the extra model-view reset at `22830`.

The display runtime has private writable files and independent native constructors. It imports a completed authority checkpoint once at activation. The [projection](../src/gameplay/multiplayer/local_scene_projection.cpp) admits writable committed checkpoint ranges with explicit private regions. A write observer records dirty pages. The publisher compares those pages with its own last image and sends changed, aligned 32-bit slots clipped to their owner boundaries. Packets own their bytes. All destinations are checked before writing. The optional verifier compares the entire admitted image after a drain.

[Write permissions](../include/halo2/source_runtime_write_protection.hpp) and memory changes have different lifetimes. A command emitter can ask for permission across the entire lower 2 GiB and use ordinary stores for a handful of words. Only those stores enter the journal. An admitted raw window marks its whole writable extent because individual stores can bypass dispatch. A rejected window marks nothing. One observer per bank handles both binding checks and publication. Checking an address never consumes the pending command change. Changes on the display side can invalidate a binding but cannot add an entry to the command journal.

This is still a projection of native memory. It needs a retained baseline and a second native allocation. It has no blanket permission to copy a later allocation just because the addresses happen to match. Both owners must keep the authenticated bindings and required occupancy bits. A release, replacement or retargeted binding invalidates the activation. Native stack, decoder scratch, object and instance visit tables, in-progress traversal flags, work queues, animation resources, geometry tokens, lens records and texture allocators stay private. The [geometry catalog](../include/halo2/source_geometry_prediction_tu15.hpp) checks signed fixup destinations for model, BSP and lightmap sections. The first-person checkpoint reader shares this validation. The multiplayer compatibility fingerprint includes the header, so connected peers need matching builds. The packet layout is unchanged.

| Operation | What crosses |
| --- | --- |
| Geometry residency | [Geometry actions](../include/halo2/source_geometry_schedule_tu15.hpp) carry the admitted header of each `1307C0` prediction or the header and flags of a direct `130980` request. A prediction covers its nested request. Each owner runs the TU1.5 controller against private resources. After the display completes a model frame the command owner advances its own `130890` frame exactly once. |
| BSP traversal | [Cluster feedback](../src/gameplay/multiplayer/local_display_feedback.hpp) returns the idle `14D0E0` epoch and the 512 marks together after pose restoration. Both owners must have the same active BSP and neither traversal may be running. Later command changes travel forward in the projection. |
| Texture scheduling | [The command schedule](../include/halo2/source_texture_schedule_tu15.hpp) delivers the recorded `12F110` work to the private allocator, including pressure and reset state. The display retains its own resource handles. |
| Lens lifetime | [Retirement packets](../include/halo2/source_lens_retirement_tu15.hpp) carry ordered full object handles from `2E1C0`. The private world runs `20E30` after the previous lens result. The success stamp at `4922C0` returns separately. |
| Render cache | [The native receipt](../src/rendering/shadows/source_multiplayer_render_history_tu15.cpp) validates the `515F14` pool, all 256 rows, occupied bits, allocator header and salted body links at `+CC`. Only changed fields are returned. |
| Deferred animation | A pending object can finish node work during presentation at the completed endpoint. The receipt validates identity, body, definition and eight block extents, then transfers completed orientation data and the corresponding cleared pending bit. No interpolated matrix is written over authoritative gameplay nodes. |
| Visibility | [Command particles](../src/gameplay/multiplayer/local_particle_visibility.hpp) retain the union of the fields actually written by `1770C0`, including same-value stores and later inactive slots. The reverse direction validates the global visibility frame, cluster union and salted particle fields. Camera feedback is limited to position and lens scale for the participating observers. |

Two failures showed why these rules matter. In a four-screen replay the image and gameplay agreed while 138 bytes differed across 20 inactive transparent records. A command store can write its old value after a display reused a slot for another particle. In a completed-endpoint replay the next command first diverged at tick 60. The deferred update had cleared a pending bit and its completed orientations became the following history. Copying a displayed pose into gameplay or comparing only active records would have hidden the underlying mistakes.

Cross-map tests exposed two other dependencies.

- On Dune the query counter returned to `0x30` after a temporary pose while the mark on cluster 13 still read `0x3c`. The next traversal at `0x3c` skipped instance 42. Making a private counter monotonic changed the meaning of that comparison. The idle counter and marks have to describe the same completed traversal.
- On Highplains the first geometry drain had 32 entries on the shared path and just two in the original private recipient. `130720` services up to five entries. Copying pending rows repaired the sampled image but the command stream diverged again on display 69. Predictions can touch resident sections or encounter pressure without adding a row. The producer now publishes the calls in order, including duplicates, before the recipient starts model collection. The original prediction controller remains in the generated TU1.5 support code. No queue address or allocator token is transferred.

## Generated code and reproducibility

The [geometry installer](../tools/native_geometry_request_replacements.py) authenticates the complete `1307C0` and `130980` bodies before adding an observer at each entry. It strips those exact prefixes for the original body checks. [Binding tests](../tests/test_native_geometry_request_bindings.py) reject changed or missing routines. The production support file has three additions, one include and the two observers. [Paired generation](../build/test-results/zanzibar-world-clock-20261214/genPair406.json) checked that applying those same three additions reproduces both the newly emitted file from its prior generator and the installed file from its prior version.

A complete regeneration also exposed a pre-existing difference in `1D6FB0`. The generator models the x87 C1 status bit at [16 original sites](../build/test-results/zanzibar-world-clock-20261214/sites405.json). The [component binding](../tools/native_object_component_tick_replacements.py) authenticates that complete spelling and its single-precision spill helper, projects only those status differences for comparison with the old digest, and checks the complete direct `FA430` child. This check leaves the emitted instructions intact. The [new bindings test](../tests/test_native_object_component_tick_bindings.py) rejects a missing status update, altered helper, changed caller or changed child. [Fresh generation](../build/test-results/zanzibar-world-clock-20261214/regen405.json) matched the installed `1307C0`, `130980` and `22A680` routines exactly. The larger generated file still has other historical differences. The integrated build uses the checked-in listing and preserves the existing native object-update implementation.

## Model bitmap observations

A lighting query can enter the [CPU bitmap adapter](../src/rendering/models/source_model_inline_cpu_bitmap_tu15.cpp) through `3DAF0` or `D3D90`. The caller's read at `D459D`, the call at `D45A5` and the directory lookup at `D5610` have to agree on the handle, stack and selected source row. An observation belongs to the synchronous model invocation that requested it.

The [model binder](../tools/native_model_bitmap_instructions.py) checks the caller and callee before routing those observations. The private service table carries a [typed descendant callback](../src/rendering/models/source_model_inline_cpu_bitmap_tu15.hpp). It forwards requests through the original checked memory adapter. The narrow instruction observer requires that table and that adapter by identity. The full callback remains available when a store observer, different executor, unsealed instruction policy or unmodified runner needs it. `HALO2_REFERENCE_MODEL_BITMAP_INSTRUCTIONS=1` selects that callback for comparison.

An earlier implementation enlarged the generated model state by one pointer. Four existing animation checks caught the change even though the interpolation code was identical. Keeping the observer with its service table preserves the authenticated `LiveState` declaration, all continuation labels and the existing codec checks.

A [private diagnostic](../build/test-results/zanzibar-world-clock-20261214/routes416.json) compared the full callback, the routed observer and the routed observer with `HALO2_VERIFY_MATRIX_LEAVES=1`. Each mode ran with both scene owners. I initially required identical counts of calls through the general dispatcher. That check failed. [Counting by caller and target](../build/test-results/zanzibar-world-clock-20261214/observer414.json) identified a single difference. [Triangle routine `1211C0`](../src/physics/runtime/native_tu15_live_support_leaves.hpp) calls [dominant-axis routine `123210`](../src/physics/runtime/native_tu15_portal_predicate_leaves.hpp) directly at `1212E3` when it can use its native implementation.

The [three-way replay](../build/test-results/zanzibar-world-clock-20261214/observer415.json) counted the return address `1212E8` at the memory adapter. Its count was identical in all modes. The [verifier](../src/physics/runtime/native_tu15_matrix_leaves.hpp) compared registers, flags, SIMD values and written bytes with the retained body and restored every expected dispatcher call. All other call counts matched. Gameplay, camera, command data and captured pixels matched in all modes. These counts are per scene owner.

| Route | Full callback calls | Routed calls through the dispatcher | Direct axis calls | Bitmap rows |
| --- | ---: | ---: | ---: | ---: |
| Zanzibar effects | 1,170 | 988 | 182 | 125 |
| Zanzibar two-player firing | 2,110 | 1,754 | 356 | 234 |
| Highplains geometry queue | 1,379 | 853 | 526 | 122 |

## Reproducing the comparison

Use an offline native executable built with this code, a prepared MCC map directory and the authenticated original TU1.5 inputs. Run the [pair validator](../tools/validate_local_presentation_world.py) from the repository root. `runtime` and `maps` below are absolute paths. The report belongs in an existing results directory.

```sh
python3 tools/run_test.py -- python3 -B tools/validate_local_presentation_world.py \
  --runtime "$runtime" --maps "$maps" \
  --report "$PWD/build/test-results/local-presentation.json"
```

The control sets `HALO2_REFERENCE_LOCAL_PRESENTATION_WORLD=1` in the same executable. Both roles use the same scripted input, command count, requested sample fractions, virtual presentation clock and GPU. `--case` selects a named pair. `--reference-runtime` selects a separate control executable. `--map` adds a map-specific firing test. Its route is 67 ticks, extended to 380 on Backwash and Turf because neither short route reaches a fixed shadow. Without a case or map selection the validator runs the complete built-in set.

- Compare every logged gameplay digest in order, the endpoint with its two random streams, and the full command-bank byte stream, including inactive transparent records. Decode every bank and reconcile the counts with actual native main, light and shadow sites. TU1.5's `12D` policy disables fixed shadows with two to four players. Each viewport must still produce a main bank.
- Check that every promoted fixed-cadence command delivered exactly one texture step. Each display must complete its own ownership check, feedback, geometry frame, submission stamp and finish. Each viewport must contribute an observer and a weather view. Selected cases also scan the whole published projection and compare private bindings on both banks independently of the change journal.
- Compare the nonuniform 1920 × 1080 image at the capture endpoint, plus the ordered 48 kHz mix digests in the audio cases. The image check covers one displayed endpoint per case. For repeated captures, the single-player test takes separate images at one third, two thirds and the completed endpoint of the same tick. The two-player test captures the first and fourth samples at one eighth and seven eighths. A later capture must have a distinct image, match its own reference and reproduce the entire earlier command stream as a byte-identical prefix. Other intermediate displays are covered by command records.
- Compare the same gameplay commands across one and two samples for a single player and across one and four samples for two players. Only matched sample schedules compare images and command banks. Different fractions intentionally show different poses.

To repeat the longer Zanzibar interpolation check, supply the four extra cases to the same validator in a separate process. This replaces the default case list for that invocation only. In the report, each ninth sample should have one `prior_samples` entry with all five checks true, including a changed image and an identical command prefix.

```sh
python3 -B tools/run_test.py -- python3 -B - --runtime "$runtime" --maps "$maps" \
  --report "$PWD/build/test-results/zanzibar-nine.json" <<'PY'
import sys
sys.path.insert(0, "tools")
import validate_local_presentation_world as replay

replay.CASES.clear()
for name, players, phase in (("zanzibar", 1, "1"), ("split", 2, "0.5")):
    for sample in (1, 9):
        replay.CASES[f"{name}-{sample}-of-9"] = replay.Case(
            players, 67, 9, phase=phase, sound=True,
            fire=(40, 56), capture_sample=sample)
raise SystemExit(replay.main())
PY
```

## What the checks establish

Each number below counts the isolated side of a matched pair once. Overlapping routes repeat ticks. A step is one gameplay digest, a display is one interpolation sample, and each local viewport produces a main command bank. Shadow and light counts are recorded secondary banks.

| Comparison | What was checked |
| --- | --- |
| [Built-in pairs](../build/test-results/zanzibar-world-clock-20261214/matched412.json) | 20 of 20 passed on the same executable. The 16 Zanzibar cases covered 1,663 gameplay steps, 3,394 displays, 5,301 main, 4,985 shadow and 1,547 lighting banks. These include 211 deferred-node completions, 558 ordered audio mixes and 2,522,570,773 bytes of command data. The additional cases cover Coagulation, Backwash, Dune and Highplains. |
| [Earlier executable](../build/test-results/zanzibar-world-clock-20261214/donor411.json) | Eight muted cases matched the executable from before the private world. Five cover Zanzibar, including two and four screens. The remaining three cover Dune, Highplains and Warlock. Both builds here use the earlier source snapshot to hold unrelated work constant. The [paired totals](../build/test-results/zanzibar-world-clock-20261214/direct414.json) cover 668 gameplay steps, 1,583 displays, 2,355 main and 2,418 shadow banks, with 1,214,705,338 bytes of command data. |
| [Additional maps](../build/test-results/zanzibar-world-clock-20261214/maps412.json) | All 23 passed. Together with the built-ins the sweep covers [25 distinct maps](../build/test-results/zanzibar-world-clock-20261214/evidence420.json). The extra routes exercised 4,265 main, 4,062 shadow and 2,476 light banks. Headlong included 841 predictions and six direct geometry requests. The longer Backwash and Turf routes exercised 380 and 714 shadow banks. |
| [Nine samples per command and longer routes](../build/test-results/zanzibar-world-clock-20261214/repeated412.json) | Capture the first and ninth samples of tick 67 on Zanzibar, firing on ticks 40–55. Use phase 1 for one player and 0.5 for two, with audio. In each pair the later capture completed 594 displays and 594 mixes with the same 66 gameplay digests. Images changed between samples and each matched its control. Both 380-tick Highplains and Warlock command streams also matched the earlier shared-world prefixes. |
| [Saved Forge layout](../build/test-results/zanzibar-world-clock-20261214/forge412.json) | 82 moving-object publications, 244 displays and 488 observer views matched on Zanzibar with two players and audio. No broken piece was observed. This covers playing the saved layout, with no editor session. |
| [Live wall clock](../build/test-results/zanzibar-world-clock-20261214/live412.json) | 125 solo and 115 two-player Zanzibar displays, plus 113 two-player Backwash displays. Catch-up consumed 98, 108 and 69 texture steps across 63, 89 and 58 promoted scenes. Every display produced its own completed receipt and geometry frame. Each viewport contributed an observer and each Backwash display advanced the weather stream. These are lifecycle checks with verification enabled. |
| [Missing drawable](../build/test-results/zanzibar-world-clock-20261214/skip413-check.json) | A [private probe](../build/test-results/zanzibar-world-clock-20261214/zero413-diag.json) supplied zero width and height on requests 10, 11 and 41. The presented counts were 9, 9 and 38. Between requests 10 and 11 the solo generation changed from 6 to 7 while the split run stayed on generation 10. Geometry, completed feedback, stamps and observers accounted for exactly the 65 solo and 66 split displays. The simulated condition exists only in the probe. |
| [Original geometry routines](../build/test-results/zanzibar-world-clock-20261214/physical411.json) | 256 request cases and 384 publication cases ran against original TU1.5 instructions. These are bounded calling-convention and state comparisons. The full gameplay comparisons use the port as their control. |

The [comparison against the preceding 18 pairs](../build/test-results/zanzibar-world-clock-20261214/anchor406.json) found no changes in the scripts, gameplay digests, camera and RNG endpoints, commands, images, audio or GPU identity on either side. The [first cross-map sweep](../build/test-results/zanzibar-world-clock-20261214/maps373.json) explains why the Dune and Highplains regressions joined the permanent set. Four maps had byte differences that an image check missed. Highplains and Warlock also differed by 3,055 and 55,573 pixels respectively.

After the model bitmap observer moved out of the generated state, [58 paired workloads](../build/test-results/zanzibar-world-clock-20261214/compare414.json) reproduced their preceding results on both sides. These include 20 built-in cases, 23 map routes, six longer or repeated routes, one saved layout and eight comparisons with the earlier executable. The [six previously divergent maps](../build/test-results/zanzibar-world-clock-20261214/maps373.json) now reproduce the original shared-world gameplay digests, endpoints, commands and captured images on both paths. The wall-clock and missing-drawable checks use a separate method because the number of commands per display can vary.

### What changed between samples

On the Zanzibar `endpoint` route, the first, second and third captures of tick 95 share the same gameplay digest. Each image differs from the other two and matches its own serial reference. The producer sent **1,667,498 bytes** of changed native fields through that tick in all three runs. The two extra samples added 15,085 bytes of feedback, including one deferred node completion. In the two-player `split` route the first and fourth samples of tick 83 both ended with **2,187,251 bytes** published. The three extra displays covered six viewports and added 38,100 bytes of feedback.

The same check at nine samples per command covered eight extra solo views and sixteen extra split-screen views. Through tick 67, the cumulative field payload held at 1,092,118 bytes for solo and 1,700,239 bytes for split. Feedback grew by 63,269 and 102,848 bytes respectively. One more solo object completed its deferred nodes at the endpoint.

Those byte counts measure the contents of [native field packets](../src/gameplay/multiplayer/local_scene_projection.hpp). They exclude the retained scene, allocator metadata, separate event queues and GPU data. The much larger command totals in the table measure the draw lists recorded by the validator. Each display still collects its own main and eligible secondary views.

### Prepared samples and submitted frames

My [first live preflight](../build/test-results/zanzibar-world-clock-20261214/owners413.json) incorrectly expected every call to `stage_publication` to produce a frame. That assertion failed on the two moving routes. The muted run staged 1,713 samples but reported 1,597 submitted frames. The audio run staged 1,511 and submitted 1,409. In each case the submitted count matched the sealed WORLD frames, private displays, feedback records, geometry frames, observers and completion stamps.

The scripted capture path stages a possible next sample during the preceding draw. [Servicing a simulation deadline](../src/gameplay/multiplayer/multiplayer_runtime.cpp) can replace it before any display begins. A [private diagnostic build](../build/test-results/zanzibar-world-clock-20261214/stages424-diag.json) tagged each staging site and checked the generation, tick and serial on entry to display. In its [muted replay](../build/test-results/zanzibar-world-clock-20261214/stages424.json), 1,188 stages yielded 1,064 consumed samples, 123 replacements and one pending sample at exit. Each replacement came from a deadline and advanced the tick and generation. Five of the 336 captured command generations were superseded before first use. The display promoted 331 and still received all 379 texture steps.

The [Release checks](../build/test-results/zanzibar-world-clock-20261214/owners423.json) use the game's submitted-frame count, independently check sealed WORLD frames, and reconcile every displayed sample with the promoted or reused scene. They retain the separate count of staging calls. The stationary path samples at view time and has no early candidate to replace. These checks use counters without timing. The private diagnostic code is absent from the Release build.

## Source and test coverage

The [12 targeted tests](../build/test-results/zanzibar-world-clock-20261214/current410/tests.log) and [112 integration tests](../build/test-results/zanzibar-world-clock-20261214/current411/tests.log) passed without skips on the same Release executable. The two lists overlap by eight tests, giving 116 distinct checks. They include offline and split-screen presentation, match exit, original first-person contexts, command emission, light collection, shadows, native publication and the multiplayer compatibility fingerprint. This is a selection from CTest.

The [final Release build](../build/test-results/zanzibar-world-clock-20261214/current419-source.json) has SHA-256 `db4c2264896b5a7970aaa26bf659d5f624e844ab65fb56ae64cc3b02e5264f09`. The [22,947 source inputs](../build/test-results/zanzibar-world-clock-20261214/current419-source-hashes.json) and [4,846 test inputs](../build/test-results/zanzibar-world-clock-20261214/current419-tests.json) identify the integrated checkout. The final two edits affected a Python helper and its test, described below. [Before](../build/test-results/zanzibar-world-clock-20261214/compilerBefore420.json) and [after](../build/test-results/zanzibar-world-clock-20261214/compilerAfter420.json) hashes match for all 162 prepared C++ files, all 162 associated compiler records and the executable. [All 12 targeted checks](../build/test-results/zanzibar-world-clock-20261214/current419/tests.log) passed again. The launcher selection was left unchanged.

The depth tests used a [fresh Lockout main camera](../build/test-results/zanzibar-world-clock-20261214/camera411.json) at tick 61, view zero, before `40E80`. Its register state, including flags, x87 and SIMD state, matches the earlier capture. The raw memory image differs. The [geometry comparisons](../build/test-results/zanzibar-world-clock-20261214/physical411.json) separately executed the original 32-bit instructions offline for 256 requests and 384 publications.

The [earlier snapshot manifest](../build/test-results/zanzibar-world-clock-20261214/integrated-delta.json) records a separate 893,640-byte compressed source patch for the controlled comparisons. Applying it to the starting copies reproduced all 507 changed files. Thirteen of those files differ in the integrated checkout, which includes concurrent work. The benchmark and the integration tests use the integrated Release hashes above. Use the earlier snapshot only to interpret the pre-split comparisons.

The [model compiler input](../build/test-results/zanzibar-world-clock-20261214/auth413.json) has the same complete state declaration as the generated input. Reintroducing the extra observer field in a private copy caused the original codec check to fail. The [bitmap and lighting tests](../build/test-results/zanzibar-world-clock-20261214/model420.json) checked 391,614 cases across 3,569 reported instruction sites against authenticated TU1.5 code and retained child boundaries. A second [sanitized run](../build/test-results/zanzibar-world-clock-20261214/modelsan420.json) checked 108,958 cases with address and undefined behavior sanitizers. Both runs rejected the deliberate store mutation in each of the three tests. All [five prepared source files](../build/test-results/zanzibar-world-clock-20261214/binding420.json) matched their compiler inputs. Child-call fixtures establish ordering and state at the boundary. The tests do not execute every external child.

The repository's [migration inventory](../build/test-results/zanzibar-world-clock-20261214/audit420.json) still has eight failures. I ran all 55 methods separately on the [final sources](../build/test-results/zanzibar-world-clock-20261214/inventory420.json) and checked the [12 initial failures](../build/test-results/zanzibar-world-clock-20261214/inventory408.json) against an [archive of `e8daa26e8`](../build/test-results/zanzibar-world-clock-20261214/donor409.json). Four checks covering rotation, translation, scale and row copies now pass. Of the 55 methods, 47 passed and the same eight failed with matching diagnostics on both source versions. The archive comparison covers those twelve methods only.

| Existing failed check | Diagnostic |
| --- | --- |
| Simplex boundary in Scene | Sibling include order |
| Object function lookup and scalar dispatch | Arithmetic sites at `1046C0` and 138 expected callbacks at `BCB70` |
| Flight and node queries | Namespace at `E0900` and AIFrame context at `1CF0E0` |
| Marker lookup, marker ownership and parent mode | Effect routing through `FC510` and its dispatcher |

These are source checks. Reproducing an earlier diagnostic establishes its provenance. It does not establish whether that unrelated code works in gameplay.

### Limits of the broader test run

The [combined CTest run](../build/test-results/zanzibar-world-clock-20261214/current405/tests.log) passed nine tests and hit its one-hour limit on `native_migration_inventory`. That timeout is why the inventory above was run one method at a time.

The [original codec tests](../build/test-results/zanzibar-world-clock-20261214/codec413/tests.log) passed rotation, translation, scale and the scale source check. Three source checks that regenerate the whole unit stopped at the `2F88D0` collision guard before validating rotation, translation and row copies. The [before and after comparison](../build/test-results/zanzibar-world-clock-20261214/collision416.json) found the same two digests on each revision. The installed collision body matches the guard at `83c7c39c`. Fresh generation adds x87 C1 bookkeeping and gives `b4b08a3a`. The guard is unchanged. [Current-source rotation and translation](../build/test-results/zanzibar-world-clock-20261214/codec416.json) and [both row-copy runtime tests](../build/test-results/zanzibar-world-clock-20261214/copy416/tests.log) passed separately.

The [live support suite](../build/test-results/zanzibar-world-clock-20261214/leaves415/tests.log) stopped at a binding assertion for `32CC0C` before numerical replay. The [starting source](../build/test-results/zanzibar-world-clock-20261214/pre418.json) and [archived commit](../build/test-results/zanzibar-world-clock-20261214/donor418.json) reproduced it. All three versions select the same `native_crt_ftol2` routine with `UntrackedStores` and report the same original body hash and 37 observation sites. No change was made to that assertion.

Loading the [specializer](../tools/specialize_native_operands.py) directly by path exposed a separate import error. Its entry points now make sibling tools available for the duration of the call and restore the original search path on return or exception. [Five standalone binding tests](../build/test-results/zanzibar-world-clock-20261214/copy419.json) passed, including loading the pure helper in isolation.
