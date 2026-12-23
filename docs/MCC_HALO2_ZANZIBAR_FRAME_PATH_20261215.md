# Halo 2 multiplayer frame costs on Zanzibar

Investigation started 15 December 2026. The motivating observation was approximately 1,000 FPS under Proton versus about 120 FPS in the Vulkan port. Only the port has repeatable local timings in this comparison. The MCC number is a player observation across several maps. There is no paired measurement of MCC on the same camera, resolution, graphics settings and present path. A static call graph can establish what a path does. It cannot assign milliseconds to it.

> **16 December update.** The timings and shared-world description below refer to the earlier build. The [local presentation world](LOCAL_PRESENTATION_WORLD_20261216.md) now owns the native pose and visibility changes for eligible offline views. The earlier path remains available as a control.

## Main result

The port already draws between 30 Hz simulation ticks. Most measured frames advanced **zero** ticks and still averaged **5.123 ms**. A 600 FPS frame has **1.667 ms** in total. Even if the tick cost disappeared, the sampled zero-tick interval would need to drop by about **67.5%**. The first place to look is the CPU work between choosing the presented pose and completing view preparation. Production changes must preserve the TU1.5 world, command ordering and pixels.

The strongest difference in the traced MCC code is where the renderer consumes interpolated object nodes. It can read bounds, admit objects, then sample nodes straight into render-owned storage. Our live presentation installs transforms into the simulation world and can relink spatial data before collecting the view. That creates extra reads, guarded writes, restoration and a synchronization boundary. The local bypass experiment below establishes that this work matters and that its output matters too. It cannot establish the share of the MCC gap due to the difference.

### Measurements on the port

The reference for the comparison is private Release build `gate201`, SHA-256 `d00e10ef9f7efcf733d3a7733f9f9105122a02753d9e9d6b7821d4e7e20146e8`. The full input inventory hash is `3ece296d705cfca06effb834ed0efae34287d8b0974122d1f1e10d7128aa7f4f` over 22,739 entries. These numbers identify a frozen build independently of further edits to the checkout and the launcher's selected binary.

The workload uses an RTX 5080, Original rendering, a hidden X11 window, dummy audio and immediate presentation requested. Frame intervals are measured between renderer starts. The moving script uses ticks [60, 360) and capture tick 380. Capture samples interpolation earlier in the frame than normal interactive play. Driver, CPU and GPU work can overlap. These figures describe throughput within that workload.

| Test | Frames | FPS | Mean interval | GPU timer |
| --- | ---: | ---: | ---: | ---: |
| Moving, 1920 × 1080, three runs in build comparison | 3,997 | 133.26 | 7.504 ms | 0.684 ms |
| Moving, 1920 × 1080, separate resolution comparison | 4,006 | 133.57 | 7.486 ms | 0.684 ms |
| Moving, 1280 × 720, same resolution comparison | 3,926 | 130.89 | 7.640 ms | 0.526 ms |
| Stationary, 1920 × 1080, build comparison | 6,000 | 205.40 | 4.869 ms | 0.640 ms |

The resolution comparison alternated three pairs on the same executable. Reducing pixel count cut the GPU timer by 23.1% while throughput moved by −2.0%. The moving run's mean acquire, present and command recording timers were 0.012, 0.062 and 0.295 ms. The measured workload is CPU limited. A different system, render mode, VSync setting or GPU workload can change that result.

| Simulation ticks during interval | Frames | Interval | Match step | Host preparation | Model collection | Shadows within models |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 3,099 | 5.123 ms | 0 | 3.485 ms | 1.581 ms | 0.655 ms |
| 1 | 896 | 15.648 ms | 7.926 ms | 4.612 ms | 1.922 ms | 0.748 ms |
| 2 | 2 | 48.347 ms | 17.942 ms | — | — | — |

Two samples give little information about a two-tick interval. Across all intervals the mean host preparation was 3.743 ms, including 1.659 ms of model collection with 0.676 ms in shadow roots. The renderer also spent 0.809 ms packing data. The match-step mean including zeroes was 1.786 ms. Avoid adding nested timers or subtracting GPU duration from wall time.

A separate 7,939-sample CPU profile places `MultiplayerObjectRuntime::render_model_view` on 33.03% of stacks, `SourceBspEffectLights::draw` on 26.57%, `source_live_shadow_root_frames_tu15` on 11.02% and `MultiplayerMatch::step` on 24.23%. These are inclusive, overlapping samples. `run_actual` is on 51.93% of stacks and also dispatches native routines. Treating it as a measure of translated work would misclassify the profile. The same applies to labeling the full model and light dispatcher as lighting.

[Frame aggregates, input hashes, resolution controls and profile](../build/test-results/mcc-local-frames-20261215/benchmarks.json) · [Measured source locations](../build/test-results/mcc-local-frames-20261215/port-evidence.json) · [Moving runs](../build/test-results/zanzibar-world-clock-20261214/gate201-motion-1080.json)

## Which renderer can Zanzibar reach?

The local Steam file `halo2/halo2.dll` is a 15,807,960-byte x64 PE. SHA-256 is `de65b4f4fdbf3f0a5eab7431fe530da17dd815599182dfd6ae9b7e21cf171946`. All MCC code and data addresses below are hexadecimal **RVAs** from preferred base `0x180000000`. Port function IDs refer separately to the original Xbox TU1.5 program. Ghidra names and inferred signatures can be wrong. Critical calls, offsets and immediates were checked against the installed bytes.

* The Zanzibar row at `B16CF8` has local ID 30 and selector 51. `CreateGameEngine` at `54730` installs table `BE3480`. The entry at offset `+10` calls `545C0`, which forwards the launch selector to `544A0`. Selector 51 resolves to `BE1C00`.
* The setup method `3ABC0` retains host D3D11 interfaces at `197ED68/197ED70`. The start method `3AD70` supplies entry `387B0`, reaching `67A130 → 67A220`. With the callback and game-state gates satisfied, `67A6D9 → 95FEC0 → 960230` can select `7E1600`. A type-zero view reaches `7E2130 → 7E30D0`, including `7DECC0` for object collection. This is the tag-renderer route used for the comparison.
* The [earlier architecture audit](MCC_CLASSIC_ARCHITECTURE_BORROW_AUDIT_20261023.md) identified a real queue requesting three workers. The launch path established here goes via selectors 29–43, table `BE3300`, `53E90`, `h2a2_main` at `533A0` and `2BC1D0`. The initialization chain reaches `2B5CD0`. The GSR camera path `2DF190 → 2E1B60` gates three submissions at `2E1C9B` and can wait on them in order. There is also instancing in GSR. Neither result establishes use on multiplayer Zanzibar. Other indirect calls or host threads may still contribute.

[Map and branch verification](../build/test-results/mcc-local-frames-20261215/routing-evidence.json) · [Clock and all map selectors](../build/test-results/mcc-local-frames-20261215/timing-evidence.json)

## Clock, history and object selection

1. MCC builds default tick options from a literal 60 at `8CC9A0`, through `6BF770` and `6A69A0`. The accepted range at `6A6C9F` is 1–300. `706910` stores the rate and its reciprocal. The independent host setting at `3CCF4` can select nominal frame targets of 60, 120, 180, 240 or disable this limiter. Active game settings and downstream presentation waits were not observed.
2. `67A43F → 6BF940` uses the performance counter. On the ordinary route `706AB0` combines scaled elapsed time with fractional carry, budgets whole ticks, and retains the remainder. `67A5F3 → 6A7790` can do zero updates. `67A618 → 723580 → 706F80` still publishes a fraction clamped to [0, 1] at `164B300`. The game-state gates permit drawing without a new tick. There is no evidence here for 1,000 simulations a second.
3. `722FA0` reserves paired histories at `164B2E8/164B2F0` and a distinct output bank at `164B2F8`. The two allocation requests total 82,500,876 bytes. Each bank includes 2,048 object slots of stride `340C`. `723520` swaps histories. `723380` records eligible `34`-byte node transforms, handles and vectors. `7235A0` finishes update bookkeeping. `723230` checks completion, update state, slot validity and full object identity.
4. `722CB0` uses the current transform across a large discontinuity (squared displacement at least 900). Otherwise `723040` blends scale and translation and normalizes the quaternion blend, flipping one weight for a negative dot product. The separate first-person code `8181F0 → 722850` checks user, identifier and counts. Its loop has no corresponding distance test. These are observations about MCC. They are insufficient grounds to change the port's tick rate, thresholds or hand poses.
5. In the object route `707F50 → 707520 → 7098C0` can test a sphere before appending a candidate. `7EDCE0 → 708A10 → 7090B0` can reach `708D90`. That function reads the live bounds at object offsets `+30` through `+3C` before `708FE8 → 7EC100`. `7E4970` can choose first-person data, the interpolated bank or current nodes. `7EC531 → 9EE410` builds the palette after that selection. This ordering is specific to the traced route. Other code can still write to world objects.

### What gets repeated here

The port already retains endpoint data and can overlap some posing with scene work. It can run a sealed render submission alongside simulation. Until the render inputs are complete, the main-thread live TU1.5 executor and the next update need access to the same world. [Presentation](../src/rendering/shadows/source_presented_model_pose_tu15.cpp) records and restores temporary state. Moving roots can cause spatial update `B95D0`. [Camera keys](../src/gameplay/multiplayer/local_world_view.hpp) invalidate portal visibility, BSP admission and selection on changed poses. [Shadow preparation](../src/rendering/shadows/source_live_shadow_roots_tu15.cpp) uses a secondary camera and shared command banks.

In the fixed four-sample diagnostic, 110 ticks produced 433 views. The main calls `3D2B0`, `C35D0` and `333F0` each ran 433 times. There were 432 camera changes and 1,133 calls apiece to `134C00` and `136230`. The light graph built 83 times and was reused 699 times. This instrumented test counts work independently of the uncapped throughput run.

**Why skipping spatial updates is invalid.** A private experiment used `HALO2_EXPERIMENT_PRESENT_WITHOUT_RELOCATION=1` on the same executable. Median run FPS moved from 130.06 to 149.84 across four pairs. One control was unusually slow. All three reference comparisons changed command bytes first at offset 112 in the trace. This lands in the `4D4F60` draw-index bank written for flag `400`. In the inspected trace the first indices changed from 46, 47, 48 to 49, 50, 51. The four-sample tick-110 capture changed 564,703 pixels with a maximum channel delta of 43. Even the much closer tick-380 and two-player results had changed commands. This is a failed correctness test and a diagnostic for where to instrument next.

[Command serialization](../src/rendering/world/source_bsp_effect_lights.cpp) · [Index append](../src/rendering/world/native_tu15_command_walk.cpp) · [Tick 110 evidence](../build/test-results/zanzibar-world-clock-20261214/rel205-sampled.json) · [Tick 380 evidence](../build/test-results/zanzibar-world-clock-20261214/rel205-long.json)

## Geometry, lighting and shadows

| Work | Installed MCC code | Implication for this port |
| --- | --- | --- |
| Model choice | `7E3BE0` validates the owner of a `110`-byte record. `7EC100` loads per-view LOD and permutation, selects resident sections and can retry a valid prior LOD. | Preserve object generations, LOD and material identity. Reuse immutable choices separately from pose bytes. |
| Early rejection | `7F1610` produces subpart masks. `7F2320` can reject a whole part using visibility, category and, when flag `40` is active, subpart overlap. `7F3200` emits 32-byte packets. `7F3400` filters and conditionally sorts surviving work. | Avoid copying and expanding geometry for rejected parts. Preserve pass order and the complete accepted part's index count. |
| Matrices | `973EA0` resets the cursor of a 256 KiB arena before views. `9EE410` composes and remaps 48-byte CPU matrices. `953C60` copies three vector rows per matrix into vertex constants starting at row 50. | The path has GPU-facing matrix inputs. Cross-frame palette reuse and the actual vertex shader math remain unproven. The port's timed skin counter already reports 10,344 GPU vertices and zero fallback vertices per measured moving frame. Other CPU pose and geometry work remains. |
| Buffers and bindings | `94E7E0` resolves residency. `97F750` saves a dynamic vertex buffer in the descriptor. `9565E0` prepares index storage. `9659A0/966060` compare stream, offset, stride and layout. `964F80` conditionally binds an R16 index page. `96506F` still emits an indexed draw per accepted part on this path. | [Vulkan code](../src/rendering/renderer/renderer.cpp) already has device-local allocation with fallback and suppresses repeated binds. A universal draw-batching explanation is unsupported. |
| Constant upload | `82C070/82C130` skip clean buffers. Dirty buffers on this route still map and replace the full 4 KiB vertex or 512-byte pixel bank. | Profile dirty uploads and command packing separately. Subrange updates cannot be inferred here. |
| Object lighting | Both render serials advance by frame. `7E3EE0` uses age limits 6, 12, 18, 30, 90, 120. [TU1.5 lighting](../src/rendering/models/native_tu15_object_lighting_3daf0.cpp) uses 3, 6, 9, 15, 45, 60 at the same descending strict thresholds 400, 200, 100, 50, 10, then default. Both paths test a squared displacement near 0.0025. | These limits count render frames. Keep the original TU1.5 rules. Of 15,150 native calls in the fixed diagnostic, 13,881 entered update handling, 9,738 froze and only 409 issued a query. A call to the lighting dispatcher does not imply a fresh lighting query. |

### A direct comparison of secondary views

[Detailed model and shadow trace](MCC_HALO2_MODEL_COLLECTION_SHADOWS_20261215.md) follows one owner through selection, palette construction and both shadow layers. It also resolves how the `LevelOfDetail` setting changes the enabled shadow targets.

At `7E270A`, `7E2460` can call `7EB210`. It collects up to 32 candidates in 20-byte records. The per-view table stride is `484`. `7F6FE0` updates the history and `7F7400` receives 4 and float bits `3BA3D70A` (about 0.005). These match the [TU1.5 selector's constants](../src/rendering/shadows/native_tu15_shadow_casters_systems.hpp) and [call boundary](../src/rendering/shadows/native_tu15_shadow_casters.hpp). Ghidra guessed that `7F7400` returned void. The caller sign-extends EAX at `7EB3AF` and uses it as the loop count, and the callee copies the full retained count. Four selects the preferred group for fading.

`7EB3C9 → 7EA5A0` can transform a volume, test admission, reach a type-two view at `7EAC26 → 707F50`, then run object preparation, subpart masks and packet selection. Conditional passes include 10 and 11. A separate mode-one route via `7E2727 → 7EB4D0` also reaches view and mask preparation. The evidence favors reducing repeated setup per admitted root while preserving selection. It gives no count of shadows enabled on the user's particular MCC frames.

[Draw evidence](../build/test-results/mcc-local-frames-20261215/draw-evidence.json) · [Lighting comparison](../build/test-results/mcc-local-frames-20261215/lighting-comparison.json) · [Secondary route checks](../build/test-results/mcc-local-frames-20261215/secondary-views.json)

## Engineering priorities from this comparison

1. Preserve the results of spatial updates outside the mutable simulation instance. Compare the first differing per-object queue membership, flags and order against the ordinary path at every sampled view. The first useful target is a read-only source of presented nodes and ordered spatial membership with full-handle validation. Publication must include child transforms, portal membership, render cache side effects and shadow selection. A second thread reading the same temporarily modified world would keep the dependency.
2. Keep the original selection checks and separate stable model ordinals and material runs from the current pose. Copy only the selected matrices where there is no consumer of the full command geometry. Check against a fresh selection after movement, lighting, overrides, split views and every observer-enabled path. Measure packing, CPU fallback work, constant uploads and full-frame time independently.
3. Reduce the cost of the retained native world operations. In the CPU profile `SourceRuntimeMemory::write` and `read` appear on 5.73% and 3.55% of stacks. Removing unnecessary per-access policy work can help render and tick code together. Preserve address validity, observers, copy overlap, serials and failure behavior. Native conversion by function count alone is a poor scheduling criterion.
4. Reprofile before expanding Vulkan parallelism. The next simulation can run during sealed rendering in eligible configurations. The expensive pre-submission steps still share state. Multiple draws, another worker or more frames in flight cannot by themselves remove those dependencies. Include the age of the displayed input and frame-time distribution in any latency comparison.

The [native census](../build/test-results/zanzibar-world-clock-20261214/ct204-translated-coverage.json) is separate instrumentation. In the 178 comparable providers, 7,966 of 8,906 original address labels still retain generated instruction sites. Another 308 addresses in the expanded scan require classification. A fixed Zanzibar object test at tick 380 entered translated sites on 54,700 of 2,121,813 calls (2.58%). All tracked phases together entered them on 131,270 of 4,130,464 (3.18%). Neither ratio describes how much of the whole engine is native or what fraction of a frame could be recovered.

## Reproduction and limits

* [Decompiler inventory](../build/test-results/mcc-local-frames-20261215/decompiler.json) records Ghidra 12.0.3, Java 21, the small extraction driver, 727 RVA requests and 530 distinct function starts across 27 batches. Each batch records the command, request, resolved start, size and digest. Recreate the project in a single owned scratch directory through [the repository supervisor](TEST_STORAGE.md), run the import in `mccGh1.json` first, and process the remaining batches in numerical order using the same project. Resolve all historical scratch paths to that directory. Analysis completed with a demangler data-creation diagnostic at `180AF2517`. Every requested entry resolved. The output is an analysis of selected functions, with the decompiler project and raw pseudocode excluded.
* The comparison uses the installed Zanzibar donor with SHA-256 `563bef8cc5f8f8cf28112eff44f4e1377e1f012b69f65e3e2e9a04484c497ca7`. The port's converted map hash is `2751a31d21e01ff516f4a4300602e101579a7df59364716e884f8f7c28bfa080`. Shared map provenance does not establish identical assets, shaders, simulation or visible work.
* The saved MCC wrapper configuration contains 1280 × 720, scale 1, VSync enabled and frame-rate limit 0. Only a live trace can establish which title settings actually applied. The port's frame counter and immediate-mode test also differ from a compositor or Steam overlay. A direct comparison would require the same map, camera and movement, player count, graphics mode, resolution, cap, presentation settings, host load and measured interval. Collect presented frames, actual simulation updates and CPU/GPU timings separately. No result above assigns a numerical cost to Proton, asserts an MCC GPU duration or verifies a 1,000 FPS run.
* Evidence links under `build/test-results` refer to local reports. Source line positions for the timed build are pinned by file digests in those reports. Later edits to this checkout can move those lines. No Steam binary or launcher selection change is required for this investigation.
