# Goal: replace all translated production code with native replications

Set 2026-11-07 at the user's direction: "we shouldnt be using any emulation, it
should ALL be native replications". Companion to
[the 4K60 split-screen goal](NATIVE_4K60_SPLITSCREEN_GOAL.md); this is now the
main lever for it.

On 2026-11-08 the user explicitly requested an active goal and checklist and
completion of **all** remaining production ports. The active goal now covers
campaign, multiplayer, rendering, audio, UI, startup and runtime dependencies.
Track implementation and independent parity separately from runtime closure,
performance and delivery in [the complete migration checklist](NATIVE_REPLACEMENT_CHECKLIST.md).
The goal is paused at the user's request. The completion gates remain open.

The [native Linux runtime checklist](native_replacement/TODO.md) tracks the
current source inventories, native ports, and qualifications. The December 12
incremental Linux Release census records **8,026 translated bodies** after
255 removals. The CRT replacements include bounded byte copy, reverse byte
search, single-byte widening, UTF-16 routines, quotient-only division,
thread-local random, binary64 classification, the free and clock routes,
stack probing, x87 integer conversion, case-insensitive comparison, low
64-bit multiply, signed division, short sort, quicksort, substring search,
MapPack11 lock initialization, cleanup, finalization and exit registration,
five CRT array construction and destruction routines, and World allocation
retry. The platform boot-mode reader, CacheStartup language query and import,
ten virtual allocation wrappers, ten CRC table writers, twelve CRC
update callers and nine World virtual constant queries also use native
providers. The mapped heap-pressure query and statistics child now use
native kernels in all three configured providers. LiveSupport, AIFrame and
CampaignDOFRecipe also use native CRT power, argument and control helpers.
LiveSupport's two-operand math exception reporter and both x87 integer
exponent classifiers now have native bodies. The CRT compiler inputs lose
70 translated sites and the three bodies pass 4,964 linked comparisons.
Both BSP surface-visit copies now use one native mapped-frame kernel.
The two projected BSP tree callers also share a native kernel.
The fixed MapPack11 segment/sphere child also uses the shared native kernel.
LiveSupport, LensDraw and ModelRender use native RGB pack/unpack bodies.
The AIFrame and ShadowFrame hierarchy-root entries `BBD10` also use the
observed native kernel and record zero translated statements.
AIFrame, EffectParticleFrame, PhysicsPoolStartup and VehicleEnvironmentState
use the shared native datum deletion kernel, removing 248 translated sites.
The LiveSupport disconnect, attachment refresh, hierarchy and placement
entries use observed native kernels. The TU1.5 and fixed MapPack11 partition
removal entries and the fixed datum delete child are native and match 896
physical original comparisons.
The `1DD9A0` vehicle shape parent now has a native body and matches
the original at all 162 sites. Live Quarantine Zone validation is underway.
The `B9A70` scenario-placement identity query removes 95 translated
sites, and the `C4D30` light-reconnect parent removes 262. The `180790`
surface plane distance now runs natively in LiveSupport and MapWorldSupport,
removing another 102 sites. Native convex extent calculation replaces
`1D1C00` in World, Contact and VehicleMotion, removing 183 sites.
The two 3D BSP traversal bodies and both TU1.5 segment/sphere bodies use
native kernels, removing 672 translated sites. Six point transform and
location bodies remove another 202 sites across LiveSupport, SandboxSpecial
and VehicleEnvironmentState.
The two `180C10` BSP contact scans remove 862 translated parent sites.
The parent qualification matches all seven original child call sites.
The two BSP query initialization parents, two oriented-plane copies, and
three packed point-to-leaf queries remove another 261 translated sites.
Both `2439E0` polygon clipping children use native code, removing 572
translated sites across LiveSupport and MapWorldSupport.
The native LiveSupport `10F960` scenery lightmap row lookup removes 70 sites.
The two `123150` surface projection entries and the LiveSupport `306DE0`
inline-sphere bounds entry remove 148 more translated sites.
World `303E30` now computes the combined shape margin and calls the native
convex extents kernel in both original image layouts.
World `318A90` uses the native body-property lookup and append, preserving
the original reserve call and the reloads after its return.
Both `11F910` angle entries now use the native kernel and preserve the
original CRT FPATAN C1 flag. Both configured inputs have zero translated sites.
LiveSupport weapon selection, ordinal lookup, sequence advancement and
entity dirty update run through native kernels. Both configured modes
remove 155 translated sites across these four bodies.
The LiveSupport weapon eligibility and object physics disconnect kernels
remove 100 more translated sites in both modes.
Both `D1220` weapon removal providers use the native parent and account
for zero translated sites. They retain the original child routing.
The World collision-agent grid update `2EBFE0` uses one native kernel for
both original images and removes its 165 translated sites.
The weapon equip-label wrapper `1123B0` removes 27 translated sites and
preserves the original query scope around `1D46A0`.
The LiveSupport spatial marker filter `1A8850` removes 101 translated sites
in the configured compiler inputs. Its original-code comparisons cover all
sites, including the read and write interruptions and the observer-supplied
positive retained-distance branch.
The three TU1.5 dominant-axis entries `123210` use the same observed native
kernel, removing 93 translated sites across LiveSupport, AIFrame and
ShadowFrame. The MapPack11 death-object provider uses the same kernel and
reports its original `121F70` addresses, removing 31 more sites.
Both `180830` projected sweep transform bodies share a native kernel,
removing 460 translated sites and preserving their direct and dispatched
dominant-axis calls.
Both packed-normal entries `183AF0` now use the same native quantization
kernel, removing another 146 translated sites.
The LiveSupport `D7FB0` weapon action selector uses a native kernel and
removes another 26 translated sites.
Generic LiveSupport `1D9510` component removal removes 218 parent sites
and preserves its 11 child calls in both configured modes.
[Per-provider translated body ledger](../build/test-results/native-replacement-crt-ledger-20261212.json),
[Frozen engine inventory](../build/test-results/native-replacement-runtime-next-20261212/configured-census.json),
[Heap-pressure qualification](../build/test-results/native-object-heap-pressure-20261212/qualification.json)

The latest frozen engine inventory contains 8,138 translated bodies in
178 providers. The 112 subsequently qualified bodies are included in the
incremental ledger, with their own configured compiler and original-image
receipts.

The frozen engine passes all 50 multiplayer smoke cases at one and four
players and ten of 15 campaign startup windows. All 65 reports have valid
accounting. The matrix measures 219,615,728 translated statements, down
823,812,658 (78.95%) from the previous 65 runs. The TU1.5 BSP surface visit
records 85,703 native activations and zero translated statements. The
launcher selections and selected binary hashes agree before and after.
[Runtime replay](../build/test-results/native-replacement-runtime-next-20261212/replay.json),
[Execution summary and remaining frontier](../build/test-results/native-replacement-runtime-next-20261212/execution-summary.json)

The same frozen engine reproduces the selected engine's 4K frames for
four-player Coagulation and one-player Lockout. Neither engine captures
Needle or Street Sweeper because both reach the authored camouflage shader
admission failure. The four interleaved Coagulation timing runs complete,
with variable frame intervals under concurrent build load.
[Frozen frame and timing comparison](../build/test-results/native-replacement-runtime-next-20261212/render-qualified.json)

Three source-authenticated material profiles now prepare all six
active-camouflage powerup map/material pairs on Needle and Street Sweeper.
The profile relink captures Street Sweeper in 4K at one and four players.
Needle advances past camouflage and exposes the Needler ammo shader. Its
authored material and the admitted Dune plasma-alpha template now have a
source-authenticated profile. The follow-up relink captures Needle at
both player counts. Pixel comparisons for the four cases remain open
because the selected engine stops at material admission.
[Material admission on both maps](../build/test-results/native-camouflage-material-admission-20261212/current-profile.json),
[4K frame replay](../build/test-results/native-camouflage-material-admission-20261212/older-frame/frame-regression.json),
[Needler ammo profile](../build/test-results/native-camouflage-material-admission-20261212/ammo/profile-source.json),
[Needle 4K captures](../build/test-results/native-camouflage-material-admission-20261212/ammo/frame/frame-regression.json)

A later frozen campaign build passed four registered checks. All 15 maps
produced valid accounting and ten reached tick 120 without script faults.
The replay recorded 105,625,410 translated statements across those
windows, 21.7% below the preceding 15-window campaign replay.
The Great Journey reached tick 120 and cleared its earlier animation reader
and decoder-table errors. Five missions reached the cinematic clone guard
at `BAF4C`, and Quarantine Zone also exposed the missing native factory route
to compound bounds at `306170`. The clone guard now reads the original
parent return word at `ESP+0x150`, and the new factory route reuses the
existing compound-bounds kernel. The follow-up linked, but its accounting
test still expected the retired `14CDB0` runtime fallback. The updated test
uses the current production binder and an independent reference fixture.
All 18 focused accounting tests pass. The new frozen build includes that
change and the `306DE0` typed and observed routes, and passes all four
registered checks. A replay with access to local interfaces reaches tick
120 without script faults in ten of 15 missions and reports valid
accounting in all 15. It clears the earlier clone disconnect and compound
bounds stops. Five missions now reach the original clone physics disconnect
at `BB51D → BA870`. Quarantine Zone also requires transformed shape bounds
at `318020 → 2E8870`, now routed to the existing native kernel in source.
[Completed campaign replay](../build/test-results/native-replacement-campaign-current-20261212/qualification.json),
[Campaign follow-up test result](../build/test-results/native-replacement-campaign-followup-20261212/cmake/tests.log),
[Campaign bounds replay](../build/test-results/native-replacement-campaign-bounds-20261212/authorized/replay.json)

The next frozen Release build passes all four registered checks and records
valid accounting across all 15 campaign startup windows. Thirteen reach
tick 120 without script faults, including Quarantine Zone. The Oracle and
The Great Journey pass the clone disconnect and reach the `BB802 → C0F60`
attachment refresh. That build records 93,126,064 translated statements,
down 7.36% from the preceding 15-window replay. The follow-up Release
snapshot routes the original caller frame to the native LiveSupport
attachment refresh. All four registered tests pass, all 15 campaign
startup windows reach tick 120 without script faults, and all 15 supply
valid execution accounting. The Oracle records 3,689 native `C0F60`
entries and The Great Journey records 2,494, with zero translated
statements in that entry. The matrix records 87,813,872 translated
statements overall, down another 5.70%. The launcher selection hashes
match before and after both runs. Full mission and native-only proof remain
open.
[Campaign disconnect and bounds replay](../build/test-results/native-replacement-campaign-disconnect-20261212/qualification.json)
[Campaign attachment refresh replay](../build/test-results/native-replacement-campaign-refresh-20261212/qualification.json)

The next frozen Release replay was paused after 45 of 65 windows. All four
registered tests and every completed window passed with valid execution
accounting. The 15 campaign startups and 30 multiplayer smoke cases recorded
114,338,072 translated statements in total. Twenty multiplayer cases and
qualification of the later kernel changes remain open. The replay's private
build was removed and the launcher selection hashes matched.
[Paused Release replay](../build/test-results/native-replacement-contact-matrix-20261212/qualification.json),
[Registered tests](../build/test-results/native-replacement-contact-matrix-20261212/cmake/tests.log)

A separate coherent Release build of the preceding 21,994-file snapshot
passes both registered tests and all 50 multiplayer smokes across 25 maps
at one and four players. Ten of 15 campaign startup windows reach 120 ticks.
All 65 cases have valid accounting. LiveSupport `1E6570` accounts for
822,099,099 of 1,043,428,386 recorded literal statements. These windows
include startup and teardown. The native-only, campaign and delivery gates
remain open.
[Frozen runtime matrix](../build/test-results/native-replacement-integrated-20261212/qualification.json),
[Source-qualified execution queue](../build/test-results/native-replacement-integrated-20261212/qualified-fallback-summary.json)

The same build matches the selected engine's rendered 4K frames on
four-player Coagulation and one-player Lockout. Both engines reach the
same active-camouflage shader check before frame capture in the Needle
and Street Sweeper cases. A bounded four-player Coagulation timing run
records mean frame intervals of 144.3 ms for the selected engine and
136.5 ms for the frozen build on one Xvfb display.
[4K frame comparison](../build/test-results/native-replacement-integrated-20261212/frozen-rendered-frame-comparison-r2.json),
[Coagulation timing](../build/test-results/native-replacement-integrated-20261212/frozen-render-timing-summary.json)

The component tests compare native results with both original images.
The x87 conversion fault checks confirm that the sticky precision bit is
published only after the original-width integer store succeeds.
All 607 sites in the TU1.5 LiveSupport formatter now run through native
kernels in both configured compiler modes. The focused comparison
matches 27 original returns across the two modes, including registered
float methods. Accounting across both complete LiveSupport aliases
reports zero translated parser sites and dynamic instruction forwarders.
The public LiveSupport parser and bounded-output entries also pass through
the actual ABI wrapper and registered services in a focused link.
Whole public World runtime linkage and MapPack11 float ownership
remain on the checklist.
[Complete TU1.5 formatter source check](../build/test-results/native-crt-formatter-parser-20261213/production-full-parser-frozen.json),
[LiveSupport execution accounting](../build/test-results/native-crt-formatter-parser-20261213/full-parser-accounting-census.json),
[Public LiveSupport ABI checks](../build/test-results/native-crt-formatter-parser-20261213/production-full-parser-public-frozen-r3.json)
The separate bounded wide formatter wrapper, character writer, three
emitters and wide flush in CombatAction are native in both configured
compiler modes. All 603 sites of the wide parser are native in both
configured compiler inputs. The expanded linked caller test covers the
full parser through ProfileBinding and both CombatAction callers. Both
compiler modes match 191 original cases, including 12 with the registered
floating-point methods.
[Bounded wide formatter census](../build/test-results/native-crt-bounded-wide-formatter-20261212/census-delta.json),
[Wide output source census](../build/test-results/native-crt-wide-flush-20261213/census-delta.json),
[Complete wide parser census](../build/test-results/native-crt-wide-parser-conversion-20261213/census-delta.json),
[Fully native wide parser caller checks](../build/test-results/native-crt-wide-profile-binding-20261212/public-and-direct-r6-final.json)
The later frozen Linux Release build passed all 50 local multiplayer
smoke cases across the selected maps, two bounded campaign startup
checks, and four byte-identical scripted 4K frame comparisons with the
launcher-selected engine. The freeze includes 281 native formatter
sites. Full parity, timing, native-only execution and launcher
qualification remain open.
[Frozen Release and smoke results](../build/test-results/native-replacement-current-release-20261212/integration.json),
[4K frame comparison](../build/test-results/native-replacement-current-release-20261212/bounded-frame-parity.json)
The next 21,936-file Release snapshot passes all 50 selected multiplayer
smokes and both campaign startup checks again. It includes the complete
narrow formatter and bounded wide wrapper. Its later wide parser stages
were qualified separately. The scripted 4K matrix records 46
byte-identical cases. Four cases stop before capture in both builds on
Needle and Street Sweeper at one and four players, at the shared
active-camouflage material admission.
[Frozen complete-narrow-formatter Release](../build/test-results/native-replacement-full-formatter-release-20261212/integration.json),
[Scripted 4K matrix](../build/test-results/native-replacement-full-formatter-release-20261212/all-map-frame-parity-adjacent-worker.json)
The bounded timing comparison has eight measured cases. The isolated
four-player Coagulation repeat averages 53.58 ms per candidate frame
and 62.10 ms per reference frame. The 21,961-file Release
snapshot with both complete CRT parsers linked and recorded all 51
workloads across the selected multiplayer maps and Armory. The reports
count 242,402,917 literal statements, so the native-only gate remains
open. The source-qualified queue covers 50 of these workloads.
[Frame timing](../build/test-results/native-replacement-full-formatter-release-20261212/bounded-frame-timing-intervals.json),
[Isolated Coagulation timing](../build/test-results/native-replacement-full-formatter-release-20261212/isolated-coagulation-4p-timing.json),
[Accounting build and runtime](../build/test-results/native-replacement-full-crt-accounting-20261212/accounting-runtime.json),
[Source-qualified queue](../build/test-results/native-replacement-full-crt-accounting-20261212/qualified-fallback-queue.json)

A 120-tick headless pass over the 15 prepared campaign maps identifies
five startup failures on the launcher-selected build. Four reach the
missing `BAF4C → BA7E0` weapon clone service. Quarantine Zone also stops in
vehicle shape construction. The Great Journey stops in animation resource
and backing-memory admission. The ten other startup windows complete.
[Campaign startup matrix](../build/test-results/native-replacement-campaign-stock-20261212/startup-matrix.json)

Latest coherent checkpoint R26 passes 258/258 components, the full engine and
all eight exact-input 4K runtime/accounting workloads. Every frame hash matches
R24, R21 and R14. It records 3,022,959 fewer literal observations than R24,
18,340,238 fewer than R21 and 53,850,272 fewer than R14; 2,733 observed fallback
functions and 65 unresolved owner identities remain. Source manifest:
`e4783108af13ae69247431ed1b7179767d6e6ed80b1e63ee146804dc7d0dcc2a`.
The complete owner and rebuildable runtime are removed, retaining 3,254,815
bytes of JSON metadata and bounded text logs, with no large binary/capture
artifacts. Closure: `native-execution-r26-closure-20261110/report.json`.
Failed R25's 251/255 results and diagnostics remain preserved; its four exact
include-reconstruction fixture corrections pass 4/4 and are included in R26.
Later observer, object-material lookup, callback-free Arena, support-pair and
three lookup-copy changes have separate scoped acceptance and postdate this
freeze. Parent/runtime closure and the remaining owners stay open. The
launcher selection is preserved; all-map/campaign, zero-translated-execution,
Original-frame, timing and delivery gates remain open.

Later three-owner codec translation is closed within its stated physical and
source domains: official 3/3, independent Clang physical/five defects and a full
installed 325,008-comparison Clang source matrix pass, with its owned tree
removed. Two-owner scalar-copy defaults also pass official 3/3, independent
Clang physical/four defects and a full installed eight-context 215,904-comparison
Clang source proof; their owned source/build tree is removed. The lookup source family now distinguishes
raw callback streams from prepared literals, requires exact function-entry
placement and uniform callback formats, and includes the canonical
DirectDamage/Vitality defaults. Its installed routing/generation suite passes
12/12 and independent canonical Clang passes. The combined global-prefix
authentication correction passes registered format 2/2 and generation 4/4.
The full catalog's older Boundary/Scene include-order rejection is closed by
an exact known-sibling correction: registered routes/generation/catalog pass
3/3, including all 38 catalog methods, with the owned tree removed. R27 is frozen at
`f7c4abc3ed8356892f4c05b9d05d3f7a1905b41c5e1c39dfc4d539974ce2ef32`
and failed 282/285 component checks before engine/runtime work: a stale Edge
mutation anchor and two empty Arena optional arguments. All three repairs have
separate focused acceptance; the owned tree is removed and R27 stays immutable.
Failure closure: `native-execution-r27-failure-closure-20261110/report.json`.
These source results postdate
R26 and establish neither a new coherent runtime checkpoint nor native-only
campaign/all-map closure.

The later frozen AI/Edge installed retry now passes all eight registered gates,
including full catalog, selector and isolated helpers, with its owner removed.
The TypeQuery parent10DE40 is inserted after both-compiler parent/source/owner
and exact candidate-route proofs. Its immutable final cohort is7/8 because an
older codec-translation include roundtrip failed; the separate focused include
repair and independent installed Clang are closed. Inherited child bodies are
preserved; complete child/public/runtime domains stay open. VehicleEnvironment's
raw/public/default/generator scope is closed with twelve installed passes plus
independent Clang. The historical regression skipped in that cohort, then ran
from the SHA-verified archive and exposed missing BBE70 renderer callbacks.
Exact controlled cause and callback-capable repair are tracked separately. Arena's twelve actual producer-policy pairs and both real removal/
restoration controls now pass with stable generated-input audits and all owned
trees removed. Its exact production binding is installed and passes all11
registered checks plus independent Clang and four defects. These component
stages do not establish a new coherent engine checkpoint.

Two-owner quaternion interpolation296240 is now closed within its declared
source/FP domain: official3/3, independent Clang766 physical paths/four defects,
and full installed tagged Clang370,272 comparisons across eight contexts and
34 feedback modes. All owned source/build/bank artifacts are removed. Closure:
`native-codec-rotation-interpolation-closure-20261110/report.json`. The later
codec-translation known-interpolation include-order repair is separately
closed by registered whole operand specialization1/1. TypeQuery's failed
immutable final cohort remains7/8; its five numeric/owner/generation gates,
selector and full catalog pass, followed by the focused include repair and
independent installed Clang routing. Projectile child100E70 is installed in
its exact CombatAction source after the ordered original-backed multiply,
physical observer and both-compiler source proof. Its actual linked public
API and independent installed Clang source proof pass. The installed suite
remains 8/9, with a separate R29 full catalog pass on the same owning code. MapWorld
1DB800/11E490 pass both physical compilers and the first complete composed
source comparison; four actual raw/prepared owner contexts are authenticated.
The exact pair is now installed; both source compilers and six registered
component checks pass, as does the actual linked public API under all five
route controls. Whole-runtime qualification remains open.
Flight query E0900 passes all 76 physical sites and both sanitizer compilers,
including original retired stores and five deliberate defects per compiler.
Primary and DeathCycle pass their separate source proofs and are installed
with separate reference routes. The linked diagnostics match guest and
host streams across all three controls for both owners. The prior registered
FP assertion rejected a caller x87 C1 change shared by all routes; the
corrected registered run remains open. The 10BE20 MapWorld leaf passes both original and source sanitizer
compilers, including original retired x87 stores and six source defects
per compiler. Its exact default is installed and all eight registered
Device/MapWorld component checks and four focused regressions pass. All
seven linked controls pass in the exact MapWorld object supplement, after
restoring the caller's host x87 C1 in the native entry. Whole-cohort and
inherited dispatch qualification remain open.
Hull Line and Sample pass all 11 registered Clang checks and independent GCC
source routes, with the owned tree removed. Hull Minimum is installed; six
registered checks and independent GCC pass, and the full catalog timed out.
Basis remains private. Hull Clear is installed and passes all four
registered checks, independent GCC source and focused catalog and operand
checks. The hull initialization catalog passed
in a separate exact-owner supplement with the longer test limit. The installed
VehicleUpdate callback repair passes the complete archived default and its own
reference route and all three affected component tests. All owners were removed.
Coherent R28, frozen at
`5c119eb66adcc8a1b3dc517ae3cc9dde3b25f14f7b4f51868a38308a1366fa00`, was
interrupted after the component targets built. The owner is removed; no
component, engine or replay acceptance followed. R29 froze its new source
at `2d9d14737d28379e17fa174970e1323afc0d4642ef9732f30dabd66636200c06`
and passed 330/332 registered components, including the full catalog. The
two timeouts each passed an independent replay using the same frozen source.
R29's engine and replay gates did not run, and its owned tree is removed.
R30 froze at `dd6179bb56ff6cec2e957d40aee4c7acf21364eb43ad2deda4081160cbd6f252`
with the later native defaults and corrected Flight tests. Its component
gate runs at most two CTests concurrently and schedules the two R29 timeout
cases alone at their unchanged limits. R30 exited 143 during compilation,
before CTest began, and its owned tree was removed. R31 is frozen at
`86e6ac1eb6bbca1c5197680bec35d022ff515ba8584ec838400ae6bfd97402d1`
and finished building the targets for 361 registered component tests. It
adds the AIFrame node-progress default and the final World 303800
registrations. The later 165590, 1655F0/24B430, 107140, Hull Clip 3147D0,
VehicleUpdate D3750 and scoped D3950 World admission are outside R31.
Their component and bounded relink evidence is tracked in the checklist.
All-map/campaign/native-only/Original-frame qualification remains open.

The earlier R19 cohort froze at
`62e3f58b4eff954443e732ea9cfe85597dbdead1e2525b655a1f28c1c96aab64`
and passed 187/189 registered component checks before stopping at two older
fixture integrations. No engine/runtime work followed. The exact callback
oracle repair passes sanitizer/Release; the triangle include roundtrip repair
passes its full registered regression. The failed cohort remains preserved with scratch removed.
Its accepted source additions and private ports are updated in the companion
checklist; R18 was the latest completed runtime checkpoint at that stage.

R20 is frozen at `54e33b77fa0646e8e2bb786bd5f7ae3565b85f068930c93c8b912d46fde11b9c`
with the accepted marker/closest-segments defaults and exact R19 fixture repairs.
Its four-worker component gate finished 195/196. The sole Motion inverse-generation fixture failed on a later marker prefix; the exact composition repair passes its focused registered regression, with original baseline/pins unchanged. Historical R20 remains failed, with no engine/runtime work and its complete scratch owner removed. Later BSP admission and paired-simplex defaults pass their final nine-test and five-test cohorts. R21 is frozen at `fd842427aa6843ecf4c0d7571f7f2d81eee5b37596ae20e94f23538f4c6f108c` and passes all 206 components, the full engine and eight runtime/accounting workloads. All eight frame hashes match R18 and R14, with 22,544,187 fewer literal observations than R18; 2,746 fallback functions and 66 unresolved identities remain. The entire owner is removed, retaining only 7,518,346 bytes of bounded metadata. Later FC510/sphere/boundary/diagnostic-stream defaults are outside that freeze; all-map/campaign, native-only, Original-frame, timing and delivery gates remain open.

Scope includes every compiled, reachable production variant. A TU1.5 parity
cohort does not exclude the retained MapPack11 `State` owners: the application
still accepts an explicit gameplay image and source-world selection, and those
owners remain linked and callable. Track their image and selection conditions
separately; code is reference-only only when an actual boundary establishes
that restriction. See [the legacy reachability audit](native_replacement/LEGACY_IMAGE_REACHABILITY.md).

## Why

MCC's Halo 2 (`halo2.dll` 1.3528.0.0) is the engine compiled natively for x64:
plain native loads of object fields, no per-instruction bookkeeping, a
three-worker render job queue (see
[the MCC architecture audit](MCC_CLASSIC_ARCHITECTURE_BORROW_AUDIT_20261023.md)).
This port still executes large parts of the game as statically translated
TU1.5 machine code (`run_XXXXX(LiveState&)` in the `*_generated.cpp` units):
emulated registers, flags and memory, an instruction-observation store per
instruction and the full store-dispatch path per memory write.

Measured 2026-11-07 (Release perf build, 300-frame scripted runs, Original
graphics, 3840x2160 internal):

| Map, players | Frame time | Frame rate | 2026-11-07 end of session |
|---|---|---|---|
| Coagulation 1p | 18.3 ms | 53 fps | 15.8 ms, 63 fps |
| Coagulation 4p | 28.3 ms | 35 fps | 28.9 ms, 35 fps |
| Zanzibar 1p | 51.9 ms | 20 fps | 31.8 ms, 31 fps |
| Zanzibar 4p | 69.3 ms | 14 fps | 45.9 ms, 22 fps |

Zanzibar at 1p executes **~1.85 million translated instructions per frame**
across 927 routines entered from native code through 210 entry points. That
instruction count does not establish native execution time; measure each
replacement in a separate non-accounted runtime cohort. At that checkpoint,
the translated work dominated frame time (presented-pose relocation ~13 ms,
tick ~9 ms at 1p).


The later installed diagnostic controller scope passes 4/4 registered checks,
independent Clang and catalog24/24, with all 30 owned trees removed. Its
formatter, writer, copy, logger initialization/getter and platform dependencies
remain explicit. The private 95-site effect-reference closure passes both
sanitizer compilers over 563 genuine whole/interrupted paths and five compiled
defects; actual current/fresh source routing is still under qualification.
The shared hull wrapper has separately qualified narrow value reuse and raw
entry-stop/continuation evidence; its full child/default scope remains open.

## Acceptance

- No translated production routine executes in any enabled production image
  variant, including startup, loading, rare/error branches and callbacks.
  The initial measured TU1.5 cohort covers multiplayer frames on the
  target maps (start with Coagulation and Zanzibar; extend to every shipped
  MP map) at 1p and 4p; the instruction census reports zero.
- Frames byte-identical to the translated route on the parity cases
  (`tools/perf_4k60/parity.py`, 4:90, 4:150, 2:150, 1:150, per map).
- Each translated route survives only as a `HALO2_REFERENCE_*` oracle until its
  native replacement has been proven, then is removed.
- Track frame time per map at 1p and 4p after every landing.

## Method (per entry point, cost order)

1. Measure: `HALO2_REFERENCE_INSTRUCTION_CALLBACKS=1 HALO2_INSTRUCTION_CENSUS=<file>`
   on two run lengths, then `tools/perf_4k60/census_roots.py SHORT LONG FRAMES`
   (entry points by per-frame instructions) and `census_map.py` (routines).
2. Understand the executed path (the census lists the exact addresses that run),
   using the existing research notes and native replicas.
3. Write a native replication over native data where the owning subsystem allows
   it; otherwise a native kernel over the published source state (pattern of the
   native 40E80 command walk and `native_tu15_matrix_leaves.hpp`).
4. Oracle: run native and translated on live data and compare every output
   (stores, records, registers/flags where they escape) — no emulation in the
   native path; observers/censuses are parity checks only.
5. Byte-identical frames on all parity cases, native by default, reference
   switch kept until the subsystem is fully native.

Rules: gameplay and frames identical to TU1.5; another session (Codex) edits
these files concurrently, keep changes surgical; test-storage rules in
AGENTS.md.

## Backlog (Zanzibar 1p census, 2026-11-07)

"share" splits a shared routine's instructions evenly across the entry points
that reach it; "exclusive" counts routines reached only from that entry.

| rank | entry | share/frame | exclusive | routines | unit | done |
|---|---|---|---|---|---|---|
| 1 | DF880 | 191,478 (10.4%) | 22,103 | 262 | physics_live_support | [ ] |
| 2 | B9180 | 173,081 (9.4%) | 22,022 | 170 | physics_live_support | [ ] |
| 3 | B9090 | 158,418 (8.6%) | 10,507 | 162 | physics_live_support | [ ] |
| 4 | B96B0 | 132,224 (7.2%) | 482 | 101 | physics_live_support | [ ] |
| 5 | 2EC9B0 | 122,014 (6.6%) | 122,014 | 3 | physics_live_support | [ ] |
| 6 | C9010 | 101,514 (5.5%) | 2,333 | 141 | physics_live_support | [ ] |
| 7 | 180520 | 93,537 (5.1%) | 3,578 | 107 | source_combat_action | [ ] |
| 8 | C2CB0 | 90,457 (4.9%) | 24,377 | 40 | physics_live_support | [ ] |
| 9 | 1179C0 | 55,690 (3.0%) | 2,165 | 39 | source_scene_device_constructor | [ ] |
| 10 | 23670 | 55,540 (3.0%) | 46,365 | 10 | source_model_render | [ ] |
| 11 | 2EBC70 | 55,271 (3.0%) | 55,271 | 1 | source_collision_query | [ ] |
| 12 | 2EB0C0 | 46,544 (2.5%) | 46,544 | 2 | physics_live_support | [ ] |
| 13 | 3DAF0 | 42,337 (2.3%) | 12,878 | 60 | source_model_render | [ ] |
| 14 | 153BA0 | 31,088 (1.7%) | 423 | 10 | source_combat_action | [ ] |
| 15 | CD4A0 | 29,713 (1.6%) | 343 | 55 | source_sandbox_special | [ ] |
| 16 | BCEE0 | 25,639 (1.4%) | 25,639 | 1 | source_vehicle_director | [ ] |
| 17 | DFEE0 | 24,731 (1.3%) | 290 | 41 | physics_live_support | [ ] |
| 18 | B8F40 | 23,119 (1.3%) | 11,529 | 19 | physics_live_support | [ ] |
| 19 | 1ADF60 | 21,959 (1.2%) | 21,540 | 12 | source_combat_action | [ ] |
| 20 | 179CD0 | 19,750 (1.1%) | 5,141 | 35 | source_combat_action | [ ] |
| 21 | 1157D0 | 18,352 (1.0%) | 5,622 | 30 | physics_live_support | [ ] |
| 22 | 114750 | 17,422 (0.9%) | 4,714 | 46 | source_ai_frame | [ ] |
| 23 | 10B840 | 17,068 (0.9%) | 1,287 | 24 | source_scene_device_constructor | [ ] |
| 24 | BEC50 | 16,331 (0.9%) | 15,869 | 10 | physics_live_support | [ ] |
| 25 | F34B0 | 15,860 (0.9%) | 5,206 | 22 | physics_live_support | [ ] |
| 26 | 15EBA0 | 11,203 (0.6%) | 11,203 | 26 | source_multiplayer_engines | [ ] |
| 27 | 18F1A0 | 11,118 (0.6%) | 1 | 12 | physics_live_support | [ ] |
| 28 | F2C40 | 10,403 (0.6%) | 534 | 29 | physics_live_support | [ ] |
| 29 | 322410 | 10,332 (0.6%) | 10,332 | 13 | physics_contact_runtime | [ ] |
| 30 | 22830 | 9,880 (0.5%) | 704 | 4 | source_model_render | [ ] |

Still to measure: Zanzibar 4p and Coagulation 1p/4p censuses (the ordering may
shift with players), and names/roles for each entry point.

## Already native (for reference)

Main frustum cull and main command walk (40E80), seat candidates, the
presentation posing lane, GPU skinning, leaf kernels 145560/144CF0, plus the
native replicas listed in the 4K60 goal document.

## Status

- 2026-11-09, r18: immutable source inventory
  `4a2bd5b5f5301402619cd0b1e00d788b27ce43f16d4feb01dae261e94d681394`
  passes 158/158 component checks, the full engine and all eight exact-input
  90-tick Coagulation/Zanzibar static/moving 1p/4p accounting runs. Runtime
  SHA-256 is `d6414a4a9752ad17452cc36d3e10b67f7f5e7feb2ec55980c79bd11e0a252460`
  (329,988,984 bytes). All eight frame hashes match r14, while literal
  observations fall by 12,965,847 to 739,656,383. Registration, activation,
  source/alias and decoded metadata hashes verify; 2,758 literal-fallback
  functions, 66 unresolved identities and the same three unwind owners remain.
  The entire owner is removed, retaining 6,273,483 bytes of bounded metadata
  and no runtime binary or frames. Comparison and queue are under
  `build/test-results/native-execution-r14-r18-comparison-20261109/` and
  `build/test-results/native-execution-hot-queue-r18-20261109/`. Later fog,
  face-refinement, affine-inverse and callback defaults are outside this freeze.
  Campaign/all-map, native-only, Original-frame, performance and launcher
  delivery gates remain open; the overall goal stays active.
- 2026-11-09, r16: frozen inventory
  `c2c0ca315ec71ee77eb78bf42259ad1b264836ef8abfb6a8e4c296a0ccc7e6ad`
  runs 135 required components, with 131 passing. Two MOPP checks reject
  repeated specialization of already prepared polygon owners; two camera
  generation checks cannot recover an absolute original manifest bank through
  the frozen analysis symlink. The strict source pins stay enforced. Engine
  and runtime stages do not run. The whole owner is removed, with no generated
  large artifacts retained. Exact integration repairs and focused regressions
  precede the next freeze; this checkpoint is not runtime acceptance.
- 2026-11-09, r15: the frozen component selector exceeds CTest's capture-group
  capacity before any test runs. Its whole owner is removed. The repaired
  selector expands the same finite language into one flat alternation; real
  CTest exact-name and negative-name checks pass. No production numeric code
  changes are involved, and this failed checkpoint is not accepted.
- 2026-11-09, r14: frozen source inventory
  `6a071b5fa7d083d905d93ec13dc636ea96bd3a147ba1e46097e0358c08372577`
  passes 106/106 component checks, the full engine and all eight exact-input
  Coagulation/Zanzibar static/moving 1p/4p accounting runs. Runtime SHA-256:
  `e62314ec0a96cf65f1410b092d8e54c026e8723746aaab5ce8ebfde188a2bf17`.
  Relative to r12, raw observations fall by 25,122,274; all eight frame hashes
  match and raw activation/registration balances pass. The queue retains
  2,769 literal candidates and 66 unresolved image/forwarder identities.
  The whole disposable source/build/capture owner is removed; no large
  artifacts are retained. Reports and exact comparison:
  `build/test-results/native-execution-hot-queue-r14-20261109/`.
  Later post-child/slab/leaf/promotion/simplex candidates are outside this
  freeze. Full native-only, timing, campaign/all-map, Original-frame and
  launcher qualification remain open; no runtime was selected or promoted.
- 2026-11-09, r13: frozen source inventory
  `9b28462132f4917a9b924189979d947dac35d317957f49e540d4c61648a6c657`
  passes 98/99 component checks. `native_bsp_leaves` stops at an isolated
  sibling-module import in the new object-node binding helper; engine build
  and runtime accounting were not started. Exact authentication pins remain
  enforced. The entire disposable source/build owner is removed, with no
  large artifacts retained. Bounded diagnostics remain in
  `build/test-results/native-execution-engine-r13-20261109/`; the import path
  repair passes the exact BSP route test and eleven binding/import regressions
  (`build/test-results/native-object-node-import-repair-20261109/`). The
  subsequent coherent checkpoint remains pending.
- 2026-11-09, r12: frozen source inventory
  `88d98f295469442c7acfe7a00c57534f64b634582bd0514ee6e550ca8ed06f5b`
  passes all 88 components, full engine and eight exact-input runtime accounting
  checks. Runtime SHA-256:
  `8d9589a9bd1634df2af6656f2d6208cf7da186648c4d25c812badf711a1cebf0`.
  Relative to r11, raw observations fall by 7,907,322, with all eight frame hashes
  equal and all activation/registration balances checked. The queue retains
  2,774 literal candidates and 66 unresolved image/forwarder identities. Entire
  disposable owner is removed. Later raw scale/key, retained-observer and
  object/resource work is outside this freeze. Native-only, timing, all-map/
  campaign, Original-frame and launcher qualification remain open. Reports:
  `build/test-results/native-execution-hot-queue-r12-20261109/`.
- 2026-11-09, r11: frozen source inventory
  `7764806e2f312599e919720b0569cb6b74800754d644539397da75ca86c5c785`
  passes all 83 component checks, full engine build and eight static/moving
  Coagulation/Zanzibar 1p/4p accounting runs. The exact runtime SHA-256 is
  `42ba1544d04122790dede12eea63ef119ad0d87327c808fe87464a21235326aa`.
  The source-qualified queue retains 2,775 literal candidates; raw observations
  fall by 6,140,014 versus r9, with all eight exact-input frame hashes equal.
  Full activation/accounting balances and owner cleanup pass. This establishes
  a native-build regression checkpoint, not Original framebuffer or native-only
  closure. See `build/test-results/native-execution-hot-queue-r11-20261109/`.
- 2026-11-09, r10: the next freeze passes 76/83 component checks, then
  stops before the engine build. Seven deliberate dispatcher-mutation tests
  require exact expectations for the stronger PageAllocate rejection; their
  production authentication pins are preserved. The disposable owner is
  removed and only bounded diagnostics remain. The affected registered checks
  are being rerun before the next coherent freeze.
- 2026-11-09, r9: the frozen source checkpoint
  `6a67b5ee5489d8928c1169d113b5eb1385884990608c873cb649e8d50d41afb4`
  passes 79 required component checks, the full engine build and eight bounded
  90-tick Coagulation/Zanzibar static/moving 1p/4p accounting runs. Evidence is
  `build/test-results/native-execution-engine-r9-20261109/`; its entire owned
  source/build/capture tree is removed. Later source includes qualified
  MapPack MOPP AABB admission and newly bound page-allocation, BSP-setup and
  animation-wait parents; those later ports need their coherent runtime gate.
  The goal remains active: substantial translated production execution,
  campaign/all-map coverage, full original-frame parity, performance and
  coherent runtime delivery remain unfinished. No runtime was promoted.
- 2026-11-09: the active migration now has original-hardware component proofs
  for shared heap/raw allocation and async comparison/insertion, plus expanded
  model/cache parents. The completed r4 frozen accounting cohort records eight
  selected 90-tick static/moving 1p/4p runs and substantial remaining literal
  execution. Later source ports include native Effect transform composition,
  node-resource lifecycle, datum allocation/deletion, BSP helpers and real
  platform clock sampling, stack probing and the halfword bit query; their
  separate component proofs are in the checklist. The r7 frozen checkpoint
  passed 65 required component tests, the full engine build and eight bounded
  accounting runs; later source ports remain outside that checkpoint.
  Use the [source-qualified queue](../build/test-results/native-execution-hot-queue-r4-20261109/hot-queue.md)
  for measured route observations and the [full checklist](NATIVE_REPLACEMENT_CHECKLIST.md)
  for component proofs and remaining gates. A separate source audit found
  compiled generated owners outside the earlier filename-based inventory and
  instruction-shaped native-named effects; coverage remains a lower bound.
  Whole-game native closure, later-port runtime integration and launcher
  qualification remain open. No runtime has been promoted by this work.
- 2026-11-07: goal set; census tools in `tools/perf_4k60/`; backlog above.
  First target: the object/physics update trees (DF880, B9180, B9090, B96B0).
  Their trees overlap heavily: a **100-routine common core** (shared with the
  presented-pose relocation B95D0/B9460) executes ~837k instructions per frame
  on Zanzibar 1p, ~45% of all translated work; the five trees together reach
  280 routines / ~1.04M instructions. Hottest core routines: 14CEA0 118k,
  14D0E0 103k, 145560 71k (native since 2026-11-07), 14CDB0 57k, BF0C0 42k,
  1D30F0 40k, 144CF0 38k (native), 16E6A0 34k, BFF20 23k, 1D2F10 20k. Census
  exports (per routine, per executed address, per tree) are in
  `build-perf-4k60/native-replacement/`; the mapping/plan/review workflow
  result is `core_map_plan_review.json` there.
- 2026-11-07, mapping results (corrections to the backlog above):
  - The "trees" and "share" columns are **static** callee closures. Dynamic
    call counts show the common core has one owner: the presented-pose
    relocation B95D0 (164 calls/frame on Zanzibar 1p, all from
    `PhysicsLiveWorldTu15::set_object_position`, driven by the presented-pose
    scope). With the Havok world churn it causes (static bodies removed and
    re-added: 2EC9B0/2EC4B0/2E9CF0/2EAFB0), that is ~0.89M instructions per
    frame (~48%). B9180/B9090 dynamically cost ~23k/~27k, not 173k/158k.
  - B96B0 never executes (its census count is B9770, generated as
    `run_b8630(VehicleState&)`). `census_map.py`/`census_roots.py` only match
    `WorldState|LiveState|State` units, so `ObservedWorldState` (Havok world,
    reports TU1.5 PCs through `world_observation_pc`) is charged to the wrong
    routines (backlog "2EBC70" is really addObject 2EC4B0) and dispatch()
    edges are missing. Fix the tools before signing off any entry.
  - Rank by profiled time, not instruction count: the leaves were cheap per
    instruction (store traffic dominates). Zanzibar 1p main thread
    (46.8 ms/frame): presented scope 25% (Havok remove/re-add under 1CD620 13%,
    BA630 cluster relink 4.7%, BF050 node rebuild 4.4%), object tick 9%,
    machine posing 7%, host collision BVH rebuild 6%. Zanzibar 4p (60 ms):
    scope 19%, object tick 17% (BE4A0 3.6%, first-person observer 3%, BE850
    2.6%, 168CA1 2.2%), machine posing 7%.
- 2026-11-07, landed: host collision BVHs build on first query
  (`HALO2_REFERENCE_EAGER_COLLISION_BUILDS=1` restores eager builds). Moving
  Zanzibar devices recomposed and rebuilt the whole BSP+scenery+device tree
  every tick. Zanzibar 4p 15.5 -> 17.0 fps (CPU 63.2 -> 58.2 ms/frame), frames
  identical, collision tests pass in both modes.
- 2026-11-07, presented-pose relocation consumption (diagnostics
  `HALO2_RELOCATION_CHANGE_CENSUS`, `HALO2_EXPERIMENT_RELOCATION_RESTORE`,
  `HALO2_EXPERIMENT_RELOCATION_POISON`, `HALO2_RELOCATION_MOVED_DIAGNOSTICS`):
  per frame the relocation changes ~10k bytes of the physics-pool heap (Havok)
  and ~6k bytes of physical allocation pages (object/cluster tables); its
  stores into the persistent resource owners rewrite identical bytes.
  Restoring every changed byte except the root/sphere words, restoring only
  Havok, only physical pages, and skipping the relocation for every root were
  all frame-identical on Zanzibar (endpoint cases and `--motion
  --render-fraction 0.5`). Presented roots differ from the simulation
  placement only by rounding (<1e-4) for static crates/scenery/items; movers
  (bipeds, vehicles, machines, settling items) differ more.
  Landed (default): childless, attachment-free roots within 1e-4 of their
  simulation placement are presented in place (root position written
  directly); all other roots keep B95D0. 127 of ~165 roots per frame on
  Zanzibar. `HALO2_REFERENCE_PRESENTED_RELOCATION=1` relocates every root.
  Frame-identical against that switch on 12 cases (Zanzibar and Coagulation;
  4:150, 2:240, 1:100 with `--motion --render-fraction 0.5`, plus the three
  default endpoint cases). A/B (interleaved, CPU monitor): Zanzibar 4p
  17.1 -> 20.0 fps (57.9 -> 49.4 ms/frame), Zanzibar 1p 23.7 -> 28.9 fps
  (41.1 -> 33.6 ms/frame). With the lazy collision trees, Zanzibar 4p went
  15.5 -> 20.0 fps this session.
- 2026-11-07, landed: machine LOD skin sharing. Every Zanzibar machine (big
  wheel, house gate, flywheels, blades, gate control) holds one identical
  bank in all six LOD slots, and each pose skinned all six (per tick and per
  frame). Skin-identical slots (same vertices, bindings, bind poses, compound
  nodes) now reuse the first slot's skin; each slot keeps its own copy and
  materials. `HALO2_REFERENCE_MACHINE_LOD_SKINS=1` skins every slot,
  `HALO2_VERIFY_MACHINE_LOD_SKINS=1` skins the aliases too and rejects any
  difference (0 over 370 frames at 4p). Frame-identical on the six Zanzibar
  cases; Zanzibar 4p 20.1 -> 21.4 fps (49.4 -> 46.4 ms/frame). Session total
  for Zanzibar 4p: 15.5 -> 21.4 fps.
- 2026-11-07, landed: retained native scenery views (`SourceSceneryScene::
  retain_source_view`) skinned the whole LOD model once per drawn section and
  view with the same WORLD nodes. One `ModelWorldPoseCache` per scenery LOD
  now serves them (node bytes plus the fresh skin's FP/errno effects key the
  reuse, as for machines); `HALO2_REFERENCE_SCENERY_VIEW_SKINS=1` skins per
  draw. Frame-identical on 12 cases (Zanzibar and Coagulation, motion and
  endpoint); Zanzibar 4p 21.2 -> 21.9 fps (46.6 -> 45.4 ms/frame).
  `shader_vertices` also reuses the previous vertex's part binding and
  admission result within a run (two map searches per vertex before).
- Found while testing (pre-existing, both routes): Zanzibar 1p with the
  `--motion` script at fraction 0.5 aborts at tick ~107 with "Selected BSP
  light material was not admitted during preload"
  (src/rendering/world/source_bsp_effect_lights.cpp:933), likely a grenade
  explosion light on a BSP material whose light/material slot was not
  prepared.

## Coordination note for the Codex session (2026-11-09, from the Claude perf session)

Codex owns the routine-by-routine native replacement
([checklist](NATIVE_REPLACEMENT_CHECKLIST.md)). To avoid overlap, the Claude
session is staying on host-side performance work that does not replace
translated bodies, and will not edit generated units, generators,
`physics_live_world_tu15.cpp` routing or the files under
`docs/native_replacement/` that Codex wrote.

Claude-owned, in the working tree now:

- `src/rendering/shadows/source_presented_model_pose_tu15.cpp`: a presented
  root whose shown position/forward/up/scale are bit-identical to its
  simulation placement is installed in place (no B95D0), with or without
  children/attachments. `HALO2_REFERENCE_PRESENTED_RELOCATION=1` relocates
  everything. Frame-identical on the six Zanzibar cases; Coagulation pending.
  Also diagnostic `HALO2_RELOCATION_PATH_CENSUS=1` (per-class relocation time).
- `tools/perf_4k60/profile_run.sh`: `H2_KEEP_LINES=REGEX`;
  `census_map.py`/`census_roots.py` match every `*State` unit.
- Next Claude target: `SourceMachineScene::Impl::pose` /
  `SourceObjectGeometry::pose_world_lod_view` vertex copies (host code only).

Measurements Codex can use when ordering its queue (Zanzibar 4p, main thread,
2026-11-08): translated code is 40% of samples. Per presented relocation call
class (`HALO2_RELOCATION_PATH_CENSUS`): three welded type-11 crates took 43%
of relocation time through the 1DC270 0x400 full-rebuild path (now presented
in place); remaining 3.6 ms/frame is bipeds 26%, vehicles 46% (two parked
vehicles take the fixed-body remove/re-insert), machines 13%, loose weapons
13%. Poisoning every Havok-heap byte the relocation changed left frames
identical (render does not read it); poisoning physical allocation pages
fails at once ("source collidable list refers to absent object generation").
Specs from the Claude mapping run: `native_replacement/B95D0_B9460_relocation_driver.md`,
`BA630_cluster_reconnect.md`, `BF050_node_rebuild.md`,
`1CD620_havok_set_position.md`, `RELOCATION_NATIVE_PLAN.md`. Tick time by
entry: B8F40 4.6% (DF880 1.9, 1179C0 1.3, C9010 0.8), B9090 2.8%, 168CA1 2.5%,
23670 PRT 1.6%, 3DAF0 1.4%, 15EBA0 1.1%, 1ADF60 0.9%.

If Codex takes over any file listed above, note it here.

The 2026-11-10 effect-reference95-site component is now installed and closed:
ten exact source defaults, three owning generators, five catalog rows, both
compiler original/ABI/provider/mutation proofs, twelve whole syntax contexts,
catalog27/27 and registered3/3. All29recorded owners are removed. The exact
required-owner policy repair is separately accepted for World/Marker/Boundary/
Paired; incidental host-FP child transport is being qualified privately before
the next coherent engine checkpoint. The broad goal remains active.
