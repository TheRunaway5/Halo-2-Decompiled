# Native Linux runtime conversion

The active goal is to replace the remaining translated execution in the existing
Linux runtime. Keep the production entry points and supported image routes
working while qualifying and retiring the translated providers.

## Baseline

On December 8, 2026 the launcher selected one `halo2_native` executable for
both the frontend and gameplay. Its selected package contained zero standalone
guest executables. The checkout's configured Linux Release inputs contained
8,518 address-named routine bodies with inline translated instruction sites
across 175 source files. This includes native wrappers with retained conditional
fallbacks. The [per-file inventory](../../build/test-results/native-binary-inventory-20261208/inventory.json)
records the source-qualified addresses and prepared input hashes.

The refreshed Linux x86-64 Release inventory finds **8,480 address-named
bodies with inline translated instruction sites across 174 generated source
files**. The same 178 generated source units are configured. The 38 removed
bodies belong to the floating-point CRT and the three memory-move providers
below. The inventory includes conditional fallbacks. Launcher and live-path
qualification remain open. [CRT and copy inventory](../../build/test-results/native-runtime-source-census-20261208/inventory.json)

After the Process startup, timer, SEH and descriptor-release replacements,
the same configured Release cohort contains **8,474** bodies with inline
translated instruction sites. A fresh Ninja configuration reached the same
178 generated units, and the prepared input hash changed only for Process.
[Process helper inventory](../../build/test-results/native-runtime-source-census-process-helpers-20261208/inventory.json)

Replacing Process descriptor acquisition and range insertion brings the same
cohort to **8,472** bodies across 174 generated source files. The inventory
also records descriptive functions with inline observation separately.
[Heap range inventory](../../build/test-results/native-runtime-source-census-heap-ranges-20261208/inventory.json)

Replacing Process segment registration and free-block insertion brings the
same configured Release cohort to **8,470** bodies. The refreshed graph
still has 178 generated source units and 174 with inline translation.
[Heap segment inventory](../../build/test-results/native-runtime-source-census-heap-segment-20261208/inventory.json)

The native heap constructor and the four shared TU1.5 heap-growth bodies
bring the cohort to **8,465** translated bodies across 173 generated source
files. All 178 generated source units still appear in the configured graph.
[Constructor and heap-helper inventory](../../build/test-results/native-runtime-source-census-constructor-growth-aliases-20261208/inventory.json)

The remaining TU1.5 heap-growth bodies and their renderer and live physics
copies bring the current cohort to **8,458** translated bodies across 172 of
the 178 configured generated source units. The dedicated TU1.5 heap-growth
provider now has zero inline translated bodies. The census traced 222
compiler input aliases and verified the seven removals after source preparation.
[Heap-growth inventory](../../build/test-results/native-runtime-source-census-heap-growth-20261208/inventory.json)

Native renderer heap decommit and lock cleanup reduce the current cohort to
**8,456** translated bodies across 172 of the 178 configured generated source
units. Both removals appear in the prepared scene-device compiler input.
[Decommit inventory](../../build/test-results/native-runtime-source-census-heap-free-20261208/inventory.json)

Replacing the TU1.5 renderer parent free routine and its two shared World
exception-frame bodies brings the current cohort to **8,453** translated
bodies across 172 of 178 configured generated source units. The three removals
appear in the two affected prepared compiler inputs.
[Parent heap-free inventory](../../build/test-results/native-runtime-source-census-parent-heap-free-20261208/inventory.json)

Native World allocator lock cleanup and the TU1.5 bitmap helper reduce the
count to **8,451** translated bodies across 172 of 178 configured generated
source units. That phase left 382 of 563 inline instruction sites in each
copy of the shared heap allocator.
[Allocation and cleanup inventory](../../build/test-results/native-runtime-source-census-heap-allocation-phases-20261208/inventory.json)

Native bitmap search, sorted-bin selection and the heap-growth call site
left 259 of 563 inline instruction sites in each allocator copy.
[Allocation search inventory](../../build/test-results/native-runtime-source-census-heap-allocation-search-20261208/inventory.json)

Replacing the shared allocator's block splitting, coalescing and remainder
insertion removed the last inline translated sites in both allocation bodies.
That inventory counted **8,449 translated routine bodies across 172 of 178
configured generated source units**. MapPack11 heap lifecycle bindings then
extended native coverage through the original callers.
[Allocator inventory](../../build/test-results/native-runtime-source-census-heap-allocation-split-20261208/inventory.json)

Native interrupt lowering and five native timer procedures reduce the
configured Linux Release inventory to 8,442 translated routine bodies.
The separate tally of descriptive bodies drops by two with native status
conversion and the power DPC.
[Status, interrupt and timer initialization inventory](../../build/test-results/native-runtime-source-census-status-interrupt-timer-20261208/inventory.json)

Native timer scheduling completes the configured modified-BIOS timer
provider. That Linux Release inventory contained **8,438 translated
routine bodies across 170 of 178 generated source units**, with 222 generated
compiler input aliases.
[Timer scheduling inventory](../../build/test-results/native-runtime-source-census-kernel-timer-scheduling-20261208/inventory.json)

Converting the ten TU1.5 controller startup entries brought the Linux
Release inventory to **8,428 translated routine bodies across 169 of 178
generated source units**, with 222 configured compiler input aliases. The
input startup provider has zero inline translated bodies.
[Input startup inventory](../../build/test-results/native-runtime-source-census-input-startup-20261208/inventory.json)

The native-only TU1.5 profile binding provider removed 18 more translated
bodies. That Linux Release source inventory contained **8,410
translated routine bodies across 168 of 178 generated source units**. The
configured graph still has 222 compiler inputs for these units and now
compiles the native profile binding provider directly.
[Profile binding inventory](../../build/test-results/native-runtime-source-census-profile-binding-20261208/inventory.json)

Nine input collection conversions brought the Linux Release inventory
to **8,401 translated routine bodies across 168 of 178 generated source
units**, with 222 configured compiler inputs.
[Input collection inventory](../../build/test-results/native-runtime-source-census-input-collection-20261208/inventory.json)

Native controller mapping brought the Linux Release inventory to
**8,400 translated routine bodies across 168 of 178 generated source units**
and 222 configured compiler inputs.
[Controller mapping inventory](../../build/test-results/native-runtime-source-census-mapped-input-20261208/inventory.json)

The native input preparation and return phases remove 260 of the 999 original
sites from `1889D0`. The configured inventory still counts the routine because
739 sites remained inline after that pass.
[Input preparation inventory](../../build/test-results/native-runtime-source-census-command-collection-phases-20261208/inventory.json)

Native look-state updates remove another 276 sites from `1889D0`. The 463
button and trigger sites kept the routine in the **8,400**-body inventory.
[Look-state inventory](../../build/test-results/native-runtime-source-census-command-look-20261208/inventory.json)

Native button and trigger collection completes `1889D0`. The configured
Linux Release inventory then had **8,399 translated routine bodies across
168 of 178 generated source units**.
[Command collection inventory](../../build/test-results/native-runtime-source-census-command-collection-20261208/inventory.json)

The native `1898A0` command builder completes the dedicated input collection
provider. The configured Linux Release count is **8,398 translated routine
bodies across 167 of 178 generated source units**. Launcher-level and live
input qualification remain open.
[Player command inventory](../../build/test-results/native-runtime-source-census-player-command-20261208/inventory.json)

Native aim-assist and biped velocity projection reduce the configured Linux
Release count to **8,396 translated routine bodies across 166 of 178 generated
source units**. The prepared targeting input contains neither of its two former
translated fallbacks. The configured graph still has 222 compiler input aliases.
[Targeting inventory](../../build/test-results/native-runtime-source-census-targeting-20261208/inventory.json)

The native VehicleEnvironment lookup (`BCDF0`) reduces the configured Linux
Release count to **8,395 translated routine bodies across 166 of 178 generated
source units**. Both CMake modes compile the direct native lookup.
[VehicleEnvironment inventory](../../build/test-results/native-runtime-source-census-vehicle-object-lookup-20261208/inventory.json)

The other seven TU1.5 `BCDF0` bindings reduce the configured Linux Release
count to **8,388 translated routine bodies across 166 of 178 generated source
units**. Both operand settings compile direct native lookup entries. The
original source bodies remain available to the comparison tools.
[TU1.5 object lookup inventory](../../build/test-results/native-runtime-source-census-object-lookup-copies-20261208/inventory.json)

Replacing the four canonical `BBCB0` copies brings the configured Linux
Release count to **8,384 translated routine bodies across 166 of 178 generated
source units**. All four native compiler inputs are present in both CMake
configurations. The configured graph still has 222 compiler inputs.
[Canonical object lookup inventory](../../build/test-results/native-runtime-source-census-canonical-object-lookup-20261208/inventory.json)

The direct TU1.5 CombatAction bindings for aim choice (`1ADF60`), entry kind
(`1062A0`), and weapon ranges (`1ADC90`) bring the configured Linux Release
count to **8,381 translated routine bodies across 166 of 178 generated source
units**. The same 222 compiler input aliases remain configured. The inventory
counts 1,025 descriptive functions with inline observation code separately.
[Aim-choice inventory](../../build/test-results/native-runtime-source-census-aim-choice-20261208/inventory.json),
[Entry-kind inventory](../../build/test-results/native-runtime-source-census-entry-kind-20261208/inventory.json),
[Weapon-ranges inventory](../../build/test-results/native-runtime-source-census-weapon-ranges-20261208/inventory.json)

The two TU1.5 magnification bindings (`106160`) and the LiveSupport slot-kind
binding (`106230`) bring the configured Linux Release inventory to **8,378
translated bodies across 166 of 178 generated source units**. The build graph
still contains 222 generated compiler inputs.
[TU1.5 combat-child inventory](../../build/test-results/native-runtime-source-census-combat-children-20261210/inventory.json)

The native MapPack11 linked-object query (`106160`) brings the configured Linux
Release inventory to **8,377 translated bodies across 166 of 178 generated
source units**. The graph still contains 222 generated compiler inputs and
uses a build-local DeathObjectPhases source for the binding.
[MapPack11 linked-object inventory](../../build/test-results/native-runtime-source-census-mappack-related-object-20261210/inventory.json)

The direct TU1.5 aim visibility binding (`1AF3E0`) brings the configured Linux
Release inventory to **8,376 translated bodies across 166 of 178 generated
source units**. The graph still configures 222 generated compiler inputs.
[TU1.5 aim visibility inventory](../../build/test-results/native-runtime-source-census-tu15-aim-visibility-20261210/inventory.json)

The direct TU1.5 aim candidate search (`1AE090`) brings the configured Linux
Release inventory to **8,375 translated bodies across 166 of 178 generated
source units**. The same 222 generated compiler inputs remain configured.
[Current source inventory](../../build/test-results/native-runtime-source-census-tu15-aim-candidates-20261210/inventory.json)

On December 10, Halo2-Launcher selected Linux Release package
`f0c87bc0255047f29d2a5a7317c16790` for the frontend and gameplay. The selected
engine and EOS worker are Linux x86-64 binaries. Its package qualification
passed 27 multiplayer smoke cases. A launch through Halo2-Launcher submitted
eight Waterworks frames and advanced 23 simulation ticks. That source snapshot
predates the MapPack11 linked-object binding above.
[Launcher publication](../../build/test-results/framerate-counter-launcher-release/report.json),
[Waterworks launcher check](../../build/test-results/launcher-current-release-20261210/post-publication.json)

The [December 7 performance build audit](REMAINING_TRANSLATED_CHECKLIST_20261119.md#round-28--70-newly-bound-owners-4-entire-units-strictly-100-native---108153-strict-linked-units--936-bound-owners)
counted 5,244 bodies without a complete native entry in its own 153-unit cohort.
Use each count with its recorded configuration and runtime hash.

## Conversion queue

Each provider is tracked by source file, entry address, selected image, and
configured build alias. Close a provider when the native entry covers its
observable contract and the corresponding production route no longer requires
its translated body. Track inherited child providers in their own rows.

| Done | Work item | Starting points | Baseline source files / bodies |
| --- | --- | --- | ---: |
| [ ] | Physics world and collision | Live support, contact and world runtime, Havok solver and agents, BSP/vector queries, construction, teardown and callbacks. | 27 / 2,791 |
| [ ] | Gameplay and multiplayer | Object and unit lifetime, combat actions, vehicles, sandbox, multiplayer engines and round transitions. | 41 / 2,440 |
| [ ] | Campaign | AI frame and actor dispatch, world and mission transitions, scripting, saves, cinematic control and campaign audio. | 26 / 1,296 |
| [ ] | Rendering and shadows | Scene device construction, model submission, shadow frame and animated player and effect rendering. | 29 / 1,093 |
| [ ] | Audio | Driver startup and output, DSP, cache and resource ownership, sound update and shutdown. | 29 / 257 |
| [ ] | Shared runtime world | Map-world support, resource control and delayed initialization or cleanup. | 1 / 193 |
| [ ] | Networking | Network session startup, dispatch and the native session handoff. | 1 / 182 |
| [ ] | Platform and CRT | Process heap creation and growth, CRT formatting, startup storage, timer and interrupt routes. Include descriptive owner `run_status`. | 10 / 110 |
| [ ] | UI and scripting startup | Startup dispatch, pause and frontend owner handoffs. | 1 / 67 |
| [ ] | Input | Controller polling and command collection, including split-screen ownership. | 3 / 40 |
| [ ] | Stencil rendering | Light constants, shape and update providers. | 5 / 40 |
| [ ] | Asset and cache startup | Cache startup and resource-pressure providers, including retained fallback branches. | 2 / 9 |

- [ ] Reconcile generated aliases, included owners and descriptive functions with
  the production `halo2_native` target. Include instruction-shaped functions
  such as `producer` and `source_run_tu15_power_dpc`, as well as runtime
  interpreter/decoder entry points. Record why each reference-only provider is
  outside production.
- [ ] Resolve explicit MapPack11 startup, object, physics and render routes,
  including `12F5E0` and the dynamic `2E8F00` owner. This work overlaps the
  physics, gameplay and rendering rows. [Legacy reachability](LEGACY_IMAGE_REACHABILITY.md)
- [ ] Classify default native entries with retained fallbacks by admission,
  unsupported inputs and remaining child dependencies. Use exact runtime
  accounting to rank remaining paths that actually execute.

## Input conversion

- [x] Convert startup and shutdown (`1273C0`, `127430`), update and device
  discovery (`127460`, `1275B0`), device sampling (`127710`), feedback
  (`1279F0`), preset creation (`21E5D0`, `21EE30`), attachment activity
  (`21EEB0`) and the fixed TU1.5 input clock (`33B590`). The replacements
  keep the existing SDL device owner and reuse the platform clock. The
  virtual-controller and directed original comparisons together exercise
  all 571 instruction sites. The baseline lowering is available through
  the offline generator's `--translated-reference` option.
  [Native input routines](../../src/input/native_tu15_input_startup.hpp),
  [World admission](../../src/physics/physics_live_world_tu15.cpp#L5386),
  [Combined qualification](../../build/test-results/native-tu15-input-startup-20261208/qualification.json)
- [x] Remove the translated fallbacks from the seven existing input
  adapters. Preserve instruction and fault observation, caller registers,
  ordered memory effects and the zoom tail call. The 301 original sites
  are covered by seeded comparisons. The connected i386 checks exercise
  preset creation and button selection for all four local controllers.
- [x] Convert the input response curve (`188920`) and command input filter
  (`18A920`). The unchanged i386 checks cover all 267 sites, including
  floating-point edge cases, source stack writes and input filter overrides.
  [Input collection qualification](../../build/test-results/native-tu15-input-collection-20261208/qualification.json),
  [Offline collection reference](../../tests/reference/source_input_collection_tu15_reference.cpp)
- [x] Convert `21E650`, which maps each physical controller sample into
  the per-slot button, trigger, stick and presence state. It reuses the native
  `21EF20` seat gate. The 244 unchanged i386 cases cover all 558 mapping sites
  and all 51 seat-gate sites. The frozen lowering also agrees at every
  interrupted site and at invalid dispatch and write-protection faults.
  [Physical sampling caller](../../src/physics/physics_live_world_tu15.cpp#L10051),
  [Native mapping](../../src/input/native_tu15_mapped_input.hpp),
  [Qualification](../../build/test-results/native-tu15-mapped-input-20261208/qualification.json)
- [x] Convert all of `1889D0`.
  - [x] Initialize the command records, select and copy a controller sample,
    apply vehicle-seat scaling and stick response, and return through the
    command filter. Reuse the native curve at `188DE4` and `188DFD` and the
    command filter at `18987F`. The 158 unchanged i386 cases cover the 260
    converted sites, with captured original effects at the retained vector
    magnitude (`24570`) and CRT power (`37CDE8`) owner boundaries.
    [Native phases](../../src/input/native_tu15_command_collection.hpp),
    [Qualification](../../build/test-results/native-tu15-command-collection-phases-20261208/qualification.json)
  - [x] Convert acceleration, magnification, target assist, tracked-object
    look and suppressed look between `188E02` and `189255`. The unchanged
    i386 comparisons exercise all 276 sites. The full-entry cases replay
    captured original effects at required owners. Direct phase cases use
    declared assist vectors to exercise the positive-assist blend.
    [Native look-state phases](../../src/input/native_tu15_command_collection.hpp),
    [Qualification](../../build/test-results/native-tu15-command-look-20261208/qualification.json)
  - [x] Convert the button and trigger sites starting at `189255`. Retain
    source-ordered per-button inhibition, latched and held-fire flags, trigger
    pressures, and the two required owner calls at `1893AF` and `18949E`.
    The 448 unchanged i386 comparisons cover all 999 source sites across
    full calls and declared continuation inputs.
    [Native button and trigger collection](../../src/input/native_tu15_command_buttons.hpp),
    [Complete entry qualification](../../build/test-results/native-tu15-command-collection-20261208/qualification.json),
    [Original held-fire evidence](../SANDBOX_TU15_PARITY_GOAL.md#source-primary-input-and-manual-reload-checkpoint-2026-10-14)
- [x] Convert `1898A0` (429 sites and 14 direct call sites), which calls
  `1889D0` at `189906`. The native entry keeps the controller selection,
  weapon and grenade state, zoom hold, vehicle look reset, and the 12-byte
  pickup record from `153BA0`. The original i386 cases cover all 429 sites
  across complete calls and declared continuation inputs.
  [Command caller](../../src/physics/physics_live_world_tu15.cpp#L10004),
  [Native player command](../../src/input/native_tu15_player_command.hpp),
  [Qualification](../../build/test-results/native-tu15-player-command-20261208/qualification.json),
  [Original pickup evidence](../WEAPONS_TU15_GOAL_CHECKLIST.md#L103),
  [Input collection tests](../../tests/native_input_collection_tu15_tests.cpp)
- [x] Use native implementations for all 18 profile binding entries,
  including full instruction callbacks, ordered stores, interrupted
  operations, and the original register and child-call contracts. Seeded
  comparisons cover all 498 sites against the pinned lowering. The unchanged
  Xbox CPU comparison exercises the production entry and connected profile
  routines for all four local controller slots, with declared responses at
  named external owners. Preserve the original lowering in the offline
  reference fixture.
  [Profile binding source](../../src/input/source_profile_binding_tu15_generated.cpp),
  [Offline reference](../../tests/reference/source_profile_binding_tu15_reference.cpp),
  [Profile binding qualification](../../build/test-results/native-tu15-profile-binding-direct-20261208/qualification.json)
- [x] Remove the tracing fallbacks from the TU1.5 aim-assist update (`1AD4F0`)
  and biped velocity projection (`1AF490`) called by command collection.
  Release and ASan/UBSan checks each compared 39,821 executions with the
  original lowering, covering all 337 instruction sites. The public-entry
  comparison added 29,516 executions, including calls from aim assist into the
  native velocity helper. External owner calls use deterministic fixtures.
  [Production entries](../../src/gameplay/units/source_targeting_input_tu15_generated.cpp),
  [Offline reference](../../tests/reference/source_targeting_input_tu15_reference.cpp),
  [Public-entry qualification](../../build/test-results/native-tu15-targeting-direct-20261208/public-parity.json)
- [x] Remove the TU1.5 combat aim-choice fallback (`1ADF60`). The native
  adapter preserves all 97 observation sites, including interruptions after
  individual words of the candidate copy. Release compared 23,998 raw
  callback executions and 24,726 prepared callback executions with the
  original lowering. ASan/UBSan covered both callback modes. The fixture
  supplies deterministic child responses and checks their call ABI. The
  prepared production owner uses its original dispatch and contains no
  comparison body. The offline validator still reads the preserved lowering.
  [Aim-choice adapter](../../src/physics/runtime/native_tu15_aim_choice.hpp),
  [Scoped validator](../../build/test-results/native-tu15-aim-choice-20261208/validator.json),
  [Raw comparison](../../build/test-results/native-tu15-aim-choice-20261208/staged-release.json),
  [Prepared comparison](../../build/test-results/native-tu15-aim-choice-20261208/staged-prepared-release.json),
  [Specialized CMake object](../../build/test-results/native-tu15-aim-choice-20261208/specialized/qualification.json),
  [Unspecialized CMake object](../../build/test-results/native-tu15-aim-choice-20261208/unspecialized/qualification.json)
- [x] Bind the TU1.5 combat entry-kind query (`1062A0`) directly to the native
  entry walk. Release compared 12,759 raw and 13,902 prepared executions with
  the original lowering. All 33 sites matched, including intermediate loop
  state when observation stopped execution. ASan/UBSan passed for the prepared
  path. An independent 150-case replay against the unchanged TU1.5 Xbox
  executable matched all 33 sites, the defined flags, registers, and ordered
  stores.
  [Entry-kind adapter](../../src/gameplay/units/native_tu15_entry_kind.hpp),
  [Scoped validator](../../build/test-results/native-tu15-entry-kind-20261208/validator.json),
  [Raw comparison](../../build/test-results/native-tu15-entry-kind-20261208/raw-release.json),
  [Prepared comparison](../../build/test-results/native-tu15-entry-kind-20261208/prepared-release.json),
  [Xbox executable comparison](../../build/test-results/native-tu15-combat-native-entries-20261208/entry-kind-xbe-oracle.json)
- [x] Remove the TU1.5 weapon-ranges fallback (`1ADC90`). Release and
  ASan/UBSan each compared 24,560 raw and 25,288 prepared executions with the
  original lowering at all 178 instruction sites, including ordered reads,
  SSE results, stores, child-call state, and interruptions. A connected
  comparison added 29,438 executions covering the parent and its three child
  bodies at all 298 combined sites. It supplies the CRT power operation
  through the existing x87 fixture.
  [Weapon-ranges adapter](../../src/gameplay/units/native_tu15_weapon_ranges.hpp),
  [Scoped validator](../../build/test-results/native-tu15-weapon-ranges-staged-20261208/validator.json),
  [Raw comparison](../../build/test-results/native-tu15-weapon-ranges-staged-20261208/raw-release.json),
  [Prepared comparison](../../build/test-results/native-tu15-weapon-ranges-staged-20261208/prepared-release.json),
  [Connected comparison](../../build/test-results/native-tu15-combat-native-entries-20261208/connected-weapon-ranges.json),
  [Compiled CombatAction entries](../../build/test-results/native-tu15-combat-native-entries-20261208/specialized/qualification.json),
  [Compiled entries without specialization](../../build/test-results/native-tu15-combat-native-entries-20261208/unspecialized/qualification.json)
- [x] Bind TU1.5 weapon magnification (`106160`) and the LiveSupport
  slot-kind query (`106230`) directly. CombatAction retains the required
  dispatch to the CRT power owner and VehicleDirector retains its direct
  call. Both magnification copies matched all 49 instruction sites in each
  callback mode. Slot-kind matched all 38 sites, including 150 comparisons
  against the unchanged TU1.5 executable. The connected weapon-ranges
  comparison covered all 298 sites across the native parent and three native
  child queries. Its CRT power call uses the existing x87 fixture.
  [Compiled entries with operand specialization](../../build/test-results/native-tu15-combat-children-20261210/specialized/qualification.json),
  [Compiled entries without operand specialization](../../build/test-results/native-tu15-combat-children-20261210/unspecialized/qualification.json),
  [Magnification comparisons](../../build/test-results/native-tu15-weapon-magnification-20261210),
  [Slot-kind Xbox comparison](../../build/test-results/native-tu15-slot-kinds-20261209/slot-kind-xbe-oracle.json),
  [Connected comparison](../../build/test-results/native-tu15-combat-children-20261210/connected-weapon-ranges.json)
- [ ] Qualify the connected aim-choice call chain. Aim choice calls `1AE090`,
  `32B560`, and `1AF3E0` directly and dispatches `32A660` and `14CDB0`.
  Replay the chain after each owner and its children have production entries
  that preserve active observation.
  [Child routing and reference pins](../../tools/native_frame_misc_replacements.py),
  [Runtime dispatch](../../src/physics/physics_live_world_tu15.cpp)
- [x] Replace the TU1.5 aim candidate enumeration (`1AE090`). The native
  entry preserves the original SSE comparisons, live x87 cone calculation,
  player-root deduplication, and all five child calls. Raw Release, prepared
  Release, and prepared ASan/UBSan each passed 94,057 comparisons across all
  156 instruction sites. The original Xbox comparison passed 160 cases with
  the actual stack probe `32A660` and player iterator `16EA60`. The flood,
  cluster-object query, and target-chain calls used fixtures. The connected
  `1ADF60`, `1AE090`, and `1AF3E0` comparisons passed 109,118 checks across
  all 308 sites in the three owners, with fixtures for their remaining children.
  [Native candidate search](../../src/physics/runtime/native_tu15_aim_search.hpp),
  [Raw comparison](../../build/test-results/native-tu15-aim-candidates-20261210/raw-release.json),
  [Prepared comparison](../../build/test-results/native-tu15-aim-candidates-20261210/prepared-release.json),
  [Sanitized comparison](../../build/test-results/native-tu15-aim-candidates-20261210/prepared-sanitized.json),
  [Xbox executable comparison](../../build/test-results/native-tu15-aim-candidates-20261210/xbe-oracle.json),
  [Connected comparison](../../build/test-results/native-tu15-aim-candidates-20261210/connected-aim-choice.json),
  [Compiled CombatAction object](../../build/test-results/native-tu15-aim-candidates-20261210/specialized/qualification.json),
  [Object compiled without operand specialization](../../build/test-results/native-tu15-aim-candidates-20261210/unspecialized/qualification.json)
- [x] Complete the active-observation paths for the CombatAction cluster
  flood (`14D200`) and cluster-object query (`BD460`). Each of the raw Release,
  prepared Release, and prepared ASan/UBSan runs passed 74,175 flood comparisons
  and 221,026 object-query comparisons. Each unchanged Xbox routine matched
  160 cases, covering all 128 flood sites and 163 query sites without child
  fixtures. The connected aim path passed 183,296 comparisons across 530 sites
  in five native routines, including both cluster routines. Its remaining
  children use fixtures.
  [Native flood](../../src/physics/runtime/native_tu15_aim_clusters.hpp),
  [Native object query](../../src/physics/runtime/native_tu15_cluster_objects.hpp),
  [Xbox flood comparison](../../build/test-results/native-tu15-aim-clusters-20261210/14d200-xbe-oracle.json),
  [Xbox object query comparison](../../build/test-results/native-tu15-aim-clusters-20261210/bd460-xbe-oracle.json),
  [Connected aim path](../../build/test-results/native-tu15-aim-clusters-20261210/connected-aim-choice.json)
- [ ] Qualify the target chain (`1AE2B0`) with active observation. Its direct
  routes reach `1AE500`, `1AE7F0`, and a recursive call back to `1AE2B0`.
  The pinned TU1.5 executable matches all 145 generated instruction sites.
  [Target chain implementation](../../src/physics/runtime/native_tu15_aim_targets.hpp),
  [Xbox target-chain inventory](../../build/test-results/native-tu15-aim-target-chain-20261210/reference.json),
  [Original-body and child-route pins](../../tools/native_frame_misc_replacements.py)
- [x] Replace the TU1.5 visibility query (`1AF3E0`). The native owner walks
  both object parent chains, prepares the ray segment, and dispatches the
  original collision-ray call at `1AF479`. Raw Release, prepared Release,
  and prepared ASan/UBSan each passed 21,134 comparisons with 55 observed
  instruction sites. A separate comparison ran the unchanged Xbox parent
  for 160 cases and checked the child-entry and return state. These
  comparisons use a collision-ray return fixture. A connected `1ADF60` to
  `1AF3E0` comparison passed 36,579 checks across all 152 sites in those two
  owners, including candidate acceptance, rejection, and repeated ray calls.
  It uses fixtures for the remaining children.
  [Native visibility query](../../src/physics/runtime/native_tu15_aim_visibility.hpp),
  [Raw comparison](../../build/test-results/native-tu15-aim-visibility-20261210/raw-release.json),
  [Prepared comparison](../../build/test-results/native-tu15-aim-visibility-20261210/prepared-release.json),
  [Sanitized comparison](../../build/test-results/native-tu15-aim-visibility-20261210/prepared-sanitized.json),
  [Xbox executable comparison](../../build/test-results/native-tu15-aim-visibility-20261210/xbe-oracle.json),
  [Connected aim-choice comparison](../../build/test-results/native-tu15-aim-visibility-20261210/connected-aim-choice.json),
  [Compiled CombatAction object](../../build/test-results/native-tu15-aim-visibility-20261210/specialized/qualification.json),
  [Object compiled without operand specialization](../../build/test-results/native-tu15-aim-visibility-20261210/unspecialized/qualification.json)
- [ ] Replay the TU1.5 visibility query (`1AF3E0`) through the actual
  LiveSupport collision ray (`16C620`) with observation enabled. The whole-ray
  native bridge declines a full trace and the prepared owner has separate
  observed native stages. The specialized LiveSupport body retains 517 inline
  instruction sites and its child routes still need qualification.
  [Original visibility query](../../src/gameplay/units/source_combat_action_tu15_generated.cpp#L29927),
  [Xbox instruction inventory](../../build/test-results/native-tu15-aim-visibility-20261210/reference.json),
  [Prepared LiveSupport route](../../build/test-results/native-tu15-aim-visibility-20261210/current-ray-route.json),
  [Collision ray binding and limits](16C620_collision_ray.md),
  [Collision ray trace admission](../../src/physics/runtime/native_tu15_collision_ray.hpp#L395)
- [x] Convert MapPack11 DeathObjectPhases `106160`. The linked-object query
  calls the native salted lookup `BBCB0` through the existing required
  dispatch. Release and ASan/UBSan each passed 24,671 paired comparisons
  covering all 97 instruction sites in the two routines. The unchanged
  MapPack11 executable matched at the same sites across 150 cases.
  Both CMake operand modes compiled the direct entry and produced identical
  objects. The launcher-level MapPack11 check is still open.
  [Native query](../../src/gameplay/units/native_mappack11_related_object.hpp),
  [Release comparison](../../build/test-results/native-mappack11-related-object-20261210/release.json),
  [Sanitized comparison](../../build/test-results/native-mappack11-related-object-20261210/sanitized.json),
  [MapPack11 Xbox comparison](../../build/test-results/native-mappack11-related-object-20261210/xbe-oracle.json),
  [Compiler qualification](../../build/test-results/native-mappack11-related-object-20261210/specialized/qualification.json),
  [Qualification without operand specialization](../../build/test-results/native-mappack11-related-object-20261210/unspecialized/qualification.json),
  [Original MapPack11 body](../../src/gameplay/units/death_object_phases_generated.cpp#L13207),
  [MapPack11 production routing](../../src/gameplay/units/death_startup_runtime.cpp#L29)
- [x] Remove the VehicleEnvironment `BCDF0` fallback. The existing shared
  salted-datum lookup now handles the fixed TU1.5 route and every callback.
  Release and ASan/UBSan each passed 21,704 public-entry comparisons. The
  independent Xbox CPU oracle exercised the shared lookup on 732 cases.
  The full VehicleEnvironment regeneration audit requires the original research
  manifest, which is missing from this checkout. The installed-source audit
  verified exact reversal against the preserved lookup and the full source pin.
  [Public-entry comparison](../../build/test-results/native-tu15-object-lookup-direct-20261208/vehicle-release/report.json),
  [Xbox CPU comparison](../../build/test-results/native-tu15-object-lookup-direct-20261208/physical-xbe/report.json),
  [Installed-source audit](../../build/test-results/native-tu15-object-lookup-direct-20261208/vehicle-installed-audit/report.json)
- [x] Bind the other seven configured TU1.5 `BCDF0` copies directly to the
  shared lookup. The two original bodies passed 41,920 Release comparisons
  with raw callbacks. Release and ASan/UBSan each passed 84,416 comparisons
  with prepared callbacks, covering cursor publication and trace changes during
  execution. The object-material dispatch still owns its
  private lookup and the campaign AI partition compiles the native body.
  [Compiler binding](../../tools/native_object_lookup_production.py),
  [CMake objects with operand specialization](../../build/test-results/native-tu15-object-lookup-copies-20261208/specialized/qualification.json),
  [CMake objects without operand specialization](../../build/test-results/native-tu15-object-lookup-copies-20261208/unspecialized/qualification.json),
  [Raw comparisons](../../build/test-results/native-tu15-object-lookup-direct-20261208/other-copies-raw-parity.json),
  [Prepared comparisons](../../build/test-results/native-tu15-object-lookup-direct-20261208/other-copies-prepared-parity.json),
  [Prepared sanitizer comparisons](../../build/test-results/native-tu15-object-lookup-direct-20261208/other-copies-prepared-sanitized-parity.json)
- [x] Bind the four canonical `BBCB0` copies in DamageDelivery, DirectDamage,
  Vitality, and the MapPack11 unit object graph. The shared lookup uses the
  object-table root for the selected image. DamageDelivery retains its
  selected-image observation option and the other owners publish canonical
  sites. Public-entry checks passed for all four owners. Release and ASan/UBSan
  each passed 146,208 comparisons across six image and observation combinations.
  The MapPack11 CPU oracle reached all 35 lookup sites in 732 cases.
  [CMake objects](../../build/test-results/native-canonical-object-lookup-20261208/specialized/qualification.json),
  [Binding comparisons](../../build/test-results/native-canonical-object-lookup-20261208/binding-comparisons-release.json),
  [Sanitized binding comparisons](../../build/test-results/native-canonical-object-lookup-20261208/binding-comparisons-sanitized.json),
  [DamageDelivery public test](../../build/test-results/native-canonical-object-lookup-20261208/public-observations/tests.log),
  [Other public tests](../../build/test-results/native-canonical-object-lookup-20261208/public-other-owners.json),
  [MapPack11 CPU oracle](../../build/test-results/native-canonical-object-lookup-20261208/physical-mappack11/report.json),
  [DamageDelivery observer policy](../../src/gameplay/units/source_damage_delivery_runtime_generated.cpp#L95)
- [ ] Verify all input paths through a built launcher-selected candidate.
  An earlier Linux Release engine passed both Waterworks input checks
  with the existing read-only observer API. The tested configuration
  includes the targeting input and TU1.5 `BCDF0` changes. It predates the
  canonical `BBCB0` and direct CombatAction bindings. The current Release
  includes those bindings, passed launcher qualification, and submitted
  eight Waterworks frames through Halo2-Launcher. The input-specific tests
  still need to run against this launcher-selected cohort.
  [CTest results](../../build/test-results/native-tu15-input-integration-read-only-20261208/tests.log),
  [Integration run](../../build/test-results/native-tu15-input-integration-read-only-20261208/report.json),
  [Fixture replays](../../build/test-results/native-tu15-input-integration-read-only-20261208/fixture-replays.json),
  [Launcher verification](../../build/test-results/launcher-current-release-retry-20261208/post-publication.json)

## Platform conversion in progress

- [x] Replace the settings wrapper and import thunk (`2E0FE2`, `2E101C`) in
  the startup settings library. The translated source belongs to the comparison
  test. Release and ASan/UBSan comparisons pass.
- [x] Replace `32CBC0`, the CRT floating-point formatter registration called
  by cold TU1.5 world startup. The native entry publishes the six table stores
  in order and preserves observer and return behavior. Release and ASan/UBSan
  each passed 2,116 comparisons against the regenerated reference, including
  return-stack aliases and fault prefixes. This removes one translated body
  from the December 8 baseline. Full candidate startup coverage remains in the
  completion checks. [Qualification](../../build/test-results/native-crt-float-registration-20261208/qualification.json)
- [x] Replace the formatter entry bodies installed by the registration table
  (`331E10`, `331ABD`, `331B22`, `331A65`, `331B08`) and the binary64 and
  binary32 conversion wrappers (`332DFF`, `332E15`). All seven appear in
  normal regeneration. Release and ASan/UBSan each passed 5,825 comparisons
  through the public CRT entry. They cover 2,816 complete returns and 3,009
  interrupted prefixes, with real in-unit calls and test implementations for
  external CRT callbacks. [Qualification](../../build/test-results/native-crt-float-formatters-20261208/qualification.json)
- [x] Replace the wide and narrow parser setup (`332E2B`, `332E58`) and
  the complete binary encoding call tree (`332CA7`, `332B07`, `332B39`,
  `332B86`, `332BF8`, `332C13`, `332C2C`, `3336F0`). Both compiler
  builds matched the regenerated reference in 12,717 comparisons, including
  6,208 returns and 6,509 interrupted paths. The probe reached all 400
  source instruction sites of the ten replacements and independently checked
  the binary32 and binary64 encodings of signed zeros, ones and twos.
  [Qualification](../../build/test-results/native-crt-float-encoding-20261208/complete/qualification.json)
- [x] Replace decimal digit accumulation (`3337CA`, `333711`, `33376F`)
  and power-of-ten scaling (`333ABA`, `333898`, `33379D`). Release and
  ASan/UBSan each matched the regenerated reference in 16,599 comparisons.
  Both reached all 387 source instruction sites of the six replacements.
  Independent expected outputs cover digit accumulation, exact scaling and
  multiplication, including each rounding carry.
  [Qualification](../../build/test-results/native-crt-float-decimal-20261208/complete/qualification.json)
- [x] Replace the shared decimal scanner (`332E85`) using the native digit
  accumulation and scaling paths. Release and ASan/UBSan each passed
  22,283 comparisons through the public CRT entry, including 5,684 direct
  scanner cases. Both reached all 388 scanner instruction sites. Independent
  expected values checked end pointers, extended encodings and range status.
  Locale-specific classification used a test callback. Both binary32 and
  binary64 callers ran the real in-unit scan and encode paths.
  [Qualification](../../build/test-results/native-crt-float-scanner-20261208/complete/qualification.json)
- [x] Replace the binary64 unpacker and digit generators (`3333C8`, `333B30`,
  `333482`) using the native extended significand arithmetic. Compare
  subnormal, non-finite and rounding cases and check exact extended
  encodings and decimal digit strings. Both builds reached all 341 sites.
- [x] Replace the digit rounding and text output helpers (`333349`,
  `331B60`, `331B83`, `331C8A`) and their scientific, fixed and general
  callers (`331C2C`, `331D31`, `331D83`). Release and ASan/UBSan each
  matched the regenerated reference in 41,281 comparisons, exercising
  all 703 sites across the ten formatting replacements. Independent
  expected strings cover rounding, locale separators and exponent case.
  [Formatting qualification](../../build/test-results/native-crt-float-format-complete-20261208/complete/qualification.json)
- [x] Add native character classification (`32F05C`) and lowercase
  conversion (`32B98D`) to the public CRT dispatcher. The integrated
  component probe matched in 50,438 comparisons per build and reached
  all 29 character sites. It used the real character routines and the
  existing shared Process memory move on the production side.
  [Character and callback qualification](../../build/test-results/native-crt-float-character-route-20261208/complete/qualification.json)
- [x] Publish the scanner phase targets, binary conversion layouts,
  scientific exponent and non-finite strings, and EOF classification
  in the cold world. The published payloads match the pinned TU1.5 image
  and the cold-world data test passed in a disposable Release build.
  [Cold data validation](../../build/test-results/native-crt-float-cold-data-20261208/report.json)
- [x] Replace the shared CRT memory move (`326E20` in MapPack11,
  `32A990` in TU1.5). The Process, stencil portal and multiplayer providers
  share one native implementation. Both private copies now cover the
  original alignment and short-copy branches. The Release probe compared
  30,434 cases through each public route, including both Process images.
  It reached all 231 instruction sites and compared 1,600 original CPU runs
  across the two images. A companion ASan/UBSan probe exercised the same
  cases with the exact multiplayer copy body. The multiplayer owner CTest
  and the 50,438-case integrated CRT probe also passed.
  [Public routes](../../build/test-results/native-crt-memmove-20261208/public-dispatch/qualification.json),
  [Release and sanitizer comparison](../../build/test-results/native-crt-memmove-20261208/comparison/qualification.json),
  [Multiplayer CTest](../../build/test-results/native-crt-memmove-multiplayer-20261208/report.json),
  [Integrated CRT](../../build/test-results/native-crt-float-native-copy-20261208/complete/qualification.json)
- [x] Replace Process startup, timer initialization and timer arming
  (`2D7F8E`, `2DC5FF`, `2DC5D2`) for MapPack11 and TU1.5. The TU1.5
  production entry exercised both power settings with the native settings,
  shutdown, timer and virtual-memory owners. Full startup published the heap
  and reached its next title-specific owner.
  [Native startup and timer check](../../build/test-results/native-process-startup-helpers-20261208/host-timer/qualification.json)
- [x] Replace the Process SEH prologue and epilogue (`326B74`, `326BAF`)
  and descriptor release (`2D9803`). Compare the saved frame, FS chain,
  return state and free-list writes. The startup, SEH and descriptor group
  matched 7,202 comparisons per build in Release and ASan/UBSan across
  both images, including 4,770 interrupted paths and all 207 replacement
  instruction sites. The probes exercised the original heap constructor
  through the same Process dispatcher. Another 474 cases ran the original
  image instructions as a reference with declared kernel callback behavior.
  [Native source](../../include/halo2/detail/native_process_startup.hpp),
  [Process dispatcher comparison](../../build/test-results/native-process-startup-helpers-20261208/complete/qualification.json),
  [Original CPU comparison](../../build/test-results/native-process-startup-helpers-20261208/original-cpu/qualification.json)
- [x] Replace descriptor acquisition (`2D96E3` / `2DD193`) and connect its
  reserve, commit and release calls to the shared native virtual-memory owner.
  Both images exhausted the first descriptor page and committed the next page
  through the platform dispatcher. The original reference comparison also
  exercised commit failure, cleanup and allocation rejection with supplied
  kernel callback results.
- [x] Replace uncommitted-range insertion and merging (`2D9824` / `2DD2D4`)
  through native descriptor acquisition and release. Both images merged two
  adjacent ranges through the real host-backed free list after inserting a
  bridging range. With the previous Process replacements, Release and
  ASan/UBSan each passed 28,102 comparisons and reached all 381 replacement
  instruction sites. A separate probe ran 574 cases against the pinned
  original instructions.
  [Native range source](../../include/halo2/detail/native_process_heap_ranges.hpp),
  [Platform regression](../../build/test-results/native-process-startup-helpers-20261208-ranges/platform-regression/qualification.json),
  [Host virtual memory](../../build/test-results/native-process-startup-helpers-20261208-ranges/host-resources/qualification.json),
  [Process dispatcher comparison](../../build/test-results/native-process-startup-helpers-20261208-ranges/complete/qualification.json),
  [Original CPU comparison](../../build/test-results/native-process-startup-helpers-20261208-ranges/original-cpu/qualification.json)
- [x] Replace free-block insertion (`2D9D19` / `2DD7C9`). Compare small
  buckets, bitmap updates, sorted large buckets, split blocks and the ordered
  successor metadata stores.
- [x] Replace segment registration (`2DA2EB` / `2DDD9B`) through the native
  range and free-block owners. Both images rejected a zero-byte commitment
  and committed one Linux-backed page for a 16-byte request through the
  platform dispatcher. The checked compatibility source establishes the
  zero-size rejection and rounding of a positive commit span. Release and
  ASan/UBSan each passed 34,044 comparisons across all 575 replacement
  instruction sites in the Process group. The original instruction probe
  passed 674 cases with declared kernel callback behavior.
  [Native source](../../include/halo2/detail/native_process_heap_segment.hpp),
  [Platform regression](../../build/test-results/native-process-startup-helpers-20261208-segment/platform-regression/qualification.json),
  [Process dispatcher comparison](../../build/test-results/native-process-startup-helpers-20261208-segment/complete/qualification.json),
  [Original CPU comparison](../../build/test-results/native-process-startup-helpers-20261208-segment/original-cpu/qualification.json),
  [Pinned Cxbx compatibility source](https://github.com/Cxbx-Reloaded/Cxbx-Reloaded/blob/585c49a50af1255ab155099e06f24505f9c5a800/src/core/kernel/memory-manager/VMManager.cpp#L1176)
- [x] Replace heap construction (`2DA83A` / `2DE2EA`) with the native
  segment and platform owners. Retain caller-supplied backing and callback
  fields, lock initialization, resource-failure branches and SEH cleanup.
  Release and ASan/UBSan each passed 46,796 Process comparisons and reached
  all 320 constructor sites in both images. The original CPU probe passed
  766 cases, including 142 direct constructor cases with declared kernel
  callbacks. Real Linux reservations and locks passed the platform and
  six-case Title Update 1.5 bootstrap checks.
  [Native constructor](../../include/halo2/detail/native_process_heap_constructor.hpp),
  [Process comparison](../../build/test-results/native-process-startup-helpers-20261208-constructor/complete/qualification.json),
  [Original CPU comparison](../../build/test-results/native-process-startup-helpers-20261208-constructor/original-cpu/qualification.json),
  [TU1.5 heap bootstrap](../../build/test-results/native-process-startup-helpers-20261208-constructor/title-update-bootstrap/qualification.json),
  [Platform regression](../../build/test-results/native-process-startup-helpers-20261208-constructor/platform-regression/qualification.json),
  [Process source](../../src/platform/source_process_heap_runtime_generated.cpp),
  [Platform join](../../src/platform/source_process_heap_platform.cpp)
- [x] Reuse the native descriptor release, range insertion, free-block
  insertion and segment registration bodies in the TU1.5 heap-growth
  provider (`2DD2B3`, `2DD2D4`, `2DD7C9`, `2DDD9B`). Preserve the TU1.5
  instruction and store addresses and the descriptor acquisition callback
  at `2DD322`. Each comparison build passed 6,290 cases and reached all
  267 sites across the four entries. The pinned generator supports the
  native output and the offline reference output.
  [Growth comparison](../../build/test-results/native-process-startup-helpers-20261208-constructor/growth-aliases/qualification.json),
  [Regenerated reference comparison](../../build/test-results/native-process-startup-helpers-20261208-constructor/growth-regenerated-comparison/qualification.json),
  [Generator check](../../build/test-results/native-process-startup-helpers-20261208-constructor/growth-regeneration/qualification.json)
- [x] Replace `2DD367`, `2DD524` and `2DDEB9` in both the TU1.5 heap-growth
  and live physics-support providers, and reuse coalescing (`2DD524`)
  in the scene constructor. Keep each call to the externally registered
  callback or child owner. Release and ASan/UBSan passed 12,572 comparisons
  through the growth provider and reached all 529 replacement sites. An
  original CPU probe passed 201 cases. Extracted live-support and scene
  routes passed 12,524 and 2,002 comparisons per build, respectively.
  The native bootstrap grew an existing segment and reserved and committed
  real Linux backing for a fresh segment. It also checked the descriptor
  acquisition instruction and store attribution.
  [Native growth source](../../include/halo2/detail/native_tu15_heap_growth.hpp),
  [Growth comparison](../../build/test-results/native-process-startup-helpers-20261208-growth/complete/qualification.json),
  [Original CPU comparison](../../build/test-results/native-process-startup-helpers-20261208-growth/original-cpu/qualification.json),
  [Live support dispatch](../../build/test-results/native-process-startup-helpers-20261208-growth/live-dispatch/qualification.json),
  [Scene dispatch](../../build/test-results/native-process-startup-helpers-20261208-growth/scene-dispatch/qualification.json),
  [Native bootstrap](../../build/test-results/native-process-startup-helpers-20261208-growth/title-update-bootstrap/qualification.json),
  [Provider regeneration](../../build/test-results/native-process-startup-helpers-20261208-growth/regeneration/qualification.json),
  [Provider type checks](../../build/test-results/native-process-startup-helpers-20261208-growth/final-provider-typecheck/qualification.json)
- [ ] Restore full live-support regeneration. The existing component tick
  binding rejects its current parent or direct vehicle-child input. The heap
  replacements regenerated in an isolated heap check, and the checked-in
  provider passed configured operand preparation and partitioning.
  [Component tick binding](../../tools/native_object_component_tick_replacements.py),
  [Generator result](../../build/test-results/native-process-startup-helpers-20261208-growth/regeneration/qualification.json)
- [x] Replace renderer free-page decommit (`2DE040`) and the heap-free
  lock cleanup (`2DF06A`). The native decommit path retains the reservation,
  reuses the Process descriptor and free-list owners, and preserves the
  caller-owned commitment route. Each comparison build passed 6,213 cases
  across all 230 instruction sites. The original CPU probe reached the same
  sites in 164 cases. The Linux host check covers holes, surviving adjacent
  pages, zero-filled recommits, and checkpoint restore.
  [Native renderer heap helpers](../../include/halo2/detail/native_tu15_heap_decommit.hpp),
  [Offline comparison](../../build/test-results/native-tu15-heap-free-20261208/body-comparison/qualification.json),
  [Original CPU comparison](../../build/test-results/native-tu15-heap-free-20261208/original-cpu/qualification.json),
  [Generator comparison](../../build/test-results/native-tu15-heap-free-20261208/generation/qualification.json),
  [Host memory test](../../build/test-results/native-tu15-heap-free-20261208/host-memory/report.json),
  [Real descriptor and memory integration](../../build/test-results/native-tu15-heap-free-20261208/platform-integration/qualification.json)
- [x] Bind the renderer `NtFreeVirtualMemory` decommit at `2DE150` and the
  coalescer's read-only guard comparison at `2DD5C3`, `2DD632`, `2DD70F`, and
  `2DD793`. The authenticated import cell `41B6D8` selects Xbox ordinal 269
  (`RtlCompareMemoryUlong`).
  [Virtual memory adapter](../../src/platform/source_process_heap_platform.cpp),
  [TU1.5 import pins](../../tools/generate_scene_device_constructor_tu15.py),
  [Guard comparison tests](../../build/test-results/native-tu15-heap-free-20261208/platform-integration/qualification.json),
  [Xbox kernel thunk table](https://github.com/Cxbx-Reloaded/Cxbx-Reloaded/blob/master/src/core/kernel/exports/KernelThunk.cpp#L306-L325)
- [x] Replace the parent TU1.5 renderer heap free routine (`2DEE89`) and
  reuse the Process exception-frame handlers for the paired-image World
  entries (`326B74`, `326BAF`). Preserve the null, notification, small-bin,
  sorted-bin, split, decommit, whole-release and lock-cleanup paths.
  Release and ASan/UBSan each passed 5,631 comparisons, including interrupted
  calls. The independent TU1.5 CPU comparison passed 280 cases across all 190
  parent, exception-frame and cleanup sites. The World helpers passed 809
  comparisons per image and observation mode.
  [Native renderer free](../../include/halo2/detail/native_tu15_heap_free.hpp),
  [Parent and World regeneration](../../build/test-results/native-tu15-parent-heap-free-20261208/regeneration/qualification.json),
  [Parent comparison](../../build/test-results/native-tu15-parent-heap-free-20261208/body-comparison/qualification.json),
  [Original CPU comparison](../../build/test-results/native-tu15-parent-heap-free-20261208/original-cpu/qualification.json),
  [Paired World frames](../../build/test-results/native-tu15-parent-heap-free-20261208/paired-seh/qualification.json)
- [x] Bind the whole-reservation release at `2DF042` and the matching large
  implicit reserve-and-commit import at `2DB2C9` (`2DED79` in TU1.5). The
  Linux memory owner returns the full released extent and preserves failure
  status for absent reservations or interior addresses. The recompiled
  providers passed small signing-heap reuse and two locked large allocation
  and release cycles. The memory-call tests reached both images, and the
  native CRT bootstrap allocated a fresh large block.
  [Host memory test](../../build/test-results/native-tu15-parent-heap-free-20261208/host-memory/report.json),
  [Compiled provider integration](../../build/test-results/native-tu15-parent-heap-free-20261208/full-providers/qualification.json),
  [Both image bindings and CRT bootstrap](../../build/test-results/native-tu15-parent-heap-free-20261208/crt-bootstrap/qualification.json)
- [x] Share native heap allocation entry, exact-size bucket removal,
  whole virtual allocation, zeroing, and completion across World `2DAC5E`
  (`2DE70E` in TU1.5) and the fixed MapPack11 startup copy. Preserve the
  original lock and notification frames. The explicit MapPack11 dispatcher
  now routes the original frame, lock-cleanup, bitmap and free-list children
  to their native owners. Release and ASan/UBSan each passed 5,896 comparisons
  across six routes. Original CPU comparisons reached all 186 converted
  allocator and cleanup sites in both images, and both bitmap leaves passed
  35 cases per image.
  [Shared native allocation phases](../../include/halo2/detail/native_world_heap_allocation.hpp),
  [Source comparison](../../build/test-results/native-world-heap-allocation-phases-20261208/body-comparison/qualification.json),
  [Original CPU comparison](../../build/test-results/native-world-heap-allocation-phases-20261208/original-cpu/qualification.json),
  [Recompiled TU1.5 provider integration](../../build/test-results/native-world-heap-allocation-phases-20261208/full-providers/qualification.json),
  [Recompiled MapPack11 provider integration](../../build/test-results/native-world-heap-allocation-phases-20261208/legacy-compiled/qualification.json)
- [x] Share native bitmap group traversal, higher-bucket selection, sorted
  free-list search, unlinking and the growth call site across both allocator
  copies. Release and ASan/UBSan each passed 5,896 comparisons across all six
  routes. The pinned Xbox CPU runs passed 460 cases per image and reached
  308 of the 309 converted allocator and cleanup sites. The remaining site
  is the default branch for a bitmap group outside 0–3. The allocator enters
  bitmap search only for a request below 128 units. The rebuilt MapPack11
  startup provider exercised sorted selection and bitmap selection across
  word boundaries.
  [Shared native allocation search](../../include/halo2/detail/native_world_heap_allocation.hpp),
  [Source comparison](../../build/test-results/native-world-heap-allocation-search-20261208/body-comparison/qualification.json),
  [Original CPU comparison](../../build/test-results/native-world-heap-allocation-search-20261208/original-cpu/qualification.json),
  [Recompiled MapPack11 provider](../../build/test-results/native-world-heap-allocation-search-20261208/legacy-compiled/qualification.json),
  [Recompiled TU1.5 provider](../../build/test-results/native-world-heap-allocation-search-20261208/full-providers/qualification.json)
- [x] Replace block splitting and coalescing in both allocator bodies
  (`2DAED8`–`2DB248`, with shared completion starting at `2DB249`).
  Release and ASan/UBSan each passed 7,420 comparisons. Original CPU
  checks covered all 259 split sites in each image, including exact
  and one-unit remainders, busy and free neighbors, both bin types, and
  the oversized remainder handoff. Both rebuilt runtime providers called
  the existing native insertion owner and published the resulting block
  headers, links and free-unit counts.
  [Shared native block split](../../include/halo2/detail/native_world_heap_allocation.hpp),
  [Paired World allocator](../../src/physics/runtime/physics_world_runtime_generated.cpp),
  [Fixed MapPack11 allocator](../../src/gameplay/units/death_startup_runtime_generated.cpp),
  [Source comparison](../../build/test-results/native-world-heap-allocation-split-20261208/body-comparison/qualification.json),
  [Original CPU comparison](../../build/test-results/native-world-heap-allocation-split-20261208/original-cpu/qualification.json),
  [Recompiled TU1.5 provider](../../build/test-results/native-world-heap-allocation-split-20261208/full-providers/qualification.json),
  [Recompiled MapPack11 provider](../../build/test-results/native-world-heap-allocation-split-20261208/legacy-compiled/qualification.json)
- [x] Connect and qualify the explicit MapPack11 heap-growth handoff
  at `2DA409` and its heap-free counterpart at `2DB3D9`. The pinned
  image layouts identify the code, kernel import and free exception
  scope addresses for 11 shared bodies. The MapPack11 multiplayer world
  routes the original heap frames to the shared native growth, commit,
  coalescing, decommit and release owners. Recompiled provider tests
  exercised growth in the original reservation, growth through a new
  reservation, ordinary free with page decommit, null free, and release
  of a whole virtual reservation. Original CPU comparisons matched the
  instruction visits, registers and committed bytes in both growth
  scenarios and across the three free caller frames. Kernel calls and
  the host notification were supplied at the declared service boundaries.
  [Native platform handoff](../../src/platform/source_process_heap_platform.cpp),
  [Pinned image layout comparison](../../build/test-results/native-world-heap-allocation-split-20261208/legacy-heap-image-layout.json),
  [Existing-reservation CPU comparison](../../build/test-results/native-mappack11-heap-lifecycle-20261208/original-cpu/qualification.json),
  [New-segment CPU comparison](../../build/test-results/native-mappack11-heap-lifecycle-20261208/original-new-segment/qualification.json),
  [MapPack11 ASan/UBSan](../../build/test-results/native-mappack11-heap-lifecycle-20261208/legacy-asan-ubsan/qualification.json),
  [TU1.5 provider regression](../../build/test-results/native-mappack11-heap-lifecycle-20261208/full-providers/qualification.json),
  [Configured Release owners](../../build/test-results/native-mappack11-heap-lifecycle-20261208/configured-graph/qualification.json)
- [ ] Exercise MapPack11 heap growth and release during a complete supported
  world session. The current compiled fixture reaches growth through the
  startup allocator and submits the exact original frames for the three
  free callers. Verify which constructed world routes execute those callers.
  [Legacy reachability](LEGACY_IMAGE_REACHABILITY.md)
- [ ] Restore full MapPack11 startup regeneration. The allocator entry
  regenerated and matched in isolation. The complete generator still expects
  the lighting-closure report under the historical shield-live research
  directory.
  [Scoped MapPack11 regeneration](../../build/test-results/native-world-heap-allocation-split-20261208/legacy-regeneration/qualification.json)
- [x] Convert the owned modified Complex4627 status routine, both interrupt
  lowering entries, and the original TU1.5 power DPC. Compare status
  conversion against 786 original CPU cases. The final range-loop exit
  requires passing a `0xffffffff` threshold, above the largest normalized
  status `0xcfffffff`. Verify all 67 interrupt instruction sites with 43
  additional original-code cases using declared scheduler returns. The power
  DPC passed 40 original Xbox CPU cases and both real Linux timerfd expiration
  routes, including the shutdown request to its owner.
  [Status and interrupt comparison](../../build/test-results/native-tu15-status-interrupt-timer-20261208/original-reference/qualification.json),
  [Returning scheduler cases](../../build/test-results/native-tu15-status-interrupt-timer-20261208/extended-interrupt/qualification.json),
  [Power callback and timerfd qualification](../../build/test-results/native-tu15-status-interrupt-timer-20261208/power-dpc/qualification.json)
- [x] Replace the one-shot entry, dispatch-level raise, timer bucket
  initialization, DPC initialization and timer record initialization in the
  modified-BIOS timer provider. Release and ASan/UBSan passed the 55-case
  interrupt and timer reference cohort, including nine connected timer returns.
  [Native timer procedures](../../include/halo2/detail/native_tu15_kernel_timer.hpp),
  [Connected timer qualification](../../build/test-results/native-tu15-status-interrupt-timer-20261208/original-reference/qualification.json)
- [x] Replace the remaining modified-BIOS timer scheduling bodies at
  `8001951C`, `8001C4CF`, `8001C3CF` and `8001CCAC`. The expanded
  original-code checks reached all 304 sites across the nine timer
  procedures. Release and ASan/UBSan passed the procedure and connected
  interrupt corpora plus 14 targeted cases for timer replacement,
  deadline ordering, changing clock samples, and periodic reinsertion.
  The targeted cases provide declared clock inputs and scheduler returns.
  [Native timer provider](../../src/platform/source_tu15_timer_runtime_generated.cpp),
  [Original procedure checks](../../build/test-results/native-tu15-kernel-timer-scheduling-20261208/original-reference/qualification.json),
  [Extended scheduling checks](../../build/test-results/native-tu15-kernel-timer-scheduling-20261208/extended/qualification.json)
- [ ] Verify live startup, timer dispatch and scheduler ownership in each
  supported runtime route. Both current launcher selections name the same
  pinned Linux executable. Its ELF symbol table contains zero of the six
  audited timer, status, interrupt and explicit startup entry points. The
  configured source graph includes their providers and the test targets
  exercise their explicit compositions.
  [Launcher package inspection](../../build/test-results/native-tu15-kernel-timer-scheduling-20261208/launcher-inspection/qualification.json)

The CRT floating-point provider supplies native bodies for all 35 original
entries, the two character callbacks, and the shared copy dependency through
the Process provider. All 12 Process routine bodies now use native code for
both selected images. The wider platform and renderer providers remain in
the conversion queue.
[CRT production source](../../src/platform/source_crt_float_tu15_generated.cpp),
[Process production source](../../src/platform/source_process_heap_runtime_generated.cpp)

## Completion checks

- [ ] Verify each replacement through its production entry point with the
  available source or original reference. Compare return state, ordered
  memory and I/O, callbacks and interrupted paths where applicable.
- [ ] Build a complete Release candidate from a coherent source snapshot.
  Record source and binary hashes and the production dependency inventory.
- [ ] Run accounting and parity on cold startup, menus, campaign transitions
  and saves, and shipped multiplayer maps with representative local and online
  configurations. Verify zero translated production execution, including
  conditional fallback routes and supported legacy images.
- [ ] Verify the qualified runtime through the launcher selection path.
- [ ] Preserve reference evidence and bounded reports, retire obsolete
  production routes, and verify that owned scratch and builds were removed.

Detailed historical component proofs remain in the
[native replacement checklist](../NATIVE_REPLACEMENT_CHECKLIST.md) and the
[conversion work log](REMAINING_TRANSLATED_CHECKLIST_20261119.md).
