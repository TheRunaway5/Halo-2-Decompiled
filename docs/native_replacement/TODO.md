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
[TU1.5 aim candidate inventory](../../build/test-results/native-runtime-source-census-tu15-aim-candidates-20261210/inventory.json)

The native CombatAction cluster flood (`14D200`) and cluster-object query
(`BD460`) bring the configured Linux Release inventory to **8,373 translated
bodies across 166 of 178 generated source units**. The graph still configures
222 generated compiler inputs.
[TU1.5 aim cluster inventory](../../build/test-results/native-runtime-source-census-tu15-aim-clusters-20261210/inventory.json)

The direct recursive target-chain binding (`1AE2B0`) brought the configured
Linux Release inventory to **8,372 translated bodies across 166 of 178
generated source units** and 222 generated compiler inputs.
[Target-chain inventory](../../build/test-results/native-runtime-source-census-tu15-aim-target-chain-20261210/inventory.json)

Direct native target admission (`1AE500`) and target append (`1AE7F0`)
brought the configured Linux Release inventory to **8,370 translated bodies
across 166 of 178 generated source units**, with 222 generated compiler inputs.
[Target admission and append inventory](../../build/test-results/native-runtime-source-census-tu15-aim-target-children-20261210/inventory.json)

The direct deferred target and rider checks (`1AE5E0` and `1AE6F0`) reduced
the configured Linux Release inventory to **8,368 translated bodies across
166 of 178 generated source units**, with 222 generated compiler inputs.
[Deferred target and rider inventory](../../build/test-results/native-runtime-source-census-tu15-aim-rider-20261210/inventory.json)

The LiveSupport unit-chain step (`D2B00`) and the two team-hostility
bindings (`1E7810`) reduced the configured Linux Release inventory to
**8,365 translated bodies across 166 of 178 generated source units**,
with 222 generated compiler inputs.
[Unit-chain and team-hostility inventory](../../build/test-results/native-runtime-source-census-tu15-rider-dependencies-20261210/inventory.json)

Native alliance-bit lookup, engine dispatch, and both stock relationship
methods reduced the configured Linux Release inventory to **8,359 translated
bodies across 166 of 178 generated source units**, with 222 generated compiler
inputs. The six removals span LiveSupport, Campaign AI, LensQuery, and
MultiplayerEngines.
[Stock hostility inventory](../../build/test-results/native-runtime-source-census-tu15-hostility-children-20261210/inventory.json)

Direct native candidate fill (`1AEA30`) and score (`1AECE0`) bring the
configured Linux Release inventory to **8,357 translated bodies across 166
of 178 generated source units**, with 222 generated compiler inputs.
[Fill and score source inventory](../../build/test-results/native-runtime-source-census-tu15-candidate-fill-score-20261210/inventory.json)

Direct native candidate geometry and weighting remove four more bodies,
bringing the configured Linux Release inventory to **8,353 translated bodies
across 166 of 178 generated source units**, with 222 generated compiler inputs.
[Candidate geometry source inventory](../../build/test-results/native-runtime-source-census-tu15-candidate-geometry-20261210/inventory.json)

Direct native unit-base lookup (`E1C10`) removes one body, bringing the
configured Linux Release inventory to **8,352 translated bodies across 166
of 178 generated source units**, with 222 generated compiler inputs.
[Unit-base lookup source inventory](../../build/test-results/native-runtime-source-census-tu15-unit-base-geometry-20261210/inventory.json)

The LiveSupport dimensions (`E1B40`), origin (`BBE00`), and marker
(`BAD60`) bindings remove three bodies from the configured Linux Release
inventory, leaving **8,349 translated bodies across 166 of 178 generated
source units**, with 222 generated compiler inputs. The build without
operand specialization also gains the native `30BD0` binding.
[LiveSupport source inventory](../../build/test-results/native-runtime-source-census-tu15-live-provider-bindings-20261210/inventory.json)

The native CRT angle and helper bindings replace twelve translated bodies
across LiveSupport and Campaign AI, leaving 8,337 translated bodies.
[Angle source inventory](../../build/test-results/native-runtime-source-census-tu15-crt-angle-20261210/inventory.json)

Native CRT error reporting and six helpers in Campaign AI ActorBehavior bring
the configured Linux Release inventory to 8,330 translated bodies.
[Reporter source inventory](../../build/test-results/native-runtime-source-census-tu15-crt-reporter-20261210/inventory.json)

Replacing four more bodies in the reporter's ActorBehavior call tree leaves
8,326 translated bodies. LiveSupport and LensQuery also select native
control-word writes when operand specialization is disabled.
[Reporter closure source inventory](../../build/test-results/native-runtime-source-census-tu15-crt-reporter-closure-20261210/inventory.json)

Four native LiveSupport CRT thread routines brought the configured Linux
Release inventory to 8,322 translated bodies across 166 of 178 generated
source units.
[Thread source inventory](../../build/test-results/native-runtime-source-census-tu15-crt-thread-20261210/inventory.json)

The native LiveSupport CRT fatal-error and exit-lock bindings brought the
configured Linux Release inventory to 8,321 translated bodies.
[Fatal-error source inventory](../../build/test-results/native-runtime-source-census-tu15-crt-fatal-20261210/inventory.json)

The native CRT heap cleanup and exception-filter bindings brought the
configured Linux Release inventory to 8,319 translated bodies. The five
subsequent CRT lock entries filled previously unowned calls.
[CRT lock source inventory](../../build/test-results/native-runtime-source-census-tu15-crt-lock-startup-20261210/inventory.json)

The World CRT allocation and heap getter replacements, including the
MapPack11 death startup getter, brought the configured Linux Release inventory
to 8,314 translated bodies.
[CRT allocation source inventory](../../build/test-results/native-runtime-source-census-tu15-crt-lazy-allocation-20261210/inventory.json)

The native TU1.5 CRT free adapter and LastError setter brought the inventory
to 8,312 translated bodies. Five additional unwind and exception entries
gained native owners.
[TU1.5 unwind source inventory](../../build/test-results/native-runtime-source-census-tu15-crt-unwind-20261210/inventory.json)

The MapPack11 CRT startup, allocation, and cleanup bindings bring the
configured Linux Release inventory to **8,302 translated bodies across 166
of 178 generated source units**, with 222 generated compiler inputs.
[Startup and unwind source inventory](../../build/test-results/native-runtime-source-census-mappack11-crt-unwind-20261210/inventory.json)

Replacing the MapPack11 CRT fatal dispatcher and its two reporting functions
brings the configured Linux Release inventory to **8,299 translated bodies
across 166 of 178 generated source units**. The same pass binds the legacy
CRT exit, stream finalization, and related helpers.
[MapPack11 CRT source inventory](../../build/test-results/native-runtime-source-census-mappack11-crt-stdio-20261210/inventory.json)

Native descriptor write admission and two XAPI error routines remove three
translated bodies from TU1.5 LiveSupport. The configured Linux Release
source inventory now counts **8,296 translated routine bodies across 166 of
178 generated source units**, with 222 generated compiler inputs.
Native descriptor bootstrap and allocation add five entries per image.
Those addresses previously had no bodies in the configured providers, and
the refreshed translated-body count stays at 8,296.
[Descriptor allocation inventory](../../build/test-results/native-crt-descriptor-allocation-20261210/inventory.json)

The native seek adapter replaces two translated bodies in TU1.5 network
startup and multiplayer engines. The configured Linux Release inventory
counts **8,294 translated routine bodies across 166 of 178 generated
source units**, with 222 compiler inputs.
Native handle publication adds an entry in each image at addresses that
previously had no translated body. Synchronous CRT file services now use
the existing host file owners. Native MapPack11 main-thread initialization
and notification-list updates retire two translated bodies. The configured
Linux Release inventory counts **8,292 translated routine bodies across 166
of 178 generated source units**, with 222 compiler inputs.

The 32-bit CRT seek conversion removes the translated locked TU1.5 seek
body at `331900` and binds its private seek and release entries in both
images. The configured Linux Release inventory counts **8,291 translated
routine bodies across 166 of 178 generated source units**, with 222 compiler
inputs.
The native XAPI file-creation entries add original call coverage at addresses
without translated bodies in the configured providers. The count remains
8,291.
[Current source inventory](../../build/test-results/native-crt-create-file-20261210/inventory.json)

The December 11 incremental Linux Release census counts **8,283 translated
bodies across 166 of 178 generated source units** from 222 configured
compiler inputs. It verifies eight removals from the prior inventory.
LiveSupport drops `32D0B1`, `32D1CA`, `32D1FD`, `32D221`, `3305B9`,
`3305E4`, and `332274`. NetworkSessionStartup drops `2DC131`.
Generated DeathStartup adds previously missing native file entry points.
The census uses the prior evidence for compiler inputs outside these
three changed aliases.
[Configured source inventory](../../build/test-results/native-crt-inventory-20261211/inventory.json)

The next TU1.5 LiveSupport input replaces `3322A0` and `32BA80`.
The same census comparison gives **8,281 translated bodies** with the
other aliases held to their recorded inputs. The newly bound missing-float
hooks supply previously unowned entries.
[LiveSupport source delta](../../build/test-results/native-crt-bounded-formatter-20261211/census-delta.json),
[Divider and fatal-helper bindings](../../build/test-results/native-crt-unsigned-divide-20261211/production-bindings.json)

The December 12 incremental Linux Release census records **8,272 translated
bodies**. It rechecks the configured graph of 222 inputs, regenerates five
changed providers, and checks the affected inputs with the configured compiler.
LiveSupport loses `32AE00`, `32BDE4` and `32C075`. NetworkSessionStartup,
MapWorldSupport and CombatAction each lose `32A8ED`. MapPack11 DeathStartup
loses `327290`, `328274` and `328505`, and gains the previously missing native
copy entry at `326D7D`. The other counts carry forward from the December 11
inventory.
[Configured provider delta and compiler checks](../../build/test-results/native-crt-production-20261212/qualification.json)

The next December 12 checks bring that incremental census to **8,264
translated bodies**. The LiveSupport and LensQuery configured aliases
each lose `32EBC3`. MapWorldSupport and CombatAction each lose `32A970`
and `32BDC2`. NetworkSessionStartup and SceneDeviceConstructor each
lose `32B479`. Execution accounting records zero literal sites in each of
the eight replaced bodies. These source counts carry forward all other
configured inputs.
[Binary64 census and accounting](../../build/test-results/native-crt-double-category-20261212/configured-census-accounting.json),
[UTF-16 length and search provider checks](../../build/test-results/native-crt-utf16-length-20261212/combined-production-bindings.json),
[CRT free provider checks](../../build/test-results/native-crt-free-tail-20261212/production-bindings.json),
[UTF-16 and free execution accounting](../../build/test-results/native-crt-production-20261212/next-accounting-aliases.json)

The clock and import-tail conversions bring the incremental source count
to **8,260**. LiveSupport removes `32BBAE` and `33A4D3`. MapPack11
DeathStartup removes `32803E` and `336983`. The native MapPack11 CRT
free route fills a dispatcher gap and leaves the count unchanged.
[Clock census delta](../../build/test-results/native-crt-time-20261212/census-delta.json),
[Installed MapPack11 CRT free route](../../build/test-results/native-crt-free-tail-20261212/fixed-world-installed.json)

The stack probe in AIFrame, PlayerDeparture and ShadowFrame, and the ASCII
comparison in AIFrame, bring the incremental source count to **8,256**.
The count uses the recorded source inputs for the unchanged providers.
[Stack-probe and ASCII census delta](../../build/test-results/native-crt-ascii-compare-20261212/census-delta.json)

The bounded byte-copy conversion brings the incremental count to **8,244**.
It removes `32A4E0` from nine TU1.5 providers and `326970` from the World,
Pool and Unit Object providers. Both compiler modes report zero translated
sites in the 12 replaced bodies on the same frozen source inventory.
[Byte-copy census delta](../../build/test-results/native-crt-bounded-string-20261212/census-delta.json)

The case-insensitive locale wrapper in AIFrame and six TU1.5 x87
integer-conversion bodies bring the incremental count to **8,237**.
[Locale and x87 census delta](../../build/test-results/native-crt-ftol2-20261212/census-delta.json)

The reverse byte-search replacement in CampaignCompletion brings the
incremental count to **8,236**. Both compiler modes use the same frozen
input inventory and report zero translated sites for its entry `32C0A0`.
[Reverse-search census delta](../../build/test-results/native-crt-reverse-byte-search-20261212/census-delta.json)

Native single-byte widening removes CombatAction entry `330389` from the
incremental count, bringing it to **8,235**. Both compiler modes use the
same frozen source snapshot and report zero translated sites at the entry.
[Widening census delta](../../build/test-results/native-crt-single-byte-widen-20261212/census-delta.json)

Native MapPack11 x87 conversion removes DeathStartup entry `32909C`,
bringing the incremental count to **8,234**. The configured Release
input and the linked provider use the same generated source. Execution
accounting reports zero translated sites in the replacement.
[MapPack11 conversion census](../../build/test-results/native-crt-ftol2-20261212/mappack-census-delta.json)

Native Sound SDK boot-mode read `33C29D` and CombatAction short sort
`32B4F0` remove two more bodies. The incremental count is **8,232**.
[Sound SDK census](../../build/test-results/native-sound-boot-mode-reader-20261212/census-delta.json),
[Short-sort census](../../build/test-results/native-crt-short-sort-20261212/census-delta.json),
[Remaining entries by provider](../../build/test-results/native-replacement-crt-ledger-20261212.json)

The native millisecond clocks in CombatAction and fixed MapPack11
DeathStartup remove two bodies. The incremental count is **8,230**.
[Clock source census](../../build/test-results/native-millisecond-clock-20261212/combat-fixed-census-delta.json)

Replacing the same clock in LiveSupport removes one more body. The
incremental count is **8,229**.
[LiveSupport clock source census](../../build/test-results/native-millisecond-clock-20261212/livesupport-census-delta.json)

Replacing the complete TU1.5 formatter removes `32D258` from the
LiveSupport inputs. The incremental count is **8,228**.
[Formatter source census](../../build/test-results/native-crt-formatter-parser-20261213/census-delta.json)

The native CombatAction bounded wide formatter wrapper removes `32BFF9`.
The incremental count is **8,227**.
[Bounded wide formatter census](../../build/test-results/native-crt-bounded-wide-formatter-20261212/census-delta.json)

The native wide character writer and three emitters remove four more
CombatAction bodies. The wide parser retains 591 sites after its native
`%n` interval. The incremental count is **8,223**.
[Wide output source census](../../build/test-results/native-crt-wide-output-20261212/census-delta.json)

The native CombatAction wide stream flush removes `330491`. The wide
parser frame and counted-text stages remove another 84 instruction
sites from the parser, leaving 507. The incremental count is **8,222**.
[Wide flush and parser census](../../build/test-results/native-crt-wide-flush-20261213/census-delta.json)

The complete native wide formatter removes `32DB25` from CombatAction.
Both configured aliases report zero translated sites in that parser.
The incremental count is **8,221**.
[Complete wide parser census](../../build/test-results/native-crt-wide-parser-conversion-20261213/census-delta.json)

The MultiplayerEngines low 64-bit multiply `32ACD0` removes one more
body. The two original images and both configured Linux compiler modes
pass. The incremental count is **8,220**.
[Multiply source census](../../build/test-results/native-crt-multiply-low-20261212/census-delta.json)

The 231-site CRT quicksort `32B560` removes one body each from CombatAction,
LevelHandles and AIFrame. Both configured compiler modes and both original
images pass. The incremental count is **8,217**. The signed row comparator
and LevelHandles row-lookup chain have separate World routing gates.
[Quicksort source census](../../build/test-results/native-crt-quick-sort-20261213/census-delta.json)

The native signed quotient `32AE70` removes the related translated body
from MultiplayerEngines and brings the incremental count to **8,216**.
Both configured compiler inputs and the 70-site original comparison in
both images pass, including all three physical divide-fault sites.
[Signed quotient source census](../../build/test-results/native-crt-signed-divide-20261212/census-delta.json)

The MapPack11 DeathStartup lock cleanup `32D045` removes one body,
leaving **8,215**. The MultiplayerEngines substring search `32B8C0`
removes one more, leaving **8,214**. Both original image comparisons and
both configured Linux compiler modes pass for each entry.
[Lock cleanup source census](../../build/test-results/native-crt-lock-cleanup-20261212/census-delta.json),
[Substring search source census](../../build/test-results/native-crt-substring-search-20261213/census-delta.json)

The observed Arena CRC table writer and fixed MapPack11 DeathStartup
copy remove two translated `165700` bodies. The incremental count is
**8,212**. Both original images and both configured compiler modes pass.
[CRC table source census](../../build/test-results/native-arena-crc32-table-20261213/census-delta.json)

The complete folded Arena and fixed DeathStartup `1656A0` CRC update
bodies remove two more translated providers. Both configured modes
report zero sites and dynamic forwarders. The incremental Linux Release
count is **8,210**. The 294 linked comparisons cover cold table formation,
warm input, fault boundaries and ordered stores in both original images.
[CRC update source census](../../build/test-results/native-arena-crc32-update-20261213/census-delta.json),
[Linked comparison](../../build/test-results/native-arena-crc32-update-20261213/linked.json)

The native variadic formatter at TU1.5 MultiplayerEngines `32A895`
brings the incremental count to **8,209**. Both configured modes account
for zero literal sites or forwarders in the wrapper. The MapPack11
native formatter passes 28 focused startup caller comparisons and the
original startup-file fixture in a scope with freshly compiled
DeathStartup and memory owners. That host compatibility route is
outside the translated-body inventory.
[Variadic formatter source census](../../build/test-results/native-crt-variadic-formatter-20261213/census-delta.json),
[MapPack11 startup caller proof](../../build/test-results/native-crt-mappack11-float-registration-20261213/startup-owner-linked-final-r2.json)

MapPack11 `32A866` and `32A86F` now use native acquisition and release
wrappers for the CRT initialization lock. Both configured modes remove
four sites per entry. The incremental count is **8,207**.
[Initialization-lock census](../../build/test-results/native-crt-initialization-lock-20261212/census-delta.json)

The eight actual-address TU1.5 `166AE0` CRC table copies now use native
providers in both compiler modes. Selected ordinary extents retain the
fast native kernel. Observed and faulting operations use the native
ABI route. The incremental count is **8,199**. The original body is
generated only for the explicit offline comparison.
[Eight-provider source census](../../build/test-results/native-tu15-crc32-existing-owners-20261213/census-delta.json)

The native SceneDeviceConstructor array destruction wrappers remove two
more bodies. Native copies of the eight local TU1.5 CRC update parents
at `166A80` remove eight more. The incremental count is **8,189**. Two
other CRC update parents still require the external World initializer
route.
[Array destruction census](../../build/test-results/native-crt-array-destruction-20261213/census-delta.json),
[CRC update source census](../../build/test-results/native-tu15-crc32-existing-owners-20261213/crc-update-census-delta.json)

The World remaining-array destruction entry `329233` (`32CDA3` in
TU1.5) removes one further translated body. Both configured modes
remove 14 sites. The incremental count is **8,188**.
[World array destruction census](../../build/test-results/native-crt-remaining-array-destruction-20261213/census-delta.json)

A fresh frozen Linux Release configuration confirms **8,188** across
the exact 178 generated units and 222 compiler inputs in the engine
link closure. Each remaining entry matches the per-provider ledger.
The registered execution-accounting component passes.
[Frozen configured source inventory](../../build/test-results/native-replacement-configured-closure-20261212/inventory.json)

The mixed-image vehicle stack probe at canonical `326AF0` now uses the
shared native probe with its existing observation namespace. Raw and
selected Release configurations remove 27 translated sites. The
incremental count is **8,187**.
[Vehicle stack probe census](../../build/test-results/native-crt-vehicle-stack-probe-20261212/census-delta.json)

The World forward array constructor and cleanup at canonical `3292F1`
and `32933B` compile natively in both modes. Both original images pass
prefix, observer mutation and actual page-fault comparisons. The public
TU1.5 entries also pass with the existing World constructor and Scene
destructor. The incremental count is **8,185**.
[Forward array census](../../build/test-results/native-crt-array-construction-20261213/census-delta.json),
[Linked World comparison](../../build/test-results/native-crt-array-construction-20261213/linked-public.json)

MapPack11 lock finalization at `32753E` runs natively through the existing
critical-section child. Both configured DeathStartup aliases compile and
the installed MapPack11 path matches 15 actual release and wake cases.
The incremental count is **8,184**.
[Configured lock finalizer](../../build/test-results/native-crt-lock-finalizer-20261213/configured-link.json)

The World CRT allocation retry loop at `32684B` (`32A3BB` in TU1.5)
removes another 16 translated sites across both configurations. Original
comparisons preserve the external allocation failure boundary and the
registered retry behavior. The incremental count is **8,183**.
[Configured allocation retry census](../../build/test-results/native-crt-throwing-allocation-20261213/census-delta.json)

MapPack11 exit-registration status entry `327544` runs natively through
the existing registration owner and lock services. Twelve public linked
returns match the original. The incremental count is **8,182**.
[Configured exit registration](../../build/test-results/native-crt-exit-registration-20261213/configured-alias-continuity.json)

Eight fixed TU1.5 copies of the virtual allocation wrapper `33B3AC`
now use a native kernel for both callback modes. The configured aliases
remove 152 translated sites. The linked transparent storage constructor
matches original allocation requests, long-lived bytes and ordered writes
in both modes. The incremental count is **8,174**.
[Configured virtual allocation census](../../build/test-results/native-virtual-alloc-wrapper-20261212/census-delta.json),
[Linked transparent storage comparison](../../build/test-results/native-virtual-alloc-wrapper-20261212/transparent-public.json)

CacheStartup language query `33A4A6` and its settings import thunk
`2E101C` now use native implementations in both configurations. The
configured aliases remove 25 translated sites and pass linked checks
through the actual host language setting. The incremental count is **8,172**.
[Configured language source census](../../build/test-results/native-cache-language-20261213/census-delta.json),
[Linked language service proof](../../build/test-results/native-cache-language-20261213/linked-public-r3.json)

Nine World virtual constant queries now use one native kernel. Both
configured inputs compile with 18 translated sites removed. The scoped
public links match 432 original comparisons in both executable images
and both public observation modes. The incremental count is **8,163**.
[Configured constant-query and original comparison](../../build/test-results/native-world-constant-queries-20261212/qualification.json)

Fixed MapPack11 DeathStartup and mixed-image PhysicsPoolStartup now use
the shared native virtual allocation wrapper at canonical `33785C`.
Both modes remove 38 translated sites and match 284 linked original
comparisons. The incremental count is **8,161**.
[Configured virtual allocation source and link checks](../../build/test-results/native-legacy-virtual-alloc-20261213/configured-link.json),
[Linked original comparison](../../build/test-results/native-legacy-virtual-alloc-20261213/installed-physical.json)

The two external TU1.5 CRC update parents at `166A80` now reach the
native MapWorldSupport initializer through the existing World routing.
Both configured modes remove 58 translated sites. Six linked World
comparisons match cold, warm and observer-interrupted cases through the
actual LiveSupport and EffectParticleFrame callers. The incremental
count is **8,159**.
[Configured CRC census](../../build/test-results/native-tu15-crc32-external-20261213/production-census-delta.json),
[Linked World CRC comparison](../../build/test-results/native-tu15-crc32-external-20261213/actual-world-r4.json)

The current frozen 22,010-file Release source agrees with all 8,159 ledger
entries across 178 providers and 222 configured compiler inputs. The
registered execution-accounting test passes.
[Current configured inventory](../../build/test-results/native-replacement-configured-final-20261212/inventory.json)

The mapped heap-pressure query `148740` and statistics child `22ECB0` now
use native bodies in World, DeathWorldScheduler and UnitObjectRuntime.
The selected World entries are `149AD0` and `2335B0`. The scoped public
links match 2,580 comparisons across the original images. Both configured
Release modes remove 228 translated sites, bringing the incremental count
to **8,153**.
[Configured heap-pressure qualification](../../build/test-results/native-object-heap-pressure-20261212/qualification.json)

The CRT helpers `332084`, `332099`, `3320C9` and `332122` use native
providers in LiveSupport, AIFrame and CampaignDOFRecipe. Both configured
modes account for zero translated sites in the eight replaced bodies.
The incremental count is **8,145**. The public links match 5,184
original comparisons across the two images and two modes.
[Configured CRT census](../../build/test-results/native-crt-pow-20261213/census-delta.json)

TU1.5 LiveSupport `1E6570` and fixed MapPack11 DeathStartup `1E1CB0`
share a native BSP surface visit with separate image observations and
child routes. The physical comparison and both scoped public links
cover the real callers, ordered writes and observer interruptions.
Both configured modes remove 484 translated sites. The incremental
count is **8,143**. Full-engine accounting is still in qualification.
[Configured BSP census](../../build/test-results/native-bsp-surface-visit-original-20261212/binding-delta.json),
[Selected public comparison](../../build/test-results/native-bsp-surface-visit-original-20261212/public-selected.json)

The fixed MapPack11 SegmentCollision child `11FD00` uses the shared
observed segment/sphere kernel with its own instruction addresses. Both
configured inputs remove 76 translated sites. The scoped original
comparison passes 1,944 cases, bringing the count to **8,142**.
[SegmentCollision qualification](../../build/test-results/native-mappack-segment-sphere-20261212/qualification.json)

RGB unpack `1346C0` and pack `1349E0` are native in configured LiveSupport,
LensDraw and ModelRender. The two-mode public links reproduce 226 original
returns and observer cases with zero translated statements in the five
bodies. The incremental count is **8,137**. Host fault delivery remains open.
[Configured RGB census](../../build/test-results/native-model-color-20261212/census-delta.json)

LiveSupport `332030` and the `37CFD1` classifiers in LiveSupport and
CampaignDOFRecipe remove another 70 translated sites across three bodies.
Both compiler inputs and 4,964 linked original-image comparisons pass.
The incremental count is **8,134**.
[Configured math-exception census](../../build/test-results/native-crt-pow-exception-20261213/census-delta.json)

AIFrame and ShadowFrame `BBD10` share the observed native hierarchy-root
walk. Both modes record 884 native activations with zero translated
statements and remove 38 sites. The incremental count is **8,132**.
[Hierarchy-root sibling comparison](../../build/test-results/native-observed-attachment-refresh-20261212/siblings.json)

AIFrame, EffectParticleFrame and PhysicsPoolStartup datum deletion now
use the shared observed native kernel. Both compiler modes remove 186
sites and the linked entries pass 624 original-image comparisons. The
incremental count is **8,129**.
[Configured datum deletion copies](../../build/test-results/native-observed-datum-copies-20261212/current.json)

VehicleEnvironmentState `16E8A0` uses the same observed kernel. The
two configured inputs remove 62 translated sites, and 156 linked
original comparisons pass. The incremental count is **8,128**.
[VehicleEnvironmentState datum deletion](../../build/test-results/native-observed-vehicle-datum-20261212/current.json)

The two projected BSP tree callers remove 104 sites, the five LiveSupport
attachment and disconnect bodies remove 246, and the three spatial partition
and fixed datum bodies remove 162. The incremental count is **8,118**.
[Projected BSP tree census](../../build/test-results/native-bsp-projected-tree-20261212/configured.json),
[LiveSupport disconnect census](../../build/test-results/native-disconnect-observed-20261212/configured.json),
[Attachment and placement census](../../build/test-results/native-observed-attachment-refresh-20261212/configured.json),
[Partition qualification](../../build/test-results/native-observed-partition-removal-20261212/qualified.json)

LiveSupport `1DD9A0` now uses the observed native vehicle shape parent.
Both configured compiler inputs pass and original comparison covers all
162 sites. The incremental count is **8,117**. Quarantine Zone's live
child graph is still in qualification.
[Vehicle shape parent census](../../build/test-results/native-vehicle-shape-refresh-20261212/census-delta.json)

SceneDeviceConstructor `B9A70` removes 95 sites, with 804 original
comparisons. LiveSupport `C4D30` removes 262 sites, with 948 original
parent comparisons and exact child entry frames. The incremental count
is **8,115**.
[Scenario-placement census](../../build/test-results/native-scenario-placement-identity-20261212/census-delta.json),
[Light reconnect census](../../build/test-results/native-observed-attachment-refresh-20261212/configured-light-reconnect.json)

The native `180790` surface-plane distance removes 51 translated sites
in each of LiveSupport and MapWorldSupport. Both prepared compiler modes
pass and the two native compiler builds match 840 physical original
comparisons. The incremental count is **8,113**. The `180C10` contact-scan
parents and integrated execution of the new leaf remain open.
[Surface distance physical comparison](../../build/test-results/native-bsp-surface-distance-20261212/physical.json),
[Configured surface distance census](../../build/test-results/native-bsp-surface-distance-20261212/configured.json)

Native convex extent calculation replaces the three World, Contact and
VehicleMotion `1D1C00` entries. GCC and sanitized Clang produce 2,232 exact
original comparisons across both images. The two compiler modes remove
183 translated sites and bring the incremental count to **8,110**.
[Convex extent configured census](../../build/test-results/native-convex-extents-20261212/configured.json)

The native 3D BSP parents `1E6150` and MapPack11 `1E1890` and both TU1.5
`120FA0` providers remove 672 translated sites, with 3,692 physical
comparisons and both configured compiler modes green. The incremental
count is **8,106** at that checkpoint.
[Combined 3D and segment qualification](../../build/test-results/native-bsp-sphere-tree-20261212/combined-qualified.json)

Native `145070` and `BC330` in LiveSupport and SandboxSpecial, and native
`11E600` in LiveSupport and VehicleEnvironmentState, remove 202 sites.
The public modes pass 2,536 physical comparisons with zero translated
statements in those bodies. The incremental count is **8,100**. The
point-location child `14CDB0` was subsequently qualified below.
[Point and root proof](../../build/test-results/native-observed-attachment-refresh-20261212/point-and-root-public-final.json),
[Point location proof](../../build/test-results/native-observed-attachment-refresh-20261212/location-from-point-live-final.json)

The two `180C10` BSP contact scan parents remove 862 translated sites.
The final kernel matches 340 physical original comparisons and 582
child boundaries. All four compiler inputs match the configured alias
proof. The incremental count is **8,098**. Porting continues on the
`2439E0` clipping child.
[Configured contact scan census](../../build/test-results/native-bsp-surface-scan-20261212/configured.json),
[Final original comparison](../../build/test-results/native-bsp-surface-scan-20261212/physical-final.json)

Both `14CE30` oriented-plane entries, both BSP initialization callers
`1E60C0` and fixed `1E1800`, and three `14CDB0` point-to-leaf entries
compile and report zero translated sites in both modes. The original
proofs include 388 plane, 840 initialization and 1,842 linked leaf
comparisons. The incremental count is **8,091**.
[Oriented plane](../../build/test-results/native-bsp-oriented-plane-20261212/configured.json),
[Outer BSP callers](../../build/test-results/native-bsp-sphere-tree-20261212/query-parent-configured-current.json),
[BSP point leaf](../../build/test-results/native-observed-attachment-refresh-20261212/bsp-point-leaf-configured-final.json)

Both `2439E0` clipping children replace 572 translated sites with one
native kernel. Raw and selected configured objects compile with zero
translated sites. The physical proof matches 404 comparisons including
partial repeated-word stores. The incremental count is **8,089**.
[Configured clip accounting](../../build/test-results/native-bsp-polygon-clip-20261212/configured.json),
[Physical clip comparison](../../build/test-results/native-bsp-polygon-clip-20261212/physical-final.json)

LiveSupport `10F960` now uses the native scenery lightmap row search.
It matches 488 physical original comparisons and removes 70 translated
sites across its configured modes. The incremental count is **8,088**.
[Configured scenery lookup census](../../build/test-results/native-scenery-lightmap-20261212/configured.json)

Both `123150` projected XYZ publication bodies and LiveSupport `306DE0`
inline-sphere bounds run as native kernels in both configured modes. The
original hardware comparisons cover all 36 projection sites and all 76
observed bounds sites, with 448 and 344 comparisons respectively. The
incremental count is **8,026** after qualifying World array reserve `2DF710`,
array growth `2DF780`,
byte copy `2DF360`, byte fill `2DF390`, the `2EBEE0` grid reset
and `2EC230` recursive range merge, both `D6D10` scenario contact
vector providers, the World `2EC2A0` shape-pair
registration and `2EC3C0` range replacement, LiveSupport `134730`, `145200`,
`184B90`, `BAC00` and `184C50`, the World `313C90` small array allocator,
LiveSupport `FBE40` and
`184A70`, both `17FCF0` contact-retention entries, both `17FE30` contact
creation entries, both `17FC90` contact insertion entries, both `17FF90`
contact duplication entries, and
LiveSupport `D75A0`, `FC9E0`, `120920`
and `1447E0`, both `1839F0` surface contact-chain entries, LiveSupport `315D60`,
`315DA0`, `1D9510` and `D7FB0`, both `183AF0` packed-normal
entries, both `180830` projected sweep transforms, the three `123210` entries,
the MapPack11 `121F70` entry, LiveSupport `1A8850` and `1123B0`, World
`2EBFE0`, both `D1220` weapon removal copies, the five preceding LiveSupport
weapon selection and update bodies and `BA870`. The current ledger includes World
`303E30` centered convex bounds, `318A90` body property append and both
`11F910` angle entries.
The centered graph matches 568 original comparisons per
compiler. The `11F910` angle graph matches 936 comparisons across both
configured routes after preserving FPATAN C1. The configured compiler
inputs have zero translated sites and forwarders. Property append matches 510 cases per compiler,
including the reserve boundary and original caller continuation with a
declared child return. Integration with genuine allocation in the mapped
World owner remains open.
[Spatial filter configured accounting](../../build/test-results/native-spatial-marker-filter-20261212/configured/configured.json),
[Dominant-axis TU1.5 compiler inputs](../../build/test-results/native-dominant-axis-20261212/configured/configured.json),
[Dominant-axis MapPack11 compiler input](../../build/test-results/native-dominant-axis-20261212/four-providers/configured.json),
[Projected sweep transform compiler inputs](../../build/test-results/native-bsp-projected-transform-20261212/configured/configured.json),
[Packed-normal compiler inputs](../../build/test-results/native-bsp-packed-normal-20261212/configured/configured.json),
[Weapon action selector compiler inputs](../../build/test-results/native-weapon-action-route-20261212/configured/configured.json),
[Weapon graph configured accounting](../../build/test-results/native-weapon-slot-graph-20261212/configured-current/configured.json),
[World grid configured accounting](../../build/test-results/native-world-manager-grid-20261212/final/configured.json),
[Equip-label configured accounting](../../build/test-results/native-equip-label-match-20261212/configured/configured.json),
[Projection accounting](../../build/test-results/native-bsp-surface-unproject-20261212/configured.json),
[Observed bounds accounting](../../build/test-results/native-factory-inline-sphere-20261212/observed-configured.json),
[Complete linked angle comparison](../../build/test-results/native-normalized-direction-angle-20261212/fpatan-authorized.json),
[Configured angle inputs](../../build/test-results/native-normalized-direction-angle-20261212/retry/configured.json),
[Centered convex physical comparison](../../build/test-results/native-centered-convex-bounds-20261212/physical-clang.json),
[Property append and reserve continuation](../../build/test-results/native-observed-body-property-20261212/with-continuation-clang.json)

The fourth frozen campaign build passes the four registered checks and
completes all 15 accounting windows. Ten reach tick 120 without script
faults. The Great Journey now clears the animation reader and decoder
backing failures and reaches the cinematic clone guard. Quarantine Zone
also exposes the compound bounds route at `318020 → 306170`. Source fixes
for both current stops are in source. The next build linked and failed the
stale `14CDB0` accounting test before replay. That test now exercises the
current production alias and a standalone reference. The 18 focused
accounting cases pass. A fresh build includes the inline-sphere bounds
factory route and LiveSupport entry and passes the four registered tests.
The replay produces valid accounting for all 15 missions. Ten reach tick
120 without a script fault. Five reach the next clone dependency
`BB51D → BA870`. Quarantine Zone also requires `318020 → 2E8870`,
which now uses the existing native transformed shape bounds kernel in source.
[Campaign matrix](../../build/test-results/native-replacement-campaign-current-20261212/qualification.json),
[Campaign follow-up test result](../../build/test-results/native-replacement-campaign-followup-20261212/cmake/tests.log),
[Campaign bounds replay](../../build/test-results/native-replacement-campaign-bounds-20261212/authorized/replay.json)

The next Release freeze passes all four registered checks and advances past
both bounds and clone disconnect, with 13 of 15 startup windows reaching
tick 120 without faults and valid accounting on all 15. The Oracle and
The Great Journey reach `BB802 → C0F60`. The follow-up Release build
routes that original cinematic clone frame to the native attachment
refresh and passes all four registered tests. All 15 campaign startup
windows reach tick 120 without script faults and with valid accounting.
The overall count is 87,813,872 translated statements. Full mission
coverage and zero translated execution remain open.
[Campaign disconnect and bounds replay](../../build/test-results/native-replacement-campaign-disconnect-20261212/qualification.json),
[Campaign attachment refresh replay](../../build/test-results/native-replacement-campaign-refresh-20261212/qualification.json)

The generic LiveSupport `1D9510` component removal and its `315D60` and
`315DA0` listener removals have native compiler bindings. Original-code
comparisons cover all 218 parent sites and both 25-site listener bodies.
The parent proof observes all 11 calls and compares continuations with
declared child outcomes. The two configured modes report zero translated
sites and forwarders in the parent and both listener entries.
[Component removal comparison](../../build/test-results/native-component-removal-20261212/physical-clang.json),
[Component removal compiler inputs](../../build/test-results/native-component-removal-20261212/configured/configured.json),
[Listener removal comparison](../../build/test-results/native-component-listener-removal-20261212/physical-clang.json),
[Listener removal compiler inputs](../../build/test-results/native-component-listener-removal-20261212/configured/configured.json)

The preceding integrated Linux Release snapshot passes 50 multiplayer
smokes at one and four players, ten of 15 campaign startup windows, and
both registered startup and accounting tests. All 65 workloads supplied
source-qualified execution reports. The queue ranks `1E6570` highest.
The matrix records all five campaign stops.
[Runtime matrix](../../build/test-results/native-replacement-integrated-20261212/qualification.json),
[Source-qualified execution queue](../../build/test-results/native-replacement-integrated-20261212/qualified-fallback-summary.json)

On December 10, Halo2-Launcher selected Linux Release package
`f0c87bc0255047f29d2a5a7317c16790` for the frontend and gameplay. The selected
engine and EOS worker are Linux x86-64 binaries. Its package qualification
passed 27 multiplayer smoke cases. A launch through Halo2-Launcher submitted
eight Waterworks frames and advanced 23 simulation ticks. That source snapshot
predates the MapPack11 linked-object binding above.
[Launcher publication](../../build/test-results/framerate-counter-launcher-release/report.json),
[Waterworks launcher check](../../build/test-results/launcher-current-release-20261210/post-publication.json)

Halo2-Launcher subsequently selected Linux Release package
`b721ae3eed554506a2318f081eb7305f` for both the frontend and gameplay. Its
launcher pause and resume check passed. That package predates the direct
target-admission and target-append bindings.
[Previous launcher publication](../../build/test-results/pause-video-panel-release-fixed/report.json),
[Launcher pause and resume check](../../build/test-results/pause-video-panel-release-fixed/launcher-live-pause.json)

Both launchers now select Linux Release package
`916beb43cbee4e2cbfe74731268060f2` for the frontend and gameplay. All 21,839
source files in the installation receipt matched the checkout. The packaged
engine passed 139 CTest checks with six skips, 27 Original multiplayer smoke
cases, four pStencil smoke cases, and frontend startup. The package scan
found seven Linux ELF files and zero Xbox XBE or Windows PE executables. All
222 generated compiler inputs match the inventory of 8,302 translated
routine bodies.
[Current launcher publication](../../build/test-results/native-crt-launcher-release-20261210/report.json),
[Installed Release verification](../../build/test-results/native-crt-launcher-release-20261210/installed-release-verification.json),
[Compiled input census](../../build/test-results/native-crt-launcher-release-20261210/compiled-input-census.json)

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
  children use fixtures. A separate comparison ran the complete search,
  flood, and object-query route in the unchanged Xbox executable across 160
  cases and 378 sites, with a fixture for the target chain `1AE2B0`.
  [Native flood](../../src/physics/runtime/native_tu15_aim_clusters.hpp),
  [Native object query](../../src/physics/runtime/native_tu15_cluster_objects.hpp),
  [Xbox flood comparison](../../build/test-results/native-tu15-aim-clusters-20261210/14d200-xbe-oracle.json),
  [Xbox object query comparison](../../build/test-results/native-tu15-aim-clusters-20261210/bd460-xbe-oracle.json),
  [Connected aim path](../../build/test-results/native-tu15-aim-clusters-20261210/connected-aim-choice.json),
  [Connected Xbox comparison](../../build/test-results/native-tu15-aim-clusters-20261210/connected-xbe-oracle.json),
  [Compiled CombatAction object](../../build/test-results/native-tu15-aim-clusters-20261210/specialized/qualification.json),
  [Object compiled without operand specialization](../../build/test-results/native-tu15-aim-clusters-20261210/unspecialized/qualification.json)
- [x] Replace the target chain (`1AE2B0`) with a native entry that preserves
  all original instruction callbacks, the destination operand of scalar SSE
  operations, and the recursive call. Raw Release, prepared Release, and
  prepared ASan/UBSan each passed 129,812 paired comparisons. The unchanged
  Xbox chain matched all 145 sites across 240 cases. The connected search,
  flood, query, and target-chain Xbox comparison matched 523 sites across 160
  cases, including 83 recursive calls. These Xbox comparisons used fixtures
  for target admission (`1AE500`) and target append (`1AE7F0`). A paired
  comparison through the six native aim-choice routines passed 265,527 checks
  across 668 sites, including 1,188 recursive calls in completed cases.
  [Native target chain](../../src/physics/runtime/native_tu15_aim_targets.hpp),
  [Sanitized comparison](../../build/test-results/native-tu15-aim-target-chain-20261210/prepared-sanitized.json),
  [Xbox target-chain comparison](../../build/test-results/native-tu15-aim-target-chain-20261210/xbe-oracle.json),
  [Connected Xbox comparison](../../build/test-results/native-tu15-aim-target-chain-20261210/connected-xbe-oracle.json),
  [Connected aim-choice comparison](../../build/test-results/native-tu15-aim-target-chain-20261210/connected-aim-choice.json),
  [Compiled CombatAction object](../../build/test-results/native-tu15-aim-target-chain-20261210/specialized/qualification.json),
  [Object compiled without operand specialization](../../build/test-results/native-tu15-aim-target-chain-20261210/unspecialized/qualification.json)
- [x] Bind target admission (`1AE500`) and target append (`1AE7F0`) directly
  in TU1.5 CombatAction. Raw Release, prepared Release, and prepared
  ASan/UBSan each passed 20,642 admission comparisons and 52,090 append
  comparisons. The unchanged Xbox executable matched across 420 cases for
  each routine, including their original call frames. The connected aim path
  passed 298,312 comparisons across 916 sites in eight routines, covering
  all 78 admission sites and 163 append sites. Completed connected cases
  kept 1,386 base candidates and 1,083 marker candidates. These comparisons
  use controlled fixtures for downstream calls. Both CMake operand modes
  compiled the production CombatAction object.
  [Native target admission](../../src/gameplay/units/native_tu15_action_target_check.hpp),
  [Native target append](../../src/gameplay/units/native_tu15_action_candidates.hpp),
  [Xbox target-admission inventory](../../build/test-results/native-tu15-aim-target-admission-20261210/reference.json),
  [Xbox target-append inventory](../../build/test-results/native-tu15-aim-target-append-20261210/reference.json),
  [Qualification reports](../../build/test-results/native-tu15-aim-target-children-20261210),
  [Connected aim comparison](../../build/test-results/native-tu15-aim-target-children-20261210/connected-aim-choice.json)
- [x] Bind the deferred target check (`1AE5E0`) and rider check (`1AE6F0`)
  directly in TU1.5 CombatAction. Raw Release, prepared Release, and
  prepared ASan/UBSan each passed 22,385 comparisons for the deferred check
  and 30,644 for the rider check. Each unchanged Xbox routine matched across
  420 cases at all 93 and 82 reachable sites, respectively. The connected
  aim replay exercised both new native owners and recorded 30 successful
  rider checks across 293,443 paired comparisons. A second connected replay
  passed 187,567 comparisons across 1,088 sites, including 27 calls back
  into native target admission for a parent object. It reached all 93
  deferred-check sites and 79 of 82 rider-check sites. The Xbox and connected
  comparisons use fixtures for downstream calls. Both CMake operand modes
  compiled the production CombatAction object.
  [Deferred check](../../src/gameplay/units/native_tu15_action_target_defer.hpp),
  [Rider check](../../src/gameplay/units/native_tu15_rider_check.hpp),
  [Qualification reports](../../build/test-results/native-tu15-aim-rider-20261210),
  [Connected aim comparison](../../build/test-results/native-tu15-aim-rider-20261210/connected-aim-choice.json),
  [Connected parent and rider routes](../../build/test-results/native-tu15-aim-rider-20261210/connected-aim-rider-routes.json)
- [x] Bind the LiveSupport unit-chain step (`D2B00`) and both TU1.5
  team-hostility copies (`1E7810`). Raw Release, prepared Release, and
  prepared ASan/UBSan each passed 19,598 unit-chain comparisons and 11,797
  comparisons per hostility copy. Each binding matched 420 original Xbox
  cases at all 33 unit-chain sites or 40 hostility sites. The hostility
  comparisons use controlled fixtures for `C1E90` and `160A60`. LiveSupport
  calls `160A60` directly and Campaign AI dispatches it. Both CMake modes
  compiled the affected LiveSupport and Campaign AI partitions and their
  public routers. The connected aim replay passed 192,933 comparisons
  across 1,099 sites with the native LiveSupport routines in the rider and
  admission calls. A second replay with varied team states passed 194,541
  comparisons across 1,156 sites. It exercised the alliance and game-mode
  branches of team hostility and recorded 28 successful rider checks.
  [Unit-chain implementation](../../src/gameplay/objects/native_tu15_unit_chain.hpp),
  [Team hostility](../../src/gameplay/multiplayer/native_tu15_team_hostility.hpp),
  [Qualification reports](../../build/test-results/native-tu15-rider-dependencies-20261210),
  [Connected LiveSupport replay](../../build/test-results/native-tu15-rider-dependencies-20261210/connected-aim-live-support.json),
  [Connected replay with varied team states](../../build/test-results/native-tu15-rider-dependencies-20261210/connected-aim-authored-teams.json),
  [Required-call routing](../../src/physics/physics_live_world_tu15.cpp#L5621)
- [x] Bind the three alliance-bit lookups (`C1E90`) in LiveSupport,
  Campaign AI, and LensQuery, plus the LiveSupport engine dispatch
  (`160A60`) and its two stock relationship methods in MultiplayerEngines.
  The original Xbox constructors populate seven of the eleven engine slots.
  At vtable offset `6C`, six slots select the default relationship method
  (`25BC70`) and Juggernaut selects its own (`198680`). The native tail call
  passes the original frame to the method using the existing dispatch.
  CMake compiled all six bindings with operand specialization enabled and
  disabled. Raw Release, prepared Release, and prepared ASan/UBSan each
  passed 84,650 comparisons across eight suites. The unchanged Xbox
  executable matched 550 cases per suite. Each full hostility path covered
  95 instruction sites and all eleven stock engine slots without child
  fixtures.
  A connected aim replay passed 195,537 paired comparisons across 1,208
  sites, including 173 default and 41 Juggernaut calls. The replay uses
  fixtures for the remaining aim children.
  [Native alliance and engine relationships](../../src/gameplay/multiplayer/native_tu15_hostility_children.hpp),
  [Original stock engine registrations](../../build/test-results/native-tu15-hostility-children-20261210/stock-mode-targets.json),
  [Original Xbox hostility comparisons](../../build/test-results/native-tu15-hostility-children-20261210/xbe-stock-hostility.json),
  [Sanitized comparisons](../../build/test-results/native-tu15-hostility-children-20261210/prepared-sanitized.json),
  [Connected aim replay](../../build/test-results/native-tu15-hostility-children-20261210/connected-aim-stock-hostility.json),
  [Release compiler qualification](../../build/test-results/native-tu15-hostility-children-20261210/specialized/qualification.json),
  [Compiler qualification without operand specialization](../../build/test-results/native-tu15-hostility-children-20261210/unspecialized/qualification.json),
  [LiveSupport source](../../src/physics/physics_live_support_tu15_generated.cpp),
  [Campaign AI source](../../src/campaign/ai/source_ai_frame_tu15_generated.cpp),
  [LensQuery source](../../src/rendering/effects/source_lens_query_tu15_generated.cpp),
  [MultiplayerEngines dispatch](../../src/physics/physics_live_world_tu15.cpp#L5752)
- [x] Bind candidate fill (`1AEA30`) and score (`1AECE0`) directly in
  TU1.5 CombatAction. Both Release compiler configurations compiled the
  new bindings. Raw Release, prepared Release, and prepared ASan/UBSan each
  passed 48,704 fill comparisons, 29,688 score comparisons, and 229,298
  comparisons through target append. The focused comparisons reach all 202
  fill sites and 145 score sites, including alternate clamp paths exercised
  by a test-only register change. Unchanged Xbox code matched 420 cases per
  entry and reached 192 fill sites, 143 score sites, and 496 sites through
  target append. The connected aim replay passed 235,989 comparisons across
  1,515 sites, including 2,595 fill calls, 1,752 score calls, and acceptance
  of 583 base and 950 marker candidates. These checks use controlled fixtures
  at downstream calls.
  [Native candidate fill and score](../../src/gameplay/units/native_tu15_candidate_fill_score.hpp),
  [Xbox comparisons](../../build/test-results/native-tu15-candidate-fill-score-20261210/xbe-oracle.json),
  [Sanitized comparisons](../../build/test-results/native-tu15-candidate-fill-score-20261210/prepared-sanitized.json),
  [Connected aim replay](../../build/test-results/native-tu15-candidate-fill-score-20261210/connected-aim-candidate-fill-score.json),
  [Release object qualification](../../build/test-results/native-tu15-candidate-fill-score-20261210/specialized/qualification.json),
  [Object qualification without operand specialization](../../build/test-results/native-tu15-candidate-fill-score-20261210/unspecialized/qualification.json)
- [x] Bind unit-base projection (`1AEED0`), marker projection (`1AEF30`),
  default marker projection (`1AF1A0`), and candidate weighting (`1AD460`)
  directly in TU1.5 CombatAction. Raw Release, prepared Release, and prepared
  ASan/UBSan each passed 63,956 focused comparisons and 199,448 comparisons
  through target append. The focused cases cover all 311 original instruction
  sites. The append replay covered 819 sites.
  [Native geometry and weighting](../../src/gameplay/units/native_tu15_candidate_geometry.hpp),
  [Sanitized comparisons](../../build/test-results/native-tu15-candidate-geometry-20261210/prepared-sanitized.json),
  [Release object qualification](../../build/test-results/native-tu15-candidate-geometry-20261210/specialized/qualification.json),
  [Object qualification without operand specialization](../../build/test-results/native-tu15-candidate-geometry-20261210/raw/qualification.json)

  Unchanged Xbox code matched 420 cases for each of the four entries and
  420 cases through target append. The two marker projections and the
  weight function ran independently without child fixtures. The base
  projection comparison uses a controlled `E1C10` return. The append
  comparison also uses fixtures at `BAD60`, `30BD0`, and `32CCD8` and
  reached 807 original instruction sites.
  The connected aim replay passed 271,182 comparisons across 1,817 sites
  and accepted 507 base candidates and 834 marker candidates. It uses
  controlled fixtures at the remaining child calls.
  [Original Xbox comparisons](../../build/test-results/native-tu15-candidate-geometry-20261210/xbe-oracle.json),
  [Connected aim replay](../../build/test-results/native-tu15-candidate-geometry-20261210/connected-aim-candidate-geometry.json)
- [x] Convert the `E1C10` unit-base geometry lookup in CombatAction.
  Both Release configurations compile the direct binding. The focused
  Release and ASan/UBSan comparisons each match 19,531 runs, including
  all three returns and all 117 lookup instructions. The missing-node
  route calls the LiveSupport dimensions query (`E1B40`) and the
  object-origin provider (`BBE00`) with the original call frame.
  The unchanged Xbox code matches 420 cases each for the lookup and its
  projection caller with no child fixtures. The append replay matches
  another 420 Xbox cases across 1,053 sites with fixtures at `BAD60`,
  `30BD0`, and `32CCD8`.
  [Native unit-base lookup](../../src/gameplay/units/native_tu15_candidate_geometry.hpp#L15),
  [CombatAction lookup](../../src/gameplay/units/source_combat_action_tu15_generated.cpp#L8312),
  [Original unit-base lookup instructions](../../build/test-results/native-tu15-candidate-geometry-20261210/e1c10-follow-up-reference.json),
  [Release object qualification](../../build/test-results/native-tu15-unit-base-geometry-20261210/specialized/qualification.json),
  [Compiled LiveSupport provider route](../../build/test-results/native-tu15-unit-base-geometry-20261210/live-provider-route.json),
  [Sanitized comparisons](../../build/test-results/native-tu15-unit-base-geometry-20261210/prepared-sanitized.json),
  [Original Xbox comparisons](../../build/test-results/native-tu15-unit-base-geometry-20261210/xbe-oracle.json)
- [x] Bind LiveSupport dimensions (`E1B40`) and object origin
  (`BBE00`) directly in both Release configurations. The dimensions
  query retains its original call to the object-origin provider.
  Each test profile matched 420 original Xbox cases covering both
  dimensions returns and both attached and unattached origins. The
  test ran with the legacy query reference switch enabled and reached
  the same native production binding.
  [Native LiveSupport query](../../src/physics/runtime/native_tu15_effect_knockback_query_e1b40.hpp),
  [Prepared Release qualification](../../build/test-results/native-tu15-live-provider-bindings-20261210/specialized/qualification.json),
  [Release qualification without operand specialization](../../build/test-results/native-tu15-live-provider-bindings-20261210/raw/qualification.json),
  [Original Xbox comparisons](../../build/test-results/native-tu15-live-provider-bindings-20261210/xbe-prepared.json),
  [Physical fault and observer comparisons](../../build/test-results/native-tu15-live-provider-bindings-20261210/dimensions-faults.json)
- [x] Bind the observer-preserving normalization implementation
  (`30BD0`) in both LiveSupport compiler inputs. The connected
  candidate-fill path uses the real normalization call. An independent
  physical i386 replay matched 48 original cases per test profile
  across all 38 instructions, including the small-vector exit and the
  normalized-vector stores.
  [Normalization bridge](../../src/physics/runtime/native_tu15_normalize_vector_bridge.hpp),
  [Native normalization implementation](../../src/gameplay/weapons/native_tu15_projectile_normalize_vector.hpp),
  [Physical i386 and candidate comparisons](../../build/test-results/native-tu15-live-provider-bindings-20261210/xbe-raw.json)
- [x] Bind LiveSupport marker lookup (`BAD60`) directly to the weapon
  effect dispatcher and use the real provider in the candidate replay.
  Each test profile matched 420 original marker requests including
  named marker emission and default transforms. The connected
  target-append replay matched another 420 original cases across
  1,495 sites with `32CCD8` as the sole child fixture.
  [Native marker dispatcher](../../src/gameplay/weapons/native_weapon_marker_matrix_tu15_internal.hpp),
  [Sanitized marker and append comparisons](../../build/test-results/native-tu15-live-provider-bindings-20261210/xbe-sanitized.json)
- [ ] Qualify the weapon-effect marker kernel's observer-gated retained
  and resume paths on the supported runtime routes. The dispatcher
  keeps those paths around the parent, lookup, and emission calls.
  [Marker kernel observer admission](../../src/gameplay/weapons/native_weapon_marker_matrix_kernel_tu15_internal.hpp#L225)
- [x] Bind the common angle call (`32CCD8`) and its local CRT helpers in
  LiveSupport and Campaign AI. Both Linux Release compiler inputs select
  the native wrappers. Raw, prepared, and prepared ASan/UBSan each matched
  25,873 comparisons per provider across 107 sites. Physical i386 runs
  matched 96 original Xbox cases per provider and profile, including 56
  that reached the `3334F0` reporter boundary.
  [Native angle and CRT helpers](../../src/physics/runtime/native_tu15_crt_angle.hpp),
  [Raw Release binding](../../build/test-results/native-tu15-crt-angle-20261210/raw/qualification.json),
  [Specialized Release binding](../../build/test-results/native-tu15-crt-angle-20261210/specialized/qualification.json),
  [Sanitized differential results](../../build/test-results/native-tu15-crt-angle-20261210/sanitized-differential.json)
- [x] Replay connected target append (`1AE7F0`) through the production
  angle binding. Each profile matched 84 unchanged Xbox cases on physical
  i386, including 193 real angle calls, 1,544 distinct instruction sites,
  and 24,222 ordered memory writes. The comparison used the actual child
  providers throughout.
  [Connected comparison](../../build/test-results/native-tu15-crt-angle-20261210/xbe-sanitized.json)
- [x] Bind the CRT error reporter (`3334F0`) and its default math-error
  handler, errno setter, x87 status readers, exponent scaler, and kernel
  exception-record adapter in Campaign AI ActorBehavior. Both Release
  inputs select the native routines. The physical i386 comparison matched
  64 original Xbox cases per entry and configuration. Among 64 connected
  angle cases, 24 ran the domain-error return and 21 ran the precision
  reporter return. The replay exercises the errno lookup against a
  preinitialized thread record. The exception-record comparison stops at
  the Xbox kernel import.
  [Native reporter and helpers](../../src/physics/runtime/native_tu15_crt_exception.hpp),
  [Raw Release binding](../../build/test-results/native-tu15-crt-reporter-20261210/raw/qualification.json),
  [Specialized Release binding](../../build/test-results/native-tu15-crt-reporter-20261210/specialized/qualification.json),
  [Original Xbox comparison](../../build/test-results/native-tu15-crt-reporter-20261210/sanitized-differential.json)
- [x] Replace the four remaining translated ActorBehavior routines in the
  reporter's call tree. The new code owns exception masking and underflow
  handling (`32E7B5`), exception status generation (`32ED0D`), exponent
  decomposition (`32EC1E`), and exception-record preparation
  (`32E511`). In each test configuration, 96 original Xbox cases per
  entry matched on physical i386. The prepared reporter and exception
  record match through the Xbox kernel import. The native underflow and
  exponent paths use the original unordered comparison (`FUCOMPP`).
  The offline differential applies this opcode correction to its reference.
  A separate differential models a returning kernel handler and exercises
  all 246 instruction sites of the exception-record routine.
  [Native exception flags](../../src/physics/runtime/native_tu15_crt_exception_flags.hpp),
  [Native exception record](../../src/physics/runtime/native_tu15_crt_exception_record.hpp),
  [Original Xbox comparison](../../build/test-results/native-tu15-crt-reporter-closure-20261210/sanitized-differential.json),
  [Handler return differential](../../build/test-results/native-tu15-crt-reporter-closure-20261210/sanitized-controlled-handler-return.json)
- [x] Bind the existing native control-word routine (`32ECE9`) in the
  raw Release inputs for LiveSupport and LensQuery. Physical i386 replay
  matched 96 original Xbox cases across all 16 instructions per profile.
  [Shared control-word implementation](../../src/physics/runtime/native_tu15_crt_floor.hpp),
  [Raw Release bindings](../../build/test-results/native-tu15-crt-reporter-closure-20261210/raw-control/qualification.json),
  [Specialized Release bindings](../../build/test-results/native-tu15-crt-reporter-closure-20261210/specialized-control/qualification.json)
- [x] Bind the LiveSupport errno accessor (`32F1E5`), thread lookup
  (`330179`), thread token (`2DC124`), and zeroed allocation caller
  (`332383`). The allocator invokes the native retry hook (`32CF28`)
  and preserves the existing heap dispatch. Physical i386 replay
  matched 84 original cases per entry and configuration. A separate
  comparison started at the allocator's caller continuation and matched
  the successful record initialization and allocation-failure boundary.
  The host heap probe allocated independent global and TLS records and
  checked reuse and preserved errno on both warm calls.
  [Native CRT thread routines](../../src/physics/runtime/native_tu15_crt_thread.hpp),
  [Raw Release binding](../../build/test-results/native-tu15-crt-thread-20261210/raw/qualification.json),
  [Specialized Release binding](../../build/test-results/native-tu15-crt-thread-20261210/specialized/qualification.json),
  [Original comparison](../../build/test-results/native-tu15-crt-thread-20261210/sanitized-differential.json),
  [Allocator return replay](../../build/test-results/native-tu15-crt-thread-20261210/sanitized-allocation-return.json),
  [Retry callback replay](../../build/test-results/native-tu15-crt-thread-20261210/sanitized-retry-callback.json),
  [Host heap integration](../../build/test-results/native-tu15-crt-thread-20261210/allocator-integration.json)
- [x] Bind the CRT fatal-error entry (`32ED75`) and exit-lock acquisition
  (`330C90`). The fatal path prepares the original CRT message and debugger
  descriptor. The default exit path retains the CRT exception frame, finalizer
  order, and lock and bugcheck dispatch. Raw Release, prepared Release, and
  prepared ASan/UBSan each matched 720 physical i386 cases across eight roots
  and an exit continuation that takes a successful lock return as input.
  The cold-world factory matched all 29 new backing ranges against the
  authenticated image.
  [Native CRT fatal-error and exit routines](../../src/physics/runtime/native_tu15_crt_exit.hpp),
  [Raw Release binding](../../build/test-results/native-tu15-crt-fatal-20261210/raw/qualification.json),
  [Specialized Release binding](../../build/test-results/native-tu15-crt-fatal-20261210/specialized/qualification.json),
  [Physical i386 comparison](../../build/test-results/native-tu15-crt-fatal-20261210/sanitized-physical.json),
  [Cold data comparison](../../build/test-results/native-tu15-crt-fatal-20261210/cold-factory.json)
- [x] Bind CRT heap cleanup (`32ED91`, `32EDE0`, `330BDE`) and the
  exception-filter install, restore, and exchange (`332256`, `332268`,
  `2DBF87`). Raw Release, prepared Release, and prepared ASan/UBSan each
  matched 560 physical i386 cases. The heap cases compare source behavior
  through a null return or up to the original heap and lock calls. The
  cold-world comparison checked 31 data ranges. The native lock call adapter
  passed recursive entry, a contended handoff between two host threads, and
  a complete release using an explicitly initialized record. The connected
  exit continuation ran 80 cases per configuration, including the original
  filter-dispatch branch, from a declared successful lock return to the
  next shutdown service.
  [Native CRT routines](../../src/physics/runtime/native_tu15_crt_exit.hpp),
  [Raw Release binding](../../build/test-results/native-tu15-crt-finalizers-20261210/raw/qualification.json),
  [Specialized Release binding](../../build/test-results/native-tu15-crt-finalizers-20261210/specialized/qualification.json),
  [Physical i386 comparison](../../build/test-results/native-tu15-crt-finalizers-20261210/sanitized-physical.json),
  [Connected exit continuation](../../build/test-results/native-tu15-crt-finalizers-20261210/sanitized-connected-exit.json),
  [Cold data and native lock comparison](../../build/test-results/native-tu15-crt-finalizers-20261210/cold-factory.json)
- [x] Bind CRT startup and lazy lock initialization (`330B6C`, `330BF0`),
  initialization guard release (`330C87`), and the initializer and kernel
  adapter (`33274F`, `33273F`). The live-world constructor calls the startup
  owner before starting the arena worker. A component check used the actual
  cold world and native lock service to publish the 14 static records, then
  acquire and release a lazy lock with a declared heap allocation. All 15
  records were registered with the same checkpoint owner. A second run
  constructed the real process heap and exercised `32CF16` for the 28-byte
  lazy lock allocation, followed by acquisition and release. The cold factory
  matched 35 CRT data ranges against the original image. Raw Release,
  prepared Release, and prepared ASan/UBSan each matched 560 physical i386
  cases including declared post-allocation and post-guard continuations.
  [Raw Release binding and live-world compile](../../build/test-results/native-tu15-crt-lock-startup-20261210/raw/qualification.json),
  [Specialized Release binding](../../build/test-results/native-tu15-crt-lock-startup-20261210/specialized/qualification.json),
  [Physical i386 comparison](../../build/test-results/native-tu15-crt-lock-startup-20261210/sanitized-physical.json),
  [Native lock startup and publication](../../build/test-results/native-tu15-crt-lock-startup-20261210/cold-factory.json),
  [Process heap and lazy lock integration](../../build/test-results/native-tu15-crt-lock-startup-20261210/actual-heap.json)
- [x] Replace CRT allocation (`32CF16`, `32CEEA`, `32CEC3`) and the process
  heap getter (`2DB419`) in World for both image variants. Replace the
  MapPack11 getter (`2D7969`) in death startup. The allocation retry
  (`32CF28` in TU1.5) now uses one native implementation in World and
  LiveSupport. A component run linked the current World provider, constructed
  the actual process heap, and allocated, acquired, and released the lazy
  CRT lock through the new call path. Each of three replay configurations
  matched 1,600 cases against the physical i386 instructions, covering both
  images, the two TU1.5 observation modes, and continuations after declared
  heap returns.
  [Raw Release binding](../../build/test-results/native-tu15-crt-lazy-allocation-20261210/raw/qualification.json),
  [Specialized Release binding](../../build/test-results/native-tu15-crt-lazy-allocation-20261210/specialized/qualification.json),
  [Physical i386 comparison](../../build/test-results/native-tu15-crt-lazy-allocation-20261210/sanitized-physical.json),
  [Native allocation and lock integration](../../build/test-results/native-tu15-crt-lazy-allocation-20261210/actual-heap.json)
- [x] Bind TU1.5 CRT heap free (`2DB402`), LastError (`2DBC56`), local
  unwind and finalizer recording (`32AD46`, `32AD24`, `32ADDA`), and
  the lock initializer's exception filter and continuation (`332783`,
  `332791`). Physical i386 replay covers null heap free, the nonnull
  handoff, TLS error storage, nested finalizers, and both lock exception
  return cases from prepared frames. Each of three configurations matched
  560 cases. With a declared failing initializer callback, the linked
  component freed the real process-heap allocation, set errno to 12,
  restored the exception frame, and released guard lock 10 without
  publishing the failed lock. The cold factory matched 37 CRT data ranges.
  [Raw Release binding](../../build/test-results/native-tu15-crt-unwind-20261210/raw/qualification.json),
  [Specialized Release binding](../../build/test-results/native-tu15-crt-unwind-20261210/specialized/qualification.json),
  [Physical i386 comparison](../../build/test-results/native-tu15-crt-unwind-20261210/sanitized-physical.json),
  [Process heap cleanup and unwind](../../build/test-results/native-tu15-crt-unwind-20261210/actual-heap.json)
- [x] Connect MapPack11's CRT lock startup, lazy initialization, heap and
  thread helpers, and local unwind to the shared native routines. The
  multiplayer constructor calls `32CFFC` before starting the arena. The
  `32D0EE` unwind follows the older scope table, calls `32D117`, and reaches
  the native lock service through `32D079`. Raw, prepared, and sanitized
  replays each matched 960 cases against the original MapPack11 instructions.
  A TU1.5 replay also matched 560 cases per configuration after the sharing
  change. A linked MapPack11 component test initialized the real process
  heap and all 14 static CRT locks, published a lazy lock, and then exercised
  an initializer failure. The failure freed the allocation, set errno to 12,
  restored the exception chain, and released guard lock 10 via `32D117`.
  [Raw Release binding](../../build/test-results/native-mappack11-crt-unwind-20261210/raw/qualification.json),
  [Specialized Release binding and multiplayer compile](../../build/test-results/native-mappack11-crt-unwind-20261210/specialized/qualification.json),
  [MapPack11 physical comparison](../../build/test-results/native-mappack11-crt-unwind-20261210/sanitized-physical.json),
  [TU1.5 physical comparison](../../build/test-results/native-tu15-crt-unwind-20261210/sanitized-physical.json),
  [MapPack11 heap cleanup and unwind](../../build/test-results/native-mappack11-crt-unwind-20261210/actual-heap.json)
- [x] Verify TU1.5 CRT static-lock startup through Halo2-Launcher. The
  installed Release executable entered `330B6C` once, reached all 14
  lock initializers and the success return, and submitted eight Waterworks
  frames with ten simulation ticks.
  [Installed launcher startup](../../build/test-results/native-crt-launcher-release-20261210/launcher-published-crt-startup.json)
- [ ] Verify MapPack11 CRT static-lock startup through its explicit legacy
  game route. The prepared MCC Waterworks launch exercises TU1.5.
- [x] Bind the TU1.5 stream finalizer (`32EE92`), flush-all wrapper
  (`32CBB7`), flush walk (`32CA92`), close walk (`3323D0`), and their
  six lock and unwind helpers in LiveSupport. The native cold world owns
  both stream globals and the two unwind scope tables. Each of the raw,
  specialized, and ASan/UBSan checks matched 126 cases across 548 segments
  of unchanged original i386 code and covered every new instruction site.
  A linked check ran 90 cases with the actual native lock service, including
  41 dynamic stream lock acquisitions and 41 releases.
  [Production binding](../../build/test-results/native-tu15-crt-stdio-20261210/production-binding.json),
  [Physical i386 comparison](../../build/test-results/native-tu15-crt-stdio-20261210/sanitized-physical.json),
  [Connected native locks](../../build/test-results/native-tu15-crt-stdio-20261210/connected-native-locks.json)
- [x] Bind buffered stream flush and close in both images. TU1.5 entries
  `32CA64` and `32BD71` share the native code with MapPack11 entries
  `328EF4` and `328201`. Their native children handle buffered byte
  counts, short writes, buffer and status resets, heap release, and
  stream lock and unwind paths. Each configuration matched 576 cases
  against unchanged i386 code. A linked MapPack11 shutdown passed the
  original bytes to a real file through a descriptor fixture, committed
  and closed the file, and released the stream and its two buffers with
  the native heap.
  [TU1.5 production binding](../../build/test-results/native-crt-buffered-stream-20261210/production-binding.json),
  [MapPack11 production binding](../../build/test-results/native-crt-buffered-stream-20261210/mappack11-specialized/qualification.json),
  [TU1.5 i386 comparison](../../build/test-results/native-crt-buffered-stream-20261210/tu15-sanitized-physical.json),
  [MapPack11 i386 comparison](../../build/test-results/native-crt-buffered-stream-20261210/mappack11-sanitized-physical.json),
  [Connected MapPack11 buffered shutdown](../../build/test-results/native-crt-buffered-stream-20261210/mappack11-connected-buffered-shutdown.json)
- [x] Bind descriptor validation, locking, handle lookup and retirement,
  commit, close, and error mapping in both images. The outer write entry
  also uses the native descriptor lock and calls the original worker entry.
  TU1.5 uses `330AC1`, `3319AB`, and `3300B3`. MapPack11 uses
  `32CF51`, `32DE3B`, and `32C543`. Both original images matched
  792 physical i386 cases across 396 instruction sites in the 22 entries.
  Linked MapPack11 shutdown initialized, acquired, and released the
  descriptor lock through the native service, wrote 11 bytes through a
  declared worker fixture, committed and closed the host file through
  declared kernel boundaries, and retired the descriptor.
  [Original entry pairing](../../build/test-results/native-crt-descriptor-20261210/authenticated-calls.json),
  [TU1.5 production binding](../../build/test-results/native-crt-descriptor-20261210/production-binding.json),
  [MapPack11 production binding](../../build/test-results/native-crt-descriptor-20261210/mappack11-specialized/qualification.json),
  [TU1.5 physical i386 comparison](../../build/test-results/native-crt-descriptor-20261210/tu15-sanitized-physical.json),
  [MapPack11 physical i386 comparison](../../build/test-results/native-crt-descriptor-20261210/mappack11-sanitized-physical.json),
  [Linked MapPack11 shutdown](../../build/test-results/native-crt-descriptor-20261210/mappack11-connected-descriptor-shutdown.json)
- [x] Bind the descriptor-table initializer, allocator, and three unwind
  entries in both images. TU1.5 uses `33042C` and `3307BA`. MapPack11 uses
  `32C8BC` and `32CC4A`. All 152 instruction sites in the five entries
  matched unchanged original i386 across 37 cases per image, including
  descriptor reuse, block growth, failed allocation, and exhaustion of the
  64-block table. The linked MapPack11 check allocated the first and second
  blocks through the native heap, reused descriptor 17, and initialized
  descriptor 32 through the native lock service. It then shut down a
  populated stream using the declared file-operation boundaries.
  [Original entry pairing and callback provenance](../../build/test-results/native-crt-descriptor-allocation-20261210/authenticated-calls.json),
  [TU1.5 configured binding](../../build/test-results/native-crt-descriptor-allocation-20261210/production-binding.json),
  [MapPack11 configured binding](../../build/test-results/native-crt-descriptor-allocation-20261210/mappack11-specialized/qualification.json),
  [TU1.5 physical i386 comparison](../../build/test-results/native-crt-descriptor-allocation-20261210/tu15-sanitized-physical.json),
  [MapPack11 physical i386 comparison](../../build/test-results/native-crt-descriptor-allocation-20261210/mappack11-sanitized-physical.json),
  [Linked MapPack11 allocation and shutdown](../../build/test-results/native-crt-descriptor-allocation-20261210/mappack11-connected-descriptor-allocation.json)
- [x] Bind the MapPack11 descriptor initializer immediately after the CRT
  thread callback. The linked startup wrapper allocated the first descriptor
  block using the native heap and grew the table when it allocated descriptor
  32.
  [Linked MapPack11 startup and file services](../../build/test-results/native-crt-host-files-20261210/mappack11-production-crt-file.json)
- [x] Replace MapPack11 main-thread initialization `32C7A6` and thread
  notification registration `2D84E9`. The linked startup allocated its
  thread record in the native process heap, registered the original callback
  under its real lock, initialized the descriptor table, and completed a real
  file write, flush, and close. The original i386 comparisons cover 50 sites
  over 64 cases per image, including cleanup on critical-section failure and
  both notification-list update directions.
  [Configured MapPack11 binding](../../build/test-results/native-crt-main-thread-startup-20261210/specialized/qualification.json),
  [MapPack11 i386 comparison](../../build/test-results/native-crt-main-thread-startup-20261210/mappack11-sanitized-startup-physical.json),
  [Linked MapPack11 startup and file check](../../build/test-results/native-crt-main-thread-startup-20261210/mappack11-linked-startup-and-crt-file.json)
- [x] Verify the allocation-failure prefix through the first unmapped store
  at TU1.5 `330350` and MapPack11 `32C7E0`. Sixteen cases per image matched
  the original i386 state at the instruction boundary. The native memory
  owner rejected the write at `0x54` after the TLS slot received zero.
  [MapPack11 allocation-failure proof](../../build/test-results/native-crt-main-thread-startup-20261210/mappack11-sanitized-startup-fault-prefix-physical.json),
  [TU1.5 allocation-failure proof](../../build/test-results/native-crt-main-thread-startup-20261210/tu15-sanitized-startup-fault-prefix-physical.json)
- [x] Qualify both images' 16-site CRT lock cleanup and bind the fixed
  MapPack11 DeathStartup entry `32D045`. Checks cover the original call
  into free and the cleanup continuation after a declared child return.
  [Cleanup comparison](../../build/test-results/native-crt-lock-cleanup-20261212/physical-asan-r2.json),
  [MapPack11 production census](../../build/test-results/native-crt-lock-cleanup-20261212/census-delta.json)
- [ ] Exercise cleanup on an actual startup failure through the native
  heap owner. The TU1.5 `330BB5` reference also needs installed route
  qualification.
- [x] Bind native descriptor handle publication at TU1.5 `330628` and
  MapPack11 `32CAB8`. Each matched 64 physical i386 cases across all 21
  instructions. The linked MapPack11 check published a real file handle and
  used the resulting descriptor for stream shutdown.
  [TU1.5 configured binding](../../build/test-results/native-crt-host-files-20261210/production-binding.json),
  [TU1.5 physical i386 comparison](../../build/test-results/native-crt-host-files-20261210/tu15-sanitized-handle-physical.json),
  [MapPack11 physical i386 comparison](../../build/test-results/native-crt-host-files-20261210/mappack11-sanitized-handle-physical.json),
  [Linked MapPack11 file check](../../build/test-results/native-crt-host-files-20261210/mappack11-production-crt-file.json)
- [x] Call `33042C` during TU1.5 world startup after native CRT lock
  construction. The linked public entry used the production cold bank and
  actual process heap to create the original 32 descriptor records. Slots
  `46D6E8` and `468628` identify the original initializer sequence.
  [TU1.5 configured binding](../../build/test-results/native-crt-main-thread-startup-20261210/production-binding.json),
  [Linked TU1.5 descriptor initialization](../../build/test-results/native-crt-main-thread-startup-20261210/tu15-linked-descriptor-startup.json)
- [ ] Verify the TU1.5 descriptor initializer during a full launcher run of
  a build containing this change. Bind and qualify the complete TU1.5 thread
  initializer `330316` and notification updater `2DBF99` in that image.
- [x] Bind the CRT open workers `332454` and `32E8E4`, the caller wrappers
  `3326EA` and `32EB7A`, and their lock finalizers. Physical i386 comparisons
  matched 960 cases per image across 247 reachable instruction sites. The
  remaining four sites belong to a rejection block that no value of the
  three-bit disposition mask can reach. The linked checks use the real heap
  and file owners for binary open, descriptor reuse after failure, append,
  and empty text-file open followed by CRLF writing.
  [TU1.5 production binding](../../build/test-results/native-crt-open-descriptor-20261210/production-binding.json),
  [MapPack11 production binding](../../build/test-results/native-crt-open-descriptor-20261210/specialized/qualification.json),
  [TU1.5 physical i386 comparison](../../build/test-results/native-crt-open-descriptor-20261210/tu15-sanitized-open-descriptor-physical.json),
  [MapPack11 physical i386 comparison](../../build/test-results/native-crt-open-descriptor-20261210/mappack11-sanitized-open-descriptor-physical.json),
  [MapPack11 linked descriptor open](../../build/test-results/native-crt-open-descriptor-20261210/mappack11-linked-open-descriptor.json)
- [x] Match the original descriptor mode switch (`333DA7`, `330237`)
  and narrow-character conversion (`3305B9`, `32CA49`). GCC and Clang
  sanitizer runs matched 48 mode returns and 58 instruction prefixes per
  image, and 80 conversion returns and 40 prefixes per image. The mode
  entries fill previously missing resize dependencies. The conversion
  replaces a retained TU1.5 LiveSupport body.
  [Mode comparison](../../build/test-results/native-crt-descriptor-mode-20261211/qualification.json),
  [Character conversion comparison](../../build/test-results/native-crt-character-conversion-20261211/qualification.json),
  [Generated owner checks](../../build/test-results/native-crt-descriptor-mode-20261211/private-bindings.json)
- [x] Compare the native descriptor read and XAPI ReadFile pair against
  both original images. GCC and Clang ASan/UBSan each matched 38 returns
  and 267 instruction prefixes per image in both callback modes. This
  includes CRLF, Ctrl-Z, lookahead, EOF, errors, and an observer changing the
  destination address. The original comparison uses declared kernel replies.
  [Read comparison](../../build/test-results/native-crt-descriptor-read-20261211/final-both-san.json)
- [x] Run both descriptor read kernels with real Linux files and the
  production file-import adapter. Tests check binary bytes, text conversion,
  EOF, ordered publication, and invalid frames and handles. A test linked
  against the configured TU1.5 NetworkSessionStartup archive also entered
  `2DC131` through the public provider and read a real owned file. The
  configured archive replaces the retained translated read body.
  [Linked read checks](../../build/test-results/native-crt-descriptor-read-20261211/linked-file-tests.json),
  [Registered Linux file tests](../../build/test-results/native-crt-real-files-20261211/report.json)
- [x] Mount the immutable TU1.5 ReadFile and CloseHandle imports at
  `41B6AC` and `41B624` in the production cold world. The cold-data test
  verifies ordinals `0x800000DB` and `0x800000BB` and their read-only backing.
  [Cold-world check](../../build/test-results/native-crt-file-cold-owner-20261211/report.json)
- [x] Compare the native descriptor resize, XAPI SetEndOfFile, and mode
  pair against both original images. Each image and callback mode matched 96
  returns, 620 comparison segments, and 39,846 source instructions in physical
  i386 comparisons. These include the actual stack probe during resize and
  all 27 sites exercised by standalone stack-probe cases.
  [TU1.5 resize comparison](../../build/test-results/native-crt-resize-descriptor-20261211/tu15-g++-literal-probe-complete.json),
  [MapPack11 resize comparison](../../build/test-results/native-crt-resize-descriptor-20261211/mappack11-g++-raw-probe-complete.json)
- [x] Qualify the Linux resize imports against real files and both images'
  original call frames. GCC and Clang ASan/UBSan verified class 14 with
  a position above 32 bits, class 20 truncation and extension, class 19
  allocation at EOF, status publication, and no file mutation on rejected
  frames or read-only descriptors. The Windows adapter compiled with MinGW.
  [GCC Linux file check](../../build/test-results/native-crt-resize-descriptor-20261211/linux-gcc-adapter.json),
  [Clang Linux file check](../../build/test-results/native-crt-resize-descriptor-20261211/linux-clang-adapter.json),
  [Windows syntax check](../../build/test-results/native-crt-resize-descriptor-20261211/windows-mingw-syntax-adapter.json)
- [x] Run both native XAPI SetEndOfFile entries through the Linux file
  imports and the native TLS error owner. Real-file tests verify the exact
  query, EOF, and allocation call sequence, plus error publication. An
  injected read-only handle at the allocation call verifies that the
  successful EOF change and file position survive that later failure.
  [Composed Linux resize checks](../../build/test-results/native-crt-resize-descriptor-20261211/linux-clang-composed-adapter.json)
- [x] Run the nonempty read/write text-file path from the CRT open worker
  through the public TU1.5 LiveSupport provider and the production Arena
  file adapter. The frozen linked component passed trailing Ctrl-Z removal,
  rewind, CRLF conversion, EOF, zero extension and close. The report
  records the provider hashes. The same tested provider objects also passed
  after relinking with the current cold World owner. The native descriptor read
  (`33160C`, `32DA9C`) calls
  XAPI `2DC131` or `2D8681` through kernel `0x800000DB`, with an original
  wait path through `0x800000E9`. The descriptor resize (`3335CD`,
  `32FA5D`) uses position-information class 14 and changes classes 20
  and 19 through `0x800000E2`.
  [Public TU1.5 text-file check](../../build/test-results/native-tu15-crt-text-savefile-20261211/r3/report.json),
  [TU1.5 check with current cold World memory](../../build/test-results/native-tu15-crt-text-savefile-20261211/current-cold-relink/report.json),
  [Linux CTest registrations for both images](../../build/test-results/native-tu15-crt-text-savefile-20261211/ctest-registration/evidence/registration.json),
  [Original text read and resize dependencies](../../build/test-results/native-crt-open-descriptor-20261210/text-read-resize-dependencies.json),
  [Original open routines and dependent calls](../../build/test-results/native-crt-seek32-20261210/open-dependent-calls.json),
  [Original startup, open, and seek calls](../../build/test-results/native-crt-descriptor-allocation-20261210/original-open-and-append.json)
- [ ] Run the same TU1.5 text-file path through the full live World and
  qualify it in a coherent launcher build.
- [x] Run the public MapPack11 CRT open entry through the actual startup
  file, heap, lock and TLS owners. A fixed-source linked test verifies
  trailing Ctrl-Z removal, rewind, CRLF conversion, EOF, zero extension,
  descriptor mode restoration and close. Unrelated link dependencies used
  the archived cohort recorded in the report.
  [Public MapPack11 with default World operand preparation](../../build/test-results/native-mappack11-crt-text-savefile-20261211/final/report.json),
  [Public MapPack11 with raw World operands](../../build/test-results/native-mappack11-crt-text-savefile-20261211/r5/report.json)
- [x] Compare formatter buffer allocation (`3305E4`, `32CA74`) with the
  original CRT heap and stream-local fallback. GCC and Clang ASan/UBSan each
  matched 12 heap successes, 12 allocation failures, and 19 prefixes per
  image in both callback modes. The raw and specialized generated aliases
  both replace the retained LiveSupport `3305E4` body and compile.
  [Formatter buffer comparison](../../build/test-results/native-crt-stream-buffer-20261211/qualification-asan.json),
  [Production binding checks](../../build/test-results/native-crt-stream-buffer-20261211/production-bindings.json)
- [x] Compare the native LiveSupport formatter output helpers `32D1CA`
  (single byte), `32D1FD` (repeated byte), and `32D221` (byte span).
  GCC and Clang ASan/UBSan matched 110 returns and 276 prefixes per
  image, plus a callback that changes the live output address and byte.
  The combined native emitters, flush and device test also matched the
  original's empty-buffer success and rejection paths. Frozen raw and
  specialized production inputs generated and passed compiler checks.
  [Formatter output comparison](../../build/test-results/native-crt-formatter-output-20261211/qualification-asan.json),
  [Native formatter and flush comparison](../../build/test-results/native-crt-formatter-output-20261211/qualification-native-flush-asan.json),
  [Frozen production bindings](../../build/test-results/native-crt-formatter-output-20261211/production-bindings-frozen.json)
- [x] Compare the native formatter flush worker `32D0B1` and descriptor
  device test `332274` against both original images. The Release and
  sanitizer comparisons cover all 105 flush instructions, 13 device-test
  instructions and 19 composed stream allocator instructions. Each run
  compares 54 returns and 172 interrupted states, including a live
  observer mutation. Existing heap, locked seek and locked write calls
  use declared boundary fixtures.
  [Formatter flush comparison](../../build/test-results/native-crt-formatter-flush-20261211/sanitized-r6.json)
- [x] Compare the formatter's 64-bit unsigned quotient-and-remainder helper
  (`3322A0`, `32E730`) against both original images. GCC and Clang
  sanitizer runs match all 58 instruction sites, 109 full returns,
  183 interrupted states and three divide fault prefixes per image.
  The two frozen TU1.5 build modes both replace the translated body and
  pass compiler checks.
  [Unsigned divide comparison](../../build/test-results/native-crt-unsigned-divide-20261211/clang-sanitized-r3.json),
  [TU1.5 production binding](../../build/test-results/native-crt-unsigned-divide-20261211/production-bindings.json)
- [x] Compare the native fixed-buffer wrapper `32BA80` through the
  existing parser and the native flush path. Both original images have
  36 instruction sites. Release and GCC/Clang ASan/UBSan matched 27
  original returns, 36 interrupted prefixes and two cold float dispatch
  boundaries per image. The raw alias and the specialized owning partition
  passed compiler checks. The parser remains translated.
  [Fixed-buffer wrapper comparison](../../build/test-results/native-crt-bounded-formatter-20261211/qualification-asan.json),
  [Frozen wrapper bindings](../../build/test-results/native-crt-bounded-formatter-20261211/production-bindings.json)
- [x] Port the 607-site TU1.5 formatting parser `32D258`. Track the format
  table, callback cells, and all output
  helpers in the same configured alias. The parser calls three writable
  floating-point method slots. Their MapPack11 targets still need
  same-image production ownership.
  [LiveSupport parser source](../../src/physics/physics_live_support_tu15_generated.cpp#L182525),
  [Cold format tables](../../src/platform/native_tu15_world_memory.cpp#L397),
  [Parser ownership and qualification checklist](../../build/test-results/native-crt-formatter-parser-20261211/audit.md)
- [x] Qualify the private formatter emission and cleanup interval
  `32D8A8` through `32D9A9`. Both original images match 92 instruction
  sites, including the child emit, conversion and release boundaries.
  GCC Release and Clang ASan/UBSan each pass 448 comparisons. The slice
  resumes at the original fetch boundary.
  [Physical emission comparison](../../build/test-results/native-crt-formatter-parser-20261213/emission-sanitized.json),
  [Full parser stage audit](../../build/test-results/native-crt-formatter-parser-20261213/stage-audit.md)
- [x] Bind the 92-site formatter emission and cleanup interval in the
  frozen raw and selected LiveSupport aliases. Both receiving partitions
  compile. The focused linked parser comparison checks 14 original
  returns, 8,384 original i386 steps and 28 native results across the two
  entry points and retained byte fetch. It covers ABI, ordered writes and
  final banks. The remaining 515 sites and whole public runtime stay open.
  [Frozen production formatter checks](../../build/test-results/native-crt-formatter-parser-20261213/production-emission-frozen.json),
  [Original control-flow closure](../../build/test-results/native-crt-formatter-parser-20261213/production-emission-closure.json)
- [x] Compare the 48-site formatter frame, dispatch and return stage.
  GCC Release and Clang ASan/UBSan each pass 280 comparisons across both
  originals, covering every site, all eight state dispatch lanes, an
  observer-updated jump-table entry and five genuine fault prefixes per
  image. A forged destination is rejected.
  [Frame and dispatch comparison](../../build/test-results/native-crt-formatter-parser-20261213/parser-frame-asan-r3.json)
- [x] Qualify the installed formatter frame and dispatch stage together
  with native emission and cleanup in the raw and selected LiveSupport
  inputs. Both actual partitions compile and match 14 original returns
  with 8,384 original i386 steps and 28 native results. The two stages
  replace 140 sites. The other 467 sites and whole public runtime stay open.
  [Combined formatter production check](../../build/test-results/native-crt-formatter-parser-20261213/production-frame-emission-frozen-r2.json)
- [x] Compare the private 112-site modifier grammar and 17-site literal
  output stage `32D2CC..32D482`. Both original images match across GCC
  Release and Clang ASan/UBSan, with 680 comparisons per compiler and all
  129 prefix sites. The original table admits seven entries. Invalid size
  joins literal output at `32D44A`; both ordinary character calls reach
  the real `32D1CA` before returning to the shared fetch.
  [Private grammar and literal comparison](../../build/test-results/native-crt-formatter-parser-20261213/parser-grammar-asan.json)
- [x] Verify the grammar and literal output stage in the configured
  parser with the native frame, emission and cleanup stages. The raw and
  selected LiveSupport partitions compile. The focused parser matches
  17 original returns, 34 results, 11,043 original i386 steps, ordered
  writes and final banks. Native stages cover 269 sites. The remaining
  338 conversion sites and full runtime stay open.
  [Three-stage formatter production check](../../build/test-results/native-crt-formatter-parser-20261213/production-grammar-frame-emission-frozen.json)
- [x] Compare the last 103 formatter conversion sites privately through
  the existing wide-character child and all 13 original continuations.
  GCC Release and Clang ASan/UBSan each match 386 comparisons per image,
  including all 103 stopped prefixes, six genuine faults and a live
  observer mutation. The original matches include empty, null and bounded
  narrow and UTF-16 inputs.
  [Original conversion comparison](../../build/test-results/native-crt-formatter-parser-20261213/parser-conversion-asan.json),
  [Original remaining conversion control flow](../../build/test-results/native-crt-formatter-parser-20261213/post-float-conversion-audit.json)
- [x] Verify the complete TU1.5 formatter in both configured inputs.
  Actual raw and selected LiveSupport partitions compile. The focused
  linked tests match 27 original returns, 54 results, 49,564 physical
  i386 steps and full supported ABI, ordered writes and final banks.
  Five cases return through the genuine registered float methods. No
  translated sites remain in the configured TU1.5 parser body.
  [Complete formatter source check](../../build/test-results/native-crt-formatter-parser-20261213/production-full-parser-frozen.json)
- [x] Run execution accounting across both whole LiveSupport aliases and
  compile the instrumented parser partitions. Raw `body_021.cpp` and
  selected `body_012.cpp` contain zero translated parser sites and
  dynamic instruction forwarders. The owned scratch is removed.
  [LiveSupport execution accounting](../../build/test-results/native-crt-formatter-parser-20261213/full-parser-accounting-census.json)
- [x] Verify the complete TU1.5 formatter through the public LiveSupport
  parser and bounded-output entry points in both compiler modes. The
  exact ABI wrapper, native children and registered services match 54
  parser results, including five registered float cases per mode. The
  bounded wrapper matches 130 results covering 27 complete returns,
  36 instruction prefixes and two cold float dispatch boundaries per mode.
  [Public LiveSupport ABI checks](../../build/test-results/native-crt-formatter-parser-20261213/production-full-parser-public-frozen-r3.json)
- [ ] Verify complete formatter behavior through the whole public World
  runtime, and qualify MapPack11's actual installed floating-point owners.
- [x] Compare `%n` as the 12-site count-store stage at `32D7A6`.
  GCC Release and Clang ASan/UBSan each match 236 comparisons across
  both originals in the private stage. Coverage includes short and
  full-width stores, a live change to argument width and pointer, and
  six genuine faults per image. The sole cleanup continuation is `32D997`.
  [Count-store original comparison](../../build/test-results/native-crt-formatter-parser-20261213/parser-count-asan.json)
- [x] Verify the installed `%n` count-store stage together with the
  other native formatter stages. Raw and selected LiveSupport compile.
  The two parser modes match 17 original cases, 34 results, 11,043
  original i386 steps, and full supported ABI, ordered writes and banks.
  Both count widths reach native cleanup. The other 326 sites stay open.
  [Four-stage formatter production check](../../build/test-results/native-crt-formatter-parser-20261213/production-count-grammar-frame-emission-frozen.json)
- [x] Compare the private 85-site integer normalization and digit-construction
  stage at `32D7D0`, including the valid second entry at `32D7F8`, the
  native quotient/remainder call and both output continuation addresses.
  GCC Release and Clang ASan/UBSan each match 520 comparisons across both
  originals, including all 85 prefixes and four genuine faults per image.
  [Original integer-stage comparison](../../build/test-results/native-crt-formatter-parser-20261213/parser-integer-asan.json),
  [Original integer-stage control flow](../../build/test-results/native-crt-formatter-parser-20261213/integer-stage-audit.json)
- [x] Verify the installed integer stage through both configured parser
  inputs and the shared native formatter continuations. The actual raw
  and selected partitions compile. Both modes match 18 original returns,
  36 results, 12,047 original i386 steps, ordered writes and final banks.
  Both integer entries, both continuation addresses and the native divide
  call execute. The full public linkage and 241 remaining sites stay open.
  [Five-stage formatter production check](../../build/test-results/native-crt-formatter-parser-20261213/production-integer-count-grammar-frame-emission-frozen.json)
- [x] Compare the private discontiguous 75-site floating-point formatting stage
  reached at `32D509` and `32D513`. It rejoins the result-length tail at
  `32D6D9` and uses one allocator call and three live float method cells.
  GCC Release and Clang ASan/UBSan pass 170 original TU1.5 comparisons,
  including six registered method returns, and 104 MapPack11 comparisons
  through the original cold method boundary. Both images exercise the
  actual allocator's 512-precision allocation and 163-precision fallback.
  [Original floating-stage comparison](../../build/test-results/native-crt-formatter-parser-20261213/parser-float-clang-asan.json),
  [Remaining formatter conversion control flow](../../build/test-results/native-crt-formatter-parser-20261213/post-integer-conversion-audit.json)
- [x] Verify the installed TU1.5 floating-point stage through both
  configured formatter inputs. Actual raw and selected partitions compile.
  Both parser modes match 23 complete returns and 44,192 original i386
  steps, including five registered float returns and the allocation
  fallback. The parser retains 166 translated sites. Registered
  MapPack11 float method ownership remains open.
  [Floating-point formatter production check](../../build/test-results/native-crt-formatter-parser-20261213/production-float-and-parser-stages-frozen-r2.json)
- [x] Compare the private 36-site counted text, character and result-length
  stage. GCC Release and Clang ASan/UBSan each match 126 comparisons per
  image, including 36 exact stopped prefixes, a live width and length
  change and four genuine faults. The original stage has five entries
  and shares an emission handoff at `32D8A8`.
  [Text finalization comparison](../../build/test-results/native-crt-formatter-parser-20261213/parser-text-finalize-asan-r2.json),
  [Remaining text conversion control flow](../../build/test-results/native-crt-formatter-parser-20261213/post-float-conversion-audit.json)
- [x] Verify the installed counted text, character and result-length
  stage through both configured parser inputs and native emission.
  Both actual partitions compile and match 25 complete original cases,
  50 native results and 46,497 original i386 steps, covering narrow and
  wide descriptors, the null-text fallback and the shared float join.
  [Counted-text formatter production check](../../build/test-results/native-crt-formatter-parser-20261213/production-counted-text-and-parser-stages-frozen.json)
- [x] Compare the private 27-site integer radix and argument setup at
  `32D585..32D5B2` and `32D760..32D7A5`. GCC Release and Clang ASan/UBSan
  each match 320 comparisons across both images, including each prefix,
  a live argument width and high-word change and four genuine faults per
  image. The seven incoming edges and both digit handoffs are verified.
  [Original radix and argument comparison](../../build/test-results/native-crt-formatter-parser-20261213/parser-radix-asan.json),
  [Integer argument setup control flow](../../build/test-results/native-crt-formatter-parser-20261213/post-float-conversion-audit.json)
- [x] Verify the installed radix and argument setup in both configured
  formatter inputs through native digit construction. Both actual
  LiveSupport partitions compile and match 26 complete original cases,
  52 results and 48,371 physical i386 steps. The last 103 sites cover
  the conversion dispatcher and narrow/UTF-16 argument scans with the
  existing wide-character conversion child.
  [Radix formatter production check](../../build/test-results/native-crt-formatter-parser-20261213/production-radix-and-parser-stages-frozen.json)
- [x] Compare the native bounded UTF-16 compare `32BDE4` / `328274`
  against both original images. GCC and Clang ASan/UBSan each matched
  79 returns, all 26 interrupted instruction sites, and a callback-directed
  pointer change per image. The latest runs also match three genuine
  memory faults per image, including a failed stack write. The known TU1.5
  callers are `14EA70` and `25AAA4`. The MapPack11 caller is `14D690`.
  [Clang comparison](../../build/test-results/native-crt-wide-compare-20261212/stack-clang-sanitized.json),
  [GCC comparison](../../build/test-results/native-crt-wide-compare-20261212/stack-gcc-sanitized.json),
  [Release comparison](../../build/test-results/native-crt-wide-compare-20261212/release-current.json)
- [x] Compare native fixed-width UTF-16 copy and padding `32A8ED` /
  `326D7D` against both original images. Release and GCC/Clang ASan/UBSan
  cover all 31 sites, including 37 returns, five register and direction-flag
  observer changes, 36 interrupted states, and seven original memory
  faults per image. The two additional faults test failed stack writes.
  The original XBE call and return addresses are verified
  for NetworkSessionStartup, MapWorldSupport, CombatAction and DeathStartup.
  [Sanitizer comparison](../../build/test-results/native-crt-bounded-utf16-20261212/stack-qualification-asan.json),
  [Original caller edges](../../build/test-results/native-crt-bounded-utf16-20261212/original-caller-edges.json)
- [x] Compare the four native copy entry points through the public ABI.
  NetworkSessionStartup, MapWorldSupport, CombatAction and DeathStartup
  each pass 156 comparisons over 78 original cases in focused slices of
  their generated providers. The combined compiler check covers the full
  providers.
  [Public ABI comparisons](../../build/test-results/native-crt-bounded-utf16-20261212/public-provider-current.json)
- [x] Compare the native unsigned quotient-only helper `32AE00` /
  `327290`. Both images matched all 43 sites, 109 returns, 128
  interrupted states and three original divide faults per profile.
  The original callers include TU1.5 `32BBD6` and MapPack11 `328066`.
  [Original quotient comparison](../../build/test-results/native-crt-quotient-only-20261212/clang-sanitized.json),
  [Private raw and prepared binding checks](../../build/test-results/native-crt-quotient-only-20261212/private-binding-compile.json)
- [x] Verify the combined production inputs for UTF-16 compare and copy,
  quotient-only division, and TLS random. All five production aliases
  generate and the affected compiler inputs pass. Execution accounting
  records zero literal sites in the replaced bodies across those aliases
  and the additional raw MapWorldSupport input. The accounting unit test
  passes with accounting configured on.
  [Combined production inputs](../../build/test-results/native-crt-production-20261212/qualification.json),
  [Accounting alias manifests](../../build/test-results/native-crt-production-20261212/accounting-aliases.json),
  [Accounting unit test](../../build/test-results/native-crt-accounting-tests-20261212/report.json)
- [x] Compare the native TLS random-number helper `32C075` / `328505`
  against both original images. The seed update uses the existing typed
  CRT arithmetic and calls the image's thread context owner. GCC and
  Clang ASan/UBSan each match 148 returns, 1,332 interrupted states and
  16 register changes at eight observer boundaries per image and mode.
  [Original comparison](../../build/test-results/native-crt-random-frame-20261212/physical-asan.json),
  [Original caller and context edges](../../build/test-results/native-crt-random-frame-20261212/original-sites.json)
- [x] Verify the TLS seed write and return value through the linked
  TU1.5 session-byte and MapPack11 startup consumers. Five cases per
  image check the exact seed store and callback addresses alongside the
  eight session bytes or the updated gameplay seed. The changed owners
  were rebuilt and other link dependencies came from the recorded archive.
  [Linked consumer check](../../build/test-results/native-crt-random-frame-20261212/linked/report.json),
  [Other configured callers](../../build/test-results/native-crt-random-frame-20261212/callers.json)
- [x] Compare binary64 classification `32EBC3` / `32B053` against the
  two original images. GCC Release and both sanitizer compilers match
  62 returns, all 37 interrupted instruction boundaries, and an
  observer-directed unaligned stack read per image. The comparisons
  preserve both live x87 values as well as result, flags, and writes.
  [Release comparison](../../build/test-results/native-crt-double-category-20261212/release.json),
  [Clang sanitizer comparison](../../build/test-results/native-crt-double-category-20261212/clang-sanitized.json),
  [GCC sanitizer comparison](../../build/test-results/native-crt-double-category-20261212/gcc-sanitized.json)
- [x] Verify the binary64 classification default in the two TU1.5
  providers, LiveSupport and LensQuery. The raw providers, prepared
  LensQuery, and the owning prepared LiveSupport partition pass compiler
  checks. MapPack11 `32B053` has no generated body or direct call in the
  configured providers.
  [Binary64 production bindings](../../build/test-results/native-crt-double-category-20261212/production-bindings.json)
- [x] Compare the UTF-16 length kernel `32A970` / `326E00` against both
  original images under GCC and Clang ASan/UBSan. Each image covers 20
  returns, seven live observer changes, three genuine read faults, and
  all ten instruction sites. No configured MapPack11 caller was found.
  [Original comparison and caller evidence](../../build/test-results/native-crt-utf16-length-20261212/qualification-asan.json)
- [x] Verify both TU1.5 UTF-16 length bindings in MapWorldSupport and
  CombatAction. Both providers compile with raw and prepared inputs.
  [Combined provider checks](../../build/test-results/native-crt-utf16-length-20261212/combined-production-bindings.json)
- [x] Compare UTF-16 character search `32BDC2` / `328252` against both
  originals under GCC and Clang ASan/UBSan. Each image covers 51 returns,
  nine callback-directed returns, three genuine read faults and 40
  interrupted states across all 14 instruction sites. The two TU1.5
  providers compile with raw and prepared inputs. The MapPack11 original
  matched offline, and no configured MapPack11 caller was found.
  [Original comparison](../../build/test-results/native-crt-utf16-find-20261212/physical-asan.json),
  [Original call edges](../../build/test-results/native-crt-utf16-find-20261212/ownership.json),
  [Combined provider checks](../../build/test-results/native-crt-utf16-length-20261212/combined-production-bindings.json)
- [x] Verify UTF-16 character search at the linked caller in both TU1.5
  providers. The specialized public slices execute the original `1A7C10`
  caller through the native search. Six original fixtures cover full
  no-token formatting and the positive-search entry and return boundaries.
  [Linked original caller comparison](../../build/test-results/native-crt-utf16-find-20261212/public-caller.json)
- [x] Qualify the narrow fixed-count copy and padding `32A4E0` /
  `326970` with callbacks. GCC, Clang and Clang ASan/UBSan pass 5,202
  comparisons across the original images and the legacy pool's distinct
  instruction and store addresses. Each original covers all 109
  instruction sites and 13 physical faults, including stack reads and
  writes. The kernel commits ESP after a successful stack write.
  [Original comparison](../../build/test-results/native-crt-bounded-string-20261212/physical.json),
  [Sanitizer comparison](../../build/test-results/native-crt-bounded-string-20261212/sanitized.json)
- [x] Verify the narrow byte-copy ABI through the three legacy providers.
  The linked slices cover seven image and observation-policy combinations,
  including the legacy pool's canonical store addresses and both World APIs.
  [Legacy public ABI comparisons](../../build/test-results/native-crt-bounded-string-20261212/legacy-public.json)
- [x] Verify the frozen raw and selected compiler inputs for all nine
  TU1.5 copies and three legacy providers. Each build mode removes 1,308
  translated instruction sites. Both checks use the same 21,900-file
  source inventory.
  [Frozen raw provider checks](../../build/test-results/native-crt-bounded-string-20261212/frozen-raw/production.json),
  [Frozen selected provider checks](../../build/test-results/native-crt-bounded-string-20261212/frozen-selected/production.json)
- [x] Compare `32B479` / `327909`, the CRT free tail, against both
  original images. The Release and sanitizer checks cover the direct
  tail, composed free, four observer mutations, and the externally routed
  lock release. The existing standalone free path also passes.
  [Physical sanitizer comparison](../../build/test-results/native-crt-free-tail-20261212/physical-sanitized.json)
- [x] Check the NetworkSessionStartup tail and folded SceneDeviceConstructor
  defaults with their full production inputs. The configured NetworkSession
  alias and both SceneDevice callback modes pass compiler checks.
  [CRT free production bindings](../../build/test-results/native-crt-free-tail-20261212/production-bindings.json)
- [x] Route the MapPack11 World call `27DB69` through native `327909`
  to the public native DeathStartup `32B221` owner. The compiled
  production aliases reproduce the original return address and compare
  12 cases through the ordinary return, heap-free, and lock boundaries.
  The MapPack11 guard leaves the TU1.5 route independent.
  [Installed World and DeathStartup check](../../build/test-results/native-crt-free-tail-20261212/fixed-world-installed.json)
- [x] Compare the CRT clock wrapper `32BBAE` / `32803E` and its import
  tail `33A4D3` / `336983` against both originals. GCC and Clang ASan/UBSan
  each pass 190 comparisons per image. Both original executions use the
  genuine divider and time-import tail, with deterministic replies at
  the OS boundary. The full raw and prepared TU1.5 and fixed MapPack11
  compiler checks pass.
  [Original comparison](../../build/test-results/native-crt-time-20261212/physical-asan.json),
  [Clock call edges](../../build/test-results/native-crt-time-20261212/callers.json),
  [Clock provider checks](../../build/test-results/native-crt-time-20261212/production-bindings.json)
- [x] Verify the linked clock caller with the TU1.5 platform clock and
  MapPack11 DeathStartup's external clock boundary. Five time inputs per
  image match the original session bytes or startup seeds, including
  both sides of the epoch and the maximum FILETIME. The comparison uses
  fresh owners from the frozen source and hashed link archives.
  [Linked clock callers](../../build/test-results/native-crt-time-20261212/linked/report.json)
- [x] Replace the retained stack probe `32A660` in AIFrame,
  PlayerDeparture and ShadowFrame. The shared native probe keeps the
  cursor-only and observer paths. GCC Release passed 830 comparisons
  across the native paths and full syntax checks for all six raw and
  prepared providers. Physical faults cover denied stack writes and an
  unmapped read. The generated legacy vehicle copy still has its own
  migration gate.
  [Stack-probe comparison](../../build/test-results/native-crt-stack-probe-20261212/gcc-release-r3.json),
  [Clang ASan/UBSan comparison](../../build/test-results/native-crt-stack-probe-20261212/clang-sanitized-r3.json)
- [x] Finish the installed stack-probe partition and execution-accounting
  checks. All six aliases have zero translated literal sites in `32A660`,
  and both instrumented AIFrame partitions compile.
  [Installed stack-probe accounting](../../build/test-results/native-crt-stack-probe-20261212/alias-accounting.json)
- [x] Compare the ASCII case-insensitive bounded comparison `32D9E0` /
  `329E70` against the original images. GCC and Clang ASan/UBSan each
  match 152 returns, all 48 instruction boundaries, three genuine faults,
  and two observer-directed returns per image. This is the ASCII fast path
  reached after the locale gate in the separate `32A604` caller.
  [Clang comparison](../../build/test-results/native-crt-ascii-compare-20261212/clang-sanitized.json),
  [GCC comparison](../../build/test-results/native-crt-ascii-compare-20261212/gcc-sanitized.json)
- [x] Verify the native ASCII comparison in the raw and selected AIFrame
  compiler inputs. The owning partitions compile, and the output keeps
  the original locale-gate entry and its direct tail.
  [AIFrame production bindings](../../build/test-results/native-crt-ascii-compare-20261212/production-bindings.json)
- [x] Verify the native ASCII comparison through the public locale gate.
  The generated AIFrame caller slice matches eight original returns and
  403 instruction steps with the C locale and count-zero routes. The
  non-ASCII locale branch remains in the original runtime owner.
  [Linked locale gate comparison](../../build/test-results/native-crt-ascii-compare-20261212/linked-caller.json)
- [x] Compare the case-insensitive locale wrapper `32A604` / `326A94`
  against both originals. GCC and Clang ASan/UBSan each match 190
  comparisons per image through the ASCII tail and the locale table's
  single-byte and multibyte routes. Each profile uses the authenticated
  image-specific table and the existing native lowercasing helpers.
  [GCC locale comparison](../../build/test-results/native-crt-ascii-compare-20261212/locale-gcc-sanitized.json),
  [Clang locale comparison](../../build/test-results/native-crt-ascii-compare-20261212/locale-clang-sanitized.json)
- [x] Verify the locale wrapper in the configured AIFrame compiler inputs.
  Both owning partitions compile, and the generated entry contains zero
  retained translated sites. Both generated public-entry slices also match
  27 original returns and 68 interrupted sites through the real CRT
  lowercase owner, including single-byte and multibyte locale modes.
  [Locale wrapper production bindings](../../build/test-results/native-crt-ascii-compare-20261212/locale-production-bindings.json),
  [Linked locale-owner comparison](../../build/test-results/native-crt-ascii-compare-20261212/linked-locale-provider-r3.json)
- [x] Compare the full native x87 integer conversion `32CC0C` / `32909C`
  against both images. GCC and Clang ASan/UBSan pass 1,094 comparisons per
  image, including 336 instruction prefixes and live observer changes.
  The tracked TU1.5 policies pass the original comparison. The LiveSupport
  policy matches its existing provider's C1 behavior at 19 observations
  where the physical original differs.
  [Physical and provider comparison](../../build/test-results/native-crt-ftol2-20261212/physical-asan.json)
- [x] Verify all six native TU1.5 x87 integer-conversion bindings. The
  raw and prepared aliases pass compiler checks, including the prepared
  LiveSupport partition.
  [Production input checks](../../build/test-results/native-crt-ftol2-20261212/production-bindings.json)
- [x] Qualify x87 fault atomicity. Commit the sticky precision bit after
  the original-width `FISTP` store succeeds. GCC and Clang ASan/UBSan
  pass 1,104 comparisons per image, including four genuine page faults
  and the throwing observer after a successful store. LiveSupport's
  previously measured C1 behavior remains covered by the provider check.
  [Original and provider fault checks](../../build/test-results/native-crt-ftol2-20261212/physical-faults-asan-r3.json),
  [Final wrapper checks](../../build/test-results/native-crt-ftol2-20261212/provider-wrapper-recheck.json)
- [x] Qualify and bind the fixed MapPack11 integer conversion `32909C`.
  Restore the original 64-bit spill and keep the provider's ordered split
  read. Clang ASan/UBSan pass 544 provider cases and 24 original caller
  cases across four sites, with a complete internal caller and three
  cross-owner continuations. The established C1 policy differs from the
  original in 19 direct provider observations and zero caller observations.
  The configured GNU Release commands compile both complete providers.
  [Public-provider comparison](../../build/test-results/native-crt-ftol2-20261212/mappack-provider-r3.json),
  [DeathStartup compilation](../../build/test-results/native-crt-ftol2-20261212/mappack-configured-direct/death_startup_runtime.json),
  [DeathObjectPhases compilation](../../build/test-results/native-crt-ftol2-20261212/mappack-configured-direct/death_object_phases.json)
- [x] Compare and install reverse byte search `32C0A0` in CampaignCompletion.
  Original TU1.5 and MapPack11 `328530` produce 1,320 matching comparisons
  across GCC, Clang and Clang ASan/UBSan. Each original image covers all
  23 sites, nine observer changes, ten genuine page faults, and 43
  interrupted cases. Both Linux compiler inputs remove the 25 translated
  callbacks for this body. The MapPack11 image serves as an offline reference.
  [Physical comparison](../../build/test-results/native-crt-reverse-byte-search-20261212/physical.json),
  [Raw binding](../../build/test-results/native-crt-reverse-byte-search-20261212/frozen-raw/production.json),
  [Selected binding](../../build/test-results/native-crt-reverse-byte-search-20261212/frozen-selected/production.json)
- [x] Verify the 22-site single-byte CRT widening conversion `330389` /
  `32C819`. GCC and Clang ASan/UBSan each match 1,600 comparisons per
  image, covering every byte, null and zero-limit behavior, aliasing, 22
  interrupted states, three register observer changes and five genuine
  page faults. Two write-protected cases cover the plain store and the
  read-modify-write zeroing instruction, including its unretired flags.
  [Original widening comparison](../../build/test-results/native-crt-single-byte-widen-20261212/physical-readonly.json)
- [x] Verify the installed widening conversion in the CombatAction raw
  and selected compiler inputs. The MapPack11 entry serves as an offline
  reference.
  [Raw binding](../../build/test-results/native-crt-single-byte-widen-20261212/frozen-raw-r2/production.json),
  [Selected binding](../../build/test-results/native-crt-single-byte-widen-20261212/frozen-selected-r2/production.json)
- [x] Identify the original CombatAction bounded wide formatter chain.
  TU1.5 `32BFF9` and MapPack11 `328489` contain the same 45-site
  wrapper. TU1.5 calls it through `142640`, `14265F` and `165FD0`.
  It formats through `32DB25` and then writes a two-byte terminator
  through the stream. Each terminator byte may require the flush helper.
- [x] Qualify and bind the bounded wide formatter wrapper in CombatAction.
  Both original images match 172 results per compiler, including
  37 complete returns, all 45 before-instruction prefixes and four
  genuine memory faults across raw and selected observer modes. Both
  frozen compiler inputs report zero translated wrapper sites. The
  separately owned wide parser and existing byte-flush routing stay
  in the call path.
  [GCC original comparison](../../build/test-results/native-crt-bounded-wide-formatter-20261212/release-r3.json),
  [Clang original comparison](../../build/test-results/native-crt-bounded-wide-formatter-20261212/clang-asan.json),
  [Raw compiler input](../../build/test-results/native-crt-bounded-wide-formatter-20261212/configured-raw/production.json),
  [Selected compiler input](../../build/test-results/native-crt-bounded-wide-formatter-20261212/configured-selected/production.json)
- [x] Verify the bounded wide formatter through the complete ProfileBinding
  caller `142650` and direct CombatAction callers `142630` and `165FC0` in
  a focused link. Both modes match 95 original cases, 55 returns, 38
  prefixes, two genuine caller faults and 101 cross-owner calls. This
  linked cohort includes the native writer, emitters and `%n` handler.
  [Public and direct caller checks](../../build/test-results/native-crt-wide-profile-binding-20261212/public-and-direct-r4.json)
- [x] Qualify the native wide character, repeat and span emitters
  (`32DA9E`, `32DAC3`, `32DAE8` and MapPack11 `329F2E`, `329F53`, `329F78`).
  The private comparison exercised all 59 emitter sites, 129 interrupted
  prefixes and six genuine faults per image. GCC, Clang and Clang with
  ASan/UBSan matched 3,780 cases with the existing writer and flush paths.
  [Original comparison](../../build/test-results/native-crt-wide-output-20261212/physical.json)
  [Sanitizer comparison](../../build/test-results/native-crt-wide-output-20261212/sanitized.json)
- [x] Qualify the wide character stream writer `32BF34` / `3283C4`.
  GCC Release and Clang ASan/UBSan each match 366 results per image,
  covering both output widths, the descriptor and errno paths, all 80
  stopped prefixes, observer changes and four genuine faults. The wide
  flush retains its existing owner and is tracked separately.
  [Wide writer original comparison](../../build/test-results/native-crt-bounded-wide-formatter-20261212/put-character-clang-asan.json)
- [x] Qualify the 12-site wide `%n` interval `32E09F` / `32A52F` through
  the shared native count-store logic. The two original images each match
  120 results per compiler, including all 12 prefixes and six genuine
  faults. The narrow count-store regression passes too.
  [Wide count-store comparison](../../build/test-results/native-crt-wide-parser-count-20261213/wide-asan-frozen.json),
  [Complete wide parser site map](../../build/test-results/native-crt-wide-parser-count-20261213/whole-wide-parser-audit.json)
- [x] Bind the wide character writer, three emitters and `%n` interval in
  the configured CombatAction inputs. Raw and selected compiler checks
  report zero translated sites in the four replaced bodies and 591 in
  the wide parser. Both configured owners retain the existing wide
  flush route.
  [Raw compiler input](../../build/test-results/native-crt-wide-output-20261212/configured-raw-r3/production.json),
  [Selected compiler input](../../build/test-results/native-crt-wide-output-20261212/configured-selected-r3/production.json)
- [x] Qualify the wide formatter's 51-site frame and UTF-16 dispatch.
  Both physical image comparisons pass GCC Release and Clang ASan/UBSan,
  with 156 results per image per compiler, all eight dispatched states,
  all 51 prefixes and eight genuine faults.
  [Wide frame comparison](../../build/test-results/native-crt-wide-parser-frame-20261213/asan-frozen-r4.json)
- [x] Qualify the 33 other wide character and counted-text finalization
  sites. GCC Release and Clang ASan/UBSan each match 152 results per
  image, including 33 prefixes and five genuine faults. The native
  stage preserves both the narrow default-text and wide count joins.
  [Wide counted-text comparison](../../build/test-results/native-crt-wide-parser-text-20261212/clang-asan.json)
- [x] Qualify the 112-site native wide stream flush `330491` / `32C921`.
  GCC, Clang and Clang with ASan/UBSan matched 3,408 raw and literal
  comparisons across both original images. Each image covered 68 returns,
  five observer mutations, eight physical page faults and all 144 flush,
  device and allocator instruction prefixes. The probe also checked 59
  heap, write and seek entry frames per image with controlled child returns.
  [Original comparisons](../../build/test-results/native-crt-wide-flush-20261213/physical.json)
  [Sanitizer comparison](../../build/test-results/native-crt-wide-flush-20261213/sanitized.json)
- [x] Bind the wide stream flush and the parser frame and counted-text
  stages in CombatAction. Both compiler modes pass, with zero translated
  flush sites and 507 remaining translated parser sites. The configured
  input still routes descriptor operations to their existing owners.
  [Raw compiler input](../../build/test-results/native-crt-wide-flush-20261213/configured-raw/production.json),
  [Selected compiler input](../../build/test-results/native-crt-wide-flush-20261213/configured-selected/production.json)
- [x] Run all three wide formatter callers with the native frame,
  counted-text path and wide flush. Both linked compiler modes match
  152 cases, including nine counted-descriptor returns, two exhausted
  string-stream flush returns, 84 prefixes and two genuine caller faults.
  [Extended linked caller checks](../../build/test-results/native-crt-wide-profile-binding-20261212/public-and-direct-r5.json)
- [x] Qualify the 45-site wide parser radix and argument stage, including
  the two separate UTF-16 hexadecimal prefix writes. GCC Release and
  Clang ASan/UBSan each match 492 comparisons per original image across
  six entries, all 45 prefixes and seven genuine faults.
  [Original radix comparison](../../build/test-results/native-crt-wide-parser-radix-20261213/asan-frozen.json)
- [x] Qualify the 70-site wide integer normalization and digit stage.
  GCC, Clang and Clang ASan/UBSan pass 1,572 comparisons across both
  original images. Each image covers 73 prefixes, five observer changes,
  eight genuine faults and 1,341 original divide calls in the return corpus.
  [Original integer comparison](../../build/test-results/native-crt-wide-parser-integer-20261213/sanitized.json)
- [x] Bind the wide parser radix and integer stages through the existing
  native LiveSupport divider. Both configured modes pass. The two stages
  remove 115 sites and leave 392 translated sites in the wide parser.
  [Raw compiler input](../../build/test-results/native-crt-wide-parser-integer-20261213/configured-raw/production.json),
  [Selected compiler input](../../build/test-results/native-crt-wide-parser-integer-20261213/configured-selected/production.json)
- [x] Qualify and bind the 75-site wide floating-point preparation stage.
  Both configured compiler modes pass. Physical checks include six
  original TU1.5 registered-method returns, all 75 TU1.5 prefixes, and
  both original images' successful and failed allocator paths. MapPack11
  comparisons stop at the cold method entry.
  [Original floating-point comparison](../../build/test-results/native-crt-wide-parser-float-20261212/clang-asan.json),
  [Selected compiler input](../../build/test-results/native-crt-wide-parser-float-20261212/configured-selected/production.json)
- [x] Qualify the 89-site wide conversion emission and cleanup stage.
  Both compilers match 230 comparisons per original image with all 89
  prefixes and four genuine faults. The proof covers both release paths
  through the real null return and the non-null heap import boundary.
  [Original emission comparison](../../build/test-results/native-crt-wide-parser-emission-20261213/asan-frozen.json)
- [x] Qualify all 117 wide grammar and literal-output sites. Optimized
  GCC and Clang and Clang ASan/UBSan pass 2,412 comparisons across both
  original images. Each image covers all prefixes, eight genuine
  faults and the literal call through the native wide output owners.
  [Original grammar comparison](../../build/test-results/native-crt-wide-parser-grammar-20261213/sanitized.json)
- [x] Verify linked wide stream flush file-descriptor routes through
  native CombatAction, LiveSupport and Arena. Both modes run six genuine
  file writes and close both descriptors. The resulting binary and text
  file bytes match the exact two-byte, buffered and CRLF paths.
  [Native arena file results](../../build/test-results/native-crt-wide-flush-20261213/real-arena-files.json)
- [x] Restore the original writable standard-output, standard-error and
  invalid-descriptor rows in the cold runtime factory. The CRT stream
  test reproduced the missing owner and passed after mounting the three
  exact original rows. Registered cold-data CTest passes 1/1.
  [Missing rows regression](../../build/test-results/native-crt-wide-stream-cold-20261212/missing-owner/report.json),
  [Configured cold rows](../../build/test-results/native-crt-wide-stream-cold-20261212/configured-rows/report.json)
- [x] Preserve ESP when the divider's first stack write faults. Both
  original images match the successful observer-relocated write and the
  two genuine store faults, including a cross-page fault. The full
  divider regression covers all 58 original sites.
  [Divider stack comparison](../../build/test-results/native-crt-divide-stack-20261213/sanitized.json),
  [Full divider regression](../../build/test-results/native-crt-divide-stack-20261213/full-divider.json)
- [x] Bind the wide parser grammar and emission intervals. Both configured
  compiler modes pass with the existing UTF-16 output owners. With the
  floating-point stage, the parser now uses native kernels for 492 sites.
  [Raw compiler input](../../build/test-results/native-crt-wide-parser-grammar-20261213/configured-raw/production.json),
  [Selected compiler input](../../build/test-results/native-crt-wide-parser-grammar-20261213/configured-selected/production.json)
- [x] Port the last 111 sites of wide output parser `32DB25`. The
  conversion and byte-length stages match 460 results per original
  image per compiler, including 111 interrupted prefixes and eight
  genuine faults. The exact original scan admits only the normal parser
  entry from outside the body. Both production aliases report zero
  translated parser sites.
  [Original conversion comparison](../../build/test-results/native-crt-wide-parser-conversion-20261213/asan-frozen.json),
  [Complete wide parser census](../../build/test-results/native-crt-wide-parser-conversion-20261213/census-delta.json)
- [x] Verify the complete native wide parser through all three callers
  with actual registered floating-point methods. Both compiler modes
  match 191 cases, including 78 returns, 111 prefixes, two caller faults,
  12 live float returns, and 205 cross-owner calls. The frozen comparison
  single-steps 203,556 unchanged original instructions.
  [Fully native wide parser caller checks](../../build/test-results/native-crt-wide-profile-binding-20261212/public-and-direct-r6-final.json)
- [ ] Qualify production ownership for MapPack11's wide parser `329FB5`
  and registered float methods. The same address in the TU1.5 World
  observation namespace belongs to a different instruction.
- [x] Replace CRT short sort `32B4F0` / `327980` in CombatAction. The
  original signed row comparator at TU1.5 `26CF00` has identical bytes at
  MapPack11 `269460`. Both images pass 2,772 combined GCC, Clang and
  Clang ASan/UBSan comparisons with 50 sort sites and all eight genuine
  comparator sites. Both configured CombatAction aliases compile and
  have zero translated sites at the short-sort entry.
  [Original short-sort comparison](../../build/test-results/native-crt-short-sort-20261212/physical.json),
  [Raw binding](../../build/test-results/native-crt-short-sort-20261212/final-raw/production.json),
  [Selected binding](../../build/test-results/native-crt-short-sort-20261212/final-selected/production.json)
- [x] Port the 231-site iterative quicksort `32B560` / `3279F0`. Both
  original images pass the exact comparator calls, duplicate order,
  element width, swap writes, interrupted stack and native short-sort
  composition. The three configured TU1.5 providers compile with zero
  translated quicksort sites in both modes.
  [Original quicksort comparison](../../build/test-results/native-crt-quick-sort-20261213/sanitized.json),
  [Quicksort source census](../../build/test-results/native-crt-quick-sort-20261213/census-delta.json)
- [x] Verify the World-registered signed row comparator and the LevelHandles
  comparator and row lookup in a scoped link through the real prepared MCC
  World. The fixture runs both actual public sorts and their registered
  comparator routes.
  [Signed row comparator](../../build/test-results/native-crt-signed-row-comparator-20261213/sanitized.json),
  [LevelHandles comparator and lookup](../../build/test-results/native-level-handle-comparator-20261213/sanitized.json),
  [Public World quicksort routes](../../build/test-results/native-crt-quick-sort-20261213/world-public-r7-report.json)
- [x] Verify the native fixed-DWORD search and its value comparator in a
  linked World. Five public cases match ten ordered original comparator
  frames.
  [Fixed-DWORD search and comparator proof](../../build/test-results/native-dword-binary-search-20261213/sanitized.json),
  [Public World binary search](../../build/test-results/native-crt-quick-sort-20261213/world-public-binary-search-report.json)
- [x] Qualify the complete LevelHandles `1A6020` caller through its real
  campaign pool with source-layout rows and co-op inputs in the prepared
  Coagulation World. Keep live campaign mission loading open.
  [Public LevelHandles caller](../../build/test-results/native-crt-quick-sort-20261213/world-public-campaign-level-handles-report.json)
- [x] Replace millisecond clocks `33B590` in CombatAction and `337A40`
  in fixed MapPack11 DeathStartup. The MapPack11 body reads ordinal 156
  through image-specific import cell `417CD4`. Both CombatAction inputs
  and the fixed provider match 33 original cases per observer mode,
  including two genuine faults. The configured CMake inputs compile and
  report zero translated sites in these bodies. All five fixed MapPack11
  caller sites pass fifteen original continuations per observer mode.
  [Public clock comparisons](../../build/test-results/native-millisecond-clock-20261212/production-r2.json),
  [Fixed caller continuations](../../build/test-results/native-millisecond-clock-20261212/production-map-callers.json),
  [Fixed provider compiler check](../../build/test-results/native-millisecond-clock-20261212/configured/death_startup_runtime_generated.json)
- [x] Compile the actual LiveSupport partitions for millisecond clock
  `33B590` in raw and selected modes. The raw alias matches the formatter
  cohort. The selected whole-file hashes differ, with matching native
  clock wrappers and registration.
  [Clock owning partitions](../../build/test-results/native-millisecond-clock-20261212/clock-owning-partitions.json),
  [Shared formatter cohort registration](../../build/test-results/native-crt-formatter-parser-20261213/live-support-clock-registrations.json)
  The subsequent immutable aliases with the `%n` stage also compile the
  clock's owning partitions. Their clock wrapper hashes match the public
  comparisons.
  [Clock partitions after the `%n` binding](../../build/test-results/native-millisecond-clock-20261212/immutable-clock-partitions.json)
- [x] Compare the native public millisecond clock `33B590` in both
  LiveSupport inputs. Clang ASan/UBSan match 33 original cases in each
  observer mode. The exact clock bodies account for zero translated
  sites. The configured call-edge audit identifies 19 LiveSupport sites.
  [LiveSupport public clock comparisons](../../build/test-results/native-millisecond-clock-20261212/support-public-final.json),
  [Clock call-edge census](../../build/test-results/native-millisecond-clock-20261212/public-caller-census.json)
- [x] Replay whole LiveSupport execution accounting on immutable aliases
  with the `%n` stage. The raw regeneration agrees across two hash seeds.
  Raw and selected whole-alias instrumentation preserve zero translated
  sites and zero dynamic observation forwards in the clock body. A prior
  live-checkout replay encountered sibling-source drift.
  [Combined immutable accounting record](../../build/test-results/native-millisecond-clock-20261212/immutable-full-accounting.json),
  [Immutable selected accounting record](../../build/test-results/native-millisecond-clock-20261212/immutable-selected-accounting.json)
- [x] Compare the native TU1.5 boot-mode reader `33C29D` in the two
  Sound SDK public paths. GCC and Clang ASan/UBSan each match 31
  original cases in both paths, including the three interrupted sites,
  observer-updated inputs and two genuine memory faults. Preserve the
  mounted import input and required-owner call at `37DABA`. MapPack11's
  corresponding getter `33874D` reads ordinal 356 through cell `417CE4`.
  [Sound SDK reader comparison](../../build/test-results/native-sound-boot-mode-reader-20261212/physical-provider-r2.json)
- [x] Compile the native boot-mode reader in the configured Linux Release
  World provider. The actual selected alias compiles and has zero
  translated accounting sites at `33C29D`. The generator reproduces
  the exact native wrapper from the original executable. The surrounding
  generated source still differs from the checked-in provider.
  [Configured Sound SDK compiler input](../../build/test-results/native-sound-boot-mode-reader-20261212/configured/provider.json),
  [Sound SDK generator replay](../../build/test-results/native-sound-boot-mode-reader-20261212/generator-replay-r2.json)
- [x] Pass the registered sound-manager regression with the native
  boot-mode reader present. The Release CTest passes 1/1 and the owned
  build tree was removed.
  [Sound-manager regression](../../build/test-results/native-sound-boot-mode-reader-20261212/sound-manager/report.json)
- [x] Mount the original narrow and UTF-16 null-string defaults as the
  22-byte read-only range at TU1.5 `41F824`. The cold-world test reproduced
  the missing backing and passed once the authenticated bytes were mounted.
  [Cold format string check](../../build/test-results/native-crt-parser-null-data-20261211/report.json)
- [x] Compare the cold formatter's missing-floating-point helper
  (`3334E7`, `32F977`) through its call to the native fatal-error owner.
  GCC and Clang ASan/UBSan matched 16 original call frames and 32
  instruction prefixes per image in both callback modes. The two
  post-fatal instructions remain outside this check. MapPack11's generated
  and public ownership routes also passed compiler checks.
  [Cold formatter fatal boundary](../../build/test-results/native-crt-formatter-parser-20261211/cold-fatal-asan.json),
  [MapPack11 production binding](../../build/test-results/native-crt-formatter-parser-20261211/mappack-cold-fatal-binding.json)
- [x] Bind the original XAPI `CreateFile` entry at TU1.5 `2DC640` and
  MapPack11 `2D8B90`. Physical i386 comparisons matched all 136 sites over
  480 cases per image. The Linux owners verified all five creation
  dispositions on the authored save-file names with synchronous options,
  plus sharing conflicts, real writes, and close. Existing arena save slots
  and imported cache files retain their existing ownership paths.
  [TU1.5 production binding](../../build/test-results/native-crt-create-file-20261210/production-binding.json),
  [TU1.5 cold import ownership](../../build/test-results/native-crt-create-file-20261210/tu15-cold-create-file-imports.json),
  [MapPack11 production binding](../../build/test-results/native-crt-create-file-20261210/specialized/qualification.json),
  [TU1.5 physical i386 comparison](../../build/test-results/native-crt-create-file-20261210/tu15-sanitized-create-file-physical.json),
  [MapPack11 physical i386 comparison](../../build/test-results/native-crt-create-file-20261210/mappack11-sanitized-create-file-physical.json),
  [TU1.5 linked file checks](../../build/test-results/native-crt-create-file-20261210/tu15-linked-create-file.json),
  [MapPack11 linked file checks](../../build/test-results/native-crt-create-file-20261210/mappack11-linked-create-file.json)
- [ ] Qualify the remaining file namespaces and creation options reached by
  the CRT open callers. Extend checkpoint ownership to retain active
  independent CRT handles where those callers require it.
- [x] Bind the 32-bit CRT seek paths `33188E` and `331900` and their
  MapPack11 counterparts `32DD1E` and `32DD90`, including descriptor lock
  release and unwind. Each image matched 144 physical i386 cases across
  the 94 newly bound instruction sites. The linked file checks exercised
  absolute, relative, and end-of-file positioning, distinguished a valid
  `0xFFFFFFFF` offset from an error through LastError, and verified errno
  for negative seeks and invalid descriptors.
  [TU1.5 configured bindings](../../build/test-results/native-crt-seek32-20261210/production-binding.json),
  [MapPack11 configured bindings](../../build/test-results/native-crt-seek32-20261210/specialized/qualification.json),
  [TU1.5 original i386 comparison](../../build/test-results/native-crt-seek32-20261210/tu15-sanitized-seek32-physical.json),
  [MapPack11 original i386 comparison](../../build/test-results/native-crt-seek32-20261210/mappack11-sanitized-seek32-physical.json),
  [TU1.5 linked file check](../../build/test-results/native-crt-seek32-20261210/tu15-linked-seek32.json),
  [MapPack11 linked file check](../../build/test-results/native-crt-seek32-20261210/mappack11-linked-seek32.json)
- [x] Bind the write workers `330936` and `32CDC6` and their write and
  seek adapters. Both images matched 384 physical i386 cases across all
  385 instruction sites. The cases include CRLF expansion across batches,
  binary and short writes, append seeks, pending writes, and error mapping.
  The linked MapPack11 shutdown appended 12 CRLF-expanded bytes to a real
  file with a four-byte prefix. Its file operations used declared kernel
  boundaries.
  [Authenticated write and seek entries](../../build/test-results/native-crt-descriptor-write-20261210/authenticated-calls.json),
  [TU1.5 physical i386 comparison](../../build/test-results/native-crt-descriptor-write-20261210/tu15-sanitized-physical.json),
  [MapPack11 physical i386 comparison](../../build/test-results/native-crt-descriptor-write-20261210/mappack11-sanitized-physical.json),
  [Linked MapPack11 append and shutdown](../../build/test-results/native-crt-descriptor-write-20261210/mappack11-connected-descriptor-write.json)
- [x] Replace both translated TU1.5 seek bodies at `2DC378` with the
  shared native adapter. The network startup and multiplayer providers each
  passed absolute, relative, and end-of-file positioning through their
  public entry point with declared file-information services.
  [Configured provider bindings](../../build/test-results/native-crt-descriptor-write-20261210/seek-copy-production-binding.json),
  [Linked provider checks](../../build/test-results/native-crt-descriptor-write-20261210/seek-copy-public-routes.json)
- [x] Bind synchronous CRT file services at their authenticated XAPI call
  frames. MapPack11 opened an owned file via the startup provider, appended
  12 CRLF-expanded bytes, flushed, closed, and retired the descriptor. The
  check also verified DOS errors 6 for a repeat close and 223 for a Linux
  file-size-limit failure. The TU1.5 arena check verified seek, write, and
  flush with a real retained save-file handle and verified that the CRT
  adapter respected the handle's arena lifetime.
  [MapPack11 production file owner](../../build/test-results/native-crt-host-files-20261210/mappack11-production-crt-file.json),
  [TU1.5 production arena file owner](../../build/test-results/native-crt-host-files-20261210/tu15-production-crt-file.json)
- [ ] Qualify asynchronous reads and writes and wait `0x800000E9` through
  their actual resource owners. The kernel comparisons use declared replies
  for pending I/O. Also qualify descriptor status values outside the Win32
  facility and independently owned file handles across TU1.5 checkpoint
  capture and restore.
  [Authenticated descriptor allocation and capacity](../../build/test-results/native-crt-descriptor-20261210/descriptor-allocation-evidence.json),
  [Authenticated descriptor dependencies](../../build/test-results/native-crt-buffered-stream-20261210/lower-descriptor-dependencies.json),
  [Existing status mapping route](../../src/platform/source_tu15_status.cpp#L39)
- [x] Bind MapPack11 CRT shutdown through exit `32A878` and the authored
  finalizer table, including `32B322`, `329047`, and `32E860`. The native
  provider also owns the fatal dispatcher and its two reporting functions.
  Each of Release and ASan/UBSan matched 306 cases over 983 original i386
  segments, including the debugger epilogue after a declared platform
  return. A linked component entered through the public startup provider,
  restored the original exception filter, and acquired, released, and
  freed a heap-backed stream using the native services.
  [Authenticated MapPack11 counterparts](../../build/test-results/native-tu15-crt-stdio-20261210/map-pack11-pairing.json),
  [Production binding](../../build/test-results/native-mappack11-crt-stdio-20261210/specialized/qualification.json),
  [Physical i386 comparison](../../build/test-results/native-mappack11-crt-stdio-20261210/sanitized-physical-continuation.json),
  [Connected MapPack11 shutdown](../../build/test-results/native-mappack11-crt-stdio-20261210/connected-shutdown.json)
- [ ] Qualify the platform debugger interrupt at `33BE04`, including the
  `33BE06` breakpoint or continuation into `33BE07`, and its MapPack11
  counterpart at `3382B4`. The MapPack11 comparison exercised the original
  epilogue at `3382B7` with a declared platform return.
  The CRT exit and elevated-IRQL routes reach kernel import `0x8000005F`.
  Qualify the handler and return from exception import
  `0x8000012E`, reached through the `2DBF1E` adapter at `2DBF69`.
  [ActorBehavior CRT source](../../src/campaign/ai/source_campaign_ai_actor_behavior_tu15_generated.cpp#L6981),
  [LiveSupport errno source](../../src/physics/physics_live_support_tu15_generated.cpp#L183338),
  [MapPack11 unwind dependencies](../../build/test-results/native-tu15-crt-unwind-20261210/mappack11-dependencies.json),
  [Authenticated startup and shutdown dependencies](../../build/test-results/native-tu15-crt-finalizers-20261210/startup-dependencies.json),
  [Authenticated remaining calls](../../build/test-results/native-tu15-crt-thread-20261210/external-owners.json)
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
  The December 12 disposable build used an authenticated snapshot of
  21,882 files with the UTF-16 and classifier ports. It was interrupted at
  1,407 of 2,640 build steps. The supervisor removed its build and source
  tree. The launcher still selects the previously qualified engine.
  [Interrupted Release build](../../build/test-results/native-replacement-crt-release-20261212/integration.json)
- [x] Validate the 21,936-file frozen Release snapshot with the complete
  narrow formatter and bounded wide wrapper. All 50 selected multiplayer
  smokes and both bounded campaign startup tests pass. The wider parser
  stages follow this freeze. The owned build tree has been removed.
  [Frozen Release results](../../build/test-results/native-replacement-full-formatter-release-20261212/integration.json)
- [ ] Compare the 21,936-file Release with the launcher-selected engine
  at 4K on all 25 selected maps and both local-player counts. The private
  staged copy includes its same-build EOS worker and shader bank.
  [All-map frame comparison](../../build/test-results/native-replacement-full-formatter-release-20261212/all-map-frame-parity-adjacent-worker.json)
- [x] Build and run the earlier 21,902-file Linux Release snapshot.
  The source manifest verifies after the build. All four Lockout and
  Coagulation smoke cases pass at one and four players, with four frames
  submitted and 11–13 simulation ticks per case. The rebuildable engine
  and owned scratch were removed. The snapshot precedes the later ports.
  [Frozen Release and smoke results](../../build/test-results/native-replacement-crt-release-retry-20261212/integration.json)
- [x] Build the later source snapshot with the 281-site native formatter
  and all three millisecond clock bindings. The immutable snapshot has
  21,922 files. All 50 cases submit four frames on the selected 25 maps
  at one and four players. The integer formatter stage and subsequent
  Sound SDK generator update are later than this freeze.
  The generated LiveSupport source matches the previously verified
  281-site selected alias byte-for-byte. The candidate and its test tree
  were removed. The launcher selections match their pretest hashes.
  [Later Release build and smoke report](../../build/test-results/native-replacement-current-release-20261212/integration.json),
  [Verified selected cache hashes](../../build/test-results/native-replacement-current-release-20261212/cache-pins.json)
- [x] Run a bounded Armory campaign check on the later frozen engine.
  It passes 120 authored ticks with zero script faults and reaches both
  native authored-area callbacks. The campaign opens only the selected
  MCC cache and its exact engine hash matches the multiplayer candidate.
  [Armory campaign startup](../../build/test-results/native-replacement-current-release-20261212/armory.json)
- [x] Render the Introduction campaign startup with the later frozen
  engine. It submits six Vulkan frames and advances 24 authored ticks
  with zero script faults. The case covers startup graphics.
  [Introduction graphics startup](../../build/test-results/native-replacement-current-release-20261212/campaign-graphics.json)
- [x] Compare the selected engine and the later frozen candidate on the
  same scripted 4K inputs on Lockout and Coagulation at one and four
  players. All four frame hashes match in both the candidate and the
  deterministic selected-engine repeat. Capture scratch was removed.
  [Bounded frame comparison](../../build/test-results/native-replacement-current-release-20261212/bounded-frame-parity.json)
- [x] Authenticate the production-bound LiveSupport alias in the optional
  execution-accounting build. The verifier replays the production preparation
  pipeline. The audited graph counted 10,482 source-qualified functions
  across 260 canonical units and 335 alias variants, with zero canonical
  drift. The registered accounting test passed. A later frozen rerun
  authenticated the LiveSupport alias used by the 8,283-body census and
  split it into 32 partitions. The newer divider and fatal-helper bindings
  postdate that rerun.
  [Accounting CMake and test report](../../build/test-results/native-execution-accounting-dec11-replay-r4/report.json),
  [Source coverage](../../build/test-results/native-execution-accounting-dec11-replay-r4/evidence/native-execution-coverage.json),
  [Frozen LiveSupport accounting alias](../../build/test-results/native-crt-provider-build-20261211/accounting-current-alias.json)
- [x] Pass the registered execution-accounting regression after the
  reverse-search, single-byte widening, and fixed MapPack11 x87 bindings.
  Release CTest passed 1/1 and the owned build tree was removed.
  [Accounting regression](../../build/test-results/native-crt-accounting-followup-20261212/report.json)
- [x] Rerun registered execution accounting after the wide formatter
  changes. Release CTest passed 1/1 and its owned build was removed.
  [Wide formatter accounting regression](../../build/test-results/native-crt-wide-execution-accounting-20261212/report.json)
- [ ] Run accounting and parity on cold startup, menus, campaign transitions
  and saves, and shipped multiplayer maps with representative local and online
  configurations. Verify zero translated production execution, including
  conditional fallback routes and supported legacy images.
- [ ] Measure frame parity and frame time from the same qualified runtime
  on every shipped multiplayer map at one and four local players. Record
  campaign parity and timing for supported player counts and repeatable
  mission inputs, including startup, transitions and saves.
- [ ] Verify the qualified runtime through the launcher selection path.
- [ ] Preserve reference evidence and bounded reports, retire obsolete
  production routes, and verify that owned scratch and builds were removed.

Detailed historical component proofs remain in the
[native replacement checklist](../NATIVE_REPLACEMENT_CHECKLIST.md) and the
[conversion work log](REMAINING_TRANSLATED_CHECKLIST_20261119.md).
