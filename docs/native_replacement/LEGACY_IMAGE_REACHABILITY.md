# Legacy image production reachability

The migration scope includes all reachable compiled production variants.
Fixed MapPack11 state construction establishes the selected image. The
initial reachability audit below was static. Later component runs are
recorded alongside the routes they exercise.

The configured Linux x86_64 Release `halo2_native` File API closure includes
all nine fixed-MapPack11 generated units below. They contain 924 translated
function instances. These were omitted by the earlier inventory expression,
which did not recognize `[[gnu::noinline]]` before function definitions. The
corrected parser finds 8,794 address-named functions, agreeing with an independent
definition scan, plus three descriptive owners across all 187 generated units.
The complete 8,797 subtotal includes `producer`, `run_status`, and
`source_run_tu15_power_dpc`; 8,749 belong to the 180 units in the recorded
configured production closure. Later native bindings do not change this source
ownership count or establish execution of retained bodies.

| Fixed MapPack11 generated unit under `src/` | Function instances |
| --- | ---: |
| `gameplay/units/death_startup_runtime_generated.cpp` | 418 |
| `gameplay/units/death_object_phases_generated.cpp` | 261 |
| `gameplay/units/unit_object_runtime_generated.cpp` | 90 |
| `gameplay/units/death_world_physics_runtime_generated.cpp` | 61 |
| `physics/collision/source_segment_collision_generated.cpp` | 40 |
| `gameplay/units/death_world_scheduler_generated.cpp` | 22 |
| `gameplay/units/biped_postphysics_phase_generated.cpp` | 20 |
| `gameplay/units/biped_postphysics_runtime_generated.cpp` | 6 |
| `rendering/source_point_collision_runtime_generated.cpp` | 6 |

## Route conditions

The ordinary MCC constructor uses compiled TU1.5 data and constructs
`PhysicsLiveWorldTu15`. Campaign ownership explicitly requires TU1.5. This
qualifies only those paths, not every branch of the shipped application.

The application parser still exposes `--gameplay-xbe PATH` and
`--mp-source-object-world DIRECTORY` in `src/app/main.cpp`. Multiplayer world
construction passes that supplied `OriginalData` into `Cache`, then the
explicit-image `MultiplayerObjectRuntime` constructor. `OriginalData::load_xbe`
recognizes MapPack11; the constructor's non-TU1.5 branch constructs `Impl`,
whose state bank and startup executor are explicitly MapPack11. `source_storage`
requires explicit source-world selection when TU1.5 automatic admission is
absent. No offline-only assertion was found along that application path.

This is a static callable path. Successful full-world construction for every
asset/configuration, current launcher selection and actual execution of all
legacy functions have not been demonstrated. An unsupported later operation
does not prove that the preceding compiled startup/resource work is unreachable.

## Named remaining owners

| Owner | Production evidence | Dynamic qualification |
| --- | --- | --- |
| `12F5E0` | In the startup ownership table and exported generated switch. MapPack11 `Impl::preload_render_model` directly requests and polls it; `Impl::build_world_model` supplies it as the geometry resource callback. Public wrappers select these methods when the TU1.5 owner is absent. Seven generated startup routines also call it literally. | Real execution under the explicit MapPack11 route remains unproved by this audit. It remains required migration work. |
| `2E8F00` | In the object-phase ownership table, exported generated switch and common dynamic dispatcher. Its complete translated `State` body is compiled into `halo2_systems`. | No distinct literal caller found outside the entry switch/dispatcher; vtable or callback reachability is unresolved. Keep the owner in the ledger until its dynamic route is proved or an actual production exclusion is established. |

The new inventory records constructor image scope and gives fixed MapPack11
entries `observed_map_pack11_entry`, with `observed_tu15_entry` null. The census
now parses attributed functions and excludes a fixed other-image unit only
when analyzing a particular image. Unknown/mixed constructors stay unresolved;
the checked vehicle observation remap remains explicit.

## December 12 BSP contact routes

- The native fixed DeathStartup caller `1E1C10` reaches native `1E1CB0`,
  which keeps the `11FD00` SegmentCollision required-owner call.
  Both bodies run through native kernels in the linked public comparison,
  with zero translated statements across all three observation modes.
  [Linked caller and child comparison](../../build/test-results/native-bsp-surface-visit-original-20261212/public-mappack-native-child.json)
  The two-image projected-tree comparison covers all 52 caller sites.
  [Configured projected-tree binding](../../build/test-results/native-bsp-projected-tree-20261212/configured.json)
- Fixed DeathStartup `1E1890` now traverses 3D contact nodes natively and
  calls the native projected tree at `1E1C10`. The two-image comparison
  exercises every parent site and matches 1,748 native and original cases.
  Full-engine activation and the outer `1E1800` caller remain in validation.
  [Configured 3D traversal proof](../../build/test-results/native-bsp-sphere-tree-20261212/combined-qualified.json)
- DeathObjectPhases `1CE830` unlinks the spatial partition through
  UnitObjectRuntime's native `16D4C0` datum deletion. Scoped public
  comparisons and the raw and selected configured accounting use the same
  prepared source hashes. PhysicsPoolStartup's separate `16D4C0` entry
  supports both images and retains canonical store identities.
  [Partition and datum qualification](../../build/test-results/native-observed-partition-removal-20261212/qualified.json),
  [Pool startup datum qualification](../../build/test-results/native-observed-datum-copies-20261212/current.json)

## December 12 CRT routes

- The fixed MapPack11 lock finalizer `32753E` calls the native release
  owner, and exit registration `327544` preserves the original child
  result before its public status return. The linked comparisons cover
  15 original lock cases and 12 original registration cases.
  [Lock finalizer](../../build/test-results/native-crt-lock-finalizer-20261213),
  [Exit registration](../../build/test-results/native-crt-exit-registration-20261213)
- MapPack11 `33785C` uses the native virtual allocation policy in the
  mixed and fixed provider inputs. The installed comparison checks 284
  original cases, including TLS updates and mutable import targets.
  [Configured link and image checks](../../build/test-results/native-legacy-virtual-alloc-20261213/installed-physical.json)
- The fixed World scheduler routes `27DB69` through the native `327909`
  tail and the public DeathStartup `32B221` free owner. The installed
  linked original comparison covers 12 cases through the return, heap-free,
  and lock-import boundaries. [Installed MapPack11 World proof](../../build/test-results/native-crt-free-tail-20261212/fixed-world-installed.json)
- Fixed DeathStartup uses the native clock at `32803E` and import tail
  `336983`. The existing multiplayer clock consumes that tail with return
  address `32804C`. The original TU1.5 solver instruction at `32803E`
  belongs to a separate generated World observation route. [Clock caller evidence](../../build/test-results/native-crt-time-20261212/callers.json)
- The fixed UTF-16 copy `326D7D` reaches DeathStartup from `1A15A4`.
  The public comparison uses the configured ABI and native copy body.
  [Public copy check](../../build/test-results/native-crt-bounded-utf16-20261212/public-provider-current.json)
- Fixed DeathStartup owns native x87 integer conversion `32909C` with the
  original 64-bit spill. It passes 24 original caller comparisons through
  one complete internal caller and three cross-owner continuations. Both
  configured Release providers compile, and the conversion body has zero
  translated accounting sites. The provider's established C1 policy
  differs in 19 direct observations and zero caller observations.
  [Public-provider comparison](../../build/test-results/native-crt-ftol2-20261212/mappack-provider-r3.json)
- Fixed DeathStartup uses the native millisecond clock `337A40` with
  ordinal 156 in cell `417CD4`. The public entry matches 33 original
  cases in each observer mode and has zero translated sites. Fifteen
  original continuations per mode cover all five configured callers,
  including the service refresh before the value is read.
  [Public clock and caller comparison](../../build/test-results/native-millisecond-clock-20261212/production-map-callers.json)
- Original MapPack11 entries `328489`, `3283C4`, `329F2E`, `329F53`,
  `329F78` and `32C921` serve as references for the TU1.5 bounded
  wide formatter and output ports. The configured binding belongs to
  TU1.5 CombatAction. The MapPack11 `329FB5` wide parser is tracked
  separately from the unrelated TU1.5 instruction at that address in
  the World observation namespace.
  [Wide formatter source census](../../build/test-results/native-crt-wide-flush-20261213/census-delta.json),
  [Both original parser control flows](../../build/test-results/native-crt-wide-parser-count-20261213/whole-wide-parser-audit.json)
- MapPack11's original constructor table at `469448` lists `329088`,
  which calls the float registration entry `329050`. The six cells
  `469BC0..469BD4` start at cold-fatal `32F977`. Registration writes
  `32E2A0`, `32DF4D`, `32DFB2`, `32DEF5`, `32DF98`, and
  `32E2A0`. The installed multiplayer startup loads the image data and
  skips that constructor. Fixed DeathStartup and the scheduler call
  `327F10`. The two guarded calls send the four integer/string startup
  patterns at `11E0FF` and `1C7EAD` through the native bounded formatter
  using the shared startup bank. It matches 28 focused returns,
  including exact-capacity and truncation behavior. The startup-file
  fixture also passes in a scoped link with fresh startup and memory
  providers. The audited
  configuration lacks a general narrow route to `3296E8` or a wide
  route to `329FB5`. The registered methods
  and optional initializer have standalone native implementations with
  separate original-image checks. Installed registration and both parser
  routes require same-image production admission.
  [Original operands and configured routes](../../build/test-results/native-crt-mappack11-float-registration-20261213/audit.json),
  [Linked bounded startup proof](../../build/test-results/native-crt-mappack11-float-registration-20261213/startup-owner-linked-final-r2.json),
  [Original startup-file fixture](../../build/test-results/native-crt-mappack11-float-registration-20261213/startup-official-fixture-fresh-generated-link.json),
  [Original narrow parser closure](../../build/test-results/native-crt-mappack11-float-registration-20261213/narrow-parser-static-audit.json),
  [Constructor and initializer](../../build/test-results/native-crt-mappack11-float-registration-20261213/initializer-clang-asan-ubsan.json)
- Original MapPack11 low-product `327160` is the reference counterpart
  of the configured TU1.5 MultiplayerEngines owner `32ACD0`.
  [Original two-image comparison](../../build/test-results/native-crt-multiply-low-20261212/physical-asan.json)
- Fixed DeathStartup `32D045` uses the native 16-site dynamic lock
  cleanup and calls the existing local free owner `32B221`. Its
  two-image comparison covers the real child entry and the cleanup
  continuation. The live startup-failure case remains open.
  [Fixed lock cleanup census](../../build/test-results/native-crt-lock-cleanup-20261212/census-delta.json)
- Fixed DeathStartup's CRC update `1656A0` and table writer `165700`
  use native kernels. The folded TU1.5 Arena uses the same kernels with
  its selected operands. The linked startup check covers the exact
  scheduler ABI and cold/warm checksum calls. Whole legacy world startup
  remains a separate gate.
  [Linked CRC comparison](../../build/test-results/native-arena-crc32-update-20261213/linked.json)

## Evidence and source owners

- CMake: `CMakeLists.txt` registers both death generated units and their runtime
  adapters directly on `halo2_systems`; the File API confirms actual target membership.
- Branch and calls: `src/gameplay/multiplayer/multiplayer_object_runtime.cpp`,
  `src/gameplay/multiplayer/multiplayer_world.cpp`, and `src/assets/original_data.cpp`.
- Ownership/dispatch: `src/gameplay/units/death_world_runtime_entries.hpp`,
  `death_startup_runtime.cpp`, `death_object_phases.cpp`, and their generated units.
- Bounded evidence: `evidence/linux-release-production-closure-20261108-r3.json`
  and `build/test-results/native-replacement-20261108/legacy-image-reachability.json`.
  Later source/configuration changes are recorded by inventory freshness fields;
  immutable cohorts do not automatically qualify the current runtime.
