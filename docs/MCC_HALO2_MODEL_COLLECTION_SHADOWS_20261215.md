# How Halo 2 in MCC collects models and renders shadows

15 December 2026 · Steam Halo 2 x64 · comparison with the original Xbox TU1.5 path in the Vulkan port

**MCC retains the main draw list and rebuilds a separate list for each admitted shadow.** The code keeps an owner cache, per-view model choices and a small shadow history. It reuses one palette across a model’s selected sections. For each projected shadow that passes its visibility tests, MCC starts a secondary collection, edits its caster and receiver flags, appends draw records, culls that suffix and builds pass lists. The traced code supplies no evidence of reusing a finished map across owners or frames.

For the Vulkan port, the practical target is the repeated CPU work inside those collections. On a moving Zanzibar run, model collection alone consumed almost the entire **1.667 ms** frame budget for 600 FPS. The priority sort was a small fraction of that work.

> **16 December update.** The port timings and suggested changes below describe the earlier build. The [local presentation world](LOCAL_PRESENTATION_WORLD_20261216.md) now keeps the presented pose, spatial changes and secondary views in a separate native world on the eligible local path.

## What the measurements say

The [moving test](../build/test-results/zanzibar-world-clock-20261214/gate204-motion-1080.json) used three uncapped runs of the same private Release executable, 4,003 measured intervals, Original graphics, one player, 1920 × 1080, RTX 5080, a hidden X11 window and immediate presentation requested. Timers overlap. Subrows in model collection are included in its duration.

| Measured on the Vulkan port | Mean time per presented view |
| --- | ---: |
| Renderer start to next start, 133.41 FPS | 7.496 ms |
| Model collection | 1.664 ms |
| ↳ Object shadow selection | 0.048 ms |
| ↳ Processing the selected shadow roots | 0.679 ms |
| ↳ Main commands | 0.346 ms |
| ↳ Main draws | 0.060 ms |

A separate [fixed-cadence diagnostic](../build/test-results/zanzibar-world-clock-20261214/gate204-long.json) reached tick 380, with 379 main views, 1,117 shadow volume tests and 1,032 admissions. That is **2.72 admitted secondary views per main view**. The following timings include diagnostic overhead. They identify where work repeats. They cannot be subtracted from the uncapped interval.

| TU1.5 call | Calls | Aggregate | Per main view |
| --- | ---: | ---: | ---: |
| `333F0` object candidates and history | 379 | 20.868 ms | 0.055 ms |
| `134C00` secondary visibility and contents | 1,032 | 77.260 ms | 0.204 ms |
| `168900` secondary queue policy | 1,032 | 1.312 ms | 0.003 ms |
| `136230` dynamic model append | 1,032 | 100.831 ms | 0.266 ms |

The native culling counter at `44710` recorded 1,411 calls, consistent with 379 + 1,032. The secondary call site recorded 1,032 native and zero reference entries. Direct World dispatch can still enter other functions. The `40E80` packet counter covers multiple uses. The 136 calls to `31570` include light visibility work and cannot be counted as 136 additional projected shadows. The diagnostic compared the same inputs, command banks and image against the checking path.

### What repeated on the actual Zanzibar route

I instrumented [a private copy of the port](../build/test-results/zanzibar-world-clock-20261214/diag237b-cmd.json) for one moving, single-player run at tick 380 with a 0.5 presentation fraction. I recorded inputs and outputs from the live model builder, the shadow scheduler and each subsequent root. The [instrumented run](../build/test-results/zanzibar-world-clock-20261214/diag237b-long.json) matched the [uninstrumented run](../build/test-results/zanzibar-world-clock-20261214/gate223-long.json) on the input script, the 109,788,215-byte main and light command trace including transparent storage, and the final image. Neither run had the [separate shadow trace switch](../src/rendering/world/source_bsp_effect_lights.cpp#L823) enabled. The shadow comparisons below use bytes recorded independently by the diagnostic. These are workload counts. The timing runs exclude this instrumentation.

* **Scheduling.** In 379 views, the port produced three candidates 363 times, two candidates 12 times and one candidate four times. The preference for four never restricted this group. Byte 3 was nonzero on 628 of 1,117 inputs. The output included all 1,117 rows. For all 378 consecutive transitions, the final table of one view was the initial table of the next.
* **Visibility.** The main camera rejected 85 of the 1,117 volumes. All 85 were at rank 1. Every admitted root produced both ordered lists. There were three admissions in 284 views, two in 89, one in two and none in four. The resulting 11,553 Generate and 1,798 Apply descriptors count ordered CPU records. They cannot be used as GPU draw counts.
* **Collection.** The 1,032 admitted shadow queries reached the model builder 7,058 times, all in mode 2 with world geometry forced. Of those, 4,608 visits referred to an owner already visited outside the shadow roots during the same render serial and view. Of the 6,925 successful model slots, 4,911 reused an existing geometry token (70.9%) and 2,014 took the palette-build path. Each reused token was traced to a prior build for the same owner, frame and view. First-person geometry has a separate exception outside these roots.
* **Decision replay.** For each of 379 original input tables and candidate lists, both MCC and TU1.5 reproduced the merge table, final history, count and every ranked row byte for byte. For the 15,631 LOD decisions across all passes, I replayed the 9,874 distinct sets of effective metric, thresholds, view and prior selection. Both originals matched the integer result and transition fraction for every invocation. Supplying no prior history would have changed 987 uncapped integer choices, including 806 shadow choices. The caller [limits the result](../src/rendering/models/source_model_admission.cpp#L133) before requesting a mesh. All 538 raw shadow choices of 5 became requests for 4, so those counts cannot tell us how often final meshes would change.

The [combined results](../build/test-results/mcc-local-frames-20261215/diag237b-schedule.json) include counts by rank and model path. A [separate capture with only the scheduler instrumented](../build/test-results/mcc-local-frames-20261215/diag234-schedule.json) gave the same scheduler results. Both used **port inputs**. Neither tells us how many models a running MCC process would send to these functions.

#### What can safely be reused

Within a single main view, the retained main units, override slots and active main arena words matched the first admitted root on **all 657** subsequent admissions. Across adjacent views there were 1,027 pairs for which the same owner had a shadow in both. The narrower the comparison, the easier it is to mistake unchanged indices for unchanged draw data.

| Data compared for the same owner across adjacent views | Identical pairs out of 1,027 |
| --- | ---: |
| Ordered Generate and Apply descriptors | 1,004 |
| Active secondary range arena | 952 |
| Secondary units, their override slots and active secondary arena | 448 |
| Both active command banks, including headers | 340 |
| Main units, their override slots and active main arena | 29 |
| All of the above together | **8** |

Even those eight comparisons omit live palette contents, shader inputs, vertex data and shadow pixels. Keep the stamp and resource checks. Reusing a completed shadow solely because the owner and sorted descriptors match would have insufficient evidence on at least 996 of these pairs.

### Which work costs time in the port?

Three [fixed-script captures](../build/test-results/zanzibar-world-clock-20261214/diag241-long.json) enabled the separate projected-shadow trace. The previous build (`gate223`), the native lighting build (`gate227`) and the [instrumented copy](../build/test-results/zanzibar-world-clock-20261214/diag241-cmd.json) agreed on the script, the **329,791,007-byte combined command trace** including shadows and the final frame at tick 380. This checks the recorded bytes. It does not compare every shadow-map texel at every tick. With the extra trace and checks active, [shadow work](../build/test-results/zanzibar-world-clock-20261214/diag241-times.json) averaged 1.302 ms after discarding the first 60 views.

For the cost estimate, I removed the trace and validation flags and [timed the same source files](../build/test-results/zanzibar-world-clock-20261214/time244b-cmd.json) during normal movement at 1920 × 1080. The [timing probe](../build/test-results/zanzibar-world-clock-20261214/time244b-motion-times.json) accumulated monotonic-clock differences in memory and wrote out the totals at shutdown. Its sampled window covers 1,349 views. The [engine's own window](../build/test-results/zanzibar-world-clock-20261214/time244b-motion-1080-optimized-timed.json) covers 1,352 frames at ticks 60–359 and gave 1.589 ms for collection and 0.665 ms for shadows. These measurements include timer overhead. They are separate from the paired build benchmarks.

| Work per moving view | Mean, ms | Median, ms | 95th percentile, ms |
| --- | ---: | ---: | ---: |
| Model collection and light preparation | 1.581 | 1.442 | 2.630 |
| All projected roots within that work | 0.664 | 0.657 | 0.940 |
| Secondary model append, `136230` | 0.230 | 0.218 | 0.443 |
| Secondary visibility, `134C00` | 0.191 | 0.196 | 0.239 |
| Shadow command production | 0.065 | 0.063 | 0.087 |
| Completed-root callback and teardown | 0.068 | 0.067 | 0.095 |

The first two rows include the rows below them. Append and visibility together account for 63.5% of the measured projected-root time. The probe saw 4,004 candidates and 3,697 secondary queries. Within append, the model builder itself averaged 0.092 ms per view, including 0.036 ms for node-bank work, 0.028 ms for lighting and 0.008 ms for resource selection. Caching only the section choice cannot recover the entire append cost. The main builder spent 0.106 ms per view on lighting alone. This is the port's workload. A matching camera and live timing trace would be needed to assign any of those milliseconds to MCC.

## How to read the traces

All MCC addresses below are hexadecimal RVAs relative to `180000000`. Field offsets, strides and flags are hex. Numeric counts, dimensions and layer numbers are decimal. Function names in the descriptions express their observed role. The installed `halo2.dll` SHA-256 is `de65b4f4fdbf3f0a5eab7431fe530da17dd815599182dfd6ae9b7e21cf171946`. Xbox addresses are PCs in the TU1.5 XBE, SHA-256 `21b207e7efdacaf6124a0822837f8be570766a42505057f7fd2d2ba8f409c4fd`. The comparison is structural. Field layouts differ between the two executables.

| Path | Entry and view setup | After visibility |
| --- | --- | --- |
| Main, mode 0 | `7E30D0 → 7DECC0`, then `7DED5D → 707F50` | `7DEE0B → 7EDCE0`, `7DEE10 → 7F1610`, then `7E24DE → 7EEF40` |
| Projected object shadow, mode 2 | `7E270A → 7EB210 → 7EA5A0`, then `7EAC26 → 707F50` | `7EAC37 → 9EEDD0`, `7EAC43 → 7EDCE0`, `7EAC48 → 7F1610`, conditionally `7EACDD → 7EEF40` |
| Per-light, mode 1 | `7E2727 → 7EB4D0`, then `7EB87B → 707F50` | Light-specific flags, `7EB957 → 7EDCE0`, `7EB95C → 7F1610`, then `7EB9A1 → 7E9E50` |

## What survives a view

| State | Lifetime and invalidation |
| --- | --- |
| Visibility and duplicate suppression | One collection. `707F50` selects main `15FE020` or shared secondary `1600B30`. It records a possible main link at `+2AF0`, handles the camera array at stride `1BC`, resets queues `+10/+18/+20/+28` and clears the previously used range. `708332 → 8D7600` advances a generation before `70833F → 707520`. |
| Per-owner render state | A 256-entry table created by `7E53E0`, `110` bytes each. `7E3BE0` checks full owner identity, tracks use and can evict. The row contains a context at `+48`, four LOD bytes at `+C8` and four 16-byte permutation rows at `+CC`. |
| Object lighting | Independent serial, motion and age gates in `7E3EE0`. The [frame comparison](MCC_HALO2_ZANZIBAR_FRAME_PATH_20261215.md) describes the different age thresholds in MCC and TU1.5. |
| Matrix palette | The arena is 256 KiB. `7E164F` and `7E19EF` reach `973EA0` to reset its cursor before views. Multiple sections and passes can consume the same handle. A repeated collection can allocate again. |
| Draw bank | At most 850 rows of 48 bytes at `1662530`. `708A36 → 7EE000` clears the counts in main mode. A secondary view resets the active count at `166C490` to the preserved main count at `166C494`. `7F1610` starts at that prefix for secondary work. |
| Shadow history | Separate, per-view tables for object and light candidates. Only the identity, ranking and fade state are retained there. The tables contain no shadow image. |

## One model, from a cluster sighting to a packet

1. **Find it once for this query.** In `7098C0`, `8DBE50` tests the generation. An accepted queue insertion through `72BA70` stamps the owner through `8D75E0`. Other cluster sightings can merge flags and a four-word cluster mask. `709D40` can consult the main membership for a secondary test. The main and secondary bounds use different fields, `+30/+3C` and `+50/+5C`. Replaying the main list alone loses that distinction.
2. **Visit the appropriate owners.** `7EDCE0 → 708A10` appends clusters, instances and dynamic objects. `7090B0` moves certain PRT-bearing models earlier, then calls `708D90`. A first-person result in mode 1 can trigger another visit to the same index with the forced-world argument set. Mode 2 directly takes the world route. `7E30D0 → 7E5430` has already prepared up to four first-person models.
3. **Choose sections and inputs.** `708FE8 → 7EC100` resolves the owner and model. `7EC700 → 7EBC50` uses prior view LOD for hysteresis. `7E4970` can take the prepared first-person matrices or retrieve world nodes through the transform and interpolation helpers `722CB0` and `8D6590`. `7EBE00` checks section residency through `94E7E0` and can fall back to prior permutations. Calls at `7EC383` and `7EC3C1` show the initial selection and possible retry at the prior LOD.
4. **Build a usable palette.** `7EC476 → 973DE0` allocates, `7EC4FD → 973E40` resolves and `7EC531 → 9EE410` builds and remaps CPU matrices. The eligible world branch stores a handle at context `+10` and `(view << 30) | (serial & 0x3fffffff)` at `+14`. A write to the stamp is insufficient evidence for a cache hit. On the paths examined, neither the selector nor the later context binder `95AA30` uses that stamp to skip allocation. PRT also has a separate side table at `18716C8`.
5. **Reuse across sections.** `708380 → 706FC0` iterates the selected model sections. `707313 → 7ED850` passes the same model handle and context to each accepted section. The draw record carries the context at `+0`, the handle at `+20` and an ordinal in the low four bits of `+24`. `9786A0 → 978EE0` and `7F2A90` use the handle directly. `953C60` supplies three vector rows per matrix starting at vertex constant row 50 on the multi-matrix route. This establishes the upload path. It does not identify every shader operation.
6. **Distinguish an overlay from a child.** `708380` can recurse with a copy of an already selected wrapper for additional flag combinations. The object child chain uses `+10` followed by sibling `+C`, and can call selection again at `70899B`. A cache keyed only by root owner would collapse those different cases.

The [TU1.5 geometry builder](../src/rendering/models/source_model_build.cpp#L94) already checks a reuse candidate against the exact token, stamp and selected resources. The [original cache trace](SOURCE_RENDER_CACHE_PARITY.md) shows the `4B775` candidate and `4B801` invalidation. Keep those checks, including the first-person exception. The evidence does not justify transplanting MCC cache layouts into the Xbox memory image.

### Does a matching stamp actually save a palette build?

The [allocation experiment](../build/test-results/mcc-local-frames-20261215/palette-allocations.json) executes the decision and allocation instructions after supplying resource outcomes. It includes the actual node counters `9EEA80` and `13A130`, the MCC size function `9EEB70` and allocator `973DE0`, and the Xbox inline allocation. It stops at the matrix builder, at reuse, or at omission. No resources were streamed and no GPU draw was executed.

For this eight-node example, both formulas use 68 + 8 × 48 = **452 bytes** per allocation. A valid context and the previous LOD are available. The two calls in each frame have identical model, view, selection and region inputs.

| Visit | MCC cursor after call | TU1.5 cursor after call | Reached the matrix builder |
| --- | ---: | ---: | --- |
| First, frame 58 | 452 | 452 | Both |
| Same model again, frame 58 | 904 | 452 | MCC |
| First, frame 59 | 1,356 | 904 | Both |
| Same model again, frame 59 | 1,808 | 904 | MCC |

MCC calls its allocator at `7EC476` before publishing the handle and stamp at `7EC4C5–7EC4D0`. On this path an earlier matching stamp still led to `7EC531 → 9EE410`. On Xbox the test starts at `4B765`. A candidate survives `4B7F1` only if the resource result keeps the region and requested LOD. With an ordinary world model, `4B865` then branches around allocation and the call to `13A2E0`. A first-person model can have the reuse flag set and still build nodes. The live port trace recorded 56 such cases. This is why the total number of reuse flags is greater than the number of allocations avoided.

Across [1,353 controlled visits](../build/test-results/mcc-local-frames-20261215/palette-allocations-replay.json), the [port allocator](../src/rendering/renderer/source_render_cache.cpp#L124) matched TU1.5 on candidate status, action, cursor, accepted token and resulting context. The cases cover different views, frames, capacity limits, LOD changes, missing priors, first-person state and region changes. These are controlled paths within a model visit. They cannot establish the frequency of visits or cache hits before the measured block in MCC.

### How the two engines choose detail

I replayed [3,618 identical inputs](../build/test-results/mcc-local-frames-20261215/model-lod.json) through MCC `7EBC50`, Xbox TU1.5 `4C440` and the [native choice and hysteresis functions](../src/rendering/source_geometry_lod.cpp#L25). **All three agreed on the integer LOD and every bit of the transition fraction.** The original instructions ran under Unicorn. Both original lookups used a real cache-hit path with synthetic records. The MCC chain was `7E4B30 → 7E3BE0 → 8D7000 → 76B320` and the TU1.5 chain reached `3DDC0`. The [replay](../build/test-results/mcc-local-frames-20261215/model-lod-replay.json) includes an optimized GCC check and a Clang ASan/UBSan check of the native functions. It takes the 258 input rows from the retail fixture and adds 3,360 boundary and invalid-bank cases. The Xbox code executed here is TU1.5.

The fallback thresholds are 10, 8, 6, 4, 2 and 0. An eligible model can supply its own descending thresholds. Both routines compare the metric to them and compute a fraction within the selected interval. If the previous LOD was one higher, a fraction below 0.8 preserves it. If it was one lower, a fraction above 0.2 preserves it. **The prior byte changed the uncapped integer result in 508 of 3,103 cases with a prior value.** A cache keyed only by distance and model can give the wrong answer.

The caller applies another limit. I ran MCC `7E1430` up to its tail jump to `95E8C0` and the Xbox policy function `2C470`. The inputs to these functions have different meanings.

| Policy input | Ordinary maximum | Coverage multiplier | Secondary scale | Effect scale | Object shadows |
| --- | ---: | ---: | ---: | ---: | --- |
| MCC setting 0 or 1 | 4 | 1 | 1 | 0.85 | Enabled |
| MCC setting 2 | 3 | 0.8 | 0.5 | 0.3 | Disabled |
| Xbox one player | 4 | 1 | 1 | 0.85 | Enabled |
| Xbox two or three players | 3 | 0.8 | 0.5 | 0.3 | Disabled |
| Xbox four players | 2 | 0.7 | 0.25 | 0.25 | Disabled |

The six feature bytes also agree for the two single-player defaults. They differ between MCC setting 2 and Xbox two or three players. At `7EC8FA` and `4BE42`, flag `40` in the model result selects a limit of 4. A separate owner flag can force 5. The [native admission path](../src/rendering/models/source_model_admission.cpp#L122) implements those exceptions. Identical choices on common inputs leave room for different cameras, metadata, previous values, resource availability or user settings to produce different workloads.

### What happens inside a sphere test

Four call sites in the cluster walk (`7075FD`, `707641`, `707840`, `707880`) reach `7098C0`. For an unstamped object, `7099B4 → 709D40` can choose a cluster frustum test at `709DBD → 79A380`. That routine walks the groups at a stride of 26 bytes per position, then indexes 264-byte frustums and calls `79A404 → 7BB590`. A fully contained result stops further classifications for that sphere. There is a separate sphere overlap branch and a separate membership check. This is why the number of object admissions need not equal the number of frustum tests.

The `7BB590` leaf takes the frustum pointer, center pointer and radius directly. It loads each center coordinate into an SSE register on demand. A sphere can fail any of six checks against the axis bounds before the first plane calculation. All six planes can reject it. Only planes 0, 1, 2, 3 and 5 participate in the final containment check. Codes 0, 1 and 2 mean outside, intersecting and contained. TU1.5 uses the same rule through `135C02 → 135970`, `1359B1 → 167EF0`, `167F40 → 184690`.

**Arithmetic order matters.** MCC sums the plane products as (Y + X) + Z. The Xbox routine computes (Z + Y) + X. In [20 synthetic tests of the original instruction bytes](../build/test-results/mcc-local-frames-20261215/sphere-frustum.json), both yielded identical codes for six axis rejections, six plane rejections, six plane intersections and one interior point. The fifth plane alone returned 2 in the intersection series. In the last case, with center (128, −128, 0.8660274), radius 0.5 and first plane normal (0.57735026, 0.57735026, 0.57735026) at offset zero, MCC got 0.50000113 and returned 0. TU1.5 got 0.5 and returned 1. This uses Unicorn, round-to-nearest and isolated, unmodified function bodies. It demonstrates a boundary condition, without establishing its frequency on Zanzibar.

I also took the [20,733 calls](../build/test-results/zanzibar-world-clock-20261214/sphere-live-diag242.json) that reached the sphere classifier from `167F40` during the fixed Zanzibar route. The [probe](../build/test-results/zanzibar-world-clock-20261214/diag242-cmd.json) combined `gate227` with the checked input spans from `gate229`. Its [combined shadow trace and final image](../build/test-results/zanzibar-world-clock-20261214/diag242-long.json) match the other three captures above. I preserved the exact center, radius, box, planes and MXCSR from each invocation, rebased the data pointers and ran both original functions under Unicorn. There were 13,778 distinct inputs. **All 20,733 results agreed** with the live port, including 12,747 outside, 4,674 intersecting and 3,312 contained. The preceding rounding example did not occur here. This sample cannot establish how MCC generates its own inputs.

The [port's classifier](../src/rendering/native_tu15_sphere_frustum_abi.hpp) now checks whether the 120-byte bounds and plane region and the 12-byte center can both be read without callbacks. When they can, it reads individual floats from those spans using the same [TU1.5 classification algorithm](../include/halo2/native_tu15_sphere_frustum_kernel.hpp). It still performs the real return-address read. If an observer needs the intermediate instructions or either input cannot be proved safe, it retains the ordered reads. This keeps the arithmetic, faults and registers that the Xbox path exposes.

## Which shadows get through

### Candidate production and history

`7EB210` reads the main object queue at `+20`. Its input filter 0 admits all flags, filter 1 requires `4000`, and filter 2 requires `8000`. These filters are a separate argument from the view mode. The producer accepts up to 32 eligible candidates. It does not rank an unlimited population before applying the input limit.

* `7EB41C → 7E4D30` checks body flags, shadow policy and object type. The ordinary distance route is available for policy 2 or policy 0 with object type 0 or 1. `7EBA40` includes a cutoff, a transition spanning seven radii and a 0.095 cutoff on the decreasing factor. Further branches use time since death, camouflage, a parent fallback and blocking tests. `7E4EC3` subtracts the recorded death tick before the time conversion.
* Each 20-byte candidate carries priority data, full identity at `+4`, owner at `+8`, requested fade at `+C` and projected coverage at `+10`. `7EB45A` enables the FOV and viewport adjustment at `7EB496 → 7E0840`. The priority byte comes from `7E4C20`. The producer clears bytes 1 and 2. A later branch reads byte 3, whose incoming value cannot be assumed to be zero.
* `7EB387 → 7F6FE0` updates the table at `1660C70 + clamp(view, 0, 3) × 484`. It matches full identities, refreshes the observed fields and last-seen serial, removes stale entries by swapping in the tail, and initializes new records at the requested fade with zero slope. Each 36-byte row has slope, current fade, last seen and creation serial at `+14/+18/+1C/+20`. The count is at table `+480`.
* `7EB3A2 → 7F7400` receives **4** and **0.005f**. When ranking is enabled, it handles priority groups, signed owner ordering and adjacent duplicates, then prioritizes projected coverage. On the active update path, lower-ranked entries lose 0.005 from their slope each invocation. Preferred entries below their request gain 0.005. Current fade advances by the resulting slope, clamped to the requested range. Hold, duplicate, saturation and bypass branches matter.

**Four marks the preferred group. More than four can still draw.** The scheduler keeps the previous slope when an object changes rank. A newly promoted object can keep fading for several updates before its opacity recovers.

I ran [523 synthetic updates](../build/test-results/mcc-local-frames-20261215/shadow-schedule.json) through the installed MCC and TU1.5 instruction bytes under Unicorn and the port’s [native merge](../src/rendering/shadows/native_tu15_shadow_record_merge.hpp), [scheduler](../src/rendering/shadows/native_tu15_shadow_schedule.hpp) and [sort](../src/rendering/shadows/native_tu15_record_sort.hpp). The inputs covered every list length from 0 to 32, repeated owners, identity changes, flags, pauses, ties and serial wrap. All three matched on the complete 1,156-byte history immediately after the merge and again after ranking, the returned count and all 7,354 active output rows. The native scheduler called the real sort 980 times. These checks compare data at the selection boundary. Each game chooses its inputs and tests the output separately.

The [scheduler replay](../build/test-results/mcc-local-frames-20261215/shadow-schedule-replay.json) reproduces the pinned data with GCC and with Clang address and undefined-behavior sanitizers. In the example below five distinct owners request full opacity. All flags are zero. The table follows the same owner in two runs. In the second run its projected coverage rises to first place at update 6. Values are rounded to three decimal places.

| Update | Remains fifth | Moves to first at update 6 |
| ---: | ---: | ---: |
| 1 | 0.995 | 0.995 |
| 2 | 0.985 | 0.985 |
| 5 | 0.925 | 0.925 |
| 6 | 0.895 | 0.905 |
| 10 | 0.725 | 0.875 |
| 11 | 0.670 | 0.880 |
| 17 | 0.235 | 1.000 |
| 18 | 0.145 | 1.000 |
| 19 | 0.050 | 1.000 |
| 20 | 0.000 | 1.000 |

The first run returned five rows on every update, even after the fifth reached zero. Setting the fourth flag byte instead kept that row at 1.0 until the flag was cleared. Each step represents one scheduler invocation. The rate at which a particular view invokes the scheduler determines how long the fade lasts on screen.

Ghidra inferred a void return for `7F7400`. The actual loop at `7F7C4F–7F7C9D` copies the retained rows, advances the two pointers by 36 and 20 bytes, replaces the outgoing fade with the current fade, reloads the count into EAX and returns. `7EB3AF` sign-extends EAX, and `7EB3C9` calls `7EA5A0` while walking that count. Even an output row with zero fade can arrive at the next routine.

The [Xbox producer](../src/rendering/shadows/native_tu15_shadow_casters.hpp#L219) pushes the very same float bits `3BA3D70A` at `33594`, the value 4 at `33599`, then calls `4AC20` at `3359D`. The [live selector](../src/rendering/shadows/source_live_shadow_selection_tu15.cpp#L102) preserves the uncleared caller scratch and a per-view history of the same size. [TU1.5 selection](../src/rendering/shadows/source_shadow.cpp#L340) also retains lower-ranked objects as they fade.

### What each retained object still has to pass

`7EA5A0` reevaluates owner fade and multiplies it by the history value. It checks for a root owner, the graphics gate at `165C4E0`, and a hierarchy test at `7E4CD0`. In the ordinary projected branch the additional cached factor must be positive and the combined opacity must exceed 0.09. After transforming the bounds, `7EAB2D → 799A60` can reject the volume against the main camera. Only surviving objects proceed to the secondary query. This explains why selecting a candidate and rendering a shadow have different counts.

### The type-12 exception

A type-12 owner (a creature in the [TU1.5 type table](../src/physics/runtime/native_tu15_player_action_systems.hpp#L134)) takes a separate route. The [comparison of both binaries](../build/test-results/mcc-local-frames-20261215/alternate-creature-shadow.json) covers the MCC tail through its return at `7EB051`, including the two leaf transforms, and the corresponding Xbox code. This is separate from object shadows using the two projected targets.

* **MCC** tests the object type at `7E4FF7` and branches at `7EA693`. State setup can be reused via `165FA58/59`. With combined opacity above 0.05, `7EAF43 → 75B850` tests from the sphere center in direction (0, 0, −1) with mask `04800001`. On a hit, `72AB60` builds a basis from the owner's forward and up vectors. The loop at `7EAFA0` transforms four corners with half-size 0.35 × radius, adds the hit point and offsets Z by 0.001. Its only calls after the hit test are the two matrix helpers. Neither helper submits a draw. The loop exits directly to register restoration and return. State setup before the query can still have effects.
* **Xbox TU1.5** publishes the type test at `3DACD..3DADB`. `323D3 → 32A1E` can run setup at `32AB0` and calls `32CD0`. The direction, mask, opacity, radius multiplier and offset match. The Xbox success path goes further. It writes a begin command with value 8 at `33134`, a color and four pairs of texture coordinate and position commands, then calls `405560` to write the end command. This shows command generation. It does not establish final pixel coverage.
* **Vulkan port** takes an early [local_light exit](../src/rendering/shadows/source_live_shadow_roots_tu15.cpp#L56). It did not take that exit in the counted [tick-380 run](../build/test-results/zanzibar-world-clock-20261214/gate213b-long.json). All 1,117 entries at `3D7E0` reached `3DC80` and the ordinary volume test, of which 1,032 were admitted. The same counts occurred in the earlier build. This difference matters for a future creature test and cannot explain this sample’s CPU cost.

### Building the secondary list and applying it

1. `707F50(2, …)` uses the secondary storage and links to the main view. `9EEDD0` rewrites the queue. On the traced arguments it can clear `1000` for the selected owner and `2000` for other objects. It can clear both. `709670` maps these two flags to draw bits 2 and 4. `708D90` can still enter model selection with both bits clear. That rules out assuming every zero-bit owner can be skipped with no side effects.
2. `7EDCE0` appends records and `7F1610` computes subpart visibility for the new range. With a positive cluster count, the renderer sets `165C4D4` to `14` hex, prepares the projected inputs through `976BF0` and `977540`, and calls `7EEF40`. This resets the secondary packet lists. The owner traversal `7EFF80` also visits children and siblings. Its `93EB80` handler gates linked entries by `2000` in mode 2 and `1000` in mode 1. Another handler, `7EF7B0`, only processes its attachment groups in mode 0.
3. `7F2320` can reject a whole part when the subpart test is active and there is no overlap. `7EE5F0` routes surviving work. Bit 4 can reach the caster list `186D4B0` and bit 2 the receiver list `186D490`. Both can be set. The extra insertion through `7EE99C → 7EF700 → 7F3200` precedes the ordinary insertion at `7EEA43`. The two pass lists do not duplicate a single unfiltered draw stream.
4. `7F33F0` returns true for an **absent** bit in the mask at `+8`. The two jumps at `7EAD05` and `7EAD09` skip the pair unless both caster layer 10 and receiver layer 11 are present. For an admitted pair the order is **layer 10 → filter → layer 11**, at `7EAD14`, `7EAD19` and `7EAD27`. `977250` performs cleanup. The layer runner `7E2C20` uses `7F2F50` to select a list and target, `7F3150 → 7F3400` to filter and conditionally sort, and `7F31A0` to finish.

### Target sizes depend on the graphics setting

The settings record at `E196D0` is named `LevelOfDetail`. Its storage is `19975A4`, and setter `95F020` passes the value to `7E1430`. Initialization also reads the setting through `954EA5 → 95F940` before calling `7E1430`. The value stored in the PE at `E13490` **before initialization** is 256. The resolver can replace it.

| Numeric setting | Base side at `E13490` | Target 9 | Targets 10 and 11 | Projected-object gate |
| --- | ---: | ---: | ---: | --- |
| 1 | 512 | 512 × 512 | 128 × 128 | Enabled |
| 2 | 256 | 256 × 256 | 64 × 64 | Disabled |
| Other branch | 1,024 | 1,024 × 1,024 | 256 × 256 | Enabled |

**The MCC host path initializes projected shadows at 256 × 256.** The distinction between the value stored in the file and the value used to allocate a target matters. The first is a base dimension of 256 before startup. With the MCC host pointer at `1E8CE68` set, the initialization route below selects a base dimension of **1,024**. It reaches the enabled 256 × 256 branch for the two projected targets.

1. The factory stores its host at `545D2`. The selected engine's start method at `3AD70` preserves it or supplies the incoming host. `387B0 → 37F20 → 951B70` reaches the video settings loader at `951BD3 → 95F030`.
2. `38600` tests the host. A non-null result takes `95F054 → 95F2DF` and calls `95F3D0`. This path copies three 16-byte default blocks, then walks 12 entries at a stride of `28` hex. The value pointer at index 10 is `E196E8` and the setter pointer at `E196F0` resolves to `95F020`.
3. The last four bytes of the third block at `E1953C` contain **zero**. They land at `19975A4`. The setter passes zero to `7E1430`, taking the 1,024 branch at `7E14FE`. The later `954EA5 → 95F940` read also passes through `7E1430`. At allocation, `961DC7` and `961DF9` shift the side by two before requesting targets 10 and 11.

The [hosted initialization checks](../build/test-results/mcc-local-frames-20261215/hosted-shadow-default.json) pin 71 instructions and the relevant data. This establishes the startup request with the original default block. A later setting change or allocation failure can alter the outcome. The host's saved graphics preset and the engine's numeric setting are separate evidence.

These are the requested dimensions if the allocation route succeeds. `961D20` passes the full side to `961730` for target 9, then shifts by two for targets 10 and 11. The table does not assign user-facing preset names or infer which numeric code ran during the reported MCC session. In particular, the 64 × 64 branch clears the feature byte checked at `7EA648`.

For a projected object, flags `14` hex set bit 4 and clear bit 5. Given the two pass table rows at `B3EDC4 + layer × 24` hex, `7F2F50` selects target 10 for the caster layer and uses the current scene target for the receiver layer. Other paths can select 9. `971110 → 971170` requests two iterations, starting at scale 1 and then 1.5, with a destination sequence of **10 → 11 → 10** when filtering is active. `971330` checks `199493C`, binds the source through `9545A0`, sets the destination through `9540F0` and issues the rectangle path through `975910`. The observed setting branches pass 1 to `95E8C0`. A zero filter setting would return the input directly. No GPU capture was used to infer sample values or the shader kernel.

The [TU1.5 renderer](../include/halo2/source_shadow_render.hpp) already uses a 128 × 128 target and [two filtering stages](../src/rendering/shadows/source_shadow_render.cpp#L226) before receiver application. The port’s depth and blend settings come from its own source. One enabled MCC setting requests the same size. Cutting the port’s resolution to 64 × 64 would change the image and would not reproduce an enabled branch demonstrated here.

### Dynamic lights are distinct

`7EB4D0 → 7E97C0` gathers up to 128 inputs from the main light queue at `+18`. The table at `165FA60` is separate from object history. It also retains at most 32, with a preference for 3 and step 0.01. `7EA3C0 → 9EEB90` adjusts membership per light. `7E9E50` can emit layers 10 and 11, then 14, 12 and sometimes 13. `7E9BE0` can revisit selected queue entries. This is a different workload from a single projected object.

The port’s [multiplayer Original light path](../src/rendering/effects/world_effects.cpp#L1787) includes light admission and sphere receivers. The [projected-light receiver](../src/pstencil/native_light_receiver.cpp#L54) can use one or six cameras in the separate rendering path. Preserve that distinction when comparing workloads.

## How an admitted model gets its light

MCC can defer the expensive lookup. The age limits at `7E3EE0` are twice the corresponding TU1.5 render-frame counts. Both versions also consider motion and the render serial. These gates distinguish visiting an object from sampling the lightmap. Once a query starts, both executables have paths that trace through collision geometry and sample CPU texture data.

1. **Select a query.** `7E4075 → 947A10` takes the origin from object `+30`. Bit 13 at object `+4` or mask 1 in the tested tag flags can select the wider search. After `947ACC → 946480`, return codes 1 through 3 with a nonzero option can cause one retry with the option cleared at `947B03`. Only some types take the fallback at `947C04 → 947470`.
2. **Trace until the result changes.** `963E90` checks the lightmap against the current BSP. Mask 1 selects the five displacements at `B5CD00`, along −X, +X, −Y and +Y by 10 units, then −Z by 40. The ordinary single direction at `B5CCF0` is −Z by 10 unless mask 4 supplies a direction. The start is offset by subtracting 0.001 times the displacement. The loop at `946510` continues only for status 2, up to the selected direction count. `946598 → 761050` traces, then a hit reaches `9465B5 → 946660`. The two vector tables and the 0.001 and 0.02 constants have byte-identical counterparts at Xbox `44A7D8`, `44A7CC`, `46A180` and `46A444`.
3. **Handle the collision.** `76112A → 75B850` uses `4800C0D` or `4480000D`. There is a conditional second trace with `4800005`. The flag test at `7611E9` and count check against 3 bound a continuation path using the 0.02 offset. Five directions therefore need not correspond to five collision calls.
4. **Resolve the sample.** At `946684`, −1 in hit field `+8` selects the BSP route. It checks residency through `947890 → 94E7E0`. The first sample can use `945A80` and `948510` or the vertex path at `947E30`. The second can use `9457F0` and `947D50`. The object branch includes conversion of 12 packed words by calls to `97FC30` between `946C89` and `946D62`.
5. **Read texels on the CPU.** Calls at `948629` and `947E07` reach `96ACC0`, which tests the CPU pointer at `+80`. The compressed branch at `96AE6A` tests mask `4000`, indexes 4 × 4 blocks using the high coordinate bits and selects texels using the low two bits. Formats `E`, `F` and `10` dispatch to `9F7950`, `9F76A0` and `9F7410` respectively. Another layout goes through `96BF20`.

On the instrumented TU1.5 Zanzibar run through tick 380, `D3D90 → D4F90` issued **396 queries**. Of these, 331 ran directly and 65 inside model append. After `14DA70`, 300 direct and all 65 nested queries entered hit handling at `D4350`. Each of those 365 reached `D42B0` and both `D54D0` and `D5610`. The 29 calls from `14DA70` to `14D410` count attempts, without evidence that all succeeded. The [instruction checks and measured calls](../build/test-results/mcc-local-frames-20261215/model-light-probes.json) distinguish the static MCC branches from the port’s live counts. Extending the Xbox update ages would change behavior. The optimization here keeps the original schedule and converts the work it requests to native code.

## Where the port can save work

| MCC | TU1.5 counterpart | Consequence |
| --- | --- | --- |
| `7EB210 → 7EA5A0` | `335D0`, `333F0`, `33637 → 32340` | Preserve all eligible rows, history, fade and invocation order. A hard cap can pop existing shadows. |
| `7EAC26/37/43/48` | `32860/6F/79/7E` into `134C00`, `168900`, `2CBA0`, `44710` | The [root collector](../src/rendering/shadows/source_live_shadow_roots_tu15.cpp#L93) and [native culler](../src/rendering/world/native_tu15_cull_walk_44710.cpp#L58) already retain the main prefix. Optimize processing each new suffix. |
| `708A10 → 7090B0 → 708D90 → 708380 → 706FC0 → 7ED850` | `136230 → 1362A0 → 1365C0 → 136A80 → 2CBD0` for the model append portion | The x64 builder receives the model fields directly. The [Xbox adapter](../src/rendering/native_tu15_model_draw_submission.hpp) publishes 21 argument words plus a return address. [World](../src/physics/physics_live_world_tu15.cpp) consumes them through the virtual bank. The [grouped writes](../src/rendering/native_tu15_model_unit_push.hpp) and [one checked argument read](../include/halo2/detail/native_tu15_model_unit_read.hpp) now handle eligible transfers. |
| `7EACB3/C8/DD`, then layers 10 and 11 | `328E2/F5`, `3290A`, `3BAA0` with `32951 → 22280` between layers | Keep command order, filtering and application. The [live phase inputs](../src/rendering/shadows/source_live_shadow_phase_inputs_tu15.cpp#L252) carry the actual secondary data. The [scene path](../src/rendering/shadows/source_shadow_scene.cpp#L508) can require clear, filter and apply even when no draw rows survive. |

The [fixed run](../build/test-results/zanzibar-world-clock-20261214/gate213b-long.json) grouped all 17,085 pushes and corresponding reads. Its control used the scalar path for all of them. Both retain the original stack, writebacks, flags and call. The [instruction comparison](../build/test-results/zanzibar-world-clock-20261214/push212proofb.json) and [receiver tests](../build/test-results/zanzibar-world-clock-20261214/recv213san.json) exercise the guarded transfer and fallbacks. Observers, traces or an unproved memory extent require the original ordered behavior. This optimization reduces memory operations within each collection. It leaves the number of shadow views unchanged.

The larger architectural difference is how the render code consumes a presented pose. MCC's selected world models can use interpolation in the renderer. Our [presentation path](../src/rendering/shadows/source_presented_model_pose_tu15.cpp) temporarily changes live transforms and spatial membership. The [earlier bypass test](MCC_HALO2_ZANZIBAR_FRAME_PATH_20261215.md) changed commands and pixels. Any replacement has to reproduce the exact visible memberships and ordering for every main and secondary query.

## Reproducible evidence

* [Direct call sites, branch checks, constants, pass data and benchmark extracts](../build/test-results/mcc-local-frames-20261215/collection-detail.json) include 304 checked relative transfers among the selected functions and 131 instruction checks. The [earlier secondary trace](../build/test-results/mcc-local-frames-20261215/secondary-views.json) independently records the root-to-layer sequence.
* [Port input hashes](../build/test-results/mcc-local-frames-20261215/collection-port-inputs.json) identify the compared source files. The [frozen Release receipt](../build/test-results/zanzibar-world-clock-20261214/gate204-source.json) identifies the exact private build. Later workspace changes can move line numbers. The launcher remains separately selected.
* [Decompiler inventory and extraction driver](../build/test-results/mcc-local-frames-20261215/decompiler.json) cover both investigations. They record 727 requests resolving to 530 distinct function starts in 27 batches. The project, original code and raw decompiler output are excluded from this report. Reproduction requires the matching local DLL and [owned scratch workflow](TEST_STORAGE.md).

This is static MCC evidence and measured TU1.5 port behavior. There is no matched live MCC capture of Zanzibar here. It would take a synchronized workload to establish the number of MCC candidates, its actual setting and GPU time, the frame rate under Proton or the size of a speedup attributable to any single difference.
