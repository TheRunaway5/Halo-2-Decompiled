# TU1.5 projected shadow reuse

The [Zanzibar movement census](../../build/test-results/zanzibar-world-clock-20261214/ct227-zanzibar-380-edges.json)
recorded 1,032 secondary views at `134C00`, 1,032 sphere queries at `14D0E0`
and 47,659 object offers from `134D30` to `135B60`. The [earlier paired
commands](../MCC_HALO2_MODEL_COLLECTION_SHADOWS_20261215.md) had identical
ordered descriptors for 1,004 of 1,027 adjacent same-owner pairs. Only eight
pairs also matched the compared active units, slots, arenas and command banks.
Those observations motivate two independent reuse boundaries.

## Rejected objects and instances

The unobserved shadow call in [the live World](../../src/physics/physics_live_world_tu15.cpp)
supplies a [bounded sphere cache](../../src/rendering/shadows/native_tu15_shadow_sphere_cache.hpp)
to the secondary receiver. Each World owns its own values. The key compares all
eight raw center and radius words plus the current MXCSR. A cold test uses the
shared `135970` overlap arithmetic. A hit can complete the negative mode-1 exit,
including the low words and upper lanes of XMM0–4 and sticky SSE exceptions.
Overlaps still run the live x87 containment and main-queue membership logic.
Other visibility modes keep their ordinary paths.

In the [317-frame Zanzibar run](../../build/test-results/zanzibar-scene-pipeline-20261216/prt11.json)
only 46 of 32,655 negative object offers took the original exact return.
The [object parent](../../src/rendering/native_tu15_object_admission.hpp) can
now finish `135B60` when the sphere or volume changes too. The
[receiver](../../src/rendering/native_tu15_receiver_transfers.hpp) reads the
current handle, epoch, stamp, body, view flags, sphere, auxiliary owner and
side override. It requires a nonzero sphere selector, an unstamped object,
no forced admission and a callback-free stack. A stamp match, alias, receipt
anchor or observer can prevent this path.

The parent checks the current key and, on a miss, evaluates the shared
[`135970` operation sequence](../../include/halo2/native_tu15_geometry_visibility_kernel.hpp)
with all SSE exceptions masked. It restores the incoming MXCSR before
deciding whether to borrow writable stack storage. Opening a write window
marks dirty pages, so overlaps leave before that step. A negative result
stays private until the window admits all 25 stores. They use the current
arguments and saved registers. Only then does the receiver publish the
result, including fresh XMM0–4 and MXCSR. A refused window leaves the
ordinary caller responsible for the original access and fault order.

BSP instances enter at the distinct
[`136EA0` caller](../../src/rendering/native_tu15_bsp_admission.hpp)
and share only the geometry decision. No visibility queue, epoch, association
or active light record is restored from a previous frame.

## Ordered Generate and Apply draws

The [scene](../../src/rendering/shadows/source_shadow_scene.cpp) checks out a
[private plan](../../src/rendering/shadows/source_shadow_ordered_plan.hpp) by
salted owner. Each phase has its own ordered list. A second concurrent view
cannot mutate the checked-out list. Only a fully validated root publishes a
plan. The scene keeps at most 32 plans and holds no plan lock during callbacks.

* Apply still walks the whole current command interval, including model
  commands without a selected descriptor. An authored model lookup is
  reusable only for the same model, section and six command words.
* A draw can reuse its immutable section and pass after matching the current
  unit flags, geometry identity, packed section, mask presence, shader, part
  and pass selection. Unit ordinals and override slots are checked live.
* A filtered range additionally checks the exact mask words in the current
  main or secondary arena. TU1.5 can alias word zero without advancing the
  cursor. A match on the used prefix alone would miss this case.
* The current descriptor, binding, owner salt, transform, palette, opacity,
  bitmap callbacks, constants and pass mapping still control every emission.
  Empty filtered output is preserved. Root selection, command production,
  sort order and the final shadow image remain live.

## Releasing gameplay before shadow packet construction

At each projected root callback, [`SourceShadowScene::seal`](../../src/rendering/shadows/source_shadow_scene.cpp)
consumes the current command banks, masks, palettes, pass addresses and
camera lease. Animated bitmaps still run `BCB70` in descriptor order. Each
call ends the current read interval. Even an empty descriptor must pass
whole-part binding admission. `has_receiver_draws()` counts only ranges that
submit triangles, so the display knows when to seal the main depth camera
before releasing gameplay.

The [move-only root](../../include/halo2/source_shadow_scene.hpp) pins the
Scene and completed materials. [Packet construction](../../src/rendering/shadows/source_shadow_draw_packets.hpp)
keeps one binding for same-topology ranges of a descriptor. The original
display lane expands them in order, checks each raw draw and validates the
root before returning its plan to the reuse cache. This step needs no live
World or attachment lease. `HALO2_REFERENCE_INLINE_SHADOW_PACKETS=1` keeps
construction in the callback for a paired comparison.

## Verification

The [integrated preparation tests](../LOCAL_PREPARATION_PIPELINE_20261216.md) exercise the sealed shadow packets in both completion orders and compare the full command streams.

The [receiver suite](../../tests/native_tu15_receiver_transfers_tests.cpp)
passed [GCC Release](../../build/test-results/zanzibar-shadow-sphere-20261216-whole/report.json)
and [ASan/UBSan](../../build/test-results/zanzibar-shadow-sphere-20261216-whole-san/report.json).
The [Clang runs](../../build/test-results/zanzibar-shadow-sphere-20261216-whole/clang-modes.json)
cover default and four reference settings. The 71 added comparisons use the
existing native child as the control. They cover complete retained bytes,
logical stores, GP, flags, XMM, MXCSR, x87 state, guards and mutation cases.
The [ordered-plan checks](../../tests/source_shadow_raw_draw_tests.cpp)
also passed in isolation with GCC and with Clang ASan/UBSan using the real
range producer. These component checks do not establish live frame rate or
original Xbox framebuffer parity.

The [expanded receiver checks](../../build/test-results/zanzibar-shadow-refresh-20261216/clang-receiver-modes.json)
passed 175 sphere comparisons under Clang in the default mode and nine
reference configurations. They also passed in [GCC Release](../../build/test-results/zanzibar-shadow-refresh-20261216-gcc/report.json)
and with [GCC ASan/UBSan](../../build/test-results/zanzibar-shadow-refresh-20261216-san/report.json).
An [earlier fixture](../../build/test-results/zanzibar-scene-pipeline-20261216/collect13/tests.log)
shared one cache between two mutation sequences and expected a miss on
a key the first sequence had already populated. The final checks isolate
those caches and still require a miss on every distinct changed key.
They cover changing volumes, a different owner
with the same sphere, a colliding cache key, tangency, forced and stamped
admission, dirty-page refusal and masked SSE exceptions. The object-parent
fixture recorded 90 negative offers, three overlaps, 45 exact returns and
44 refreshed returns. The forced offer stayed in its original caller. The
exact-only control retained 45 exact returns and zero refreshed returns.
These counts describe the fixture, independent of the earlier Zanzibar run.

The [raw packet test](../../tests/source_shadow_raw_draw_tests.cpp) compared
immediate and delayed construction using the [TU1.5 Lockout tick 61 fixture](../../tests/fixtures/shadow_raw_tu15_native_v21.json).
All six caster and twelve receiver descriptors matched across 25 ordered
ranges and 21 palette matrices. Controls include a changed range bank,
trailing short strips, empty output, an invalid index and a changed pass.
[Clang ASan/UBSan](../../build/test-results/zanzibar-shadow-seal-20261216/packet-check.json)
covered the test and packet helper linked to the
[Release libraries](../../build/test-results/zanzibar-scene-pipeline-20261216/pipe7-source.json).
This fixture supplies declared CPU raster and surface controls. It does
not exercise live bitmap callbacks, foreground entries or the renderer lease.

Set `HALO2_NATIVE_SHADOW_VIEW_STATS=1` on an ordinary run to count rejections,
repeated hits, full negative object returns and reused model, draw and range
selections. For paired comparisons, `HALO2_REFERENCE_SHADOW_SPHERES=1`
disables both sphere and full-object reuse. `HALO2_REFERENCE_SHADOW_OBJECT_RETURNS=1`
disables only the parent shortcut. `HALO2_REFERENCE_SHADOW_OBJECT_REFRESH=1`
keeps the earlier exact-only parent. `object_returns` is the sum of
`object_exact` and `object_refreshed`, including cold calculations in the
latter. `reused` counts exact sphere hits across both the parent and child.
`HALO2_REFERENCE_SHADOW_PLANS=1` disables ordered-plan reuse independently.
