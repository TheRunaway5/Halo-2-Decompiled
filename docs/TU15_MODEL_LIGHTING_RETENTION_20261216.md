# TU1.5 retained model inputs and lighting

The renderer still visits each model in the current view and pass. A hit
replaces one calculation. The live caller owns its addresses, reads that
decide admission, observable writes, resource requests and final publication.
The caller revalidates all consumed inputs even when a frame number, model
handle or memory address repeats. The retained records contain values and
source indices. They hold no borrow on the simulation bank.

## Section selection and palettes

* [4C2B0 section selection](../src/rendering/models/source_model_resources.cpp)
  keeps 128 plans per executor. Each compares the model, section table, LOD,
  all active permutation bytes, the complete region rows and the selected
  16-bit section words. The path covers at most 16 regions and six LODs.
  Each visit rechecks every resident link, the 512-entry pool with 24-byte
  records and the current physical clock. The [live owner](../src/physics/physics_live_world_tu15.cpp)
  writes the age at +0x14 for every ordered request, including duplicates,
  before updating the selected and cached bytes. A pending request, signed
  permutation disagreement, unsafe overlap or rejected policy restores the
  complete two-pass selector with its cached-permutation fallback.
* [4B5C0 / 13A2E0 palette construction](../src/rendering/models/source_model_node_bank.cpp)
  has 128 executor-local entries on x86-64. The caller resolves deferred
  nodes and supplies the current presented WORLD transforms. The key includes
  the full owner and model, LOD and group, compact mode, counts, selection
  and map lengths, fallback counts, every transform and inverse-bind row,
  compound operands and actual node maps. Forward references to unbuilt
  rows disqualify a palette. Node, output and age spans must pass alias and
  policy checks. Main-view pose observation still occurs on a hit. The writer
  emits the current allocation's header, matrices, range pairs and ordered
  resident requests, including the twelve 32-bit writes per noncompact map
  row. A nested visit cannot consume a partially constructed entry.

## Lighting and precomputed radiance transfer

[3DAF0](../src/rendering/models/native_tu15_object_lighting_3daf0.cpp) still
resolves the current root, token, child copies, query cadence, movement and
interpolation. The query may replace the backing. 3DFD0 therefore borrows
the record's writable interval `[0x03, 0xA8)` only after that step. [D65C0 conversion](../src/rendering/models/retained_lighting_conversion.hpp)
keeps one result per native slot, up to 256 per executor. The complete object
and token, destination, type, five sample words, x87 control and status,
MXCSR and each external input byte must match. A hit replays all ordered
stores, including intermediate clamps and same-value writes, and restores
the resulting floating-point state. D65C0 writes twenty words from +0x00
through +0x4C of the output. The caller owns +0x50.

The trace holds at most 64 ranges, 768 external bytes and 64 stores.
On range pressure, up to four packing passes merge adjacent consumed fields.
Gaps remain outside the comparison. The nested 13DE70 evaluator verifies
repeated scalar reads and records up to 40 distinct operands, including
two-layer control points. Missing ordinary views, aliases with the output,
local reads before initialization, overflow, an external evaluation or a
lost window prevent publication. These cases retain the native work and its
observations.

[Live 23C80 projection](../src/rendering/models/native_tu15_prt_projection_reuse.hpp)
keeps 32 candidates per executor for order 3, ten clusters and four PCA
vectors. It checks all 5,400 coefficient bytes and three 36-byte light
vectors in ordinary ranges disjoint from both destinations. The current stack and output
must both be covered by a write window. The retained values replace 150
nine-term dot products including the final SIMD lanes. The helper still
performs register saves, stack writes and output writes in caller order.
For both projection and palette reuse, SSE exceptions must be masked, mode
bits identical and previously inherited sticky bits present. Replay adds
only the measured sticky bits.

The separate [object PRT publication](../src/gameplay/objects/source_object_geometry.cpp)
can share [samples and projections](../src/rendering/source_prt.cpp) within
six LODs and with a compatible prior publication. This requires the same
cache and lighting owner. Samples compare the node, WORLD transform and
inverse including scale. Projections compare the basis offset and all
three coefficient vectors. Both require covered floating-point effects.
The publication caps each list at 32 entries and projection storage at 256
vectors. Material bindings are validated on every visit.

## Physical ownership and dirty pages

Each restored [physical preparation](../src/runtime/source_runtime_host_physical_memory.cpp)
installs its own [typed staging guard](../src/runtime/source_runtime_staged_physical_guard.hpp).
Only a commit to the matching owner with every backing present binds that
guard to the destination bank and the live protection state. A failed or
abandoned attempt cannot authorize a later preparation. Bank replacement
and ownership commit still require the existing quiescent publication
barrier in [commit_authority](../src/physics/physics_live_world_tu15.cpp).
That operation checks the incoming arena against the replacement, swaps
the bank and commits the staged owners before consuming the old bank.
Ordinary page protections stay in force.

[Writable extent admission](../src/runtime/source_runtime_memory.cpp)
rechecks the backing, destination, live owner and protected pages when the
page index still carries the conservative staged permission. The extent is
read-only evidence. [Native store admission](../src/runtime/source_runtime_write_protection.inc)
also checks the registry, pins physical pages through the window and refuses
other active guards, per-store serial subscribers and non-inert observers.
The main receipt owner must first exclude overlapping anchors. A dirty-page
tracker receives admitted extents and the call-boundary serial advances by
the actual logical store count. Later protection changes are checked again.

## Controls

Set a flag to `1` for a fresh run. Leave it unset for the default.

| Scope | Disable reuse | Report counts |
| --- | --- | --- |
| Sections | `HALO2_REFERENCE_RETAINED_MODEL_SECTIONS` | `HALO2_RENDER_NODE_INPUT_STATS` |
| Complete palettes | `HALO2_REFERENCE_RETAINED_MODEL_PALETTES` | `HALO2_RENDER_NODE_INPUT_STATS` |
| D65C0 | `HALO2_REFERENCE_MODEL_LIGHTING_RETENTION` | `HALO2_MODEL_LIGHTING_RETENTION_STATS` |
| Live projection | `HALO2_REFERENCE_MODEL_PROJECTION_REUSE` | `HALO2_LIVE_PRT_STATS` |
| Object PRT parts | `HALO2_REFERENCE_OBJECT_PRT_LIGHTING` | `HALO2_LOCAL_PUBLICATION_STATS` |

`HALO2_REFERENCE_MODEL_STORES` removes the live model write service.
`HALO2_REFERENCE_LIGHTING_REUSE` also disables resident-record and
authored-function reuse. A lighting `new_frames` count requires a different
native frame stamp on a hit. Palette and projection hits include reuse
within a frame.

## Focused verification on 2026-12-16

The local results under `build/test-results/zanzibar-model-lighting-20261216-*`
include small reports and reproduction commands. The `-expanded` and
`-physical-live` directories each have a `commands.json` with source hashes.
The original TU1.5 gameplay XBE used for lighting and PRT has SHA-256
`21b207e7efdacaf6124a0822837f8be570766a42505057f7fd2d2ba8f409c4fd`.

| Report suffix | Verification |
| --- | --- |
| `physical` | 14 focused CTests including staging, cancellation, stale and wrong-owner tokens, a repeated same-backing prepare, re-protection, guards, serial accounting and dirty pages |
| `pose` | Clang ASan/UBSan with controls. 170 original 137800 cases, 525,130 words and 293 deferred/request events. 259 resource cases, 4,255,403 words and 476 ordered requests |
| `prt` | 558 original PRT helper cases. Separate projection checks compare writes, stack bytes, final lanes and MXCSR, mutate every input bank and test rejection before writes |
| `expanded` | 568 original 3DAF0 cases, including 508 with persistent stores. Additional checks cover reverse-ordered inputs, gap mutations, overflow and two-layer curves |
| `expanded-oracle` | Live-bank adapter with ASan/UBSan, repeated calls and observer controls. Each variant matched 1,824 calls, 217,707 logical stores and 608 observer transcripts |
| `expanded-after` | Restored physical-bank adapter with four independent curves. Each variant matched 216 calls, 13,494 stores and 72 observer transcripts. Enabled retention recorded 43 builds, 97 hits, 27 changed frame stamps and zero recording refusals |
| `expanded-controls` | The same 216 calls under six configurations. `HALO2_REFERENCE_ALL_PHYSICAL_WRITE_GUARDS=1` refused every native window while preserving the scalar result. `HALO2_REFERENCE_SMALL_REGION_LOOKUP=1` retained the default counts |

The `expanded/ranges.json` pressure test used seed `0x3daf0` and ASan/UBSan.
Of 512 synthetic read sequences, 272 fit the bounded trace and 240 declined.
All 278,528 single-byte mutations agreed with the exact consumed-byte set.

The adapter comparisons include full declared banks, return values, x87
control/status and MXCSR. The observer cases require the original ordered
address and size sequence. The physical fixture also checks dirty coverage.
These checks exercise the native helpers and the live write service in
isolation. They do not establish image parity with Xbox hardware or a
frame-rate result.

## Matched Zanzibar run

The [integrated preparation tests](LOCAL_PREPARATION_PIPELINE_20261216.md) also exercise these records across repeated poses, split views and concurrent gameplay.

The local `build/test-results/zanzibar-scene-pipeline-20261216` reports
`workStep10.json`, `workStep12.json` and `workStep14.json` used the same
script, one player, Original graphics, 1920 × 1080 and two samples per
tick with the render fraction fixed at 0.5. Each produced 757 display
frames, 379 gameplay digest entries and 6,392 D65C0 calls.

| Report | Built | Hit on a changed frame stamp | Unavailable | Range limit |
| --- | ---: | ---: | ---: | ---: |
| `workStep10` | 0 | 0 | 6,392 | 0 |
| `workStep12` | 1,595 | 1,459 | 0 | 3,338 |
| `workStep14` | 3,460 | 2,932 | 0 | 0 |

The shorter `prt10b.json` diagnostic isolated the original admission issue.
All 461 unavailable conversions lacked a writable extent for the restored
physical record. The typed guard admitted committed windows in `workStep12`.
Packing the exact input ranges then removed the remaining 3,338 refusals.

`workStep14` retained 45.9% of conversions across frame stamps. As in
`workStep12`, the lighting owner admitted 8,529 windows and counted
462,599 logical writes. The larger window count includes child copies.
Section plans had 31,290 hits including 14,608 changed stamps, issued
64,903 resident requests and declined 60 visits. Palette reuse accounted
for 10,769 hits including 1,037 secondary visits. The live projection
helper reused 477 of 1,098 projections. The separate object publication
shared 18,942 samples and projections within publications and recorded
zero prior-publication part hits on this route.

All 379 ordered gameplay digests and the final image matched across these
three builds. The image SHA-256 was
`5267c0b021a23d40277f8d6f44f0acf0f87448d2e15ec23746306128e539b0df`.
The final executable SHA-256 was
`ff9ebac5de3db6b41466f9d97402fc7d1dc2cb20758a1ca7f192c8aa5e0abef4`.
These counts describe one repeatable workload. The three builds also
contain concurrent renderer work, so their elapsed times cannot isolate
the effect of lighting retention.
