# TU1.5 first-person particle admission

The [particle graphics API](../../include/halo2/source_world_particle_draws_tu15.hpp)
lets the native display owner finish the particle visibility writes for a
camera before the hand interpolation work is ready. Each admitted view has a
move-only `FirstPersonInputs`. The ordinary WORLD and serial first-person
callers still consume each command immediately.

## Native display owner

The [local display loop](../../src/gameplay/multiplayer/multiplayer_runtime.cpp)
calls `admit_first_person` inside its own `render_model_view` boundary after
ordinary WORLD commands and the lens consumers finish using this view's
transparent queue. Split views keep their original camera order. For an active
graphics owner, the [common pass](../../src/rendering/effects/source_world_particle_draws_tu15.cpp)
resets the two queue counters, publishes the foreground camera and visibility,
runs `1373F0` and `136EA0`, then calls `1770C0(1)` once. The submitting-view
word at `4C66F4` stays with its prior owner. Location visibility and LOD
writes complete here, including when no supported sprites are selected.

The consumer keeps the native queue order and original 1,024-command bound.
For each eligible `176B30` command it resolves the system and location by
full datum and [copies the completed particle chains](../../src/rendering/effects/source_particle_render_state_tu15.cpp).
It also stores the effect and attachment owner, the sort depth at command
`+04`, and the center at `+64/+68/+6C`. The camera, fog, orientation, depth
limits and viewport belong to this view. Immutable references pin the
material, sprite or model definition and shader function tables.

## Geometry owner

`finish_first_person` consumes those inputs and the sampled hand poses.
It applies [the original emitter adjustment](../../include/halo2/first_person_particle_pose.hpp)
to copied emitter frames, then uses the same value, sprite and model routines
as immediate submission. It has no World, resource catalog or queue pointer.
An admission failure remains on the native caller. A host geometry failure
propagates to the finishing caller. Neither phase retries the native pass.
For a paired comparison, `HALO2_REFERENCE_LATE_VIEW_ADMISSION=1` keeps the
local first-person pass, screen flash, lens retirement and objective waypoint
work at their serial locations.

## Verification boundary

The [native history test](../../tests/native_particle_history_tu15_tests.cpp)
compares uninterrupted immediate draws with a second World at the same
completed gameplay tick. The second World issued 24 admissions with distinct
fog inputs. A worker finished the views in reverse order with deterministic
test pose deltas after destruction of the producer's resource catalog. The test
compares vertex and depth inputs, model range, effect identity, transparent
sort fields, six native pool banks and RNG state.

* [Zanzibar](../../build/test-results/zanzibar-fp-admission-20261216/zanzibar-continuation.json)
  matched eight live draws across those 24 views. Its
  [stale control](../../build/test-results/zanzibar-fp-admission-20261216/zanzibar-stale.json)
  detected four differing native record banks when retention was disabled.
* The [Lockout continuation and stale control](../../build/test-results/zanzibar-scene-pipeline-20261216/pipe2/tests.log)
  passed in the same [source cohort](../../build/test-results/zanzibar-scene-pipeline-20261216/pipe2-diff.json).
* The [Zanzibar resource test](../../build/test-results/zanzibar-fp-admission-20261216/evidence/particle-resource-admission.json)
  admitted 201 of 201 catalog entries and verified rollback and retry after
  a deliberately failed second material. This resource test passed under
  [GCC Release](../../build/test-results/zanzibar-fp-admission-20261216/report.json)
  and [GCC ASan/UBSan](../../build/test-results/zanzibar-fp-admission-20261216-san/report.json).
  The native continuation comparisons above ran in Release.

These checks cover the component handoff and native continuation. They do
not measure frame rate or establish whole-frame, split-screen or Xbox image
parity.
