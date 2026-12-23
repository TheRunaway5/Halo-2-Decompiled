# Local simulation and render preparation

16 December 2026 · Native Xbox TU1.5 gameplay · MCC maps · Vulkan

This follows the [initial two-world implementation](LOCAL_PRESENTATION_WORLD_20261216.md).
That implementation let a game step overlap the renderer after CPU collection.
The display now has a permanent executor. It can build the remaining camera
packets, finish the shadow passes and submit them while the command owner
services audio, accepts native feedback and runs one or more game steps.

## What can run independently

The [local frame loop](../src/gameplay/multiplayer/multiplayer_runtime.cpp)
uses this schedule for eligible offline matches, including split screen and
play on saved Forge layouts. A match needs its own local authority, MCC map,
authoritative body poses, independent command effects and a compatible native
model and particle world. The serial controls, recorded calls, online roles,
editor, Theater, observers, unsupported machines and capture configurations
keep their existing fallback paths. The final screenshot packet deliberately
finishes synchronously.

| Point in a frame | Command owner | Display owner |
| --- | --- | --- |
| Select a completed state | Service the [30 Hz clock](../src/gameplay/multiplayer/local_simulation_clock.hpp), poll SDL, acquire targets and issue a scene with immutable interpolation endpoints. | Retain the presentation world, resources and display history across calls. |
| Admit views | Handle ordered requests such as first-listener ambience. | Install the scene, interpolate WORLD poses, update membership, admit objects and shadows, collect the listeners and complete all native cameras in order. |
| Release | Receive the sealed observations, finish the native audio step, apply validated feedback and reclaim the HUD adapters. | Restore temporary poses, seal observations and signal the command owner. No new command callback is legal on this frame. |
| Run concurrently | Advance gameplay on its deadlines and capture a successor. | Finish admitted geometry, constants, shading, host packets and Vulkan work from pinned data. |
| Join | Resolve success-only frame stamps before the next publication. | Finish lens query and draw ownership against this submission. |

[LocalPresentationExecutor](../src/gameplay/multiplayer/local_presentation_executor.hpp)
keeps the [native execution lane](../src/runtime/native_parallel.cpp) separate
from the pose workers. The display constructs, uses and destroys its own
[world](../src/gameplay/multiplayer/local_presentation_world.cpp). An ordered
callback transports the current arithmetic context and errno. The command
owner can service due ticks during a long draw. A pause or resize can also
join safely. A new scene publication or lens retirement requires a completed
join even if another command has already finished.

The [projection](../src/gameplay/multiplayer/local_scene_projection.cpp)
checks each bank on its owner. The display drains its written pages at seal.
Receipt admission checks the command generation, bindings and mutation
counters. The join checks both banks again. An activation change, replaced
allocation, incomplete view set or stale command invalidates the operation.
A renderer ticket binds one drawable to its actual device and size. SDL calls
and swapchain recreation stay with the command owner.

[Camera batching](../src/gameplay/multiplayer/local_view_batch.hpp) keeps at
most four camera scopes alive. Later native cameras can observe the earlier
WORLD completions. Each deferred packet uses the completion state for its
own camera. Ordered execution preserves secondary views, weather, HUD and
listener order. Particle inputs, muzzle timeline data and effect-only scene
adapters no longer borrow the next command's mutable timelines.

### Why part of the frame is ordered

A freely running simulation could consume the wrong query history. At
`1358A5` the [light view](../src/pstencil/native_tu15_light_view.hpp) reads
`0x4F3CE4` and at `1358BF` it publishes an increment before `14D0E0`.
The [contact traversal](../src/physics/runtime/native_bsp_contact_chain.hpp)
increments that same word at `183A27`. All 380 steps in the earlier
[Zanzibar access trace](../build/test-results/zanzibar-scene-pipeline-20261216/readsetA.json)
touched this address. The [Dune cluster example](LOCAL_PRESENTATION_WORLD_20261216.md)
shows why the current marks must travel with it. Deferred node completion
and the weather/audio random stream also affect the next command.

The independent interval begins **after native admission**. The next
command can finish before CPU preparation finishes. A second display cannot
overwrite the prior display's storage, consume unpublished feedback or
commit a lens stamp for a failed draw. This imposes a real limit on overlap.

## What is retained

* The [unit draw plan](../src/rendering/models/retained_model_draws.hpp)
  carries ordered section selections, source ordinals, material slots and
  stipple inputs. Identical results can be shared. A changed pose can reuse
  the layout and pin its own [skin output](../src/rendering/models/model_world_pose_cache.hpp).
  Gathering can then finish after release. A later pose cannot overwrite a
  pending packet. Tests cover reversed completion and cache eviction.
* [Section selection, node palettes, PRT and lighting](TU15_MODEL_LIGHTING_RETENTION_20261216.md)
  reuse validated inputs. A hit still replays required residency requests,
  native stores and current destination bindings. A [staging guard](../src/runtime/source_runtime_staged_physical_guard.hpp)
  becomes eligible for a bounded write window only after the physical
  ownership transition. The live registry, pins, observation and protection
  checks remain in effect.
* [Secondary shadow admission](native_replacement/SHADOW_COLLECTION_REUSE_20261216.md)
  can return exact rejections, refresh the negative result when sphere
  inputs change and reuse ordered draw plans. The [shadow scene](../src/rendering/shadows/source_shadow_scene.cpp)
  seals the live material, bitmap, phase and receiver decisions. It finishes
  range expansion and draw construction from the sealed packet. A receiver
  mismatch fails the frame. Positive visibility decisions still run live.
  The original split-screen policy disables fixed shadows.
* A complete shadow root is rarely interchangeable. The [earlier MCC and
  TU1.5 comparison](MCC_HALO2_MODEL_COLLECTION_SHADOWS_20261215.md) found only
  eight matching active payloads among 1,027 adjacent same-owner pairs.
  A repeated handle, descriptor list or simulation tick alone cannot authorize
  reuse of an entire view.

## Verification on the release build

The [release build](../build/test-results/zanzibar-scene-pipeline-20261216/pipe17-source.json)
has SHA-256 `f75699a699c0e55e727cb88fac7f0b914a195c4d3e9ad56ae46ff5bc66b93d3b`.
It covers 22,957 engine inputs and 4,847 auxiliary test inputs.
The [rebuild from production source](../build/test-results/zanzibar-scene-pipeline-20261216/proof17-source.json)
after the ordering and sanitizer probes produced the same SHA-256 and
passed the same 41 focused tests. The [previous build](../build/test-results/zanzibar-scene-pipeline-20261216/baseline-source.json)
came from the preceding private-world implementation in the same checkout.

### Proving independence

* The [20 paired scenarios](../build/test-results/zanzibar-scene-pipeline-20261216/matched17.json)
  exercised 1,958 commands, 4,061 displays, 6,212 viewports, 802 audio
  mixes and 2,912,905,184 bytes of command data on the candidate side.
  All matched the serial control. Both sides matched the archived
  [earlier pairs](../build/test-results/zanzibar-world-clock-20261214/matched412.json)
  for script, device, gameplay digests, camera endpoints, command bank
  hashes, captures and audio. This included the full command stream with
  inactive rows. Captures compare the final requested sample of each run.
* In the moving one-view case, 378 of 379 game steps overlapped CPU
  preparation before the renderer call. The final screenshot retains its
  synchronous ordering. Across all 20 cases, 6,181 viewport packets ran
  after release. A step can span both CPU preparation and drawing. These
  instrumented test counts are unsuitable for estimating throughput.
* In a [private ordering build](../build/test-results/zanzibar-scene-pipeline-20261216/hold17-source.json),
  a timed latch forced one side to finish first. The
  [gameplay-first run](../build/test-results/zanzibar-scene-pipeline-20261216/held17.json)
  held 2,192 displays across ten cases. A successor had replaced the issued
  scene on 1,076 releases before host construction resumed. The
  [host-first run](../build/test-results/zanzibar-scene-pipeline-20261216/ahead17.json)
  held command audio and feedback for 1,810 displays across nine cases.
  The host finished without a new command in every held display. Both
  orders matched the archived command streams, gameplay, audio, endpoints
  and final images. No latch is present in the release executable.
* [Repeated samples](../build/test-results/zanzibar-scene-pipeline-20261216/repeat17.json)
  compared the first and ninth sample at a single command in solo and
  two-player runs. The earlier byte stream was an exact prefix of the later
  stream. The images changed while gameplay stayed the same. The longer
  Highplains and Warlock cases also matched their original early prefixes.
* The [validator](../tools/validate_local_presentation_world.py) can require
  the independent executor, packet and listener totals, real overlap on
  the long route, retained model and shadow work, and valid nested host
  timings. It also checks the split-screen shadow policy.

```sh
python3 -B tools/run_test.py --scratch-root "$PWD/.local/test-scratch" -- \
  python3 -B tools/validate_local_presentation_world.py --require-independent \
    --reference-runtime "$BEFORE" --runtime "$AFTER" --maps "$H2_MAPS" \
    --report "$PWD/build/test-results/presentation-comparison.json"
```

Use absolute paths to the two native builds and to the MCC map directory.
The control uses the serial world switch. The performance runs below use
each build's default local world.

### What repeated work disappeared

The [fixed-cadence Zanzibar trace](../build/test-results/zanzibar-scene-pipeline-20261216/workStep17.json)
runs the movement script with two samples per tick and fraction 0.5. It
matched the [earlier trace](../build/test-results/zanzibar-scene-pipeline-20261216/workStep10.json)
for all 379 gameplay digests and the final framebuffer hash. There were
757 displays, 378 reuses of the same published scene and 2,047 shadow
roots sealed for independent completion.

| Work | Observed on this trace |
| --- | --- |
| Unit draws | 894 selections, 403 unchanged results, 469 new poses using a retained layout. The display completed 462 of those after release. |
| Model sections | 31,290 hits, including 14,608 on changed frame stamps. The native owner still made 64,903 ordered residency requests. |
| Palettes | 10,769 hits, including 1,037 secondary passes. |
| Model PRT projection | 477 hits and 621 builds for 1,098 requests, with zero projection refusals. |
| D65C0 conversion | 2,932 hits on changed stamps out of 6,392 attempts. The lighting owner observed 462,599 logical stores and zero refused write windows. |
| Rejected objects | 81,447 negative parent returns. Of these, 13,357 reused exact results and 68,090 calculated a fresh negative using current inputs. |
| Rejected instances | 2,364 exact sphere hits among 14,882 negatives. |
| Shadow draws | 26,215 of 26,554 draws reused the immutable section and pass. There were 26,170 filtered range hits. The draws were still emitted when required. |

The [camera timer check](../build/test-results/zanzibar-scene-pipeline-20261216/rollCheck17-coverage.json)
covers the normal clock and the [script check](../build/test-results/zanzibar-scene-pipeline-20261216/scriptCheck17-coverage.json)
covers finite tick captures. The previous diagnostic cursor carried time
across frames after a command had advanced during a draw. Each handoff now
resets that cursor. The active check bounds the sum of non-overlapping
per-camera work by the current preparation interval. Frame intervals use
a separate renderer clock.

### Additional coverage

The [comparison across 25 maps](../build/test-results/zanzibar-scene-pipeline-20261216/archives17.json)
combines the 20 main cases, [23 additional maps](../build/test-results/zanzibar-scene-pipeline-20261216/maps17.json),
six repeat and extended cases, and [a saved Forge layout](../build/test-results/zanzibar-scene-pipeline-20261216/forge17.json).
The 50 candidate runs reproduced 5,206 commands, 12,444 displays, 16,019
main viewports, 13,602 shadow command banks and 3,406 mixes. The candidate
and control each matched their own earlier evidence. Ordered command
streams totaled 7,495,017,598 bytes per side. The retained reports store
hashes. They exclude raw command banks, full frame dumps and game binaries.

In the [normal-clock check](../build/test-results/zanzibar-scene-pipeline-20261216/live17.json),
Zanzibar ran 125 solo displays and 115 two-player displays. Backwash ran
113 two-player displays with 113 weather changes. These runs used real-time
deadlines. Their checks cover progression, capture validity, viewport
counts, feedback, stamps and command promotion. They do not require equal
simulation progress at unequal wall times.

The [executor and camera tests](../build/test-results/zanzibar-scene-pipeline-20261216/lane-end17.json)
passed 138 independent invocations across GCC, Clang, GCC ThreadSanitizer
and GCC AddressSanitizer with UndefinedBehaviorSanitizer. Each configuration
exercised ordinary and serial worker policies. The [focused ownership tests](../tests/local_presentation_world_tests.cpp)
also reject premature publication, stale feedback and a changed display
binding before retirement.

### Independent controls

The [nine control cases](../build/test-results/zanzibar-scene-pipeline-20261216/references17.json)
compared three routes per configuration against the archived isolated world.
They checked the effects of the switches in the counters and compared
the existing messages separately. For example, the earlier dynamic light
receiver and lens-flare warning is still present. Initial checks that
treated every occurrence of `unavailable` as a failure also caught successful
zero counts. Those preliminary runs stay outside the accepted set.

* [Forced fresh selection](../build/test-results/zanzibar-scene-pipeline-20261216/freshAssets17.json)
  set 14 controls covering unit draws, sections, poses, lighting, shadows,
  packet completion and physical write guards. Movement, effects and
  two-player audio agreed with the earlier execution.
* [Inline preparation](../build/test-results/zanzibar-scene-pipeline-20261216/inlineAssets17.json)
  covered movement, audio and two-player firing.
* [Earlier ordering](../build/test-results/zanzibar-scene-pipeline-20261216/orderedAssets17.json)
  put the host before the step, kept listeners inline and interleaved the
  local cameras. Audio, two-player audio and four-player rendering agreed.

### Concurrency diagnostics

An [instrumented build](../build/test-results/zanzibar-scene-pipeline-20261216/race17-source.json)
covered [43 translation units](../build/test-results/zanzibar-scene-pipeline-20261216/race-units.json).
The rest of the engine and the Vulkan drivers were outside this build's
instrumentation. These experiments used a fixed display cadence. They are
separate from the RTX hardware benchmarks.

* ThreadSanitizer reported a [startup lock order](../build/test-results/zanzibar-scene-pipeline-20261216/raceInitial17.json)
  before the first display. An [isolated reproducer](../build/test-results/zanzibar-scene-pipeline-20261216/mutex-startup17.json)
  linked the same [native synchronization code](../src/platform/native_synchronization.cpp)
  with one thread, one uncontended mutex and no game or renderer.
  It produced the same warning. The wait takes the shared operation gate
  before the native mutex. Release enters the shared gate while owning the
  mutex. The native reproducer, mutex tests and continuation tests completed
  normally. No deadlock was observed. The diagnostic remains open.
* The hardware driver did not complete the earlier [instrumented startup](../build/test-results/zanzibar-scene-pipeline-20261216/raceDebug6.json).
  With six lavapipe workers and interception restricted to instrumented
  modules, [solo](../build/test-results/zanzibar-scene-pipeline-20261216/raceSolo17.json)
  and [four-player](../build/test-results/zanzibar-scene-pipeline-20261216/raceQuad17.json)
  runs completed 193 frames and 97 commands each.
* Enabling interception in uninstrumented modules with lock-order detection
  disabled exposed a separate [driver warning](../build/test-results/zanzibar-scene-pipeline-20261216/raceMemory17.json).
  A [serial control](../build/test-results/zanzibar-scene-pipeline-20261216/raceLvpControl17.json)
  reported the same mutex destruction and lock pair at
  `libvulkan_lvp.so+0x6c3438` and `+0x2780cd` before any display.
  These observations do not establish the underlying cause.

The [follow-up memory checks](../build/test-results/zanzibar-scene-pipeline-20261216/race17-summary.json)
used `LP_NUM_THREADS=0` and `detect_deadlocks=0` with interception active
in uninstrumented modules. The [one-player](../build/test-results/zanzibar-scene-pipeline-20261216/raceSingleZero17.json),
[two-player](../build/test-results/zanzibar-scene-pipeline-20261216/raceLvpZero17.json)
and [four-player](../build/test-results/zanzibar-scene-pipeline-20261216/raceFourZero17.json)
runs completed 507 displays with 252 overlapping commands in total.
ThreadSanitizer reported no memory race on those runs. Both 193-frame
cases matched their six-worker command digests and final captures.
This does not exclude races on other schedules or code outside the
instrumented files.

### CMake coverage and fixture provenance

All [134 selected tests](../build/test-results/zanzibar-scene-pipeline-20261216/selected17.json)
passed in the [release validation run](../build/test-results/zanzibar-scene-pipeline-20261216/full17a/tests.log).
This includes the 41 focused tests. The count uses exact CTest names,
including the two `declared-actions` suffixes with hyphens. A first
name parser skipped those two passing rows. The [full build record](../build/test-results/zanzibar-scene-pipeline-20261216/full17a-source.json)
ties the selection and runtime to the production source inventory.

An earlier [validation attempt](../build/test-results/zanzibar-scene-pipeline-20261216/full17/tests.log)
passed 125 of the 134. Nine fixture loads refused a linked path in the
temporary source tree. Staging [33 verified regular files](../build/test-results/zanzibar-scene-pipeline-20261216/verified-assets.json)
(2,416,406,150 bytes) inside the private tree fixed the path condition.
The loader and its path checks stayed unchanged.

The depth consumers used a [new Lockout camera bank](../build/test-results/zanzibar-scene-pipeline-20261216/full17a-camera.json)
captured with this release at tick 61, 640 × 480, entry `40E80`.
Its entry state and ABI digest matched the selected earlier fixture.
The 60,318,366-byte bank had a different full memory hash. The check
establishes the matching ABI and tested consumer behavior only.

### Delayed displays and skipped drawables

A [private instrumented copy](../build/test-results/zanzibar-scene-pipeline-20261216/stress17b-probe.json)
held the CPU packet for 205 ms immediately after release and before shadow
completion on displays 12, 32 and 51. The command owner also received a
synthetic resize notification during submission, and requests 10, 11 and 41
received a zero drawable. The [checked runs](../build/test-results/zanzibar-scene-pipeline-20261216/clock17.json)
count only steps that **started and finished inside** the hold while a
submission was in progress.

| Players | Requests | Displayed | Viewport packets | Steps inside the three holds | All steps |
| --- | ---: | ---: | ---: | --- | ---: |
| 1 | 68 | 65 | 65 | 6, 6, 6 | 103 |
| 2 | 69 | 66 | 132 | 6, 7, 6 | 108 |

Both cases deferred one resize. All six holds advanced gameplay while
CPU preparation was blocked. Both produced valid 1080p captures. A
[first checker](../build/test-results/zanzibar-scene-pipeline-20261216/pressure17b.json)
expected the three skipped requests to increment the display sample
count. The [loop](../src/gameplay/multiplayer/multiplayer_runtime.cpp)
records `view_samples` at clock selection, then tests the drawable, then
samples the selected scene. The corrected checker distinguishes these
events. It also checks the number and position of the skipped requests,
the entire command sequence and every completed viewport. Both runs
used the same private executable.

The [restored release](../build/test-results/zanzibar-scene-pipeline-20261216/restore17-source.json)
reversed every private probe substitution and matched the original
production executable byte for byte. The [evidence summary](../build/test-results/zanzibar-scene-pipeline-20261216/evidence17.json)
checks the runtime identities, the 90 changed inputs, the 50 comparisons
and the CMake selection. The launcher selection remained at
`9e9ba5c22fa6f54c7923a031c5bde8d2604fe68ec6ed3c8f8246db20c1805328`.
The benchmark compares two private builds. It does not compare that
launcher selection or measure Halo 2 inside MCC.
