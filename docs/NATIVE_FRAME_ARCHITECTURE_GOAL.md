# Native CPU execution and frame preparation

**Active · Updated 2026-12-20 at 20:44 UTC**

Use native x64 calls and direct access to validated data for simulation and
frame preparation. Let rendering read completed simulation states, reject
invisible objects before building their poses and schedule independent work
concurrently. Preserve original Xbox TU1.5 behavior, including the 30 Hz
gameplay clock, arithmetic, visibility and draw order.

MCC Halo 2 Classic provides the architectural reference. The evidence comes
from the [retail DLL analysis](MCC_CLASSIC_PERFORMANCE_REFERENCE_20261022.md#native-cpu-execution-is-a-concrete-comparison)
and the [traced Classic multiplayer path](MCC_HALO2_ZANZIBAR_FRAME_PATH_20261215.md#clock-history-and-object-selection).
The five items below define the entire goal. The separate
[full native conversion](NATIVE_REPLACEMENT_GOAL.md) stays paused. New
features, visual changes, unrelated subsystem ports, FPS targets and
launcher deployment are outside this goal.

### Current verification

**Launcher delivery requested December 20.** [Halo2-Launcher reports](../build/test-results/native-frame-20261216/delivery67/launcher-info.log)
build 67 for both menus and gameplay. [The installed copy](../build/test-results/native-frame-20261216/delivery67/installed.json)
uses the permanent shader directory. The old engine remains available.
[All four startup checks](../build/test-results/native-frame-20261216/delivery67/frontend/report.json) passed.
The [packaged gameplay checks](../build/test-results/native-frame-20261216/delivery67/draft.json) finished after
publication and passed four frames each on Coagulation with two players
and Zanzibar with one. [The original build 67 executable](../build/test-results/native-frame-20261216/baseline-results67.json)
matched the starting port across 44 scenarios, 4,168 state checks,
802 audio mixes and 8,457 displays. The timing below is from that
executable before packaging. Build 68 and later edits are outside this
launcher selection.

| Area | Verified in the port | Remaining check |
| --- | --- | --- |
| CPU execution | [Build 67](../build/test-results/native-frame-20261216/singleAudit67.json) matched all 44 accounting pairs with no translated statements or unwinds among 21,028,687 measured entries. [Dispatcher visits](../build/test-results/native-frame-20261216/serialDelta67.json) fell to 1,009,075, down 27,977 since 66 and 566,962 since 57. All 363 measured [general register routes](../build/test-results/native-frame-20261216/hostGP67.json) have a checked host reader. | Repeat the register and stack checks on the final builds. |
| Memory access | [Build 67](../build/test-results/native-frame-20261216/controlCoverage67.json) initialized 102,575,104 of 4,692,328,448 stack bytes across 44 processes. All 62,731 pair returns matched the checked path. [The caller comparison](../build/test-results/native-frame-20261216/callerProof67.json) matched 12 counters on both pairs and recorded zero uses with those callers disabled. | Repeat lifetime, guard, field and page tests on the combined builds. |
| Simulation and rendering | [Build 66 across 44 scenarios](../build/test-results/native-frame-20261216/baseline-results66.json) matched 4,168 gameplay checks, 802 audio mixes and 8,457 displays with the starting port. [All 20 full-pose controls](../build/test-results/native-frame-20261216/frameProof66poses.json) also matched. The frame owns 61,696,262 render field writes, with zero journal frames or undo writes. | Repeat cadence and feedback on the combined build. |
| Object visibility | [All 20 view scenarios on build 66](../build/test-results/native-frame-20261216/frameProof66views.json) matched 6,212 camera packets with 604,844 rejections and no pose requests or builds inside the tests. Separate consumers later built 1,858 poses after a rejection. [All were accounted for](../build/test-results/native-frame-20261216/verify66.json). | Repeat every view with the remaining changes. |
| Multithreading | [Build 66 matched both forced completion orders](../build/test-results/native-frame-20261216/frameProof66.json) across 4,061 displays apiece. The pool tests covered 152 launches under ThreadSanitizer. | Repeat with the last callers and measure open and fixed cadences. |

[Build 34](../build/test-results/native-frame-20261216/frame34.json) and its [accounting build](../build/test-results/native-frame-20261216/account34.json) used identical inputs.
[139 tests passed](../build/test-results/native-frame-20261216/frame34/tests.log). The historical vehicle constraint cleanup
and phantom world tests skipped because their hardware captures
are absent. The [source audit](../build/test-results/native-frame-20261216/audit34.json) matched all 23,430 inputs and
5,136 test files to this checkout and confirmed the selected launcher
engine, its inventory and its qualification still have their recorded
hashes. The added tests and more precise reports left both binaries
byte-identical to build 33.

[All 20 standard routes](../build/test-results/native-frame-20261216/reach34.json) matched 1,958 state comparisons
and the sampled outputs. Across 140 measured phases and 19,454,589 calls,
accounting recorded no translated statements. It found none in the rest
of the measured loop either. The [owner audit](../build/test-results/native-frame-20261216/standard-boundaries34.json)
matched 440 entries to the compiled manifests. These checks cover the
instrumented owners. Some entry points forward work or lack an image
classification, so call totals alone cannot prove a fully native stack.

The [comparison with the starting port](../build/test-results/native-frame-20261216/baseline34.json) and the [forced full-pose reference](../build/test-results/native-frame-20261216/verified34.json)
each passed 20 routes and 1,958 gameplay checks on build 34. The pose
comparison covered 445,315 placement nodes. None of the 2,261,018 body
writes required a journal entry or a write to published simulation state.

[Build 35](../build/test-results/native-frame-20261216/frame35.json) passed [139 tests](../build/test-results/native-frame-20261216/frame35/tests.log) with the same two historical
captures unavailable.

[Build 35 accounting](../build/test-results/native-frame-20261216/account35/build.log) stopped when its independent regeneration
could not reproduce a death-cycle binding installed only by the command
line. The object lookup provider also bypassed the particle binding.
Build 36 moves both into the shared preparation function. The verifier
reproduced the affected source during preparation without any exception
to its checks. [Accounting build 36](../build/test-results/native-frame-20261216/account36.json) compiled successfully.

[Build 36](../build/test-results/native-frame-20261216/frame36.json) also passed [139 tests](../build/test-results/native-frame-20261216/frame36/tests.log) with the same two skips.
The [intermediate accounting run with call counts](../build/test-results/native-frame-20261216/account36e.json) compared
[the 14 affected maps](../build/test-results/native-frame-20261216/mapreach36e.json) with build 35. All gameplay and
sampled output comparisons agreed. The translation check failed on
nine maps. The total fell from 4,569,832 to 316,622 statements on those
14 maps. Waterworks accounted for 292,582. On Backwash the count went
from 3,410,241 to 8,079, a decrease of 99.76%. Needle cleared. Headlong
reached 112 statements in a different branch of the same collision
routine. These counts exclude the native clock observations.

[Build 37](../build/test-results/native-frame-20261216/frame37.json) passed [139 tests](../build/test-results/native-frame-20261216/frame37/tests.log) with the same two skips.
Its [accounting build](../build/test-results/native-frame-20261216/account37.json) matched 23,471 source inputs and
5,152 test inputs. The [workspace audit](../build/test-results/native-frame-20261216/audit37.json) flags later edits
since that snapshot. The selected launcher, runtime inventory and
qualification were unchanged. On the [380-tick Backwash comparison](../build/test-results/native-frame-20261216/mapreach37.json)
all 379 states, command banks and the sampled image matched. The active
loop recorded 1,911,314 instrumented entries and no translated statements
across all seven phases or between them. There were 806 native clock
observations.

All [20 standard routes](../build/test-results/native-frame-20261216/reach37.json) passed in build 37. All 24
additional maps matched the gameplay and output checks. The [joined interval](../build/test-results/native-frame-20261216/caller-summary37.json)
covered 4,168 state comparisons, 308 phases and 31,606,378 instrumented
entries. Headlong alone still executed translated statements, 104 during
update and eight in late preparation. All 6,111,452 visits to the shared
entry point matched their incoming edge counts. An edge identifies the
nearest instrumented caller and can include uninstrumented native code.
The new site and target counters will distinguish the calls within these
edges. The [frozen build audit](../build/test-results/native-frame-20261216/boundaries37.json) matched all 449
boundary owners to the compiled manifests. It counts calls to routines
that retain original bodies separately from execution of those bodies.
Both suites recorded zero body writes to published simulation
state or the undo journal across 3,991,379 recorded writes.

[Build 38](../build/test-results/native-frame-20261216/frame38.json) and its [accounting build](../build/test-results/native-frame-20261216/account38.json)
share the same source files. Release [passed 146 tests](../build/test-results/native-frame-20261216/frame38/tests.log). The same
two historical checks skipped. The [post-build comparison](../build/test-results/native-frame-20261216/audit38.json) confirmed
the same inputs in the instrumented executable and detected 35 files
already changed for the next build.
Their [source audit](../build/test-results/native-frame-20261216/freeze38.json) matched all 23,481
inputs and 5,156 test files to the checkout at freeze time. The selected
runtime, inventory and qualification hashes were unchanged.

[All 24 additional maps](../build/test-results/native-frame-20261216/mapreach38.json) passed in build 38, including Headlong,
Needle, Backwash and Waterworks. The [call-site audit](../build/test-results/native-frame-20261216/map-calls38.json)
reconciled 11,584,760 entries, including 2,035,058 shared dispatches
in 168 phases. Across the complete active interval, 14,508 clock
observations accounted for all literal statements. Translated statements
fell from 4,569,832 in build 34 to zero. All 2,210 gameplay checks
and sampled outputs matched. The 1,730,361 body writes stayed private.

The [20 standard routes](../build/test-results/native-frame-20261216/reach38.json) also passed. The [44-route audit](../build/test-results/native-frame-20261216/caller-summary38.json)
reconciled 30,397,356 instrumented entries in 308 phases and the
intervening work. All 28,452 literal observations were native clock
samples. It found no translated statements. All 4,168 gameplay state
comparisons passed. The [source review](../build/test-results/native-frame-20261216/boundaries38.json) matched 449 boundary
owners to the compiled inputs. The shared entry handled 5,485,228
visits across 1,300 distinct site, target and call or tail combinations,
down 626,224 visits from build 37. Some calls still rebuild caller
arguments or have unclassified ownership. This audit covers only the
measured routes and instrumented owners.
The [combined comparison](../build/test-results/native-frame-20261216/evidence38.json) matched across 44 routes,
including the [full-pose verification](../build/test-results/native-frame-20261216/verified38.json) on the 20 standard routes.

[Build 39](../build/test-results/native-frame-20261216/frame39.json) passed [146 tests](../build/test-results/native-frame-20261216/frame39/tests.log).
The two historical checks skipped again. [Its accounting build](../build/test-results/native-frame-20261216/account39.json) also linked.
The [frozen input hashes](../build/test-results/native-frame-20261216/freeze39.json) matched 23,495 files and 5,160 tests
and test helpers. Launcher selection, inventory and qualification
hashes were unchanged.
The [post-build audit](../build/test-results/native-frame-20261216/audit39.json) matched both executables'
source and test inventories. The working files already included 15
further changes. The [first six comparisons](../build/test-results/native-frame-20261216/smoke39.json)
passed all 766 state checks, sampled images, commands and audio. They
covered 18,302 relative transforms, 3,418 collection transforms, 18,302
normal rotations and 52,402 shape queries with no refusals. Across
10,278 light calls, 1,464 used the active branch. All 19,964 paired
lens calls were admitted and made 86,244 argument reads.

[All 20 standard routes](../build/test-results/native-frame-20261216/reach39.json) and [24 additional maps](../build/test-results/native-frame-20261216/mapreach39.json)
passed in build 39. [The combined comparison](../build/test-results/native-frame-20261216/evidence39.json) matched
4,168 gameplay checks and the sampled output across 8,457 displays.
[The call-site audit](../build/test-results/native-frame-20261216/caller-summary39.json) reconciled 29,201,740
instrumented entries in 308 phases. The live loop executed zero
translated statements. [The boundary audit](../build/test-results/native-frame-20261216/boundaries39.json)
matched 450 owners. The shared dispatcher handled 4,762,752 visits
at 1,283 combinations of caller, target and transfer kind, down
722,476 visits from build 38. Some still carry Xbox arguments.
The route totals exclude the extra six same-executable comparisons.

[Build 40](../build/test-results/native-frame-20261216/frame40.json) and [the accounting version](../build/test-results/native-frame-20261216/account40.json)
use the [same frozen inputs](../build/test-results/native-frame-20261216/freeze40.json). All 23,504 source
inputs and 5,163 test files matched the checkout when frozen. The
launcher selection, engine and qualification still matched.
[147 release tests](../build/test-results/native-frame-20261216/frame40/tests.log) passed with the same two
missing-fixture skips. [The build audit](../build/test-results/native-frame-20261216/audit40.json) confirmed the
input inventories still agreed after further work in the checkout.
[Command-first](../build/test-results/native-frame-20261216/order40command.json) and
[display-first](../build/test-results/native-frame-20261216/order40display.json) each passed 20 routes with
4,061 displays and 1,958 gameplay comparisons. The
[transfer counts](../build/test-results/native-frame-20261216/order40-transfer.json) matched between orders.
The [20 standard](../build/test-results/native-frame-20261216/reach40.json) and [24 additional routes](../build/test-results/native-frame-20261216/mapreach40.json)
passed 4,168 gameplay checks and the sampled output comparisons.
[Execution accounting](../build/test-results/native-frame-20261216/caller-summary40.json) measured 28,899,558
entries in 308 phases and between them with zero translated statements.
[450 compiled owners](../build/test-results/native-frame-20261216/boundaries40.json) were identified. Of those
entries, 4,563,979 crossed [1,280 dispatcher routes](../build/test-results/native-frame-20261216/dispatch40.json),
198,773 fewer visits than build 39. The [transfer report](../build/test-results/native-frame-20261216/transfer-report40.json)
accounts for 97,095 node rebuilds, 62,731 contact calls, all 643,657
collision-tree children, and all 32,497 formerly declined effect writes.
The scan capacity still excluded 105,156 of 112,047 calls. Light
reconnection still used the ordinary route.

Build 41 uses [identical release and accounting input inventories](../build/test-results/native-frame-20261216/inputs41.json)
covering 23,511 source inputs and 5,165 tests. The [checkout comparison](../build/test-results/native-frame-20261216/freeze41.json)
matched every production input. A test changed between staging and
comparison. It adds assertions at C100E and C100F to the light
reconnect test. The staged trees both retained the earlier test.
The selected launcher engine, inventory and qualification were unchanged.
[Build 41](../build/test-results/native-frame-20261216/frame41.json) and [the accounting executable](../build/test-results/native-frame-20261216/account41.json)
also matched [after compilation](../build/test-results/native-frame-20261216/audit41.json). [155 release tests](../build/test-results/native-frame-20261216/frame41/tests.log)
passed with the two known missing captures skipped.
[Six initial routes](../build/test-results/native-frame-20261216/smoke41.json) passed 741 gameplay checks.
All 23,509 resource scans were admitted. They executed 80,853
queries and 360,104 stores.

All [20 standard routes](../build/test-results/native-frame-20261216/reach41.json) and [24 map runs](../build/test-results/native-frame-20261216/mapreach41.json)
matched 4,168 states, 802 audio blocks where enabled, and the sampled
images, endpoints and command buffers. [All 450 measured boundary
owners](../build/test-results/native-frame-20261216/boundaries41.json) matched the compiled manifests. The
[caller audit](../build/test-results/native-frame-20261216/caller-summary41.json) found 28,340,797 entries,
30,696 service observations and zero translated statements. Across
[1,280 routes](../build/test-results/native-frame-20261216/dispatch41.json), 4,172,442 calls visited the shared
dispatcher, 391,537 fewer than on build 40. [Transfer totals](../build/test-results/native-frame-20261216/transfer-report41.json)
cover 112,047 admitted scans, 404,999 queries and 1,775,232 stores.
There were no input, capacity, fence, policy or write refusals for
these scans. All 118,129 measured light reconnect transfers succeeded.
Other callers still invoked the shared entry point. The 8,457 displays
used 61,696,262 private field writes with no undo or journal frames.
All 3,991,379 completed-body writes stayed private.

[Sound caller validation](../build/test-results/native-frame-20261216/backwash-effect/object-sound41-qualified.json)
matched gameplay and images on Street Sweeper and Zanzibar, plus
all 131 Zanzibar audio blocks. Seven paired Street Sweeper trials
covered 24,500 calls per side. The direct path reduced the median
paired time by 288 ns, or 3.68%, for the whole 18F9B0 caller.
Both initial verification attempts with interleaved diagnostics were
excluded and repeated with separate output streams.

[Build 42 staging](../build/test-results/native-frame-20261216/freeze42.json) matched the working tree and
both independent build inventories across 23,523 source and 5,170
test inputs. The selected engine, inventory and qualification hashes
still match. The [release build](../build/test-results/native-frame-20261216/frame42.json) and
[accounting build](../build/test-results/native-frame-20261216/account42.json) matched [after compilation](../build/test-results/native-frame-20261216/audit42.json).
[160 tests passed](../build/test-results/native-frame-20261216/frame42/tests.log). The two tests that need
the historical vehicle cleanup and phantom captures skipped.
[20 standard routes](../build/test-results/native-frame-20261216/reach42.json) and [24 map routes](../build/test-results/native-frame-20261216/mapreach42.json)
matched 4,168 state checks, 802 audio hashes and the sampled draw and
image outputs. The [owner audit](../build/test-results/native-frame-20261216/boundaries42.json) matched all 450
observed entries to build manifests. Across 8,457 displays,
[all 3,991,379 body writes](../build/test-results/native-frame-20261216/transfer-report42.json) remained private.
There were no undone render writes. All 47,650 marked submissions,
54,071 shape and filter pairs and 112,047 resource scans took the
direct path.

[Build 43](../build/test-results/native-frame-20261216/freeze43.json) staged the same 23,532 production inputs and
5,173 test files for release and execution accounting. The working
tree matched at staging. The [32 accounting checks](../build/test-results/native-frame-20261216/controls43b.log)
passed with the new counters and their invalid-input controls.
[Release](../build/test-results/native-frame-20261216/frame43.json) and [accounting](../build/test-results/native-frame-20261216/account43.json) agreed
on [all inputs after compilation](../build/test-results/native-frame-20261216/audit43.json). [164 tests passed](../build/test-results/native-frame-20261216/frame43/tests.log)
and the same two capture checks skipped. All [20 built-in cases](../build/test-results/native-frame-20261216/reach43.json)
and [24 map cases](../build/test-results/native-frame-20261216/mapreach43.json) passed. Across 27,299,930 entries
there were 29,448 clock observations and zero translated statements.
The [comparison to build 42](../build/test-results/native-frame-20261216/bridge43.json) also matched every
script, gameplay, audio and sampled image digest. The [caller counts](../build/test-results/native-frame-20261216/caller-summary43.json)
and [450 observed boundary owners](../build/test-results/native-frame-20261216/reported-owners43.json) reconcile to
the replay reports. The temporary build tree expired before a separate
manifest check could run for 43. Repeat it on the integrated build.
[All 45,679 live contact tests](../build/test-results/native-frame-20261216/transfer-report43.json) declined on layout.
The corrected predicate still needs its live check.

[Build 44 staging](../build/test-results/native-frame-20261216/freeze44.json) matched the checkout on all
23,538 source and 5,177 test files. Both builds use this snapshot.
The [32 validator tests](../build/test-results/native-frame-20261216/controls44a.log) include the new counters.
The accounting build finished before the scratch trees were retired.
A fresh [staging inventory](../build/test-results/native-frame-20261216/stage45pre.json) starts the next build.
The new [34 accounting tests](../build/test-results/native-frame-20261216/controls45a.log) verify stack reporting
across groups and reject inconsistent caller measurements.
[All 34 tests also passed](../build/test-results/native-frame-20261216/controls45c.log) with scalar reads through
direct pages counted separately from read requests and granted views.
The counts apply to diagnostic builds and to the dynamic extent of each
dispatch. The earlier build 43 totals exclude those scalar reads.

[Build 45](../build/test-results/native-frame-20261216/freeze45.json) froze 23,555 production inputs, 5,188
test files and 341 auxiliary files. All matched the checkout at
staging. [34 validator tests](../build/test-results/native-frame-20261216/controls45e.log) pass with separate
counts for emitter and sound-source updates, attachment products,
collision agents, lightmap rays and effect iterators. The combined
[release build](../build/test-results/native-frame-20261216/frame45.json) passed [182 tests](../build/test-results/native-frame-20261216/frame45/tests.log).
Two tests lack the historical hardware captures listed below.
[All 75 sanitizer tests passed](../build/test-results/native-frame-20261216/san45guards/tests.log). The first
[release test run](../build/test-results/native-frame-20261216/frame45-assets/tests.log) rejected a link in the
fixture path in six tests. The rerun used local scratch copies of
[33 matching files](../build/test-results/native-frame-20261216/maps45fixed.json) and the same executable hash.
The path check remained enabled.

[Zanzibar movement](../build/test-results/native-frame-20261216/moving45a.json) matched the starting port at
379 gameplay checks and 379 displays, including command output,
camera endpoint, the sampled image and visibility decisions. The
candidate recorded 1,510 direct contact tests, 2,912 agent calls,
758 camera products and 602 attachment products without refusal.
The ray transfer declined 1,107 particle and 396 lightmap queries.
Four lightmap queries used the new call. All 137 geometry reads
retained the original allocation checks. These are process totals,
including setup. The joined-loop results follow.

[The build 45 audit](../build/test-results/native-frame-20261216/audit45.json) matched release and accounting
executables to their build reports and to the same 23,555 production,
5,188 test and 341 auxiliary inputs. The launcher's selected engine,
inventory and qualification match the original hashes.

The [20 standard routes](../build/test-results/native-frame-20261216/baseline45.json) and [24 map routes](../build/test-results/native-frame-20261216/allmaps45.json)
matched the starting executable on build 45. Across [the combined checks](../build/test-results/native-frame-20261216/baseline-transfer45.json)
the candidate made 61,696,262 private field writes without undo.
There were 41,624 early rejections among 45,679 weld predicates.
All 8,324 agent calls and 62,731 relative transforms used direct
inputs. The geometry path declined 3,610 requests. The ray path
declined all 12,980 particle queries and 7,379 of 7,510 lightmap
queries. These counts include setup and may overlap.

A [two-route diagnostic](../build/test-results/native-frame-20261216/probe45f.json) tested the new geometry
and ray bindings against that build. [All 758 gameplay checks](../build/test-results/native-frame-20261216/probe45f-match.json),
script digests and sampled images matched the starting port on Zanzibar
movement and Backwash. All 201 geometry requests, 6,841 particle
queries and 643 lightmap queries used direct inputs. Neither route
mixed audio. Repeat this check across all maps after integration.

[Standard accounting](../build/test-results/native-frame-20261216/reach45.json) and [all map routes](../build/test-results/native-frame-20261216/mapreach45.json)
matched the release executable. In [the instrumented loop](../build/test-results/native-frame-20261216/transfer-report45.json),
all 3,991,379 body writes stayed private. All 33,528 literal observations
came from native service notifications. There were no translated
statements across 26,658,582 entries. The [449 observed owners](../build/test-results/native-frame-20261216/boundaries45.json)
matched the [195 compiled units](../build/test-results/native-frame-20261216/manifests45.json) and their embedded
headers. Unclassified images and forwarding wrappers remain in these
counts. Coverage ends at the measured loop boundary.

[Build 46](../build/test-results/native-frame-20261216/freeze46.json) froze 23,570 production, 5,196 test and
341 auxiliary inputs. The [38 accounting tests](../build/test-results/native-frame-20261216/controls46e.log) and
[18 timing tests](../build/test-results/native-frame-20261216/bench46a.log) passed. Preserve separate main draw,
cull, shadow and skin counts by number of simulation steps per display.

[Build 46b](../build/test-results/native-frame-20261216/freeze46b.json) corrected the CD4A0 child-call check. Reversing
just that change recovered the [previous owner](../build/test-results/native-frame-20261216/eye46-details.json).
All [five negative controls](../build/test-results/native-frame-20261216/eye46-pins.json) rejected a changed owner.
The two integrated builds were interrupted. [Build 47](../build/test-results/native-frame-20261216/freeze47.json)
started from matching copies of 23,576 production files, 5,199 test
files and 341 auxiliary inputs. The [source comparison](../build/test-results/native-frame-20261216/inputs47.json)
lists every changed input in the earlier focused tests. In particular,
the [256 camera cases](../build/test-results/native-frame-20261216/camera-aim46-physical.json) compared the CD5B9
call and E18D0 correction against 94,864 original instructions and 13,792
writes using recorded child results. Two inputs changed afterwards.
All 17 inputs to the [camera controls](../build/test-results/native-frame-20261216/camera-aim46-controls.json) still match.
The [38 accounting tests](../build/test-results/native-frame-20261216/controls47a.log) passed. The [91 ASan and UBSan checks](../build/test-results/native-frame-20261216/san47guards/tests.log)
also passed. They exercise the focused owners and guard handling.
The [release build](../build/test-results/native-frame-20261216/frame47.json) passed [198 tests](../build/test-results/native-frame-20261216/frame47/tests.log).
Vehicle constraint cleanup and phantom world still lack their original
reference captures and were skipped.
The [20 scenarios with visibility checks](../build/test-results/native-frame-20261216/verify47.json) and
[24 additional maps against the starting port](../build/test-results/native-frame-20261216/allmaps47.json) passed.
The two comparisons use different controls. The [accounting build](../build/test-results/native-frame-20261216/account47.json)
matched the [frozen inputs](../build/test-results/native-frame-20261216/audit47.json). On the [20 standard routes](../build/test-results/native-frame-20261216/reach47.json),
[all measured owners](../build/test-results/native-frame-20261216/boundaries47std.json) reconcile across 195 linked
manifests. The joined intervals covered 15,932,582 entries in 2,039 owners.
There were 5,324 native service observations, zero translated statements
and no unmarked entries. The [shared dispatcher](../build/test-results/native-frame-20261216/dispatch47std.json)
still handled 1,718,498 visits at 1,070 sites. This alone cannot show
which routines used Xbox arguments.

[All 20 standard routes](../build/test-results/native-frame-20261216/baseline47.json) also matched the starting port.
[Combined with the 24 maps](../build/test-results/native-frame-20261216/baseline-results47.json), 508 output checks passed
across 4,168 gameplay states, 802 mixes and 8,457 display frames.
The [same-executable visibility run](../build/test-results/native-frame-20261216/verify-results47.json) covered 4,061 frames
with the transfer controls switched off for the serial reference.
The [24 instrumented maps](../build/test-results/native-frame-20261216/mapreach47.json) completed the [44-route audit](../build/test-results/native-frame-20261216/transfer-report47.json).
The [2,194 measured owners](../build/test-results/native-frame-20261216/boundaries47.json) accounted for 26,101,677
entries, 11,240 service observations and zero translated statements.
Of [2,811,799 dispatcher visits at 1,223 sites](../build/test-results/native-frame-20261216/dispatch47.json),
877,273 visits at 450 sites are stack candidates. This classification
uses the original call instruction. The new counters record address,
width and access kind. A cursor may still point at an earlier instruction.
Classify arguments, returns and caller data using the actual owners.

[Build 48](../build/test-results/native-frame-20261216/freeze48.json) pins 23,589 production inputs, 5,205 test
inputs and 341 auxiliary files. It includes 89 changes since build 47.
The live checks now require direct camera, model, marker, sphere, body,
collection and MOPP transfers on the movement route. The [38 accounting
tests](../build/test-results/native-frame-20261216/controls48e.log) also reject missing counter fields.

Frozen [body movement](../build/test-results/native-frame-20261216/owners48frozen-btTool.json) and
[first-person model](../build/test-results/native-frame-20261216/owners48frozen-fpmtool.json) comparisons passed in release
and under [movement](../build/test-results/native-frame-20261216/owners48san-btTool.json) and [model](../build/test-results/native-frame-20261216/owners48san-fpmtool.json)
sanitizers. Both tests exercised the checked routes with direct calls disabled.
The [98 sanitizer tests](../build/test-results/native-frame-20261216/san48guards/tests.log) on these inputs passed,
including the live world page guards, completion orders, camera,
view-section bindings, MOPP collector and measurement controls.

The [release](../build/test-results/native-frame-20261216/frame48b/tests.log) rerun passed 202 of 204 tests. The
two original physics captures remain unavailable. Snapshot adoption
[hit the 60 MiB budget](../build/test-results/native-frame-20261216/frame48/tests.log) on the first attempt and passed
unchanged at the same limit. [The linked inputs](../build/test-results/native-frame-20261216/audit48.json)
matched across the two builds, including the unmodified launcher
selection. The [first six visibility routes](../build/test-results/native-frame-20261216/pilot48.json) passed
793 gameplay states and 1,484 displays. Movement took 758 of 758
direct camera calls, 379 of 379 direct model calls and 5,504 of
5,504 direct body snapshots. Of 11,688 marker requests, 11,612
went directly to the owner and 76 used the checked policy path.

The [complete visibility comparison](../build/test-results/native-frame-20261216/verify-results48.json) covered
20 routes, 1,958 gameplay states, 802 mixes and 4,061 displays. The
[20 instrumented routes](../build/test-results/native-frame-20261216/reach48.json) and [24 maps](../build/test-results/native-frame-20261216/mapreach48.json)
also passed all 680 checks. The [source and execution audit](../build/test-results/native-frame-20261216/boundaries48.json)
identified 2,193 active owners with no gaps in the measured entries.
[These counts](../build/test-results/native-frame-20261216/transfer-report48.json) include 11,236 service
observations. Dispatcher visits fell by 176,929 since build 47.

[The next focused snapshot](../build/test-results/native-frame-20261216/freeze49test.json) uses 23,603 source files,
5,211 test inputs and 341 auxiliary files. It is a test snapshot,
separate from the full game builds. The [39 accounting tests](../build/test-results/native-frame-20261216/controls49d.log)
check the latest counters, including section coverage and ordered writes.
[Additional controls](../build/test-results/native-frame-20261216/controls49f.log) check per-stage hull counts,
animation channel transfers, matrix views and nested record inputs.

[Build 49](../build/test-results/native-frame-20261216/freeze49.json) pins 23,613 production files, 5,215 test
inputs and 341 auxiliary files. The [39 validation tests](../build/test-results/native-frame-20261216/controls49i.log)
cover eager storage, private effect output, per-stage hull counts
and individual marker policy checks. The [build audit](../build/test-results/native-frame-20261216/audit49.json)
matched both binaries to the same 29,130 distinct inputs. The
[release tests](../build/test-results/native-frame-20261216/frame49/tests.log) passed 205 with two missing capture
fixtures. All 102 [ASan and UBSan tests](../build/test-results/native-frame-20261216/san49guards/tests.log) passed.

The [frozen rotation](../build/test-results/native-frame-20261216/vectors49-rotTool.json),
[particle direction](../build/test-results/native-frame-20261216/vectors49-dirTool.json),
[channel seek](../build/test-results/native-frame-20261216/vectors49-chTool.json), [WORLD locations](../build/test-results/native-frame-20261216/vectors49-ewtool.json)
and [marker rotation](../build/test-results/native-frame-20261216/vectors49-mrt.json) comparisons ran again on the
build 49 files. The [camera controls](../build/test-results/native-frame-20261216/controls50b.log) and
[timing controls](../build/test-results/native-frame-20261216/measure50a.log) belong to the following revision. They
passed 39 and 19 tests respectively.

Build 49 matched the output checks across [20 standard cases](../build/test-results/native-frame-20261216/reach49.json)
and [24 map cases](../build/test-results/native-frame-20261216/mapreach49.json). **Its moving case failed four
activation checks.** The [diagnostic](../build/test-results/native-frame-20261216/dispatch49-failed.json) keeps
that failure. The 8,457 displays recorded 24,627,282 measured entries
without translated statements. Of these, 2,447,803 went through shared
dispatch at 1,211 sites. [Movement and split-screen checks](../build/test-results/native-frame-20261216/pilot49.json)
matched the image, gameplay and ordered draws. All 463 moving private
WORLD batches matched 6,453 products and 18 copies. A [separate run](../build/test-results/native-frame-20261216/phase49.json)
reached the same image as [build 48](../build/test-results/native-frame-20261216/phase48c.json) after 380 ticks
at two displays per tick. Neither run measures open-cadence throughput.

[Build 50](../build/test-results/native-frame-20261216/freeze50.json) pins 23,629 production files, 5,221 test
files and 341 auxiliary files. Its [41 accounting tests](../build/test-results/native-frame-20261216/controls50e.log)
include the presentation caller, active resource callbacks, sweep
operands, cull masks and shadow FP state. The [scratch movement run](../build/test-results/native-frame-20261216/probe50b.json)
used the four fixes with build 49's remaining code. At one display
per tick its final image matched the [original diagnostic](../build/test-results/native-frame-20261216/inputs49d.json).
It transferred all 1,913 body rotations, 3,290 particle directions,
5,490 component frames and 1,912 seeks.

[Release 50](../build/test-results/native-frame-20261216/frame50.json) and [execution accounting 50](../build/test-results/native-frame-20261216/account50.json)
used the same [29,152 distinct inputs](../build/test-results/native-frame-20261216/audit50.json). The launcher
selection was unchanged. [208 release tests](../build/test-results/native-frame-20261216/frame50/tests.log)
passed. Two vehicle and phantom tests still lack hardware captures.
All [102 sanitizer tests](../build/test-results/native-frame-20261216/san50guards/tests.log) passed.

[All 20 standard routes](../build/test-results/native-frame-20261216/reach50.json) and [24 map routes](../build/test-results/native-frame-20261216/mapreach50.json)
matched 4,168 states, 8,457 displays and 802 mixes on the two builds.
The [owner audit](../build/test-results/native-frame-20261216/boundaries50.json) resolved all 448 boundaries.
All seven measured phases and the rest of the joined loops had zero
translated statements. The 11,068 native service observations are
counted separately. The [dispatcher audit](../build/test-results/native-frame-20261216/dispatch50.json) found
1,203 sites, including 137 requiring a PC mapping. Of 2,224,112 visits,
510,359 were at sites where the original routine could use the stack.
That count includes caller data and does not measure removable calls.

All 9,299 rotations, 37,184 particle directions, 45,669 component frames
and 9,451 channel seeks reached the new transfers. Of the component
frames, 45,557 ran in placement. The [same-executable movement check](../build/test-results/native-frame-20261216/controlCoverage50.json)
matched states, commands, image, endpoint and sound with the
[serial reference](../build/test-results/native-frame-20261216/serial50probe.json). Shared dispatcher visits
fell from 845,750 to 191,705. That control intentionally restores
translated execution and uses a different phase layout. Compare both
paths on every route with the complete set of changes.

On [two samples per tick](../build/test-results/native-frame-20261216/phase50.json), 1,088 of 2,072 cull matrices
reused adjacent inputs. Native code retained all 81,447 shadow rejection
results. The [same executable with both changes disabled](../build/test-results/native-frame-20261216/phase50reference.json)
recorded zero of each optimization. Both had 19,276 changed cull words
and the same tick 380 image. The 44 instrumented runs kept the observed
shadow path, with 266,725 transfers. [ASan and UBSan](../build/test-results/native-frame-20261216/cull50asan.json)
covered the integration test and five culling units linked to the
ordinary release libraries. All 32 histories and 12 non-stack bank
comparisons passed.

The [instrumented movement run](../build/test-results/native-frame-20261216/mpSegments50b.json) timed disjoint
sections in a separate executable. On 338 displays without a simulation
step, the shadow root loop averaged 694 µs, presentation setup 626 µs
and the beginning of collection through its first main draw callback
408 µs. The run overlapped other validation. It locates costs within
larger timers and cannot establish release speed.

A [separate shadow probe](../build/test-results/native-frame-20261216/shadowRoots50.json) reproduced the same
tick 380 image, with 2,049 admissions from 2,231 tested roots. On the
338 displays without a step, the shadow loop took 607 µs on average.
Model submission took 235 µs and receiver selection 157 µs. Copying
both mask arenas, overlays and the completed commands took about 4 µs.
Preserve the order and feedback on both walks when testing reuse.

[Build 51](../build/test-results/native-frame-20261216/freeze51.json) freezes 23,643 production files, 5,228 test
files and 341 auxiliary inputs for the three builds. All
[42 accounting tests](../build/test-results/native-frame-20261216/controls51final.log) passed, including a negative
test for each recorded return field of the pair query. The integrated
checks must compare the records for every call on both paths and still
match the game, camera, command, audio and image results.

[Build 51b](../build/test-results/native-frame-20261216/freeze51b.json) changes only the nested swarm counter
and its regression test. On build 51 the first two inline direction
calls reported one animation and one rotation but zero total calls.
The new test checks the total and its breakdown against actual Xbox
CALL and FSTP sites on each input. Use 51b for live transfer totals.

The [two build 51 binaries](../build/test-results/native-frame-20261216/audit51.json) matched every frozen file.
The [first release run](../build/test-results/native-frame-20261216/frame51-first/tests.log) hit its 60 MiB limit
in snapshot adoption. The [unchanged rerun](../build/test-results/native-frame-20261216/frame51/tests.log)
passed all 211 available tests with the same executable, arguments and
limit. The vehicle cleanup and phantom world hardware captures remain
absent. [All 103 sanitizer tests](../build/test-results/native-frame-20261216/san51guards/tests.log) passed.

[Build 51b](../build/test-results/native-frame-20261216/audit51b.json) passed all
[211 available release tests](../build/test-results/native-frame-20261216/frame51b/tests.log), with the same
two missing captures. All [six visibility scenarios](../build/test-results/native-frame-20261216/pilot51b.json)
matched the serial control, including query order and first access to
full nodes. The [same-executable comparison](../build/test-results/native-frame-20261216/serial51bpilot.json)
matched 8,604 movement, 2,502 split and three Backwash collision pairs.
All 11,109 direct calls reproduced the caller data and return state.
Game, camera, command bytes, mix and sampled output agreed. The
[same-executable replay](../build/test-results/native-frame-20261216/controlCoverage51b.json) then matched all
44 routes with the direct paths enabled and disabled. The serial
reference used 10,278,888 shared entries. The candidate used 1,949,360,
an 81.04% reduction. The serial control restores the older execution
path including 51,065,878 translated statements. This comparison
measures work and correctness. It is separate from the windowed timing
comparison with the starting port.

[All 20 standard routes](../build/test-results/native-frame-20261216/reach51b.json) and
[24 additional maps](../build/test-results/native-frame-20261216/mapreach51b.json) matched the release
control. [The joined interval](../build/test-results/native-frame-20261216/transfer-report51b.json) covers 680
checks, 4,168 state comparisons, 8,457 displays and 802 mixes. The
[compiled owners](../build/test-results/native-frame-20261216/boundaries51b.json) accounted for all 447
boundaries. There were no translated statements. The 11,348 native
service observations are counted separately. The [dispatcher audit](../build/test-results/native-frame-20261216/dispatch51b.json)
matched 1,177 sites. The 274,752 fewer visits than in build 50
represent less shared dispatch work. They do not measure elapsed time.

[Build 52](../build/test-results/native-frame-20261216/freeze52.json) pins 23,652 production, 5,232 test and
341 auxiliary files. It includes body matrices, swept casts, HUD,
vehicle skinning and model stores. All [103 sanitizer tests](../build/test-results/native-frame-20261216/san52guards/tests.log)
passed. [Release](../build/test-results/native-frame-20261216/frame52/tests.log) passed 211 checks. The historical
vehicle constraint cleanup and phantom world captures were unavailable.
[Both runtime hashes](../build/test-results/native-frame-20261216/audit52.json) matched their build records and
the same source, tests and auxiliary inputs. The [visibility pilot](../build/test-results/native-frame-20261216/pilot52.json)
matched movement, two through four views, weather and Backwash.
The [disabled-path comparison](../build/test-results/native-frame-20261216/serial52pilot.json) matched all four
selected cases, including audio. The movement route used 6,353,178
distinct vehicle skinning inputs for 16,323,066 corners on 769 poses.
It recorded 4,348 body matrices, 763 HUD queries and 1,103 mask and
restore pairs. There were 155,674 shared dispatches compared with
845,751 with the paths disabled.

[All 20 routes](../build/test-results/native-frame-20261216/reach52.json) and [24 map runs](../build/test-results/native-frame-20261216/mapreach52.json)
matched the release executable. The [680 checks](../build/test-results/native-frame-20261216/transfer-report52.json)
cover 4,168 gameplay comparisons, 8,457 displays and 802 mixes.
All [447 owners](../build/test-results/native-frame-20261216/boundaries52.json) were present in the compiled
manifests. The [1,172 dispatcher routes](../build/test-results/native-frame-20261216/dispatch52.json) accounted
for 87,824 fewer visits than in 51b. The [same-binary control](../build/test-results/native-frame-20261216/serial52.json)
passed all 20 standard cases. [The extra 24 maps](../build/test-results/native-frame-20261216/serialmaps52.json)
also matched. With direct paths disabled, [the same executable](../build/test-results/native-frame-20261216/controlCoverage52.json)
made 10,278,885 shared visits and executed 51,065,908 translated
statements in the joined interval. The optimized route avoided
8,417,349 visits (81.89%) and recorded no translated statements.
All 1,819,199 compared bytes from 62,731 caller results matched.
The [caller recount](../build/test-results/native-frame-20261216/callerProof52.json) matched all twelve groups.
The 11,380 and 11,306 native service observations belong to separate
replays and are outside the instruction totals.
Six stack arguments at 130F68 account for 9,924 reads on 1,654 calls.
Another 3,610 geometry reads already consumed 50,540 native fields.
Keep the remaining resource calls until the caller can demonstrate the
same ownership and service semantics.

[Build 53](../build/test-results/native-frame-20261216/freeze53.json) pins 23,662 production, 5,237 test
and 341 auxiliary files. It includes the placement, deferred matrix,
root and emitter handoffs. Its [inverse transform](../build/test-results/native-frame-20261216/affine53Full/report.json)
matched all 82 original instruction sites on four compiled copies.
The 3,808 physical cases included 3,360 interruptions. Of 102,144
host comparisons, 896 exercised direct or changing access policy,
covering 9,408 granted words. [Release](../build/test-results/native-frame-20261216/affine53-production.json)
and [sanitizers](../build/test-results/native-frame-20261216/affine53-production-san.json) also matched all four
192-case cohorts. All [103 guard and lifetime checks](../build/test-results/native-frame-20261216/san53guards/tests.log)
passed under sanitizers. The [accounting build](../build/test-results/native-frame-20261216/audit53accountOnly.json)
and [release build](../build/test-results/native-frame-20261216/audit53.json) match the same frozen inputs.
The [first run](../build/test-results/native-frame-20261216/frame53-first/tests.log) hit the 60 MiB limit on
snapshot adoption. The [unchanged repeat](../build/test-results/native-frame-20261216/frame53/tests.log) passed
211 tests including adoption. The two unavailable hardware captures
still skipped. [Seven views](../build/test-results/native-frame-20261216/pilot-results53.json) matched 1,138
gameplay comparisons, 2,134 displays and 375 mixes. All 8,390 root
flag, 8,645 voice root and 1,666 emitter calls used the direct paths.
Of 2,558 deferred chains, 825 used the new route for 11,550 nodes.
The remaining 1,733 retained checked processing. A separate [five-route
comparison](../build/test-results/native-frame-20261216/serial53pilot.json) matched controls on the same binary.
The [full release and accounting comparison](../build/test-results/native-frame-20261216/transfer-report53.json)
matched 44 routes, including 4,168 gameplay states, 802 mixes and
8,457 displays. All 55,366 flag queries, 18,505 voice roots and
5,340 basis calls used the direct paths. The deferred node walk took
4,711 of 9,978 chains and used checked processing for the other 5,267.
The [dispatcher](../build/test-results/native-frame-20261216/dispatch53.json) handled 1,784,865 visits, down
76,671 from build 52. The [same-binary controls](../build/test-results/native-frame-20261216/controlCoverage53.json)
matched 62,731 pair results covering 1,819,199 bytes, all 4,168 gameplay
states and all displays and mixes. With the shortcuts disabled the same
intervals recorded 10,278,898 dispatcher visits. With them enabled there
were 8,494,033 fewer visits (82.64%). [Twelve independent counters](../build/test-results/native-frame-20261216/callerProof53.json)
agreed between both instrumented runs and were zero in the disabled run. Window
timings remain open.

[Build 54](../build/test-results/native-frame-20261216/freeze54.json) pins 23,674 production files, 5,242 tests and
341 auxiliary inputs. The five changes carry typed inputs into the
[device and death callbacks](../build/test-results/native-frame-20261216/typeObject54Release/report.json),
[Backwash ray queries](../build/test-results/native-frame-20261216/sphere-check47/query-ray54-index.json),
[audio scalar evaluation](../build/test-results/native-frame-20261216/audioscalar54-release.json),
[contact comparisons](../build/test-results/native-frame-20261216/contactkey54-release.json) and
[wheel contacts](../build/test-results/native-frame-20261216/wheel54a-cotool.json). The World material lookup
and register diagnostics are later changes. They have no role in the
build 52 timing results. All [103 Clang sanitizer tests](../build/test-results/native-frame-20261216/san54guards/tests.log)
passed on the build 54 sources. [Release and accounting](../build/test-results/native-frame-20261216/audit54.json)
matched all frozen inputs. The [release suite](../build/test-results/native-frame-20261216/frame54/tests.log)
passed 211 tests with two unavailable captures skipped.
The [moving control](../build/test-results/native-frame-20261216/serial54.json) matched the simulation, image,
commands and audio. Both wheel calls ran 572 times, including 1,144
missing inputs. These calls retained all 20,592 stores. The direct
contact check failed to activate. All 35 visits from the 229644 site to
22E040 still used the checked route. The [next pilot](../build/test-results/native-frame-20261216/serial55pilot.json)
reproduced that failure. Its [register sample](../build/test-results/native-frame-20261216/registerPilot55.json)
covers 147,738 visits. This is diagnostic data only.
[All 24 maps](../build/test-results/native-frame-20261216/serialmaps54.json) passed the paired checks. The
standard set passed 19 of 20, with the missing contact comparison in
movement as its only failed check.

[Build 55](../build/test-results/native-frame-20261216/freeze55.json) pins 23,677 production files, 5,243 test
files and 341 auxiliary inputs. It adds register measurements, the
material lookup and three reductions in repeated CPU work.

* [Camera admission](../build/test-results/native-frame-20261216/cameraAdmission55Index.json) avoided 1,866 empty
  floating-point saves in the fixture while retaining 2,970 real hooks.
  The [caller](../build/test-results/native-frame-20261216/cameraAdmission55Caller.json) matched 128 original
  cases up to rejection or the far-sphere test.
* [Shadow rejection](../build/test-results/native-frame-20261216/shadowStack55d.json) checked the two output
  ranges once per eligible object. It saved 24 to 32 ns per call in
  four isolated comparisons. [Release](../build/test-results/native-frame-20261216/receiver55/tests.log) and
  [the original store path](../build/test-results/native-frame-20261216/receiver55control/tests.log) passed.
* [Foreground planning](../build/test-results/native-frame-20261216/sphere-check47/foreground55-index.json)
  counted vertices during packing and checked coverage by bit. In a
  paired diagnostic using build 52 inputs, 6,206,400 records matched
  across 600 steady displays. Mean time fell from 48.89 to 33.66 µs.
  Repeated body addresses did not establish unchanged data.

All [104 guard and lifetime tests](../build/test-results/native-frame-20261216/san55guards/tests.log) passed
with Clang sanitizers on the frozen build 55 sources. The
[accounting executable](../build/test-results/native-frame-20261216/audit55accountOnly.json) and
[owner list](../build/test-results/native-frame-20261216/storeManifest55.json) match that snapshot.
The [release build](../build/test-results/native-frame-20261216/audit55.json) matches all 29,222 frozen
inputs. Of 214 selected tests, [212 passed](../build/test-results/native-frame-20261216/frame55/tests.log).
The same two hardware captures remain unavailable. The [five
replays](../build/test-results/native-frame-20261216/pilot55.json) matched gameplay, outputs, visibility
decisions and query order. The same contact shortcut did not run
in movement, so four of the five passed every check. Separate timing
for this intermediate build remains open.

[Build 56](../build/test-results/native-frame-20261216/freeze56.json) includes 23,685 production, 5,247 test and
341 auxiliary inputs across 29,234 distinct paths. The changes below
have separate component results. No new FPS result
is attributed to them.

* The [attachment walk](../build/test-results/native-frame-20261216/walk56-release.json) selects its original
  edges through an index. Both [checked builds](../build/test-results/native-frame-20261216/walk56-san.json)
  ran 12,000 comparisons and reached all 24 outcomes. A separate wake
  traversal had mixed timings and retains its previous search.
* The [contrail caller](../build/test-results/native-frame-20261216/contrail56-source.md) passes the three fresh
  arguments to the marker evaluation directly. The [two negative
  tests](../build/test-results/native-frame-20261216/contrail56-negative.json) changed the final bytes when the
  later callback reads were removed.
* [Thirteen control and instruction tests](../build/test-results/native-frame-20261216/dispatchControls56.log)
  check replayed register rows, coverage, original operand direction,
  partial-register access and call targets.
* The [queue exit](../build/test-results/native-frame-20261216/notice56cost.json) and [resident PRT lookup](../build/test-results/native-frame-20261216/geo56costD.json)
  preserve the ordered saves and use native return values on eligible
  paths. Each test includes arithmetic setup and control runs.
* The [wake handoff](../build/test-results/native-frame-20261216/wake56-release.json) covers two callers of BDA50.
  [Sanitizers](../build/test-results/native-frame-20261216/wake56-san.json) matched the same 64 physical cases,
  1,512 ordered saves, 378 interrupted prefixes and 410 exceptional exits.
* [Damage arguments](../build/test-results/native-frame-20261216/damage56-source.md) retain the D80A0 and D8539
  callback boundaries. [Five mutation tests](../build/test-results/native-frame-20261216/damage56-faults.json)
  distinguish the initial handoff from the required later reads.
* [Command preparation](../build/test-results/native-frame-20261216/resource56-index.json) reused plane and bank
  addresses and checked transparent stores in order. All 15,351,048
  compared bytes matched across the three fixture maps. Isolated CPU
  medians fell 5.25 µs on Zanzibar, 2.95 µs on Dune and 8.81 µs on
  Coagulation. A separate global write-dispatch override stopped at
  1407E7 calling 3BBC0 with these changes on, off and on untouched
  build 52. The narrower command controls and the 120 original descriptor
  sort cases passed. The global diagnostic remains unavailable.

The [accounting build](../build/test-results/native-frame-20261216/audit56accountOnly.json) and [owner list](../build/test-results/native-frame-20261216/storeManifest56.json)
match build 56's frozen inputs. A [diagnostic](../build/test-results/native-frame-20261216/modelTrial57.json)
at BF640 on this build saw 341 ordinary admissions and 287 refusals
in a 757-display movement run. Every refusal had the presentation
observer attached. In a [second run](../build/test-results/native-frame-20261216/modelRows57.json), all
287 contained 14 selected nodes in two groups. The private display
page was present, but none of those 14 nodes was already claimed.
Seven intervening rows must keep their earlier ownership. Both runs
matched the final image at tick 380.

The [Clang suite](../build/test-results/native-frame-20261216/san56guards/tests.log) passed 106 of 107 tests
on build 56. I had omitted the path to the TU1.5 executable for the
command test. That [test passed](../build/test-results/native-frame-20261216/san56command/tests.log) on the same
inputs with the path supplied. In the [live pilot](../build/test-results/native-frame-20261216/serial56pilot.json),
weather, audio, split-screen and Backwash passed. Movement also
matched the outputs, with 5,754 direct wake calls and 1,668 item
checks. Its activation checks failed for the contact comparison
and command buffers. Only 26,850 plane reads were direct.
The [release audit](../build/test-results/native-frame-20261216/audit56.json) verified the same 29,234 paths.
The [release tests](../build/test-results/native-frame-20261216/frame56/tests.log) passed 216 cases. The two
hardware-dependent cases were skipped. The [release pilot](../build/test-results/native-frame-20261216/pilot56.json) repeated
the same result. All five output comparisons matched. Movement
failed both activation checks. The other four passed.

[Build 57](../build/test-results/native-frame-20261216/freeze57.json) freezes 33 changes with 23,687 production,
5,250 test and 341 auxiliary inputs. The [accounting build](../build/test-results/native-frame-20261216/audit57accountOnly.json)
matches all 29,239 inputs. Its [195 manifests](../build/test-results/native-frame-20261216/storeManifest57.json)
cover 11,397 instrumented owners in 269 linked units. The
[first four paired replays](../build/test-results/native-frame-20261216/earlyDelta57.json) reduced dispatcher
visits from 177,346 in build 53 to 147,679. Each matched its gameplay,
draw commands, endpoint, image and audio checks. This sample covers
single, effects, split-single and split.

The [20 standard cases](../build/test-results/native-frame-20261216/serial57.json) and [24 maps](../build/test-results/native-frame-20261216/serialmaps57.json)
now all pass with the shortcuts enabled versus disabled in the same
accounting executable. The [matched comparison with build 53](../build/test-results/native-frame-20261216/serialDelta57.json)
agreed on gameplay, endpoint, commands, device, input script, sampled
image and audio for all 44. It measured 1,784,865 dispatcher visits
before and 1,576,037 after, down 11.70%. None of the per-case sites
increased. The [accounting totals](../build/test-results/native-frame-20261216/singleAudit57.json) cover 4,168
gameplay checks, 802 audio mixes and 8,457 displays. The independent
release build passed 219 tests, with [two missing fixtures](../build/test-results/native-frame-20261216/frame57/tests.log).
The [release and accounting binaries](../build/test-results/native-frame-20261216/audit57.json) match the same
29,239 source files. The [20 release cases](../build/test-results/native-frame-20261216/reach57.json) and
[24 additional maps](../build/test-results/native-frame-20261216/mapreach57.json) match the accounting build on
all output checks. They logged 22,912,518 entries, 280 more than in the
separate run above. Every [dispatch route](../build/test-results/native-frame-20261216/dispatch57.json), nearest
caller and child count agrees. The stricter [repeat check](../build/test-results/native-frame-20261216/countLinks57.json)
failed on 28 routes. Each difference was in the registers on return
from 12F110, a root entry. In the [clock comparison](../build/test-results/native-frame-20261216/clockProof57.json)
the difference in XMM0 and XMM2 counts equals the difference in texture
pressure checks. The instruction at 12F124 compares real milliseconds
against the next deadline and 12F131 adds 200. The replay check stays
open. EDX and the numerical control counts also depend on the pages
present when the timer expires.
These counts measure dispatcher traffic.

The [contact audit](../build/test-results/native-frame-20261216/key59-source.json) distinguishes 12,682 direct
comparisons in the measured loops from 859 extra process counts. Of
13,180 visits to 2295F0, 498 still called 22E040 through 229644.
There were 22 in movement, 10 in firing and 466 on Turf. The latter
also reaches a separate phantom route.

* The [contact trace](../build/test-results/native-frame-20261216/contactkey57-source.json) showed that the 304350
  physics caller is nested. Only its checked collection packet can now
  admit the comparison at depth two. [Release](../build/test-results/native-frame-20261216/contactkey57-release.json)
  and [sanitizers](../build/test-results/native-frame-20261216/contactkey57-san.json) each matched 186 ordinary and
  186 nested direct comparisons. The other controls still decline.
* The [wheel children](../build/test-results/native-frame-20261216/wheel57-release.json) retain the original list
  checks and the real selection path. The [sanitizer test](../build/test-results/native-frame-20261216/wheel57-san.json)
  includes 1,084 interrupted write prefixes. The release fixture saved
  447–638 ns per pair when both eligible paths ran. An ineligible
  pair ranged from 13.3 ns slower to 3.4 ns faster.
* The [object callback table](../build/test-results/native-frame-20261216/body57-proof.md) now uses a fixed index
  for 13 types. The literal lookup passes the current mapped name to
  the same call. The [release](../build/test-results/native-frame-20261216/body57-suite-release.json) and
  [sanitizer](../build/test-results/native-frame-20261216/body57-suite-san.json) fixtures reject both selecting
  a different row and translating a name twice.
* The [movement query trace](../build/test-results/native-frame-20261216/rayTrial57.json) identified 409 particle
  roots at 16C620. They use six values and leave seven original words.
  [Release](../build/test-results/native-frame-20261216/rayRoot57b/tests.log) and [sanitizers](../build/test-results/native-frame-20261216/rayRoot57bsan/tests.log)
  passed five controls each. Both keep the checked path for observers,
  interrupted packets, wrong owners and changed arguments.
* The [command comparison](../build/test-results/native-frame-20261216/command57-index.json) isolated two
  separately mounted headers of 72 and 18 bytes. Requiring an entire
  page for each had excluded every direct bank and transparency
  append. The corrected field bounds admitted 5,232 bank and 480
  transparency appends across 24 frames each on Zanzibar, Dune and
  Coagulation. All 15,351,048 command bytes matched. This comparison
  used build 57 command sources within a build 56 runtime. The
  [combined movement comparison](../build/test-results/native-frame-20261216/moveDelta57.json) now passes
  all checks. It recorded 27,730 direct plane reads, 50,027 direct
  bank operations and 2,768 direct transparency appends. The particle
  root ran directly 535 times. The function table used its index on
  all 108,478 lookups. Movement went from 150,992 dispatcher visits
  on build 53 to 136,192 on build 57, a reduction of 9.80%. At
  229644, 13 of 35 calls took the direct path and 22 remained.
  The process counter of 36 direct comparisons includes activity
  before the measured loop.

All [108 sanitizer checks](../build/test-results/native-frame-20261216/san57guards/tests.log) passed for build 57.
The [build 58 snapshot](../build/test-results/native-frame-20261216/freeze58.json) adds 51 changes. It pins
23,699 production, 5,256 test and 341 auxiliary inputs. Its independent
component tests below precede the combined gameplay comparison.

In preparation for build 58, the [lighting comparison](../build/test-results/native-frame-20261216/light58b-trace.json)
matched 550 TU1.5 cases. All 8,544 direct writes matched the original
order, widths, addresses and bytes, including temporary values. The
[three other runs](../build/test-results/native-frame-20261216/light58b.json) covered both optimized compilers
and Clang sanitizers. The tests covered 151 interrupted prefixes.
[Caller checks](../build/test-results/native-frame-20261216/light58a/tests.log) verified checked dispatch on
stale or observed inputs. The [camera replay](../build/test-results/native-frame-20261216/eye58e.json)
compared 512 cases from the same TU1.5 image. It exercised the shared
144BF0 basis, 144090 inverse, optional view override and 145560
composition. All 12,928 writes matched. The [final camera runs](../build/test-results/native-frame-20261216/eye58matched.json)
repeated the comparison with GCC, Clang, store tracing and sanitizers.

* [Node writes](../build/test-results/native-frame-20261216/nodes58release/tests.log) can use a private deferred
  buffer for one or two adjacent groups of matrices. No holes are
  overwritten. [Sanitizers](../build/test-results/native-frame-20261216/nodes58sanB/tests.log) covered the
  fallback paths. On the [two-group fixture](../build/test-results/native-frame-20261216/nodeCost58B.json) the
  median time fell from 8.745 µs to 1.056 µs in 20 alternating pairs.
* The [attachment scale tests](../build/test-results/native-frame-20261216/scale58-index.json) covered 208 cases,
  including 17 faults. Eight deliberately broken controls failed. These
  checks compare the consumed result. The previously observed differences
  in upper EAX, XMM2–4 and retired stack storage remain outside that claim.
* The [moving and local shape checks](../build/test-results/native-frame-20261216/shape58b-source.json) distinguish
  2E5320 calls from local collection and sweep calls. The [event vector](../build/test-results/native-frame-20261216/gp58-event.md)
  rechecks its owner after the component step. The [effect allocator](../build/test-results/native-frame-20261216/gp58-datum.md)
  preserves the original write sequence. Its final comparison covered
  1,210 cases and rejected 29 mutations.

For build 59, the [first-person attachment comparison](../build/test-results/native-frame-20261216/hand59final.json)
passed 512 cases from 16B567 and 16B587. The manager test uses
one view. The fraction takes the duration already read at 16B574
when the original CALL cannot overwrite it. GCC, Clang, tracing and
sanitizers agreed across 10,127 Xbox instructions. The [write trace](../build/test-results/native-frame-20261216/hand59final-trace.json)
matched all 570 return-word stores, including 58 nested curve calls.
These isolated tests precede activation in live gameplay.

The [build 58 accounting executable](../build/test-results/native-frame-20261216/audit58accountOnly.json) matched
29,257 inputs and the [113 sanitizer checks](../build/test-results/native-frame-20261216/san58guards/tests.log)
passed. Its [movement replay](../build/test-results/native-frame-20261216/move58.json) agreed with the same
executable using the checked routes. Both camera calls ran directly
758 times each, 1,907 lighting calls took the new route and all 685
deferred node operations completed without fallback. Compared with
build 57, [dispatcher visits](../build/test-results/native-frame-20261216/movementDelta58.json) fell from 136,192
to 124,300 on this case. The [byte comparison](../build/test-results/native-frame-20261216/useMove58.json)
matched changed EAX bytes to a potential first-block use on 35,979
visits. Five more had only a PUSH match. The 75,040 visits without
a match can include SSE, status and later-block uses. The
[six-site audit](../build/test-results/native-frame-20261216/move58-six-owners.json) found that 20FC13 consumes
XMM0 on 1,144 wheel calls. The 1D3F90 epilogue also passes AL on
to the test at 16B727 across 1,204 returns. The [nine-site review](../build/test-results/native-frame-20261216/near59.md)
separates scalar reads from original argument transport.

The [20 standard build 58 replays](../build/test-results/native-frame-20261216/serial58.json) matched in the
same accounting executable with the shortcuts on and off. The
[release suite](../build/test-results/native-frame-20261216/frame58-first/tests.log) ran 226 cases. There were
223 passes, the same two fixture skips and one memory-limit failure
in source_runtime_snapshot_adoption. The [isolated rerun](../build/test-results/native-frame-20261216/frame58/tests.log)
passed with the same 60 MiB limit. [The executable hash](../build/test-results/native-frame-20261216/frame58.json)
was identical before and after. Both [source inventories](../build/test-results/native-frame-20261216/audit58.json)
match the frozen inputs.

The [44 accounting replays](../build/test-results/native-frame-20261216/singleAudit58.json) completed 4,168
gameplay checks, 8,457 displays and 802 mixes. The
[1,154 measured routes](../build/test-results/native-frame-20261216/serialDispatch58.json) accounted for
1,456,995 visits, down 7.55% from build 57. No site gained visits.
The [byte comparison](../build/test-results/native-frame-20261216/useSerial58.json) found 441,328 visits where
a changed GP byte may be consumed before the next branch. Another
491 matched a PUSH only. These counts still require host review.
The [release comparison](../build/test-results/native-frame-20261216/transfer-report58.json) confirmed
[1,456,995 shared calls](../build/test-results/native-frame-20261216/caller-summary58.json). [All 44 runs](../build/test-results/native-frame-20261216/clockProof58.json)
matched gameplay, outputs and caller identities. Register changes
differed on 39, all at the 12F110 root. The
[separate caller check](../build/test-results/native-frame-20261216/callerCounts58.json) passed. It does not
close the register comparison.

[Build 59](../build/test-results/native-frame-20261216/freeze59.json) pins 23,702 production, 5,257 test and
341 auxiliary inputs. The [attachment comparison](../build/test-results/native-frame-20261216/hand59matched.json)
passed again with the frozen World binding. Additional tests cover
three kinds of repeated work.

* The [contact tests](../build/test-results/native-frame-20261216/key59-results.json) compare 222 physical cases,
  including 4,668 ordered stores. A [negative control](../build/test-results/native-frame-20261216/key59-negative.json)
  verifies that the caller rechecks the observer after pushing the return
  address. [Movement, firing and Turf](../build/test-results/native-frame-20261216/site59.json) matched build
  58 on state, commands, audio and image. At 229644, all 22, 10 and
  466 residual calls respectively left the shared dispatcher. The
  calculation and observable writes remain. Location reuse avoided
  7,370, 4,462 and 578 walks on the same runs.
* [Shadow receiver tests](../build/test-results/native-frame-20261216/shadow59.md) cover 26 cases and 133 repeat
  accesses. Groups of four or more objects benefited on both compilers.
  Single objects cost more. The borrow ends before any callback.
  In a [fixed two-display release run](../build/test-results/native-frame-20261216/shadow59live.json) without
  visibility counters, 8,500 windows served 81,447 visits. The other
  72,947 reused an existing binding. Draw counts, stack and floating-
  point bookkeeping and final image matched through tick 380.
* [Map reconnection](../build/test-results/native-frame-20261216/sphere-check47/placement59-release.json) matched
  all 34,577 ordered writes across 256 active calls. Reusing the location
  result spared 124 lookups, including 104 BSP traversals. The
  [sanitizer run](../build/test-results/native-frame-20261216/sphere-check47/placement59-san.json) also passed.
  Both port paths differ from the Xbox in sticky MXCSR status in 51
  cases. [Replaying the continuation](../build/test-results/native-frame-20261216/sphere-check47/placement59-return.json)
  with the original, native or cleared status produced the same memory,
  calls, control flow and results through B969E. The flags themselves
  survive RET on Xbox. This check stops at that return.
  The [157-file comparison](../build/test-results/native-frame-20261216/sphere-check47/placement59-index.json) records both
  paths. A separate BA630 test saved a median 96.53 ns in
  [13 of 17 GCC pairs](../build/test-results/native-frame-20261216/loc59gcc.json) and 76.45 ns in
  [15 of 17 Clang pairs](../build/test-results/native-frame-20261216/loc59a.json). Those are isolated CPU results.

Both [build 59 binaries](../build/test-results/native-frame-20261216/audit59.json) matched all 29,261 frozen
inputs. [Release](../build/test-results/native-frame-20261216/frame59/tests.log) had 225 passes and two
missing-fixture skips. All 114 [sanitizer tests](../build/test-results/native-frame-20261216/san59guards/tests.log)
passed.

The [44 build 59 accounting replays](../build/test-results/native-frame-20261216/singleAudit59.json) matched
4,168 state checks, 802 audio mixes and 8,457 displays. They made
[1,425,187 dispatcher visits](../build/test-results/native-frame-20261216/serialDispatch59.json). Two attachment
calls accounted for 15,655 removals each, with a further 498 at
229644. [No route gained visits](../build/test-results/native-frame-20261216/serialDelta59.json). An original
continuation could use a changed GP byte on [425,241 visits](../build/test-results/native-frame-20261216/useSerial59.json).
The [independent repeat](../build/test-results/native-frame-20261216/clockProof59.json) matched all 44 routes on
caller links, step counts and outputs. The strict register check
**failed on 36**. Each difference was at the 12F110 texture cache
root where the live clock can select a different branch. The
[per-caller counts](../build/test-results/native-frame-20261216/callerCounts59.json) agreed on all 44. Those
counts alone cannot close the register check.

[Build 60](../build/test-results/native-frame-20261216/freeze60.json) pins 29,272 inputs. Its
[replay clock](../build/test-results/native-frame-20261216/clockScope60.json) generates 30 Hz millisecond
samples to the texture cache during comparison only. The second
clock call still occurs on the due branch. The test checks the
200 ms deadline, nested reads, two Worlds and exception cleanup.
The [audit tests](../build/test-results/native-frame-20261216/dispatchControls60.log) reject missing samples,
changed totals and mixed clock modes. Production timing continues
to use the live clock. The 44-route register comparison remains open.
[Both builds](../build/test-results/native-frame-20261216/audit60.json) matched the frozen sources.
[225 tests passed](../build/test-results/native-frame-20261216/frame60/tests.log) and the same two vehicle
and phantom fixtures were unavailable.
All 114 [sanitizer tests](../build/test-results/native-frame-20261216/san60guards/tests.log) passed.
The [movement, firing and Turf pilot](../build/test-results/native-frame-20261216/move60.json) matched
gameplay and visible results. Its replay clock **failed**. The command
recorder accepted only one comparison update against 380, 154 and
380 on the serial side. These results cannot establish a repeatable
register comparison. No frame timing uses comparison time.

With the normal clock, [all 44 accounting replays](../build/test-results/native-frame-20261216/singleAudit60.json)
matched 4,168 state comparisons, 8,457 displays and 802 audio mixes.
There were [1,353,814 visits](../build/test-results/native-frame-20261216/serialDispatch60.json) to 1,146 routes.
[No site gained visits](../build/test-results/native-frame-20261216/serialDelta60.json). The [10,608 unwinds](../build/test-results/native-frame-20261216/lensUnwinds60.json)
were still at 13660. A first-block read overlapped a changed GP byte
on [425,241 returns](../build/test-results/native-frame-20261216/useSerial60.json), the same total as build 59.

The [private display scheduler](../include/halo2/source_texture_schedule_tu15.hpp)
records command samples for the display. The initial clock test
excluded all recorders. The revision admits only the scheduler's
producer and checks the final tick on each run. After one startup
update, the [release](../build/test-results/native-frame-20261216/clockStrict62/tests.log) and
[sanitizer](../build/test-results/native-frame-20261216/clockStrict62san/tests.log) tests replayed 433 reads
from 379 recorded updates. They use the original unsigned strict
comparison at 12F124, including the 200 ms equality case.
[The comparison tests](../build/test-results/native-frame-20261216/dispatchControls62.log) reject pairs with
identical incomplete samples. A live run of this fix is still due.

* [Wheel and transition curves](../build/test-results/native-frame-20261216/mod60matched.json) matched 768
  original cases across 72,632 instructions with GCC, Clang, tracing
  and sanitizers. Tracing matched all 11,520 stores. The first pass
  exposed a stale x87 rounding bit after an exact store. The final
  path clears it. A replacement child callback, recursive motion
  or a detached controller declines before the phase push.
* The [edge-list release tests](../build/test-results/native-frame-20261216/hull60-index.md) matched 202 cases in
  each of nine modes, including 120 original instruction sequences.
  The 115 direct calls kept 1,610 writes. Descriptors that can call
  an allocator retain the original path.
* The [wheel-distance comparison](../build/test-results/native-frame-20261216/wheel60-results.json) traced 990
  stores in 198 direct samples. A one-player list took 226 ns against
  521 ns in the paired CPU test. The 33-slot fallback cost an extra
  61 ns. These results precede the final controller check.
* A [second cluster-write experiment](../build/test-results/native-frame-20261216/sphere-check47/placement60-index.json)
  saved 112 to 141 ns per call in isolation. It remains outside the
  build pending evidence of a measurable frame benefit.
* After the final controller binding, all six [wheel, child and parent
  comparisons](../build/test-results/native-frame-20261216/wheelParent60.json) passed on the frozen inputs.
  [Camera](../build/test-results/native-frame-20261216/eye60matched.json) and [attachment](../build/test-results/native-frame-20261216/hand60matched.json)
  controls agreed under GCC, Clang, tracing and sanitizers.

[Build 61](../build/test-results/native-frame-20261216/freeze61.json) pins 29,282 inputs. The [44 accounting tests](../build/test-results/native-frame-20261216/controls61.log) check the
changed XMM dwords, flags and x87 status and control bits on the
same return as the GP bytes. The [18 analyzer checks](../build/test-results/native-frame-20261216/dispatchControls61c.log)
cover scalar loads, shuffles, partial flag writes and an upper-lane
change that leaves the older counters identical. No live throughput
claim depends on this instrumentation.
[Both builds](../build/test-results/native-frame-20261216/audit61.json) matched all 29,282 frozen
inputs. [225 tests passed](../build/test-results/native-frame-20261216/frame61/tests.log) and two original
physics fixtures were unavailable.
[Three instrumented routes](../build/test-results/native-frame-20261216/laneCases61.json) covered firing,
effects and split screen. All [1,086 lens calls](../build/test-results/native-frame-20261216/laneUnwinds61.json)
used the direct plan. No frame-loop exception remained. Out of
[117,638 visits](../build/test-results/native-frame-20261216/lanePilot61.json), 105,627 returned normally.
On 41,835 of those returns at least one changed register field
overlapped a first-block input. GP, XMM and x87 depth comparisons
matched 40,945, 454 and 436 times. Four more returns overlapped only
a push. These counts identify candidate consumers.

* [Motion vectors, centers and angle returns](../build/test-results/native-frame-20261216/motion-vector61-summary.json)
  matched 48 complete original callers and 64 returned x87 values
  across 9,068 instructions. Guard and observer interruptions covered
  2,012 prefixes each. Other x87 precision settings retain the checked path.

* The [44-route exception review](../build/test-results/native-frame-20261216/lensUnwinds58.json) attributed all
  10,608 frame-loop unwinds to the first world pass at 13660. A
  [typed six-argument result](../src/rendering/effects/native_tu15_lens_pass_plan.hpp)
  now carries that pass without the two C++ exceptions. The
  [three compiler and sanitizer runs](../build/test-results/native-frame-20261216/plan61.json) each matched 411
  original instruction windows, 2,877 ordered pushes and 2,466 arguments.
  The comparisons keep the three live caller words intact. The first
  harness replaced those words and produced a false mismatch. Live
  exception counts reached zero on the [movement replay](../build/test-results/native-frame-20261216/move61.json),
  down from 379. Full-route confirmation remains open.
* The [model and shadow fade pair](../build/test-results/native-frame-20261216/fade61-current-clang.json) matched
  576 original paths, including 7,386 ordered writes. The
  [GCC](../build/test-results/native-frame-20261216/fade61-current-gcc.json), [sanitizer](../build/test-results/native-frame-20261216/fade61-current-san.json)
  and [caller](../build/test-results/native-frame-20261216/fade61-object.json) checks also passed.
* The [vertex reuse experiment](../build/test-results/native-frame-20261216/sphere-check47/vertex60-index.json)
  stayed out of the build. Four late displays differed in section reuse.
  The loaded CPU measurement also went from 1.029 to 1.058 ms.
The [movement replay](../build/test-results/native-frame-20261216/pilotVisits61.json) compared 379 gameplay
states, tick 380 endpoints, command banks and the sampled image.
All five reports matched those outputs. Dispatcher visits fell
from 136,192 on build 57 to 124,300, 122,762, 116,358 and 106,096
on builds 58 to 61. No site gained visits. This is a 22.1% reduction
on this route. Both the [visibility pilot](../build/test-results/native-frame-20261216/pilot61.json) and
[accounting pilot](../build/test-results/native-frame-20261216/move61.json) **failed** the shadow fade
activation check. They are diagnostic results only.

[Build 62](../build/test-results/native-frame-20261216/freeze62.json) pins 29,290 inputs. The
[45 accounting tests](../build/test-results/native-frame-20261216/controls62.log) cover the extra counters.

The [release and instrumented builds](../build/test-results/native-frame-20261216/audit62.json) matched every file.
The [first release suite](../build/test-results/native-frame-20261216/frame62-first/tests.log) passed 225 tests, skipped
two absent captures and hit the 60 MiB limit on snapshot adoption.
The [same binary passed in isolation](../build/test-results/native-frame-20261216/frame62/tests.log) at the [same limit](../build/test-results/native-frame-20261216/adoption62.json).
Both runs reached the ceiling. Keep that sensitivity visible. All
[115 sanitizer checks](../build/test-results/native-frame-20261216/san62guards/tests.log) passed.

The [four visibility runs](../build/test-results/native-frame-20261216/pilot62.json) matched 680 gameplay states and
all sampled outputs. Every one of 3,670 shadow fades ran directly.
On movement, 769 deferred vehicle poses needed 1,272,455 of 6,353,178
candidate inputs. None required a late full read. All 4,582 player
walks, 2,047 particle allocation calls, 1,495 hold queries and 380
sensor masks used their direct paths.

The [accounting pilot](../build/test-results/native-frame-20261216/move62.json) matched movement, firing and Turf,
including the recorded texture clock on all 914 updates. The three
frame loops had zero translated statements and zero unwinds. Matched
[movement visits](../build/test-results/native-frame-20261216/pilotVisits62.json) fell by 8,091 across 24 sites,
from 106,096 to 98,005. None increased. The 379 states, command bank
hash, endpoint and sampled image matched every comparison back to
build 57, a total reduction of 38,187 visits. These counts do not
predict the change in elapsed time.

All 20 [gameplay routes](../build/test-results/native-frame-20261216/serial62.json) and 24 [map routes](../build/test-results/native-frame-20261216/serialmaps62.json)
passed on build 62. The [accounting comparison](../build/test-results/native-frame-20261216/singleAudit62.json)
covers 4,168 gameplay checks, 802 mixes and 8,457 displays. All
[10,608 lens calls](../build/test-results/native-frame-20261216/lensUnwinds62.json) ran directly. None unwound.
The [comparison against build 60](../build/test-results/native-frame-20261216/serialDelta62.json) matched all
44 sets of inputs, states, commands, audio, endpoints and sampled
images. The dispatcher recorded 158,895 fewer visits and no increases.
Relative to [build 57](../build/test-results/native-frame-20261216/singleAudit57.json), visits fell 24.2%.
This comparison uses the recorded texture clock in the paired control.
The independent release comparison and windowed timings are separate.

The following isolated measurements describe the individual changes.
* All 6,562 model fades ran directly in the movement test but
  all 1,117 shadow fades took the checked path. The [live root](../src/rendering/shadows/source_live_shadow_roots_tu15.cpp)
  reserves 0x110 bytes before 3D7E0 and uses another 0x50 by
  4BC76. The [test with that address](../build/test-results/native-frame-20261216/fade62red.json) reproduced
  the rejection. The [frame check](../src/rendering/native_tu15_fade_words.hpp) now admits
  precisely that additional address for the shadow caller. [GCC](../build/test-results/native-frame-20261216/fade62gcc.json),
  [Clang](../build/test-results/native-frame-20261216/fade62clang.json) and [sanitizer](../build/test-results/native-frame-20261216/fade62san.json)
  each matched all 576 calls, 31,260 instructions and 7,386 writes.

* The [player iterator](../src/physics/runtime/native_tu15_frame_player_walk.hpp) now takes a typed
  request for the active or linked list. The [Clang](../build/test-results/native-frame-20261216/playerPhysical62c.json),
  [GCC](../build/test-results/native-frame-20261216/playerPhysical62d.json) and [sanitizer](../build/test-results/native-frame-20261216/playerPhysical62e.json)
  tests each matched 576 original calls, 70,615 instructions, 9,137
  ordered stores and 4,718,592 bytes, including all tested flags.
  The 1,240 checks include 292 interruptions. The [seven caller
  tests](../build/test-results/native-frame-20261216/playerCall62final.json) and [three slot tests](../build/test-results/native-frame-20261216/walk62last/tests.log)
  passed. Eighteen call sites previously made 59,472 visits.
* The [hold query](../src/physics/runtime/native_tu15_frame_integer_queries.hpp) at 13F620 has six direct callers
  in 1EFD60. Four sites previously made 19,870 visits. The
  [GCC](../build/test-results/native-frame-20261216/hold62gcc.json), [Clang](../build/test-results/native-frame-20261216/hold62a.json) and
  [sanitizer](../build/test-results/native-frame-20261216/hold62san.json) runs each included 78 direct hold
  checks. The full query set covered 220 physical returns,
  2,580 original instructions and 268 ordered stores.
* Five particle allocation sites pass the pool and handle directly.
  They keep the original return read and reload after callbacks.
  The [allocator tests](../build/test-results/native-frame-20261216/datum62-summary.json) cover 5,207 comparisons
  in each configuration, including 981 guard and 981 observer
  interruptions. Successful calls saved 101 to 246 ns in isolation.
  A full pool ranged from 21 ns slower to 16 ns faster. The earlier
  30,117 visits indicate how often the path runs.
* [Vehicle section tests](../build/test-results/native-frame-20261216/skin62-index.json) matched 7,372,284
  selected vertices across 1,533 poses. Each changed pose keeps its
  own palette and only evaluates selected inputs until a full read.
  All 108 late full reads matched. The fixture avoided 77.37% of
  the eligible work, saving an equivalent 49.45 µs per display with
  GCC and 40.44 µs with Clang across the 757-display schedule.
* The [motion sensor test](../build/test-results/native-frame-20261216/sphere-check47/sensor62-index.json) read
  the current mask directly at exact texel or half-texel positions.
  All 5,554,176 eligible alpha samples per schedule matched. Elapsed
  savings at 64 pixels were 15.18 µs with GCC and 11.36 µs with
  Clang per updated view. An older Clang comparison against a scalar
  reference differed in the denormal flag on case 4 on both builds
  even with the new path disabled. Both section and mask timings
  measure isolated CPU work.

[Build 63](../build/test-results/native-frame-20261216/freeze63.json) pins 29,293 inputs, including 36 changes.
It keeps two calls to the first-person model code.
[Simulation history](../src/gameplay/multiplayer/multiplayer_runtime.cpp) and the display
can use different inputs. It removes the repeated argument setup
within the second call. These checks predate combined gameplay testing.
The [119 sanitizer tests](../build/test-results/native-frame-20261216/san63guards/tests.log) passed.
The [release and accounting audit](../build/test-results/native-frame-20261216/audit63.json) matched both
executables to the 29,293 inputs. The [first release run](../build/test-results/native-frame-20261216/frame63-first/tests.log)
passed 229 of 232 tests. The historical vehicle constraint and
phantom world captures were unavailable. The 52 MiB snapshot adoption
case exhausted its 60 MiB limit in that run and on [an isolated retry](../build/test-results/native-frame-20261216/frame63-second/tests.log).
The [same test executable](../build/test-results/native-frame-20261216/adoptProbe63.json) passed six standalone
runs and [one more CMake run](../build/test-results/native-frame-20261216/frame63/tests.log). The [recorded limits](../build/test-results/native-frame-20261216/adoption63.json)
show zero swap and 62,914,560 bytes in every attempt. Every run
reached that limit. Treat the result as intermittent.

In [four visible Zanzibar pairs](../build/test-results/native-frame-20261216/visible63.json) at 1920 × 1080, build 63
averaged **194.36 FPS** over 7,774 frames. The starting port averaged
**143.35 FPS** over 5,734 frames. Build 63 won all four pairs. Mean
frame time fell from 6.976 to 5.145 ms and p99 from 21.506 to 16.076 ms.
Frames above 16.67 ms fell from 428 to 52. The [window log](../build/test-results/native-frame-20261216/visible63-windows.json)
confirms all eight windows. The [load log](../build/test-results/native-frame-20261216/visible63-load.json) found no
competing builds or shader jobs in 138 samples. Mean GPU time changed
from 0.679 to 0.676 ms. A frame without a simulation step still took
3.894 ms on average and one with a step took 11.997 ms. These are
measurements of the starting and candidate builds on this machine. They do not establish
MCC performance or attribute the change to a single optimization.

The [four gameplay pairs](../build/test-results/native-frame-20261216/pilot63.json) agreed on the captured gameplay,
audio, commands, visibility order and image. The dynamic CPU input check
failed in movement, firing and effects. The [three accounting pairs](../build/test-results/native-frame-20261216/move63.json)
also failed this check. On movement the direct dispatcher visited
92,047 entries, down from 98,005 on build 62 and 136,192 on build 57.
Firing fell from 53,478 to 50,846 and Turf from 68,654 to 66,168 since
build 62. Keep this measurement separate from correctness acceptance.

[Repeated isolated runs](../build/test-results/native-frame-20261216/stream63isolated.json) produced different reuse counts
under identical settings. The cache requires the caller's floating-point
state and error value to cover the effects of the original arithmetic.
Check each result under the state present at its call. The reuse total
alone cannot establish that the inputs or results changed.

* [Direct display input](../src/physics/runtime/native_tu15_frame_first_person_models_kernel.hpp)
  still publishes five caller words. [Clang](../build/test-results/native-frame-20261216/display63final.json),
  [GCC](../build/test-results/native-frame-20261216/display63heldGcc.json) and [sanitizers](../build/test-results/native-frame-20261216/display63heldSan.json)
  matched all 216 comparisons. The 96 original 168DED runs covered
  eight empty-view exits, 4,956 instructions and 696 ordered stores.
  A [retained memory view](../build/test-results/native-frame-20261216/display63heldRed.json) could change a
  published argument without changing the write count. Verify the
  bytes again before use. Populated models require live draws.
* The [type callback](../src/physics/runtime/native_tu15_type_update.hpp)
  passes the device handle at 10DD5B through three real pushes to
  10B846. Keep the later reads at 10BDC2, 10BDCC and 10BDD7.
  The [release](../build/test-results/native-frame-20261216/type63extra/tests.log) and [sanitized](../build/test-results/native-frame-20261216/type63san/tests.log)
  tick tests each cover 264 comparisons including changed bytes,
  remapping and interrupted pushes. The [device reference](../build/test-results/native-frame-20261216/device63.json)
  matched 12,000 release and 2,400 sanitized cases including 2,555
  and 525 faults respectively. A wrong argument offset failed.
  This removes an argument read and retains the required dispatch.
* The [linear and angular phantom calls](../build/test-results/native-frame-20261216/sphere-check47/channel63-index.json)
  share current object fields at BE718 and BE72F. GCC and Clang with
  sanitizers checked 366 original cases and 16 resumptions. Eight
  stopped cases differ on the undefined auxiliary flag after a shift
  on both the existing literal path and the new path. The continuations
  agree. Require direct execution of both channels on movement.
* The [dynamic pose producer](../build/test-results/native-frame-20261216/skin63-index.json) uses a private vertex
  buffer for changed single-view CPU poses. Each accepted update or
  refusal computes its palette once. The [release](../build/test-results/native-frame-20261216/skin63-cmake/tests.log)
  and [sanitized](../build/test-results/native-frame-20261216/skin63-cmake-san/tests.log) suites passed all four
  cases. [Six mutations](../build/test-results/native-frame-20261216/skin63-checkb.json) were detected. An isolated
  117-corner test saved 214 ns per request under GCC and 294 ns under
  Clang. With unique vertices the GCC run cost an extra 6 ns.
* The [46 accounting checks](../build/test-results/native-frame-20261216/controls63pin.log) include a real memory
  view over a 12-byte packet, an overlapping view rejected before the
  copy and a single field read. Count grants and copied data separately.

### Direct calls under test for build 64

[Build 64](../build/test-results/native-frame-20261216/freeze64.json) pins 29,307 inputs, including 36 changes
from build 63. The [syntax checks](../build/test-results/native-frame-20261216/updates64syntax4.json) and
[48 accounting tests](../build/test-results/native-frame-20261216/controls64final.log) include the corrected
sibling imports in the isolated preparation pass. The [release](../build/test-results/native-frame-20261216/sphere-check47/update64-wrappers-release2.json)
and [sanitized](../build/test-results/native-frame-20261216/sphere-check47/update64-wrappers-san1.json) checks
exercise the actual four update wrappers with their private leaves
replaced by test probes. Each rejects all four wrong target and
observation-site changes. The live comparisons still need to verify
which paths run.

* Give the machine, device, death and damage update callers a typed
  entry to their existing child. The binding requires the selected
  source hash, private entry, dispatch case and exact child call. Keep
  the World and floating-point scopes at the call and preserve the
  original return and stop state. Unselected callers keep their existing
  path. [GCC checked all five affected units](../build/test-results/native-frame-20261216/updates64syntax3.json).
  The [release](../build/test-results/native-frame-20261216/type64fault/tests.log) and [sanitized](../build/test-results/native-frame-20261216/type64faultSan/tests.log)
  tests compare 1,024 calls per configuration across four rounding
  modes. Of those, 512 stop before a write and 256 stop after it.
  Compare the destination bytes as well as registers and flags.
* The existing [death child](../build/test-results/native-frame-20261216/death64.json) matched 768 cases including
  432 faults, 8,156 ordered stores and 1,353 child calls in each build.
  The [damage reference](../build/test-results/native-frame-20261216/dmg64rel.json) and [sanitized run](../build/test-results/native-frame-20261216/dmg64san.json)
  cover 96 original cases, 6,368 instructions and 1,216 ordered stores.
  The [device checks](../build/test-results/native-frame-20261216/device63-64.json) matched 12,000 release cases and
  2,400 sanitizer cases, including 2,555 and 525 faults respectively.
  These child tests complement the [48 accounting checks](../build/test-results/native-frame-20261216/controls64updates.log)
  and [independent service counts](../build/test-results/native-frame-20261216/controls64services.log). Verify the
  new caller selection in live play.
* [Three inverse transforms](../build/test-results/native-frame-20261216/sphere-check47/inverse64-index.json) at
  1DC362, 1E13ED and 1E1411 enter 144090 directly. The 1,236 cases
  include 281 interruptions. Twelve raw stops in the forced literal
  comparison retain the inherited ESP difference at PUSH EDI. Keep
  that difference separate from the matching ordinary calls.
* At 30A020, use the original x87 memory arithmetic for subtraction and
  multiplication. An intermediate load changed four status results
  and the sign of ten temporary NaN writes. Final memory masked these
  differences. The [original replay](../build/test-results/native-frame-20261216/mopp64-original.json) now matches
  all 24 cases, including write order and preimages. Preserve the
  [earlier failing case](../build/test-results/native-frame-20261216/mopp64-legacy20.json). The [controls](../build/test-results/native-frame-20261216/mopp64-control.json)
  cover 8,000 release cases with 324,736 stores and 500 faults, 1,600
  sanitized cases, and all 14 deliberate changes were detected.
  The [retained reference](../build/test-results/native-frame-20261216/mopp64-sse-original.json) also swapped
  two NaN operands under Clang. [Eight explicit operations](../build/test-results/native-frame-20261216/mopp64-sse-fixed.json)
  preserve the selected operand order. The [repeated controls](../build/test-results/native-frame-20261216/mopp64-control-final.json)
  pass after both corrections.
* At 1F262E the instance query can supply nine arguments directly.
  The [release](../build/test-results/native-frame-20261216/query64-release.json) and [sanitized](../build/test-results/native-frame-20261216/query64-san.json)
  checks include 696 paired calls, 504 interrupted prefixes and 19
  disabled modes. The [owner test](../build/test-results/native-frame-20261216/query64-owner.json) checked 20,000
  cases, 3,958,312 ordered stores and 4,446 faults.
* The [presented object reader](../build/test-results/native-frame-20261216/pose64-index.json) reuses one ordinary
  page only during its current lookup. Reacquire after count and guard
  callbacks. [Stale reads](../build/test-results/native-frame-20261216/pose64-order-gcc.json) of the header size,
  cache token and next row each failed the test. The [Lockout fixture](../build/test-results/native-frame-20261216/pose64-shadow.json)
  agreed across the two producers and three checked paths against
  build 63 libraries. A [separate resource directory experiment](../build/test-results/native-frame-20261216/resource64-real.json)
  saved less than 4 µs per construction. Leave that path unchanged.

### Dynamic model verification for build 65

[Build 65](../build/test-results/native-frame-20261216/freeze65.json) pins 29,308 inputs with 40 changes since 63, including the build 64 changes. The new [pose check](../src/gameplay/objects/dynamic_cpu_pose_audit.hpp)
runs a separate cache on the original construction path with the same
floating-point and error state for each request. Compare the decision,
published identifier, full vertex and palette bytes, arithmetic status
and error value. Across processes compare the ordered input and output
hashes. Count reuse within each process. The [release](../build/test-results/native-frame-20261216/skin65audit/tests.log)
and [sanitized](../build/test-results/native-frame-20261216/skin65auditSan/tests.log) tests passed, including a corrupted
publication and four rounding modes. All [49 accounting checks](../build/test-results/native-frame-20261216/controls65audit.log)
passed. This verification is disabled in timing runs.

The [release](../build/test-results/native-frame-20261216/frame65.json) and
[accounting executable](../build/test-results/native-frame-20261216/account65.json) both match
[the same 29,308 files](../build/test-results/native-frame-20261216/audit65.json). The selected launcher
runtime, inventory and qualification are unchanged. The
[release suite](../build/test-results/native-frame-20261216/frame65/tests.log) passed 231 checks, including
snapshot adoption on the first attempt. Two historical vehicle and
phantom captures remain unavailable. The [sanitizer suite](../build/test-results/native-frame-20261216/san65guards/tests.log)
passed all 119 checks under Clang with address and undefined behavior
sanitizers. The [instrumented ownership list](../build/test-results/native-frame-20261216/storeManifest65.json)
is tied to the accounting executable's hash.

The [isolated scene replay](../build/test-results/native-frame-20261216/poseGate65c.json) linked the new scene unit
against the audited 63 archives. The factory and candidate agreed at
every request under each thread's own incoming state. Both processes
agreed on every input and output byte in the ordered comparison, as
well as the gameplay, visibility, command, camera, audio and image checks.
The older engine lacks all three new direct caller groups in movement.
The three groups are checked below in the full build.

| Route | Requests per process | Repeated poses | Reuses in serial / isolated | Vertices per process |
| --- | ---: | ---: | ---: | ---: |
| Movement | 19,431 | 17,364 | 15,034 / 16,974 | 2,212,434 |
| Firing | 13,494 | 11,750 | 10,415 / 3,524 | 1,418,826 |
| Effects | 4,461 | 4,172 | 3,846 / 3,524 | 408,780 |
| Split | 0 | 0 | 0 / 0 | 0 |

All 8,226 repeated requests declined on the isolated firing run differed
in x87 status. The serial firing run declined 1,335, including 1,007
status differences and 328 error value differences. Keep the arithmetic
checks in both paths.

### Results on build 65 and changes in build 66

The [65 verification replay](../build/test-results/native-frame-20261216/pilot65.json) compared 680 states across
movement, firing, effects and split screen. Both processes agreed on
the ordered inputs and outputs for 37,386 pose requests and 4,040,040
vertices per side. Each agreed with its local factory, including the
reuse decision, error state and arithmetic status. All 12,234 selected
update calls and 5,538 inverse transforms ran directly. **Both 65 pilots
failed the movement coverage check.** None of 231 moving instance
queries used the direct path. Keep the same activation check for 66.

The [accounting pilot](../build/test-results/native-frame-20261216/move65.json) matched 911 state checks with
cache-clock playback. The [cross-build comparison](../build/test-results/native-frame-20261216/cohort65pilot.json)
matches the isolated state, endpoint, ordered banks, audio if requested
and sampled images to 63. Its internal pose comparison had failed on
63. These are diagnostic call counts. They exclude startup and do not
establish speed or acceptance.

| Route | Dispatches on 63 | Dispatches on 65 | Fewer |
| --- | ---: | ---: | ---: |
| Zanzibar movement | 92,047 | 83,933 | 8,114 |
| Firing | 50,846 | 46,814 | 4,032 |
| Turf | 66,168 | 62,859 | 3,309 |

[Movement since 57](../build/test-results/native-frame-20261216/pilotVisits65.json) removed 52,259 visits
from 136,192. On 65, 5,730 updates and 2,444 inverses were direct.
The process counters exceed the dispatch reductions by 58 updates
and two inverses. Compare identical measurement intervals directly.
The seven measured edges together account for the 8,114 reduction.

[Build 66](../build/test-results/native-frame-20261216/freeze66.json) freezes 29,317 files, with 38 changes from
65. The [49 checks](../build/test-results/native-frame-20261216/controls66control.log) passed. Verify these
changes together in the two builds.

* The virtual method at 461F5C and the absolute-value mask at 461950
  share a partially mapped image page. The [first trace](../build/test-results/native-frame-20261216/query65reason.json)
  counted only 122 of the 231 diagnostic lines, so it cannot explain
  every refusal. The [counted replay](../build/test-results/native-frame-20261216/query66probe.json) matched all
  231. Both whole-page lookups failed every time, while the 4-byte and
  16-byte fields were accessible. Check their ranges, then read the
  slot and mask in their original order. All 2,079 argument reads went
  directly through the native packet. Across 757 frames the per-frame
  draw counts and final image matched the release. The [release](../build/test-results/native-frame-20261216/query66release.json)
  and [sanitizer](../build/test-results/native-frame-20261216/query66san.json) tests each passed 711 cases with
  504 stops and 19 disabled modes. They cover the original slot bytes,
  adjacent owners, split fields and missing final bytes.
* The [shadow replay](../build/test-results/native-frame-20261216/groupLengths65.json) used 8,500 stack write
  windows for 81,447 rejections. Exactly 72,947 were subsequent visits
  within a window. Each object still needs its own test. Borrow the
  validated addresses of the current frame, view, epoch, pool and
  auxiliary rows until the walk ends, the policy changes or a callback
  or other store intervenes. Read their values again for each object.
  [28 cases and six fault injections](../build/test-results/native-frame-20261216/lease66mutants.json) include
  view and pool remounts. The [weighted component estimate](../build/test-results/native-frame-20261216/lease66weights.json)
  is 5.8–7.1 µs saved per display with [GCC](../build/test-results/native-frame-20261216/lease66e.json) and
  [Clang](../build/test-results/native-frame-20261216/lease66d.json). Singletons cost more. This estimate uses
  the measured group sizes and isolated CPU costs.
* [Eight readers](../build/test-results/native-frame-20261216/marker66-render.json) now distinguish individual
  scalar copies, raw loads and grants. The 28 cases produced 81 scalar
  events, 13 raw reads and 33 grants. With the accounting probes off,
  the compiled wrappers are identical to 65. Check live dispatches for
  reads outside the first block and grants with no subsequent copy.
* The [model collection diagnostic](../build/test-results/native-frame-20261216/collection65.json) and
  [widget split](../build/test-results/native-frame-20261216/widget65.json) both matched the 757-frame route and
  final image. In 1,187 main cases with active markers and no widgets,
  D7230 took 2.65 ms over the entire route and 41970 still ran 1,187
  times. Keep the existing ordering. Skipping D7230 in those cases
  could save at most 3.5 µs per display on this run.
* Five callers of BCDF0 accounted for 1,693 visits during movement
  and 24,864 across the [build 62 sample](../build/test-results/native-frame-20261216/sphere-check47/body66-index.json).
  The new transfer covers seats, vehicles, weapons, placements and
  effects. The focused tests compared four paths on 200 complete
  cases, 65 instruction stops and 35 missing reads. They recorded
  308 ordered saves and 511 refusals without side effects. At the
  traced stop before BCE3D the original flags read 0212 and both
  checked implementations read 0202. The preceding shift leaves AF
  undefined and the following TEST replaces it. Keep the observed
  path checked and the differing stop visible.
* Three audio callers share 14DD70. The [GCC](../build/test-results/native-frame-20261216/portal66-gcc.json),
  [Clang](../build/test-results/native-frame-20261216/portal66-clang.json) and [sanitizer](../build/test-results/native-frame-20261216/portal66-san.json)
  checks each compared 594 executions. Each site accepted 44, with
  114 interruptions across the sites. [21 disabled configurations](../build/test-results/native-frame-20261216/portal66-controls.json)
  and six deliberate errors tested the controls. The movement replay
  has no audio. Check activation separately on the sound routes.
  [Component timings](../build/test-results/native-frame-20261216/portal66-timing.json) exclude frame delivery.

[Release 66](../build/test-results/native-frame-20261216/frame66.json) and [accounting 66](../build/test-results/native-frame-20261216/account66.json)
[matched](../build/test-results/native-frame-20261216/audit66.json) the 29,317 frozen inputs. The selected
engine, inventory and qualification retained their hashes. The first
[test filter](../build/test-results/native-frame-20261216/frame66-filter/tests.log) exceeded CTest’s group
limit before any test started. Spelling out the new test names kept
the executable identical. [236 tests passed](../build/test-results/native-frame-20261216/frame66/tests.log)
including the 52 MiB snapshot adoption. Vehicle constraint cleanup
and phantom world still lack their historical captures. All
[124 sanitizer tests](../build/test-results/native-frame-20261216/san66guards/tests.log) passed and their
[private build](../build/test-results/native-frame-20261216/san66guards/report.json) was removed.

The [consecutive animation trace](../build/test-results/native-frame-20261216/descPairs66.json) uses the same
build with one instrumented World unit. It matches the movement draw
counts and endpoint image at tick 380. Of 17,622 successful descriptor
lookups previously counted on [65](../build/test-results/native-frame-20261216/move65.json), the two relevant
sequences are also present on 66. Frame position to clamp had 1,912
consecutive matches and clamp to event checking had 4,515. The
descriptor, key, owner, node, cursor and save count matched in each
pair. Four writes intervened in the first sequence and six or seven
in the second. These matches alone do not permit caching across writes
or resource callbacks.

The [movement, firing, effects and split checks](../build/test-results/native-frame-20261216/pilot66.json)
all passed, including the pose stream comparison that failed in 63.
The [four pairs](../build/test-results/native-frame-20261216/pilot-results66.json) matched 680 gameplay
comparisons over 1,140 isolated displays. Of 37,386 pose requests
with 4,040,040 vertices, 23,588 reused a result covering 2,289,492
vertices. All 238 instance queries delivered their nine arguments.
The five body-query sites used 4,685 direct calls and 9,370 saves.
Two additional requests during firing took the policy fallback.
The comparison includes startup counters and no audio-enabled routes.

[The three instrumented pairs](../build/test-results/native-frame-20261216/cohort66pilot.json) matched 911
state checks, endpoints, ordered command banks and sampled images
across movement, firing and Turf. The isolated loops recorded
3,816,234 entries with zero translated statements and no unwinds.
[Dispatch visits](../build/test-results/native-frame-20261216/moveDispatch66.json) fell from 193,606 to
189,534 over the same intervals. Of the [1,905 visits removed on
movement](../build/test-results/native-frame-20261216/pilotVisits66.json), 1,676 were from the five body
queries and 229 from the instance call. No measured site increased
on movement. The process counters above have a longer lifetime.

| Route | Build 65 visits | Build 66 visits | Fewer |
| --- | ---: | ---: | ---: |
| Zanzibar movement | 83,933 | 82,028 | 1,905 |
| Firing | 46,814 | 45,621 | 1,193 |
| Turf | 62,859 | 61,885 | 974 |

The [shadow fields control](../build/test-results/native-frame-20261216/leaseLive66.json) used the same
release for both passes. With reuse disabled it reported zero reused
field addresses. With reuse enabled all 72,947 later visits borrowed
the validated addresses. Both ran 81,447 tests, made 2,036,175 logical
stack stores and matched the FP counts, receiver groups, draw counts
on all 757 displays and the tick 380 image.


[The independent comparison](../build/test-results/native-frame-20261216/controlCoverage66.json) on build 66
covered all 44 routes against the checked execution path. Measured
dispatcher visits fell from 10,278,752 to 1,037,052. The checked
control ran 51,060,184 translated statements. The native run had
zero. Both recorded 9,488 service entries. This comparison switches
execution modes. The earlier-build comparison below holds the mode
constant. Neither comparison measures speed.

[All 44 pairs](../build/test-results/native-frame-20261216/singleAudit66.json) passed with instrumentation
on both sides. The [shared dispatcher](../build/test-results/native-frame-20261216/serialDelta66.json)
received 1,037,052 visits, down 13.21% from build 62. The per-route
comparison found no increases at individual sites. The comparison
includes the same 4,168 gameplay checks, 802 audio mixes and 8,457
isolated displays. The [44 process totals](../build/test-results/native-frame-20261216/usages66.json)
include startup. They record 108,041 pose reuses for 11,445,396 of
18,818,520 requested vertices. All 8,970 distance calls and 1,297
instance queries used the direct path.

The body queries used 28,982 direct calls out of 28,987 attempts.
Two in firing, two in split firing and one on Backwash retained
the checked path. The [private diagnostic](../build/test-results/native-frame-20261216/refusalWorld66.json)
measured a live store observer at 17A45C for both firing exceptions
and the Backwash exception. The [selected caller](../build/test-results/native-frame-20261216/body66-observer.json)
requires the weapon effect collector to receive the pushes in
order. The diagnostic records observer presence. Its identity follows
from the caller. Split firing was counted without this diagnostic.

**Build 67**

[The frozen inputs](../build/test-results/native-frame-20261216/freeze67.json) include 28 changed or added files. The [126 sanitizer tests](../build/test-results/native-frame-20261216/san67guards/tests.log)
passed, including acceleration, channel position and instance lookup.
The [test runner](../build/test-results/native-frame-20261216/san67guards/report.json) removed its temporary build. The
[accounting executable](../build/test-results/native-frame-20261216/account67.json) also passed the
[29,324-file audit](../build/test-results/native-frame-20261216/audit67accountOnly.json) against the frozen
inputs. Its [owner inventory](../build/test-results/native-frame-20261216/storeManifest67.json) covers 11,397
entries in 269 linked units.

[The release and accounting audits](../build/test-results/native-frame-20261216/audit67.json) agree on
all 29,324 frozen files. The [first release run](../build/test-results/native-frame-20261216/frame67-first/tests.log)
passed 237 of 240 checks. Two historical captures were unavailable.
The 52 MiB snapshot adoption test reached its 60 MiB limit and
was stopped. [The identical executable](../build/test-results/native-frame-20261216/adoption67.json) passed
the same check in isolation. [Eight more attempts](../build/test-results/native-frame-20261216/adoptProbe67.json)
passed without changing the memory or swap limits. That leaves a
repeatability issue in the constrained test.

* [The island trial](../build/test-results/native-frame-20261216/islandProbe66c.json) tested the two nested
  304350 callers in a private build of the World unit, with the rest
  from 66. The island entry stack identifies the 2F36F0 key array
  and the 1F6D10 child frame. Check the packet, execution depth and
  live memory again before the call. The process used the native
  path for 986 island and 231 other instance queries, with 10,953
  typed argument reads, no refusals and the same movement draws and
  final image. These totals include startup. [GCC](../build/test-results/native-frame-20261216/island67release.json)
  and [Clang with sanitizers](../build/test-results/native-frame-20261216/island67san.json) each passed 787
  comparisons, including 504 stops. Disabling the island branch
  excluded exactly four direct calls and 36 reads. The ordinary
  branch was still active.
* At 17DE60 → BCDF0 the empty hook needs no floating-point save.
  The two unobserved saves use the existing callback-free writer,
  falling back before any refused write. [The paired test](../build/test-results/native-frame-20261216/held67-checked.json)
  matched 1,102,628 bytes across 1,120 cases, with 768 accepted
  stores, 144 refusals, 448 observer records and 128 exceptions.
  [Sanitizers](../build/test-results/native-frame-20261216/held67-sanitized.json) covered the body, observers
  and continuations. An extra [format check](../build/test-results/native-frame-20261216/held67-format.json)
  also fails on unchanged 66 before it reaches either edited header.
  It reports a second specialization of the unit-view reset source.
* [The acceleration change](../build/test-results/native-frame-20261216/sphere-check47/accel67-index.json)
  sends the vector from 1D723A through the live setter. It rechecks
  the body, island, method and permissions at the call. The tests
  cover 416 completions, 108 interrupted executions and 11 missing
  inputs. Of 186 attempts, 90 took the direct path and made 1,890
  stores. All 35 disabled configurations and eight deliberate errors
  were detected. Five trace stops after the original shift by five
  show 0256 on Xbox instructions and 0246 in both checked builds.
  The shift leaves AF undefined and the next TEST replaces it.
  The traced path stays checked. All final packets agreed.
  The median CPU saving in the isolated test was 402 ns with GCC
  and 407 ns with Clang over 48 pairs each. Count calls at 1D723A
  separately from the earlier motion-type test at 1D721C. Two
  intervening branches can skip the call.
  [Nine boundary placements](../build/test-results/native-frame-20261216/sphere-check47/accel67-edges.json)
  ran directly. All 20 aliases stayed checked.
* At 10DE40 the empty hook skips floating-point saves around object
  type queries. [GCC](../build/test-results/native-frame-20261216/type67-direct.json) and [Clang with sanitizers](../build/test-results/native-frame-20261216/type67-clangsan.json)
  returned the same packets in 1,408 cases, including 280 exceptions,
  3,872 observer packets, 6,412 direct writes and 2,308 refusals.
  [The installed sequence](../build/test-results/native-frame-20261216/type67-installed.json) also matched all
  24 sites. The [older text check](../build/test-results/native-frame-20261216/type67-order.json) loses the
  branch label at the first pair of pops on unmodified 66. Its
  failure precedes the new hook.
* At 1E11B0 the port can now identify the empty marker callback.
  [The installed path](../build/test-results/native-frame-20261216/marker67-installed-physical.json)
  matched 20,200 comparisons including 12,312 source calls, 116,040
  packets before memory access and 1,760 remaps. The 3,456 forced
  reference runs checked that the reference was reachable. They
  exclude packet comparison. [Clang with sanitizers](../build/test-results/native-frame-20261216/marker67-physical-clang-physical.json)
  passed 7,888 comparisons on 1,824 paths.
* [Movement through tick 380](../build/test-results/native-frame-20261216/descPairs66.json) repeated the
  same animation descriptor and key 1,912 times from the fraction
  calculation to the clamp and 4,515 times from the clamp to event
  selection. Reuse the answer to 1E3150 within that chain only.
  Verify the stack, descriptor, target and event spans before the
  first direct write. Keep the checked path for observers, aliases,
  faults detected at entry and the reference switches.
  [GCC](../build/test-results/native-frame-20261216/channel67checked.json) and [Clang with sanitizers](../build/test-results/native-frame-20261216/channel67current.json)
  matched 488 comparisons each and all 32 controls. The original
  instructions covered 128 inputs and 4,008 ordered stores. The
  direct fixture reused 208 of 352 requests and preserved 4,394
  logical writes, including eight interrupted calls. Measure actual
  reuse and refusals across the whole replay suite.
* [The three accounting pairs](../build/test-results/native-frame-20261216/move67.json) matched
  movement, firing and Turf. Movement reused 6,427 of 10,942
  descriptor results, firing 2,927 of 5,075 and Turf 736 of 1,472.
  The admitted chains had no refusals or faults. These are process
  counters, including startup. All [5,165 acceleration predictions](../build/test-results/native-frame-20261216/sphere-check47/accel67-move66-67.json)
  used the direct path across 911 steps.
* Within [the measured movement interval](../build/test-results/native-frame-20261216/pilotVisits67.json),
  dispatcher visits fell from 82,028 to 76,499. The reduction came
  from 2,652 acceleration calls, 1,901 clamps and 976 instance
  queries. [The raw call sites](../build/test-results/native-frame-20261216/shapeJump68.json) confirm
  that all three fell to zero. The flag on 1CE948 identifies a
  tail call. No other counted
  route increased. The animation reuse and dispatcher totals overlap
  and cover different intervals.
* [The first release checks](../build/test-results/native-frame-20261216/pilot-results67.json) matched 680
  gameplay states and 1,140 displays in four replays. [The accounting
  comparison](../build/test-results/native-frame-20261216/cohort67pilot.json) matched all three routes to 66
  and removed 9,152 dispatcher visits. All [24 additional map
  replays](../build/test-results/native-frame-20261216/serialmaps67.json) also passed.
* [Both accounting runs](../build/test-results/native-frame-20261216/serial67.json) matched in all 44 cases,
  covering 4,168 gameplay checks, 802 mixes and 8,457 displays.
  The [dispatcher audit](../build/test-results/native-frame-20261216/serialDispatch67.json) recorded 870,441
  returns, 124,032 entries and 14,602 tails on 1,097 routes.
  [The host readers](../build/test-results/native-frame-20261216/hostGP67.json) still cover all 244,261
  possible register uses. [Sixteen counterexamples](../build/test-results/native-frame-20261216/hostGP67checks.json)
  failed the check as intended. The [process counters](../build/test-results/native-frame-20261216/usages67.json)
  include 50,687 reused animation results out of 91,906 requests.
  The difference of 27,977 dispatcher visits against build 66
  measures the frame loops alone. These counts overlap.
* [Rerunning the six acceleration cases](../build/test-results/native-frame-20261216/accelBefore66.json)
  with counters at entry, exit and shutdown found exactly seven
  calls before measurement. Elongation contributed two and the
  other five cases one each. No further calls came after the
  loop. [All 44 pairs reconcile](../build/test-results/native-frame-20261216/accelVs67.json) to the original
  13,488 predictors and 14,072 linear setters. Build 67 performs
  the same work directly, eliminating 13,481 dispatcher visits
  at 1D723A within the loops.
* [All 1,097 stack routes](../build/test-results/native-frame-20261216/stack67-closure.json) reconcile to
  615 first-block signatures, 2,031,223 scalar reads and 162,969
  provider or wider accesses. There were 30,820 grants including
  7,259 output alias checks. Classification still leaves argument
  transport to remove, including 25,160 reads of object, name
  and output pointers at 11E490 and 22,920 initial reads at 130EB0.
* [The 20 standard scenarios](../build/test-results/native-frame-20261216/reach67.json) and [24 additional
  maps](../build/test-results/native-frame-20261216/mapreach67.json) passed against the checked release.
  [All 446 measured boundary owners](../build/test-results/native-frame-20261216/boundaries67.json) matched
  the compiled inventory. The [paired checks](../build/test-results/native-frame-20261216/controlCoverage67.json)
  covered 62,731 pair returns and 1,819,199 caller bytes. The
  [12 direct counters](../build/test-results/native-frame-20261216/callerProof67.json) agreed between runs
  and were zero with those callers disabled.

**Changes after the build 67 freeze**

* The renderer now passes ownership of the queued raw shadow, hologram
  and light uploads to their single consumer. Each native material is
  completed directly in one local slot. [Ordered CPU comparisons](../build/test-results/native-frame-20261216/order68.json)
  measured a paired saving of 3.02 µs for 25 captured Lockout ranges
  and 5.50 µs for a synthetic mix of 41. [GCC and Clang](../build/test-results/native-frame-20261216/queue68-installed.json)
  validated 3,240 payloads per run with nested calls, faults and
  rejected spans. All three [deliberate changes](../build/test-results/native-frame-20261216/queue68-private.json)
  failed the permanent regression check. The measurements end at the
  CPU upload interface.
* The 30B952 collision call can pass its variables, program and
  bounds to 30AA70 in native fields. Consume them once so a
  recursive call cannot inherit the root. Check aliases, observers,
  stack permissions and the first opcode before taking this path.
  Preserve all 14 writes. [GCC](../build/test-results/native-frame-20261216/program68release.json) and
  [Clang with sanitizers](../build/test-results/native-frame-20261216/program68sanitize.json) each matched
  280 comparisons and 22 controls. Of 132 direct entries, 116
  intentionally stopped at the next boundary and 16 returned.
  Unmodified Xbox instructions ran on 128 inputs with 4,224 ordered
  stores. The [earlier timing fixture](../build/test-results/native-frame-20261216/program68g.json) saved a
  median 63 ns in 16 pairs on the empty return, excluding World
  lookup. This does not measure a live frame. [All 49 accounting
  tests](../build/test-results/native-frame-20261216/ray68controls.json) passed. Measure activation on the
  combined build.
* [The model cache change](../build/test-results/native-frame-20261216/cache68installed.json) keeps the first
  frame check at 4B5D0. If the observer only verifies membership of
  this frame and the LOD byte is an ordinary page read, the next two
  checks have identical inputs. Keep all three for other observers
  and checked reads. Reuse table addresses at 3DDD0 and the final
  stamp only until a callback or write could intervene.
  [Two private runs](../build/test-results/native-frame-20261216/cache68live2.json) rebuilt six consumers
  against the accounting build of 67. Each finished 757 displays at
  tick 380 with the same draw counts, image and model-store counts.
  The change saved 65,700 frame checks in 32,850 resident contexts
  and 128,003 table reads. The counts include setup. [GCC](../build/test-results/native-frame-20261216/cache68finalgcc.json)
  and [Clang with sanitizers](../build/test-results/native-frame-20261216/cache68finalsan.json) also checked
  stale frames, table rebinds and missing pages. [849 original cases](../build/test-results/native-frame-20261216/cache68finalfixtures.json)
  matched 16,514,683 words. The direct sequence saved a median
  [4.45 ns with GCC](../build/test-results/native-frame-20261216/cache68bench4.json) and
  [2.05 ns with Clang](../build/test-results/native-frame-20261216/cache68bench4clang.json) in 20 pairs.
  Clang's generic reader took 4.53 ns longer. These are component
  timings. [50 accounting checks](../build/test-results/native-frame-20261216/cache68ctrl.json) passed.
* Display writes on a private physical page can use the committed
  owner again after validation. The stored page permissions stay
  unchanged. A missing claim, stale owner, observer or protected byte
  still requires the original checks. [The private comparison](../build/test-results/native-frame-20261216/staged68-live.json)
  on 67 recorded 1,632,403 more writes through the pinned page in
  757 displays. Ordered field events, private and shared byte counts,
  draw order and the final image matched. Across 300 displays of each
  kind, the placement code used an average of 50.38 µs less CPU time
  without a step and 68.79 µs less with a step. Both processes ran
  alongside other tests. These figures describe the placement code.
  [The installed changes](../build/test-results/native-frame-20261216/staged68-index.md) also cover aliases,
  protections, owner replacement and stores spanning a page boundary.
* [A movement trace](../build/test-results/native-frame-20261216/shape68groups.json) recorded 23,414 shape
  keys at 1F6FBA. The [original jump table](../build/test-results/native-frame-20261216/shapeJump68.json)
  selects 1F7711 for the 22,197 kind-one keys and 1F77A7 for
  1,217 kind-two keys. The previous comments had the wrong
  numbering. The runtime already read the table. Keep reading the
  live targets and every applicable surface flag. Share the table
  for non-breakable groups only when the saved words, backing and
  frame are safe. Any other case starts the ordinary loop before
  the first child write.
  [GCC](../build/test-results/native-frame-20261216/shapeTrial68gcc.json) and [Clang with sanitizers](../build/test-results/native-frame-20261216/shapeTrial68clang.json)
  matched 1,190 pairs each, including 774 interrupted paths, and
  14 reference controls. The 64 original inputs reached 15,721
  instructions and 1,712 ordered stores. The [GCC](../build/test-results/native-frame-20261216/shapeBench68gcc.json)
  and [Clang](../build/test-results/native-frame-20261216/shapeBench68clang.json) focused five-key comparisons
  saved a median 196 and 159 ns per group. At two keys GCC saved
  29 ns and Clang was even. [The 50 accounting tests](../build/test-results/native-frame-20261216/shape68ctrl.json)
  passed with the added counters. Check live admissions in the
  integrated build.
* Snapshot adoption compared the same complete allocation twice
  when it already belonged to the requested backing. Check lengths
  and all bytes once in that case. Keep the second comparison for
  distinct owners. The [constrained tests](../build/test-results/native-frame-20261216/adopt68-variants.json)
  covered a stale or overlapping owner and mismatches at the start,
  middle and end. The alternative sparse allocator in the report
  remains a private experiment. All variants reached the 60 MiB
  ceiling.
* A [private per-view lighting comparison](../build/test-results/native-frame-20261216/geometry-bind68-live-index.json)
  on 67 completed 115,626 of 124,540 eligible slots directly.
  Only 15,098 of those could reuse an exact result. Recomputing
  every accepted slot for verification matched all 379 gameplay
  checks, 757 displays, upload totals and the final image.
* [Aim target selection](../build/test-results/native-frame-20261216/aim68/final/index.json) now shares a
  validated frame only for rejected terminal roots. Candidates
  and siblings follow the checked path. The Xbox comparison
  covered 80 inputs and 34,112 writes. GCC and sanitized Clang
  matched 672 paired searches, including 176 interruptions.
  With two candidates among 81 roots, median CPU time per search
  fell from 22.13 to 3.10 µs on GCC and from 23.76 to 3.64 µs
  on Clang. Checking every root cost an extra 0.64 and 2.28 µs
  respectively in paired medians. Check actual admission in
  the next live run. [All 51 accounting tests](../build/test-results/native-frame-20261216/aim68ctrl.json)
  passed with this change.
* [Direct view lighting](../build/test-results/native-frame-20261216/geometry-bind68-direct-final-private.json)
  now uses an already selected pipeline only for stable bindings.
  Re-evaluate the light with the current switches and brightness,
  then update changed constants. A private comparison on build 67
  recompleted 115,626 direct selections out of 124,540 eligible
  slots. All 435,438 pipeline and material selections, 885,441
  ordered writes (196,970,832 bytes), 379 gameplay checks, 757
  displays and the final image matched. The isolated CPU saving
  was 5.97 µs with GCC and 6.45 µs with Clang per display in a
  synthetic replay of measured branch counts. Looking for exact
  previous results was slower. The integrated queue changes still
  require a combined live check.
* [Paired marker transforms](../build/test-results/native-frame-20261216/reset68index.json) at 16B6B2 share
  the frame and constant views. Each quaternion and position still
  comes from its own current record. GCC and sanitized Clang each
  passed 560 comparisons, including 80 faults and 20 separate
  reference controls. A private [store trace](../build/test-results/native-frame-20261216/reset68writes.json)
  matched 8,064 ordered stores across 192 physical Xbox cases.
  [GCC on the combined checkout](../build/test-results/native-frame-20261216/reset68working.json) and
  [51 accounting tests](../build/test-results/native-frame-20261216/reset68ctrl.json) passed. Verify the two
  144CB3 calls per pair are gone on the live path.
* [The attachment iterator](../build/test-results/native-frame-20261216/iterator68/implementation.json)
  can enter 1E5250 directly at 1D3FB6. Keep each lookup, including
  the call that reports the end. [GCC](../build/test-results/native-frame-20261216/iterator68/standalone-release.json)
  and [sanitized Clang](../build/test-results/native-frame-20261216/iterator68/standalone-sanitized.json) matched
  872 comparisons each, including 66 stops, plus 320 stale-cursor
  refusals and 24 controls. All 160 physical caller exits and 8,318
  original writes matched. The host sets AF differently on the
  intermediate SHL at 1D3FA3, where x86 leaves AF undefined. INC
  replaces it before use. Replaying from the physical child entry
  matched every return flag. [51 accounting checks](../build/test-results/native-frame-20261216/rec68ctrl.json)
  passed.
* [The Linux buffer experiment](../build/test-results/native-frame-20261216/sparse68-live.json) on 67 found
  1,025 resident pages for each of the display and command buffers
  at retirement. Opting out of huge pages for the sparse projection
  reduced those samples to 112 and 43 pages. The ordered frame
  counts, 757 displays, 379 commands and final image matched. The
  measured CPU difference was inconclusive. The [installed policy](../build/test-results/native-frame-20261216/sparseApplied68.json)
  is narrower. It applies at growth to large, contiguous, aligned
  physical allocations only. [GCC](../build/test-results/native-frame-20261216/sparse68-gcc.json) and
  [sanitized Clang](../build/test-results/native-frame-20261216/sparse68-asan.json) checked allocation and
  advice failures and the ordinary allocator. Four complete adoptions
  passed with the same 60 MiB ceiling. All four reached the ceiling.

**Build 68**

[The frozen inputs](../build/test-results/native-frame-20261216/freeze68.json) include 54 changes since 67.
[The release and accounting audit](../build/test-results/native-frame-20261216/audit68.json) matched both
executables to the same 29,342 inputs used by the guard tests. The
[release suite](../build/test-results/native-frame-20261216/frame68/tests.log) passed 250 tests. Vehicle
constraint cleanup and phantom world skipped because their historical
captures are unavailable.
The earlier timing and private tests do not establish the combined
frame cost.

[All 133 guard and sanitizer tests](../build/test-results/native-frame-20261216/san68guards/tests.log)
passed on the frozen build 68 inputs. The [launcher recheck](../build/test-results/native-frame-20261216/deliveryRecheck67.json)
verified the preserved December 14 engine, the newly selected build
67 and the publication record. The launcher changed after the freeze.

[Movement, firing and Turf](../build/test-results/native-frame-20261216/move68.json) matched with
[the audited accounting executable](../build/test-results/native-frame-20261216/audit68accountOnly.json).
The [aiming comparison](../build/test-results/native-frame-20261216/aim68live.json) measured 30,601 requests on
379 Zanzibar ticks. Of those, 26,471 avoided 1AE2B0 and 4,130
took the checked path. The caller supplied 182,644 repeated argument
values. The movement process also recorded 602 attachment resets,
1,204 direct record steps and 17,415 surface filter reuses. These are
call counts. [The separate dispatcher comparison](../build/test-results/native-frame-20261216/earlyDelta68.json)
matched state, commands, audio where present, images and endpoints.
The three frame loops together went from 180,382 to 171,394 required
dispatcher entries. Of the 8,988 avoided entries, 2,076 were MOPP
program calls and 3,456 each were attachment and record calls. The
aiming routine's internal calls are outside this count.

**Caller work after the build 68 freeze**

* [Measured call sites](../build/test-results/native-frame-20261216/prior69calls.json) on 67 place the
  10DE95 → 11E490 machine-property call in 13 of 44 routes. None
  of its 6,290 frame calls occurred on the Zanzibar movement tape.
  Carry the four arguments through the 1DB800 child and retain
  the target check for the other method. [GCC](../build/test-results/native-frame-20261216/machine69release4.json)
  and [sanitized Clang](../build/test-results/native-frame-20261216/machine69san4.json) each matched 583
  comparisons. Those covered 144 physical Xbox exits, 1,358
  ordered writes on the observed path, 144 corresponding cases with
  the compiled property name and 56 faults. [An isolated timing
  check](../build/test-results/native-frame-20261216/machine69bench.json) compared direct calls with the
  checked code without the full World dispatcher. Median thread CPU
  time fell from 323 to 264 ns for a result and 271 to 202 ns for
  an unsupported property. Missing attachments rose from 144 to
  163 ns. Check actual traffic before interpreting this as a gain.
* [The convex bounds caller](../build/test-results/native-frame-20261216/bounds68/index.json) passes the
  output, margin and transform from 2E239E through 306760 on the
  selected target. Keep the virtual target read after its argument
  stores. GCC and sanitized Clang matched 496 comparisons each
  including 160 physical exits and 60 interruptions. The moving
  [component trial](../build/test-results/native-frame-20261216/bounds68/standalone-release.json) measured
  2.332 versus 1.641 µs per call. Both patches share the
  [World provider](../build/test-results/native-frame-20261216/installedMachine69.json). The [51 counter
  tests](../build/test-results/native-frame-20261216/machine69ctrl.json) passed. These tests do not measure
  whole frames.
* The [geometry request test](../build/test-results/native-frame-20261216/geometry-input68-index.json) covered
  1,344 calls per arm, including 464 failures and 96 priority changes.
  Only the descriptor and the conditional byte read at the start of
  130EB0 can reuse the caller's inputs. The allocation can change the
  priority, and reusing it failed the mutation test. The
  [counter checks](../build/test-results/native-frame-20261216/geo69ctrl.json) count complete deliveries.
* At FAE39, [GCC](../build/test-results/native-frame-20261216/orient69-replay.json) and [sanitized Clang](../build/test-results/native-frame-20261216/orient69-replay-asan.json)
  checked 408 original intervals each. Of 316 direct transfers, 192
  followed the exact upright case. The only intermediate flag
  difference was undefined AF after SHL at FA90A, overwritten before
  use. [The accounting tests](../build/test-results/native-frame-20261216/orient69ctrl.json) passed.
* [GCC](../build/test-results/native-frame-20261216/hull69gcc.json) and [sanitized Clang](../build/test-results/native-frame-20261216/hull69san.json)
  agreed on 128 original hull support cases and 368 comparisons
  each, including 56 interrupted calls. The two pointers from
  3133AB and 313425 can travel directly through 2E5DB0. The nested
  306790 box still reads the vector after writing the output.
  All eight aliasing cases and [51 accounting tests](../build/test-results/native-frame-20261216/hull69ctrl.json)
  passed. Live use and whole-frame timing remain to be checked.
* The [wheel contact counts](../build/test-results/native-frame-20261216/wheel69need.json) showed 4,896 nonempty
  calls in eight processes on 67. Supply the first member from the
  validated group row at 20FBF5, and reload the argument and both
  tables on a second iteration. [GCC](../build/test-results/native-frame-20261216/wheel69rgcc.json) and
  [sanitized Clang](../build/test-results/native-frame-20261216/wheel69rsan.json) each passed 1,080 comparisons.
  The 72 original Xbox runs stopped before the first child, with
  1,476 ordered prefix writes. Host fixtures exercised 96 direct
  members, 16 replacements of the argument and tables, and 328
  interrupted writes. [All 51 counter tests](../build/test-results/native-frame-20261216/wheel69ctrl.json) passed.
  The Coagulation run must exercise this path in the combined build.
* A [private model write comparison](../build/test-results/native-frame-20261216/model69probe.json) on the
  build 68 inputs matched the image and draw counts on 757 displays.
  The ordinary direct path served 909,031 of 1,014,685 writes. All
  105,654 refusals involved pages without direct write access. None
  qualified for the existing staged write path. Keep the checks.
* Validate salt, signed pool limit, stride and body storage before
  sharing a render object row between validation and the model or
  shadow read. Check consecutive main queue rows under one World
  read and stop at the first uncertain row. The [release](../build/test-results/native-frame-20261216/rows69gcc/tests.log)
  and [sanitizer](../build/test-results/native-frame-20261216/rows69san/tests.log) checks cover stale identities,
  replaced tables and bodies, unusual strides, missing pages and split
  rows. The [counter checks](../build/test-results/native-frame-20261216/rows69ctrl.json) passed.
* The [item spawn comparison](../build/test-results/native-frame-20261216/slot69-evidence.json) covered
  278 original segments through 15D952 → 15CAB0, with 214 direct
  transfers and 1,022 stores. Of ten consecutive callback changes,
  six stayed direct and four resumed the checked call. The
  [release](../build/test-results/native-frame-20261216/slot69-release.json), [sanitizer](../build/test-results/native-frame-20261216/slot69-asan.json)
  and [counter checks](../build/test-results/native-frame-20261216/slot69ctrl.json) passed. Recheck live
  admission after the engine callback.





The [two-sample placement trace](../build/test-results/native-frame-20261216/placementProbe51.json) reached tick
380 with the expected image. Across 338 displays between ticks, adoption
averaged 634 µs, of which 514 µs were spent moving roots. Node rebuilds
and spatial reconnection took 172 and 164 µs within that interval.
Displays with a step averaged 650 µs for adoption. These nested samples
identify work to inspect. They include timers and concurrent load.

In the [skin replay](../build/test-results/native-frame-20261216/probe51-skin.json), the 51 trace supplied
1,533 vehicle poses. Of 8,395 changed draws, 8,376 could be joined to
the preceding stream. Keep the 19 unpaired draws outside this claim.
The [52 component](../build/test-results/native-frame-20261216/sphere-check47/skin52-audit.json) matched the
reference on the joined data and reduced median CPU time for this work
from 137.12 to 92.09 ms over 757 displays. The [51b palette probe](../build/test-results/native-frame-20261216/shadowPalette51b.json)
attributed about 48 µs per display to deferred nodes. Only 575 of
[1,358 BF640 calls](../build/test-results/native-frame-20261216/shadowBF64051b.json) sampled all 33 nodes.
The [orientation hook trace](../build/test-results/native-frame-20261216/nodeProbe53.json) includes 10,589
placement calls in 757 displays and 380 ticks. The integrated throughput
comparison will test the benefit of the changes together.

The [build 49 dispatch breakdown](../build/test-results/native-frame-20261216/cpu-dispatch49-classification.json)
covers the earlier diagnostic runs with failed activation checks.
Of 2,447,803 shared transfers, 2,234,364 were explicit calls. The
sample found 509,016 calls into leaves with no nested calls or explicit
stack-pointer manipulation. The instruction scan alone cannot show
which arguments may safely pass by value. The six fixed queries below
account for 85,554 visits. A further 4,135 visits belong to 39 other
sites.

A [single-sample movement probe](../build/test-results/native-frame-20261216/nodeSource50.json) traced 2,924
remaining eager frames to deferred object matrices (2,536), first-person
update (380), rebuild (3), state (2) and a matrix product (3).
The probe initialized 813,824 bytes on demand across these callers,
compared with 47,906,816 bytes for their full extents. The final image
matched at tick 380. Intermediate checks and integrated timing remain open.

The first checks for build 46 cover the deferred animation feedback
on the three endpoint routes. [Release](../build/test-results/native-frame-20261216/backwash-effect/deferred46.json),
[ASan/UBSan](../build/test-results/native-frame-20261216/backwash-effect/deferred46san.json) and
[the comparison tests](../build/test-results/native-frame-20261216/backwash-effect/deferred46schema.json)
passed. Compare the flags, completed orientation bytes, callback order,
BSP counter and all 512 visit marks on the next paired run. An older
external executable may lack the feedback digest. Record those samples
as candidate-only and require both sides on the same build.

<details>
<summary>Builds 32 and 33</summary>

[Build 33](../build/test-results/native-frame-20261216/frame33.json) and its [accounting build](../build/test-results/native-frame-20261216/account33.json) matched across 23,430 inputs
and 5,136 test files. The [workspace and runtime audit](../build/test-results/native-frame-20261216/audit33.json) found no unexpected drift.
[139 tests passed](../build/test-results/native-frame-20261216/frame33/tests.log) and two skipped for unavailable historical fixtures.
[Two replay pairs](../build/test-results/native-frame-20261216/loop33.json) matched all 445 state checks and outputs. The
interval across all threads included 2,898 native clock observations.
The instrumented owners recorded no translated statements in the
seven phases or between them. Call counts include wrappers with no
literal sites and functions where the instrumenter cannot identify the
Xbox image. These totals alone cannot establish full native execution.
This interval excludes setup before the local loop and shutdown after it.

Builds 32 and 33 produced identical release executables. Build 32
[passed 127 tests](../build/test-results/native-frame-20261216/frame32/tests.log) with the same two skips. Its [five paired replays](../build/test-results/native-frame-20261216/smoke32.json)
matched gameplay, ordered commands, audio and sampled images. The new
bound retained all 454 eligible effects vehicles, correcting the failed
expectation on build 31. [Long routes on Coagulation and Dune](../build/test-results/native-frame-20261216/routes33.json)
also matched. Moving chassis accounted for 341 of 2,081 avoided vehicle
draws on Coagulation and 60 of 798 on Dune.

</details>

<details>
<summary>Builds 30 and 31</summary>

[Build 31](../build/test-results/native-frame-20261216/frame31.json) and its [accounting build](../build/test-results/native-frame-20261216/account31.json) matched across 23,427 inputs.
[127 tests passed](../build/test-results/native-frame-20261216/frame31/tests.log). The two fixture skips below are unchanged.
[Five paired replays](../build/test-results/native-frame-20261216/smoke31.json) matched all 670 state checks and every output check.
One assertion failed. The effects route retained every chassis. The
movement route rejected 1,157 chassis and 305 attachments before posing.
Its independent vehicle draws accounted for all 233 subsequent requests
on rows the ordinary queue had rejected, including 69 interpolations.

[Build 30 against the starting port](../build/test-results/native-frame-20261216/baseline30.json) matched 1,958 gameplay digests across
20 replays. The [accounting run](../build/test-results/native-frame-20261216/reach30.json) measured zero translated statements
in all seven phases of every replay. These counts exclude loading,
work outside the phases and callbacks from the native clock.

[Build 30](../build/test-results/native-frame-20261216/frame30.json) and its [instrumented build](../build/test-results/native-frame-20261216/account30.json) used the same
23,427 inputs. Of [129 tests](../build/test-results/native-frame-20261216/frame30/tests.log), 127 passed and two skipped for unavailable
historical fixtures. On [Zanzibar](../build/test-results/native-frame-20261216/smoke30b.json), all 379 gameplay digests matched. The
two consumers accounted for 40,708 nodes and 814,160 logical stores.
Each left 2,366 of 2,996 deferred matrices unused. Of 204 diffuse material builds, 109 used the shared sphere
variant calculation. The [first run](../build/test-results/native-frame-20261216/smoke30.json) failed one validation rule.
Serial execution does publish completed rows. The corrected check verifies
all 379 endpoints and zero activity on the optimized attachment path.

</details>

<details>
<summary>Builds 27b through 29</summary>

[Build 29](../build/test-results/native-frame-20261216/frame29.json) passed 126 of [128 tests](../build/test-results/native-frame-20261216/frame29/tests.log) with the same two fixture skips.
The [accounting executable](../build/test-results/native-frame-20261216/account29.json) used the same 23,422-file source inventory.
Its [380-tick replay](../build/test-results/native-frame-20261216/account29-380x2-execution.json) reported no translated statements in the
seven measured phases. [Five replays](../build/test-results/native-frame-20261216/smoke29b.json) matched 742 gameplay
digests, commands, audio and endpoint images. This snapshot predates
the particle fault fix and the guard for attachments whose vertices
extend beyond their camera bound. The five replays used the corrected
serial check used at the time. It omitted serial publication evidence.

[Build 28](../build/test-results/native-frame-20261216/frame28.json) passed 117 of the
[119 selected tests](../build/test-results/native-frame-20261216/frame28/tests.log) with the same two fixture skips as 27b.
The [instrumented build](../build/test-results/native-frame-20261216/account28.json) used the same source inventory.
The [380-tick run](../build/test-results/native-frame-20261216/account28-380x2-execution.json) recorded zero translated statements
in each measured phase. This count excludes work outside those phases.
[Eight combined replays](../build/test-results/native-frame-20261216/late28.json) matched gameplay,
draw commands, sampled images and audio with delayed placement and
attachment rejection explicitly enabled. No body-pose write reached
simulation storage. The [command-first](../build/test-results/native-frame-20261216/order28command.json)
and [display-first](../build/test-results/native-frame-20261216/order28display.json) runs each passed six cases,
including movement, split-screen firing and weather.

[Build 27b](../build/test-results/native-frame-20261216/frame27b.json) passed 115 of the
[117 selected tests](../build/test-results/native-frame-20261216/frame27b/tests.log). Vehicle constraint
cleanup and phantom world skipped because the two hardware fixtures
are absent. The [instrumented build](../build/test-results/native-frame-20261216/account27b.json) has the
same input inventory and test sources.
[Eight replays](../build/test-results/native-frame-20261216/late27.json)
matched all 971 gameplay digests, draw commands, endpoint images and
audio checks. The placement switch did not yet defer any work on this
build. The later body and placement results below are separate probes.
[All 20 output comparisons](../build/test-results/native-frame-20261216/demand27.json) and [20 execution checks](../build/test-results/native-frame-20261216/reach27.json)
passed on 27b.

</details>

### Current performance

[Build 67](../build/test-results/native-frame-20261216/audit67.json) averaged **198.83 FPS** against
**144.56 FPS** for the starting port. It won [all four alternating
pairs](../build/test-results/native-frame-20261216/visible67.json), by 33.47–41.78% with a pooled gain of
37.54%. The runs used Zanzibar, 1920 × 1080 Original, immediate
presentation, the RTX 5080 and 30 Hz gameplay. Each scored run
advanced 300 ticks. The two warmups are excluded. [All eight
windows](../build/test-results/native-frame-20261216/visible67-windows.json) were visible and [139 load
checks](../build/test-results/native-frame-20261216/visible67-load.json) found no competing builds or game
shader jobs.

| Measurement | Starting port | Build 67 |
| --- | ---: | ---: |
| Scored frames | 5,782 | 7,953 |
| Mean interval | 6.917 ms | 5.030 ms |
| Median interval | 4.831 ms | 3.681 ms |
| 95th percentile | 17.708 ms | 12.996 ms |
| 99th percentile | 21.193 ms | 16.185 ms |
| Worst interval | 51.560 ms | 35.961 ms |
| Intervals over 16.67 ms | 411 | 59 |
| Mean without a simulation step | 4.788 ms | 3.810 ms |
| Mean including one step | 14.968 ms | 11.892 ms |
| Mean simulation step | 7.554 ms | 6.047 ms |
| Mean GPU time | 0.686 ms | 0.678 ms |

On the 6,753 displays without a step, pre-render averaged 2.572 ms
including 1.172 ms collecting models. That included 0.533 ms for
shadow roots and 0.198 ms for main commands. On the 1,200 stepped
displays, pre-render averaged 3.706 ms and collection 1.363 ms.
Reaching a 1 ms mean would require a further 80.1% cut in total
frame time. Only the starting port and build 67 were paired in
this session. The difference from 66 cannot be attributed to
individual changes.

#### Earlier visible comparison on build 66

[Build 66](../build/test-results/native-frame-20261216/audit66.json) averaged **195.94 FPS** against
**143.59 FPS** for the starting port. All [four alternating
pairs](../build/test-results/native-frame-20261216/visible66.json) favored 66, by 33.88–38.99%. The pooled
gain was 36.45%. Both used Zanzibar at 1920 × 1080 Original on the
RTX 5080, immediate presentation and 30 Hz gameplay. Each pass
advanced 300 ticks. Both warmups were excluded. [Eight windows](../build/test-results/native-frame-20261216/visible66-windows.json)
were visible. None of the [138 load checks](../build/test-results/native-frame-20261216/visible66-load.json)
detected competing builds or game shader jobs.

| Measurement | Starting port | Build 66 |
| --- | ---: | ---: |
| Scored frames | 5,744 | 7,837 |
| Mean interval | 6.964 ms | 5.104 ms |
| Median interval | 4.876 ms | 3.720 ms |
| 95th percentile | 17.710 ms | 13.271 ms |
| 99th percentile | 21.207 ms | 16.398 ms |
| Worst interval | 50.749 ms | 34.818 ms |
| Intervals over 16.67 ms | 409 | 66 |
| Mean without a simulation step | 4.820 ms | 3.846 ms |
| Mean including one step | 15.001 ms | 12.061 ms |
| Mean simulation step | 7.531 ms | 6.151 ms |
| Mean GPU time | 0.686 ms | 0.674 ms |

For the 6,637 displays without a step, pre-render averaged 2.592 ms,
including 1.183 ms collecting models. This contained 0.534 ms of
shadow roots and 0.201 ms of main commands. For the 1,200 stepped
displays collection took 1.374 ms. A 1 ms mean would still require an
80.4% cut in the whole interval. The gain compares two port builds.
The mean on 66 is close to the earlier run on 63 and its p99 is
0.322 ms higher. Separate sessions cannot isolate the impact of a
single change.

#### Earlier visible comparison on build 63

[Build 63](../build/test-results/native-frame-20261216/audit63.json) averaged **194.36 FPS** against **143.35 FPS**
for the starting port. The [four alternating pairs](../build/test-results/native-frame-20261216/visible63.json) ran on
Zanzibar at 1920 × 1080 Original with immediate presentation and 30 Hz
gameplay. Each binary had its own warmup. The paired gains ranged from
34.21% to 37.85%. Across all scored frames throughput rose 35.58%.
The earlier dynamic CPU validation mismatch is tracked above.
A speed comparison does not qualify a build for gameplay.

| Measurement | Starting port | Build 63 |
| --- | ---: | ---: |
| Scored frames | 5,734 | 7,774 |
| Mean interval | 6.976 ms | 5.145 ms |
| Median interval | 4.882 ms | 3.771 ms |
| 95th percentile | 17.754 ms | 13.272 ms |
| 99th percentile | 21.506 ms | 16.076 ms |
| Worst interval | 50.824 ms | 37.058 ms |
| Intervals over 16.67 ms | 428 | 52 |
| Mean without a simulation step | 4.826 ms | 3.894 ms |
| Mean including one step | 15.015 ms | 11.997 ms |
| Mean simulation step | 7.534 ms | 6.101 ms |
| Mean GPU time | 0.679 ms | 0.676 ms |

On 6,574 displays without a step, pre-render took 2.623 ms and model
collection 1.187 ms. Within collection the shadow roots took 0.539 ms
and main commands 0.200 ms. On 1,200 displays with a step, the same
collection took 1.374 ms. The timers overlap. Reaching 1 ms on average
requires another 80.56% reduction in the measured frame interval.

#### Earlier visible comparison on build 61

[Build 61](../build/test-results/native-frame-20261216/audit61.json) averaged **188.51 FPS** against
**142.86 FPS** for the starting port in [four alternating pairs](../build/test-results/native-frame-20261216/visible61.json).
Zanzibar ran at 1920 × 1080 Original, immediate presentation and 30 Hz
simulation on the RTX 5080. Each scored run advanced 300 ticks after
a separate warmup per binary. All [eight scored windows](../build/test-results/native-frame-20261216/visible61-windows.json)
were visible. No competing build or game shader process appeared
in [139 samples](../build/test-results/native-frame-20261216/visible61-load.json), taken every two seconds.

| Measurement | Starting port | Build 61 |
| --- | ---: | ---: |
| Scored frames | 5,714 | 7,542 |
| Mean interval | 7.000 ms | 5.305 ms |
| Median interval | 4.911 ms | 3.862 ms |
| 95th percentile | 17.966 ms | 13.817 ms |
| 99th percentile | 21.186 ms | 17.079 ms |
| Worst interval | 51.248 ms | 37.039 ms |
| Intervals over 16.67 ms | 442 | 91 |
| Mean without a simulation step | 4.842 ms | 3.960 ms |
| Mean including one step | 15.037 ms | 12.414 ms |
| Mean simulation step | 7.573 ms | 6.322 ms |
| Mean GPU time | 0.684 ms | 0.680 ms |

Throughput rose 31.96% overall. The four gains ranged from 28.76%
to 33.40%. Build 58 ran in another session. Build 61 has a similar
mean and a higher 99th percentile than that run. This test does not
isolate an improvement from the latest call removals or measure MCC.
Build 61 still took the checked shadow fade path. Timing excludes the
subsequent changes in build 62.

Across 6,342 displays without a step, preparation averaged 2.085 ms
before releasing the command thread and 0.714 ms afterward. The draw
call took 1.086 ms and the join wait 0.0006 ms. The 1.193 ms of model
collection included 0.539 ms in shadow roots. These times overlap.
On 1,200 displays with a step, the simulation advance extended 6.961 ms
past cleanup on average. The mean interval would have to fall by
81.15% to reach 1 ms with the same simulation and quality settings.

#### Earlier visible comparison on build 58

[Build 58](../build/test-results/native-frame-20261216/audit58.json) averaged **187.17 FPS** against **143.97 FPS**
for the starting port in [four alternating pairs](../build/test-results/native-frame-20261216/visible58.json).
The RTX 5080 rendered the same Zanzibar movement at 1920 × 1080 Original
with immediate presentation. Each pass advanced 300 ticks. All
[eight scored windows](../build/test-results/native-frame-20261216/visible58-windows.json) were visible. None of the
[137 checks](../build/test-results/native-frame-20261216/visible58-load.json) found a competing build or game shader
process. There was one unscored warmup per executable.

| Measurement | Starting port | Build 58 |
| --- | ---: | ---: |
| Scored frames | 5,758 | 7,487 |
| Mean interval | 6.946 ms | 5.343 ms |
| Median interval | 4.896 ms | 3.907 ms |
| 95th percentile | 17.791 ms | 13.838 ms |
| 99th percentile | 21.132 ms | 16.529 ms |
| Worst interval | 50.575 ms | 35.854 ms |
| Intervals over 16.67 ms | 417 | 68 |
| Mean without a simulation step | 4.814 ms | 4.007 ms |
| Mean including one step | 14.960 ms | 12.341 ms |
| Mean simulation step | 7.550 ms | 6.255 ms |
| Mean GPU time | 0.682 ms | 0.676 ms |

Throughput rose 30.00% overall, with gains between 28.39% and 31.67%
in the four pairs. Build 52's 184.51 FPS came from a different session.
The new measurement covers all changes since the starting port.

The 6,287 no-step displays spent 2.131 ms before releasing command
work, 0.713 ms preparing afterward and 1.086 ms in the draw call.
Mean join wait was 0.0006 ms. Model collection took 1.214 ms including
0.553 ms on shadow roots. On 1,200 stepped displays, 6.917 ms of
command work extended past cleanup. A 1 ms mean would require a further
81.28% reduction at the same quality and simulation rate. This comparison
does not measure MCC.

The [CPU profile](../build/test-results/native-frame-20261216/cpu58.json) samples seven seconds at two displays
per update. The two busiest threads account for 52.93% and 40.36%
of sampled time. A [private material lookup experiment](../build/test-results/native-frame-20261216/view-material58-next-58-full.json)
reused 120,555 of 435,438 lookups. Its 379 states, 757 displays,
upload order and image matched. The two paired comparisons reduced
preparation by 54 and 46 µs but increased the whole frame interval
by 480 and 42 µs. The change is excluded.

#### Earlier visible comparison on build 52

[Build 52](../build/test-results/native-frame-20261216/audit52.json) averaged **184.51 FPS** across
[four alternating pairs](../build/test-results/native-frame-20261216/visible52.json) on the RTX 5080. The starting
port averaged 144.00 FPS. Both ran the same Zanzibar movement at
1920 × 1080 Original with immediate presentation and 300 simulation
ticks per pass. All [eight windows](../build/test-results/native-frame-20261216/visible52-windows.json) were
visible. [137 samples](../build/test-results/native-frame-20261216/visible52-load.json) found no competing compiler
or game shader jobs. Warmups were excluded.

| Ticks 60 through 359, pooled | Starting port | Build 52 |
| --- | ---: | ---: |
| Frames per second | 144.00 | 184.51 |
| Frames | 5,759 | 7,379 |
| Mean interval | 6.945 ms | 5.420 ms |
| Median interval | 4.879 ms | 3.971 ms |
| 95th percentile | 17.719 ms | 14.054 ms |
| 99th percentile | 20.953 ms | 16.639 ms |
| Worst interval | 50.754 ms | 38.307 ms |
| Intervals over 16.67 ms | 435 | 71 |
| Mean without a simulation step | 4.815 ms | 4.050 ms |
| Mean including one step | 14.957 ms | 12.471 ms |
| Mean simulation step | 7.527 ms | 6.324 ms |
| Mean GPU time | 0.685 ms | 0.677 ms |

The throughput gain was 28.14%. Each measured pair gained between
26.27% and 30.34%. Build 50 averaged 174.32 FPS in a separate session.
The 52 run measures all changes together. It cannot assign the gain
to any one caller.

On a display without a step, work before releasing the next command
averaged 2.149 ms. Further preparation took 0.733 ms and the renderer
call 1.093 ms. The join wait averaged 0.001 ms. Within preparation the
model collection timer averaged 1.229 ms, including 0.552 ms on
shadow roots. These nested times overlap. On stepped displays,
6.972 ms of command work extended past display cleanup. Keeping
gameplay at 30 Hz while reaching a 1 ms mean interval would require
an 81.55% cut in average elapsed time. This is a port comparison.
There is no equivalent MCC timing run.

#### Earlier visible comparison on build 50

[Four alternating pairs](../build/test-results/native-frame-20261216/visible50.json) used a visible 1920 × 1080
Original window, immediate presentation and the same Zanzibar movement
on the RTX 5080. The [window records](../build/test-results/native-frame-20261216/visible50-windows.json) confirm
all eight measured windows. The [load samples](../build/test-results/native-frame-20261216/visible50-load.json)
showed no competing compilation during those intervals.

| Ticks 60 through 359, pooled | Starting port | Build 50 |
| --- | ---: | ---: |
| Frames per second | 144.49 | 174.32 |
| Frames | 5,779 | 6,973 |
| Mean interval | 6.921 ms | 5.736 ms |
| Median interval | 4.881 ms | 4.267 ms |
| 95th percentile | 17.635 ms | 14.515 ms |
| 99th percentile | 20.643 ms | 17.167 ms |
| Worst interval | 50.586 ms | 38.897 ms |
| Intervals over 16.67 ms | 407 | 100 |
| Mean without a simulation step | 4.812 ms | 4.270 ms |
| Mean including one step | 14.886 ms | 12.793 ms |
| Mean step itself | 7.509 ms | 6.455 ms |
| Mean GPU time | 0.680 ms | 0.682 ms |

The visible port gained 20.65% in throughput. Even displays without a
step take 3.27 ms more than a 1 ms interval. Keeping the 30 Hz simulation
and amortizing its work across those displays still requires cutting
the average interval by 4.736 ms. These results compare two builds of
the port. We have no equivalent MCC run.

#### Earlier hidden comparison on build 48

[Build 48 at unrestricted cadence](../build/test-results/native-frame-20261216/timing48.json) completed two
alternating pairs on Zanzibar. Both builds used the same movement tape,
1920 × 1080 Original settings and immediate presentation on the RTX 5080.
The window was hidden. [Load samples](../build/test-results/native-frame-20261216/timing48-load.json) found no
competing compiler or shader worker in the timed intervals. The visible
measurements below are a separate experiment. All rates here are for the port.

| Ticks 60 through 359, pooled | Starting port | Build 48 |
| --- | ---: | ---: |
| Frames per second | 143.84 | 173.06 |
| Frames | 2,876 | 3,461 |
| Mean interval | 6.95 ms | 5.78 ms |
| Median interval | 4.89 ms | 4.32 ms |
| 95th percentile | 17.51 ms | 14.85 ms |
| 99th percentile | 21.33 ms | 17.56 ms |
| Worst interval | 47.52 ms | 52.51 ms |
| Mean GPU time | 0.684 ms | 0.677 ms |

The 20.3% improvement in throughput still leaves 4.78 ms to remove from
the mean interval to reach 1 ms. Of the 600 gameplay steps, 598 ran one
per display with a mean of 6.62 ms in simulation and 12.91 ms overall.
The other two shared the slowest display, including 33.13 ms in draw.
The 2,862 displays between ticks averaged 4.27 ms. Model collection
averaged 1.26 ms there, including 0.57 ms for shadow roots and 0.030 ms
for main culling. Geometry binding averaged 0.45 ms within the renderer.
These measurements overlap. The cause of the worst draw is unresolved.


[Build 42](../build/test-results/native-frame-20261216/visible42.json) won four alternating Zanzibar pairs at
1920 × 1080, Original, immediate presentation on the RTX 5080. All
[eight windows](../build/test-results/native-frame-20261216/visible42-windows.json) were visible, and both hidden
warmups were excluded. The [desktop load sample](../build/test-results/native-frame-20261216/visible42-load.json)
caught Steam shader workers during the batch. Overall CPU use ranged
from 11.5% to 36.7%. The pooled gain of 23.55% includes this variation.

| Measurement | Starting port, 4 pairs | Build 42, 4 pairs | Starting port, pair 4 | Build 42, pair 4 |
| --- | ---: | ---: | ---: | ---: |
| Frames per second | 118.10 | 145.91 | 136.17 | 158.97 |
| Median interval | 5.97 ms | 5.02 ms | 5.11 ms | 4.61 ms |
| 95th percentile | 20.33 ms | 16.88 ms | 18.52 ms | 15.86 ms |
| 99th percentile | 23.66 ms | 20.26 ms | 21.88 ms | 18.68 ms |
| Worst frame | 70.30 ms | 53.90 ms | 52.59 ms | 36.48 ms |
| Frames over 1/60 second | 689 of 4,724 | 320 of 5,837 | 137 of 1,361 | 56 of 1,590 |

The fourth pair had the lowest combined CPU load and comparable usage
on each build. It gained 16.75%. Gameplay advanced 300 steps per run
at 30 Hz. GPU time averaged 0.69 ms on both builds across the four
pairs. The two longest intervals on the fourth candidate run ended
at ticks 63 and 107. Repeat under steady desktop load after integration.

#### Where the remaining time goes

Sustaining 1,000 FPS would require 1.00 ms per displayed frame on
average. In the fourth pair build 42 averaged 6.29 ms. Its 1,290
displays without a simulation step averaged 4.57 ms. Host preparation
averaged 3.11 ms, including 1.38 ms collecting models. Of those 1.38 ms,
0.61 ms went to shadow roots. The renderer took 1.15 ms. The 300
displays with one simulation step averaged 13.69 ms, including 7.00 ms
of simulation. CPU and GPU work can overlap. The initial target is to
reduce repeated CPU preparation while preserving 30 Hz simulation,
output and original view order. No matched MCC timing is available.

[Rechecking the installed Classic DLL](../build/test-results/native-frame-20261216/reuse45.json) matched 186
code ranges and 395 direct calls and jumps in the existing clock, draw
and model reports. Some ranges overlap. The [Classic model trace](MCC_HALO2_MODEL_COLLECTION_SHADOWS_20261215.md#what-survives-a-view)
shows that MCC retains per-owner LOD and permutation history and the
main draw prefix during secondary collection. It rebuilds secondary
visibility and shares a palette between selected sections. In the
[controlled allocation comparison](../build/test-results/mcc-local-frames-20261215/palette-allocations-replay.json),
TU1.5 avoided 274 allocations by retaining a valid palette. The tested
MCC branch rebuilt on repeated visits. Keep the Xbox resource and
first-person checks.

[Build 45 movement](../build/test-results/native-frame-20261216/baseline45.json) recorded 15,636 section hits
and 765 builds. Shadow preparation reused 12,775 of 13,351 draw plans.
Of 47,659 object visits at 134E2A and 134EE0, 41,097 were rejected.
Only 6,130 rejections matched an earlier decision exactly. Rechecking
the current camera and owner remains necessary. These are call counts
from fixed inputs. They cannot assign a share of open-cadence time.

<details>
<summary>Build 39 results</summary>

In [four alternating pairs](../build/test-results/native-frame-20261216/visible39.json) on Zanzibar, build 39 gained
17.75% in pooled frame rate over the frozen starting port. The individual
changes were 18.06%, 18.32%, 17.91%, 16.70%.
[All eight windows](../build/test-results/native-frame-20261216/visible39-windows.json) were visible. Each run used
Original mode at 1920 × 1080 with immediate presentation on the RTX
5080. Fortnite and the compilers were idle. Both executables advanced
1,200 ticks at the original 30 Hz across their four measured runs.

| Measurement | Starting port | Build 39 |
| --- | ---: | ---: |
| Frames per second | 130.32 | 153.46 |
| Mean frame interval | 7.67 ms | 6.52 ms |
| Median | 5.40 ms | 4.74 ms |
| 95th percentile | 19.10 ms | 16.45 ms |
| 99th percentile | 22.51 ms | 19.39 ms |
| Worst frame | 51.00 ms | 39.61 ms |
| Frames over 1/60 second | 628 of 5,212 (12.05%) | 280 of 6,138 (4.56%) |
| Frames advancing two ticks | 4 | 0 |
| Mean interval with one gameplay update | 15.92 ms | 14.16 ms |
| Mean interval between updates | 5.18 ms | 4.66 ms |
| GPU mean | 0.68 ms | 0.67 ms |

Build 39 won every measured pair. Its 153.46 FPS is close to the
152.19 FPS in the previous round. The 95th percentile now falls
0.22 ms inside a 60 Hz interval. The 99th percentile still exceeds it.
All 280 longer frames were among the 1,200 that advanced gameplay.
The other 4,938 displays topped out at 14.87 ms. These figures compare
the two local builds and exclude MCC and the launcher-selected engine.

The longest three intervals in each candidate run ended at ticks 63,
107 and 62, in that order. Tick 63 followed 30.52–31.45 ms of renderer
work. Tick 107 had 22.21–23.82 ms of gameplay work and only 1.17–1.55 ms
in the preceding renderer. The table excludes both warmups. The
candidate warmup contained a 142.36 ms interval.

</details>

<details>
<summary>Build 37 results</summary>

In [four alternating pairs](../build/test-results/native-frame-20261216/visible37.json) on Zanzibar, build 37 gained
16.57% in pooled frame rate over the frozen starting port. The individual
changes were 16.95%, 16.65%, 17.53%, 15.19%.
[All eight windows](../build/test-results/native-frame-20261216/visible37-windows.json) were visible. Each run used
Original mode at 1920 × 1080 with immediate presentation on the RTX
5080. Fortnite and the compilers were idle. Both executables advanced
1,200 ticks at the original 30 Hz across their four measured runs.

| Measurement | Starting port | Build 37 |
| --- | ---: | ---: |
| Frames per second | 130.56 | 152.19 |
| Mean frame interval | 7.66 ms | 6.57 ms |
| Median | 5.33 ms | 4.75 ms |
| 95th percentile | 19.10 ms | 16.52 ms |
| 99th percentile | 22.65 ms | 19.35 ms |
| Worst frame | 50.51 ms | 39.59 ms |
| Frames over 1/60 second | 630 of 5,223 (12.06%) | 279 of 6,088 (4.58%) |
| Frames advancing two ticks | 4 | 0 |
| Mean interval with one gameplay update | 15.93 ms | 14.26 ms |
| Mean interval between updates | 5.17 ms | 4.68 ms |
| GPU mean | 0.68 ms | 0.67 ms |

Frames that updated gameplay still took longer than intervening
displays. The 95th percentile met the 60 Hz interval by 0.15 ms.
The 99th percentile and worst frame exceeded it. Build 33 measured
153.34 FPS in an earlier comparison. These runs show a consistent
gain over the starting port and little change between builds 33 and 37.
The comparison excludes MCC and the launcher-selected engine.

All 279 over-budget frames were among the 1,200 that advanced
gameplay. The longest of the 4,888 displays without a gameplay step
was 14.27 ms. In each run the two longest intervals ended on ticks
63 and 107. The interval ending at tick 63 followed 30.55–32.14 ms
of renderer work. The gameplay step at tick 107 took 22.20–22.64 ms.
Renderer intervals span consecutive draw starts. These times can
overlap and should not be added.

[Four hidden sampling runs](../build/test-results/native-frame-20261216/hitch38-live-hidden-r2.json) on build 38 examined the
two gameplay commands 42 ticks after the scripted grenade inputs.
The sampler took 106 main-thread samples at tick 62 and 130 at tick 107.
At tick 107, [33 stacks contained the effect event update](../build/test-results/native-frame-20261216/hitch38-chains-hidden.json)
and 49 contained the death-cycle dispatcher. Calls can overlap in the
same sample. At the 48-frame depth limit 47 stacks were truncated.
These profiled runs include catch-up frames and cannot measure a change
in game FPS.

</details>

<details>
<summary>Build 33 results</summary>

In [four alternating pairs](../build/test-results/native-frame-20261216/visible33.json) on Zanzibar, build 33 gained
15.92% in pooled frame rate over the frozen starting port. The individual
gains were 15.17%, 17.61%, 16.34% and 14.59%.
[All eight measured windows](../build/test-results/native-frame-20261216/visible33-windows.json) were visible. Each run covered
300 gameplay steps after warmup in Original mode at 1920 × 1080 with
immediate presentation on the RTX 5080. Fortnite and the test compilers
were idle. Both executables advanced 1,200 ticks at the original 30 Hz.

| Measurement | Starting port | Build 33 |
| --- | ---: | ---: |
| Frames per second | 132.27 | 153.34 |
| Mean frame interval | 7.56 ms | 6.52 ms |
| Median | 5.33 ms | 4.74 ms |
| 95th percentile | 18.90 ms | 16.52 ms |
| 99th percentile | 22.35 ms | 19.34 ms |
| Worst frame | 51.39 ms | 42.26 ms |
| Frames over 1/60 second | 611 of 5,291 (11.55%) | 279 of 6,133 (4.55%) |
| Frames advancing two ticks | 4 | 0 |
| Mean interval with one gameplay update | 15.82 ms | 14.27 ms |
| Mean interval between updates | 5.11 ms | 4.64 ms |
| GPU mean | 0.68 ms | 0.67 ms |

Frames with a gameplay update still took longer than the intervening
displays. The 99th percentile remained above the 60 Hz frame budget.
The starting port is the frozen pre-change build. Neither MCC nor the
launcher-selected engine was timed in this comparison.

On [Coagulation](../build/test-results/native-frame-20261216/coagulation33.json) all three hidden-window pairs favored build 33.
The gains ranged from 20.23% to 21.45%. The combined rate increased
from 289.11 to 349.37 FPS. The 95th percentile fell from 7.86 to 6.60 ms
and the 99th from 12.70 to 9.49 ms. Both builds averaged 0.53 ms on the GPU.

Dune used hidden windows. [The first three pairs](../build/test-results/native-frame-20261216/dune33.json) lost 2.45% pooled.
During the slowest stretch, host utilization reached 22–28%, up from
12–13%. [Five more pairs](../build/test-results/native-frame-20261216/dune33b.json) gained 13.43% pooled. Over all eight pairs,
the new build led seven times. It rendered 26,120 frames in 79.9995 s,
compared with 24,225 in 79.9961 s for the starting port. That gives
326.50 versus 302.83 FPS, a 7.82% gain. Both advanced 2,400 ticks.
The worst interval fell from 58.69 to 28.23 ms. Over-budget intervals
rose from 24 to 34, or 0.10% to 0.13% of frames. No pair was discarded.

</details>

<details>
<summary>Prior real-window test</summary>

The [four paired runs](../build/test-results/native-frame-20261216/visible30.json) compare build 30 with the frozen
starting port. All [eight measured windows](../build/test-results/native-frame-20261216/visible30-windows.json) were visible.
Each run covered the same 300 gameplay steps after warmup on Zanzibar
in Original mode at 1920 × 1080 on the RTX 5080. Fortnite had closed
and the test compilers were idle. Each executable advanced 1,200 ticks.
Both kept the 30 Hz gameplay clock.

| Measurement | Starting port | Build 30 |
| --- | ---: | ---: |
| Frames per second | 132.42 | 154.78 |
| Mean frame interval | 7.55 ms | 6.46 ms |
| Median | 5.34 ms | 4.71 ms |
| 95th percentile | 18.70 ms | 16.32 ms |
| 99th percentile | 21.86 ms | 19.08 ms |
| Worst frame | 51.88 ms | 40.90 ms |
| Frames over 1/60 second | 577 of 5,296 (10.90%) | 264 of 6,192 (4.26%) |
| Frames advancing two ticks | 4 | 0 |
| Mean interval with one gameplay update | 15.70 ms | 14.11 ms |
| Mean interval between updates | 5.14 ms | 4.62 ms |
| GPU mean | 0.68 ms | 0.67 ms |

The alternating pairs gained 17.77%, 14.42%, 17.62% and 17.79% in FPS,
or 16.89% pooled. The 95th percentile fits the 60 Hz frame budget on this
route. The 99th percentile still exceeds it. Fixed-cadence comparisons
below measure the gameplay handoff separately.

</details>

<details>
<summary>Earlier performance measurements</summary>

### Visible comparison on build 26

[Build 26](../build/test-results/native-frame-20261216/frame26.json) passed
[110 tests](../build/test-results/native-frame-20261216/frame26/tests.log),
with the same two unavailable hardware fixtures. Its executable SHA-256 is
`7b126e38a55b171cbeaa4fd6643ad6e153b41007e018752eb9a07a7dc3ea61bd`.
Both [normal](../build/test-results/native-frame-20261216/demand26.json)
and [delayed placement](../build/test-results/native-frame-20261216/late26.json)
runs matched serial execution in all eight cases and 971 gameplay digests.
No chain qualified for delay in this build.

The [visible-window comparison](../build/test-results/native-frame-20261216/visible26.json)
ran on Zanzibar in Original mode at 1920 × 1080 with Fortnite closed,
the engine compilers paused and the RTX 5080. After hidden warmups the
starting port and build 26 ran in both orders for 300 gameplay steps
per pass. [All four measured windows](../build/test-results/native-frame-20261216/visible26-windows.json)
were normal desktop windows. Both builds kept the 30 Hz game clock.

| Measurement | Starting port | Build 26 |
| --- | ---: | ---: |
| Average frames per second | 128.45 | 149.60 |
| Mean frame interval | 7.79 ms | 6.68 ms |
| Median | 5.37 ms | 4.76 ms |
| 95th percentile | 19.56 ms | 16.88 ms |
| 99th percentile | 23.88 ms | 19.70 ms |
| Worst frame | 50.45 ms | 49.64 ms |
| Over 1/60 second | 329 of 2,569 | 170 of 2,993 |
| One gameplay update | 16.25 ms | 14.42 ms |
| Between updates | 5.18 ms | 4.72 ms |
| GPU mean | 0.68 ms | 0.67 ms |

The two pairs gained 15.57% and 17.37% in FPS, or 16.46% pooled.
Each build had two long frames advancing two ticks. These throughput
results cover the tested route. The fixed-cadence comparison above
checks gameplay and presentation independently.

The [hidden rerun](../build/test-results/native-frame-20261216/slow26.json)
averaged 152.93 versus 131.98 FPS. All four measured passes showed the
same two-tick interval from tick 62 to tick 64. At tick 62 the renderer
spent 41.72 and 45.60 ms on the CPU in build 26 versus 43.53 and 40.55 ms
on the starting port. GPU time on those frames stayed below 0.81 ms.
The frame timer runs between renderer entries. The following gameplay
work can overlap the preceding renderer call.

A separate one-display fixed tape produced identical images with both
CPU samplers and the [starting executable](../build/test-results/native-frame-20261216/handoffBaseCheck.json).
Of 6,259 [gameplay thread samples](../build/test-results/native-frame-20261216/commandCpu26.json),
190 landed in the runtime write function, 187 in read and 118 in the
required call dispatcher. Of 5,779 [display samples](../build/test-results/native-frame-20261216/displayCpu26.json),
755 landed in graphics pipeline creation, including external library
work. These simultaneous, instrumented runs used cold private caches
and had active compilers. They identify candidates for optimization.

### Earlier hidden-window measurement

[Build 25](../build/test-results/native-frame-20261216/frame25.json) passed
[110 tests](../build/test-results/native-frame-20261216/frame25/tests.log).
The phantom world and vehicle cleanup hardware fixtures remain unavailable.
The executable SHA-256 is
`b2f0e1a7816d4cb0419d4bfc8820f66748d9c38efe88897531801c05630b8343`.
All [eight paired runs](../build/test-results/native-frame-20261216/demand25.json)
matched the serial outputs on 971 gameplay digests, audio, camera
endpoints, sampled images, commands and visibility order. Firing retained 19 of
21 weapon refreshes on the original path. Replay the restart correction
on the next build.

[Four alternating passes](../build/test-results/native-frame-20261216/quiet25.json)
per mode on moving Zanzibar used the RTX 5080, hidden 1920 × 1080
Original Vulkan windows and a fixed 300-step measurement window.
Each mode warmed up separately and both engine builds were paused.
The starting port and build 25 used the same route and game clock.

| Mode | Pooled FPS | Median frame | 95th percentile | 99th percentile | Frames over 16.67 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Starting port | 132.43 | 5.23 ms | 18.97 ms | 22.19 ms | 581 of 5,296 |
| Build 25 with jobs inline | 150.33 | 4.70 ms | 16.99 ms | 19.80 ms | 356 of 6,013 |
| Build 25 with ordered scene cameras | 148.90 | 4.74 ms | 16.98 ms | 20.11 ms | 342 of 5,956 |
| Build 25 with workers | 151.63 | 4.66 ms | 16.89 ms | 20.11 ms | 326 of 6,065 |

Build 25 gained 14.5% against the starting port. All four passes
improved, ranging from 11.7% to 16.5%. The 0.9% lead over inline jobs
was much smaller. At one step per frame, gameplay took 7.39 ms on
average, down from 7.94 ms. The whole frame took 14.45 ms, down
from 15.87 ms. Frames between ticks took 4.63 ms, down from 5.09 ms.
Five double-step displays still averaged 46.76 ms. GPU time averaged
0.68 ms. Repeat with visible windows after integrating the remaining
changes.

### Earlier performance

The [corrected build](../build/test-results/native-frame-20261216/frame23b.json)
includes the two animation callers missed in build 23. The
[integrated suite](../build/test-results/native-frame-20261216/frame23b/tests.log)
passed 97 tests with the same two Xbox fixture skips.

[Four paired runs after Fortnite closed](../build/test-results/native-frame-20261216/quiet23b.json)
used hidden 1920 × 1080 Original Vulkan windows on the RTX 5080. Each
mode warmed up once. Each measured run covered 300 real-time simulation
steps on moving Zanzibar. Starting and ending order alternated.

| Mode | Pooled FPS | Median frame | 95th percentile | 99th percentile |
| --- | ---: | ---: | ---: | ---: |
| Starting port | 127.16 | 5.39 ms | 19.70 ms | 24.20 ms |
| Build 23b with inline jobs | 130.69 | 5.37 ms | 18.96 ms | 21.88 ms |
| Build 23b with worker jobs | 122.64 | 5.73 ms | 19.43 ms | 22.95 ms |

Worker jobs averaged 3.6% fewer frames than the starting port. The
candidate ranged from 107.6 to 132.8 FPS. GPU time averaged 0.68 ms.
The results do not support a repeatable throughput gain from this
worker configuration. Keep the ordered inline path for comparison.

[Two visible runs per build](../build/test-results/native-frame-20261216/visible23b.json)
used the same scene, real-time gameplay and immediate Vulkan presentation.
After hidden warmups, the desktop showed four regular game windows in
starting, candidate, candidate, starting order. These are application
frame intervals. The benchmark does not count monitor scanouts.

| Visible mode | Pooled FPS | Median frame | 95th percentile | 99th percentile |
| --- | ---: | ---: | ---: | ---: |
| Starting port | 125.54 | 5.54 ms | 19.90 ms | 23.31 ms |
| Build 23b with worker jobs | 125.96 | 5.63 ms | 19.47 ms | 23.21 ms |

Throughput was effectively tied. Of 2,519 candidate frames, 1,921
between ticks averaged 5.31 ms, 596 advancing one tick averaged
16.28 ms and two advancing two ticks averaged 51.54 ms. Simulation
itself averaged 8.37 ms on the single-step frames. GPU work averaged
0.68 ms across all frames. Each run advanced exactly 300 ticks and
the test did not replace the launcher engine.

### Prior run under load

[Build 23 on moving Zanzibar](../build/test-results/native-frame-20261216/warm23.json)
used 1920 × 1080, Original graphics, real time and an RTX 5080. Each
mode had a separate warmup. Run order reversed on alternate sets.
Every measured run covered exactly 300 simulation steps, checked by
the [window tests](../build/test-results/native-frame-20261216/warm-window.json).
The two private engine builds were suspended during measurement.
Another game was running. CPU utilization varied from 63% to 81%.

| Mode | FPS across four runs | Median frame | 95th percentile | 99th percentile |
| --- | ---: | ---: | ---: | ---: |
| Starting port | 44.69 | 21.52 ms | 35.09 ms | 58.06 ms |
| Build 23 with inline jobs | 46.20 | 19.60 ms | 36.01 ms | 63.34 ms |
| Build 23 with worker jobs | 47.60 | 19.13 ms | 34.63 ms | 64.11 ms |

The candidate averaged 6.5% more frames than the starting port and 3.0%
more than the inline setting. Gains against the starting port ranged
from −9.8% to +25.1%. The slowest 1% worsened. The GPU averaged
0.68 ms. Repeated displays averaged 11.07 ms and single-step displays
26.13 ms. Of 1,904 displays, 27 advanced two or more simulation ticks.
The 14 double-step displays averaged 63 ms. Keep the 30 Hz clock and
its catch-up behavior while investigating these delays.

[All seven paired cases](../build/test-results/native-frame-20261216/demand23.json)
matched 818 gameplay digests and the command, pixel, audio and ordering
checks. There were no pose requests or builds after 184,763 early
rejections. Two animation callers were absent from this snapshot.
The [integrated test](../build/test-results/native-frame-20261216/frame23/tests.log)
caught these residual stack calls. Test the corrected snapshot separately.

### Prior build

[Build 22](../build/test-results/native-frame-20261216/frame22.json)
passed [84 of 86 tests](../build/test-results/native-frame-20261216/frame22/tests.log).
Two skipped tests require unavailable Xbox hardware fixtures for phantom
world and vehicle constraint cleanup. The executable SHA-256 is
`35c8b72233238bc81f8cf317cd07c3c47f1165c514fed84d29c5c71e675341d6`.
The [movement comparison](../build/test-results/native-frame-20261216/demand22.json)
matched every one of 379 gameplay digests. It exercised 1,030 shadow jobs
for 15,562 draws, delayed skinning of 15,816 vertices and borrowed 449
collector poses and 1,112 vehicle poses. All 3,370 direct chains and 1,434
groups of fields completed without refusal. All seven gameplay cases
passed. The two modes matched on 818 gameplay digests, commands, sampled
images, audio, camera endpoints and visibility order. Across 184,763
early rejections there were zero pose requests or builds in the tests.
With both private builds paused on the same RTX 5080,
[two moving runs](../build/test-results/native-frame-20261216/clean22.json) averaged 53.44 FPS at
1920 × 1080 in Original mode. In the pair covering exactly 300 steps
per executable, the baseline ran at 48.30 FPS and build 22 at 50.18 FPS.
Their 95th-percentile intervals were 33.70 and 33.71 ms. The first
baseline crossed 340 steps due to startup catch-up. Another game was
running throughout. [Under compiler load](../build/test-results/native-frame-20261216/bench22.json)
the baseline averaged 25.82 FPS and the candidate 27.45 FPS across
four runs each. These are local results under contention. Repeat on
warmed caches and record every run, including incomplete windows.

<details>
<summary>Earlier integrated runs and corrections</summary>

On [build 21](../build/test-results/native-frame-20261216/frame21.json)
[81 tests passed directly](../build/test-results/native-frame-20261216/frame21/tests.log),
two hardware fixtures were absent and one test finished before its runner
verified the kernel limits. That test [passed under the same limits](../build/test-results/native-frame-20261216/frame21-backing/tests.log)
on the unchanged binary. The [executable hash](../build/test-results/native-frame-20261216/frame21-backing.json)
is `71c3a52e540325231e021e7270fa55c5a8dbbd12192211a8ef845dd05c9b2eb1`.
The [movement comparison](../build/test-results/native-frame-20261216/demand21.json)
matched all 379 gameplay digests with zero discarded direct groups,
3,370 chains, 40,708 model nodes, 814,160 node stores and zero pose
undo writes. [All seven cases](../build/test-results/native-frame-20261216/demand21.json)
passed with 818 gameplay digests and no rejected pose reads or builds
across 184,763 rejected rows. Another [three maps](../build/test-results/native-frame-20261216/pose-visibility/frame21-shortlist-complete.json)
passed, with 9,743 rejected rows out of 18,249 tested.
Over 380 ticks the [accounting run](../build/test-results/native-frame-20261216/account21-380x2-execution.json)
matched all 379 gameplay digests and the sampled image on build 20.
The seven measured phases still had 18,294 translated statements.

[Build 20b](../build/test-results/native-frame-20261216/frame20b.json)
passed [81 tests](../build/test-results/native-frame-20261216/frame20b/tests.log).
The two Xbox hardware fixtures for phantom world and vehicle constraint
cleanup are unavailable. The device constructor and its allocation caller
both passed. The executable SHA-256 is
`90ad2db630d1361cd05350bb7df08428d72d8ac0a1e9a61be5e0b0d5b16e8205`.
On [build 20 movement](../build/test-results/native-frame-20261216/pre20.json)
all 1,183 groups, 6,149 fields, 32,099 direct searches and 29 intervals
ran without fallback. [All seven 20b cases](../build/test-results/native-frame-20261216/demand20.json)
matched 818 gameplay digests, ordered commands, camera endpoints, audio
and sampled images. Across 184,763 rejected candidates the three passes
requested zero nodes and built zero poses. There were zero pose undo
writes. The workers prepared 3,242 model light commands across 139 jobs.

Build 19b [ran 82 tests](../build/test-results/native-frame-20261216/frame19b/tests.log).
79 passed, two lacked reference fixtures and the device constructor's
observed instruction trace differed. The build hash is
`a5aa25f855d6d73c7b5796aee4db7ee3f6bdf66859f7405c0d9c41ade2a3db65`.
The [trace correction](../build/test-results/native-frame-20261216/scene-allocation-observations.json)
restored the terminal count check at 16E733 inside a nested allocation.
It passed 400 scene fixtures and 213 physical allocator cases on relink.
The combined retest passed on 20b. The [seven gameplay comparisons](../build/test-results/native-frame-20261216/demand19.json)
passed on build 19b, matching 818 digests, 184,763 early rejections with
no full pose work in those tests and zero pose undo writes. Movement used
two variable resets, ten range samples and 32,099 direct searches with no
refusals.

The [rebuild with physical page pinning](../build/test-results/native-frame-20261216/frame18b.json)
passed [75 tests](../build/test-results/native-frame-20261216/frame18b/report.json).
Its SHA-256 is `1939224ddb765e47a85ddfcb1c49d4ebbb78bc213c2ac2d7feb62e3a10e0b753`.
Movement passed with all 1,088 groups and 5,376 fields, 32,099 direct
searches and 75 model light jobs. All [seven cases](../build/test-results/native-frame-20261216/demand18.json)
passed with 818 matching gameplay digests, zero render field undo writes
and 184,763 early rejections across the three visibility passes. The
workers prepared 3,242 model light commands across 139 jobs.

The [eighteenth integrated build](../build/test-results/native-frame-20261216/frame18.json)
passed [75 tests](../build/test-results/native-frame-20261216/frame18/report.json).
Its SHA-256 is `277fe54c50f4b124a8c9c9c03e87e42f30a1585fa3fe5eb01a0de0f27baa7441`.
The [movement comparison](../build/test-results/native-frame-20261216/pre18.json)
matched the reference path. Its only failed check was the 384 declined
write groups on physical pages. This build predates the fix.

The [seventeenth integrated build](../build/test-results/native-frame-20261216/frame17.json)
passed [69 tests](../build/test-results/native-frame-20261216/frame17/report.json).
Its SHA-256 is `0f512f8f18b164b464313f9e62adb0bf52df7f31d6fdd27ba7bd3bf53f346fbe`.
It includes nested record selection and grouped stores. The overlay
lookup, complete damage group and lighting changes came later.
All [seven comparison cases](../build/test-results/native-frame-20261216/demand17.json)
matched gameplay, commands, audio, visibility and sampled images. Six
passed all checks. Movement failed the field group check with 384
declined groups. All seven passed on build 18b with physical page pinning.

The [sixteenth integrated build](../build/test-results/native-frame-20261216/frame16.json)
passed [68 tests](../build/test-results/native-frame-20261216/frame16/report.json).
Its SHA-256 is `f8d18b0861a954f391eb8ab6a771f51370f057ebf4da224eef6e1357a193b61d`.
All [seven comparisons](../build/test-results/native-frame-20261216/demand16.json)
matched 818 gameplay digests, commands, audio, visibility order and sampled
output. Across 1,409 displays there were zero pose undo writes, later
requests for rejected poses or scene sampling retries.
The build predates the nested animation lookup and grouped stores below.

The [fifteenth integrated build](../build/test-results/native-frame-20261216/frame15b.json)
passed [67 tests](../build/test-results/native-frame-20261216/frame15b/report.json) on rerun.
Its SHA-256 is `1c7e3ac88252abafd424f98787d7e88a1fa89fbd2389e3197be4f1d43ff03b38`.
The [first run](../build/test-results/native-frame-20261216/frame15/tests.log) hit the
60 MiB limit during snapshot adoption. Both runs used identical source and
test inventories. Five further runs under the same cap passed
([1](../build/test-results/native-frame-20261216/adopt151/report.json),
[2](../build/test-results/native-frame-20261216/adopt152/report.json),
[3](../build/test-results/native-frame-20261216/adopt153/report.json),
[4](../build/test-results/native-frame-20261216/adopt154/report.json),
[5](../build/test-results/native-frame-20261216/adopt155/report.json)).
The 65–85 comparison has 534 literal statements across nine routines.
Extending the run to 380 ticks exposed 210,191 more statements on
the later events. This build predates the command state, unit and collision
services and direct record searches.
The [seven build 15 comparisons](../build/test-results/native-frame-20261216/demand15.json)
passed with 818 matching gameplay digests, matching sampled output and
zero pose undo writes.
The [full pose comparison](../build/test-results/native-frame-20261216/precheck8.json)
used [build 8](../build/test-results/native-frame-20261216/frame8.json)
for movement, effects and split audio. The
[on-demand comparison](../build/test-results/native-frame-20261216/demand9.json)
passed those three cases plus Dune and Highplains on [build 9](../build/test-results/native-frame-20261216/frame9.json).
The [pre-change comparison](../build/test-results/native-frame-20261216/baseline9.json)
passed all 20 cases and both cadence checks on build 9.
Checked subtasks below identify the evidence for each result. Open items still
need implementation or testing in the combined build.

</details>

</details>

**Progress estimate on December 20** · About 95% across the five objectives.
This estimate gives each objective equal weight. It reflects the remaining
implementation and verification work. A checked subtask can be much smaller
than a remaining acceptance check.

| Area | Estimate | Remaining evidence or implementation |
| --- | ---: | --- |
| CPU execution | 92% | Verify the remaining argument and register transfers across the complete live suite |
| Memory access | 96% | Reconcile uses and refusals of the new field views on the final routes |
| Simulation and rendering | 96% | Repeat the full comparison against the starting port |
| Object visibility | 96% | Verify the full view and consumer comparisons after the new callers |
| Multithreading | 96% | Repeat both orders after integration and measure the completed changes |

## Critical

- [ ] **CPU execution.** Replace translated execution and reconstructed
  Xbox calling conventions on the live simulation and frame preparation
  paths with typed native calls. Trace the actual callers and callees.
  Verify that the converted paths perform no translated dispatch or virtual
  stack round trips. Count remaining fallbacks separately and compare
  return values, arithmetic state, faults and observable writes with TU1.5.
  - [x] Close the newly reached CPU work in the [24-map firing sweep](../build/test-results/native-frame-20261216/mapreach34.json).
    Backwash at 380 ticks matched all gameplay and output checks. It
    executed 3,410,241 translated statements in 36 routines. Four
    collision routines accounted for 3,255,929. The other active work
    included support for effects, strings, scene devices, multiplayer
    and world queries. All 24 maps matched 2,210 state comparisons and
    their sampled outputs. Ten passed the CPU check. The other 14 reached
    101 routines and executed 4,569,832 translated statements.
    - [x] Check feature intersections, feature gathering and projection.
      [Four intersection routines](../build/test-results/native-frame-20261216/backwash-effect/ray-original.json) matched the Xbox image across
      160 paths and 5,176 writes. [Another eight routines](../build/test-results/native-frame-20261216/backwash-update/physical.json)
      matched 192 paths and 12,588 writes. The [collision](../build/test-results/native-frame-20261216/backwash-effect/ray-sanitized.json)
      and [feature](../build/test-results/native-frame-20261216/backwash-update/sanitizer.json) sanitizer runs passed. The [extended comparison](../build/test-results/native-frame-20261216/backwash-update/release.json)
      also checked interruptions and changes to tracing after a child call.
    - [x] Verify the live physics, scene, map and command calls.
      - [x] Isolate the [Needle collision branch](../build/test-results/native-frame-20261216/moppfall34.json). The same
        19 statements ran 129 times. Implement both missing diagonal
        plane variants with their original byte bias, instruction order
        and register destinations. Compare four diagonal branches and
        three key operations in both compiled owners. [Original image](../build/test-results/native-frame-20261216/diagonals35b.json)
        and [sanitizer](../build/test-results/native-frame-20261216/diagonals35bsan.json) checks passed 448 inputs and 5,712 comparisons
        per mode. Direct execution matched the physical x87 rounding bit
        on 42 inputs where the retained implementation missed it.
      - [x] Check [contact directions, chain cleanup, transforms and submission](../build/test-results/native-frame-20261216/contact35.json)
        against all 165 sites. Match callback order and the saved stack
        pointer on a failed matrix write. [Sanitizers](../build/test-results/native-frame-20261216/contact35san.json) passed.
      - [x] Reuse the [radial query](../build/test-results/native-frame-20261216/radial35b.json) with the CombatAction
        child table and check all seven continuations. The census test
        omits the store observer as required by that adapter. The
        normal test retains the observer and faults after each store
        site. [Sanitizers](../build/test-results/native-frame-20261216/radial35bsan.json) passed.
      - [x] Bind the CombatAction copies of [collector release](../build/test-results/native-frame-20261216/collector35b.json)
        and [closest point](../build/test-results/native-frame-20261216/proximity35b.json). Cover 10 and 26 returns respectively
        across their compiled callers. The [release](../build/test-results/native-frame-20261216/collector35san.json) and [query](../build/test-results/native-frame-20261216/proximity35san.json)
        sanitizer runs passed. Virtual calls dispatch by site even
        when the selected method has a local direct binding.
        Add [collector](../build/test-results/native-frame-20261216/collector37b.json) and [proximity](../build/test-results/native-frame-20261216/proximity37b.json) fixtures that place a direct
        child address in all six virtual slots. The tests must see every
        virtual dispatch, including the right cleanup for each site.
        [Collector](../build/test-results/native-frame-20261216/collector37bsan.json) and [proximity](../build/test-results/native-frame-20261216/proximity37bsan.json) sanitizers passed.
      - [x] Check the [lift and constraint calls](../build/test-results/native-frame-20261216/backwash-effect/forces-original.json) including
        33 child returns, direct callbacks and remapped instruction
        sites. The original i386 replay had 31 differences in AF after
        a shift, where x86 leaves AF undefined. Both child prefixes
        replace those flags before reading AF. Preserve the original
        port's flag model. [Sanitizer run](../build/test-results/native-frame-20261216/backwash-effect/forces-sanitized.json).
      - [x] Check the seven [notice and language routines](../build/test-results/native-frame-20261216/notices35.json).
        Each mode matched 93,575 comparisons. Normal tracing covered 290
        reachable instruction sites and 10 returns. The original unsigned
        branch above UINT32_MAX cannot be taken. [Sanitizer run](../build/test-results/native-frame-20261216/notices35san.json).
      - [x] Check seven [parameter, query and particle helpers](../build/test-results/native-frame-20261216/records35.json).
        The tests include overlapping input and output, faults between
        fields and changes to child state. Each mode matched 87,648
        comparisons. [Sanitizer run](../build/test-results/native-frame-20261216/records35san.json).
      - [x] Check the remainder callback on vehicle motion. All nine
        [sampled fallbacks](../build/test-results/native-frame-20261216/zerocursor34c.json) had a valid remap and an empty
        destination callback. Keep the original fallback for active
        observation or incomplete mappings. The extended test compares
        floating-point state and return faults in [release](../build/test-results/native-frame-20261216/remainder35.json)
        and [sanitizer](../build/test-results/native-frame-20261216/remainder35san.json) runs.
      - [x] Match seven [Waterworks damage routines](../build/test-results/native-frame-20261216/waterworks-damage/release.json) across 81,598
        comparisons per mode, 1,058 instruction sites and 34 returns.
        The original Xbox image ran through 107 complete calls and 61
        prefixes with 3,447 ordered writes. The [sanitizer run](../build/test-results/native-frame-20261216/waterworks-damage/sanitizer.json)
        passed 43,966 comparisons per mode.
      - [x] Verify [scene shadow calls](../build/test-results/native-frame-20261216/backwash-effect/shadow-original.json) across 30,523 comparisons
        and 80 complete original executions with 9,539 ordered stores.
        The [sanitizer run](../build/test-results/native-frame-20261216/backwash-effect/shadow-sanitized.json) included 6,523 faults.
      - [x] Test [motion setup and processing](../build/test-results/native-frame-20261216/backwash-live/motion-production.json) across 17,440 comparisons,
        4,992 faults and 96 resumptions. The original image executed
        8,158 instructions in 96 cases. [Sanitizers](../build/test-results/native-frame-20261216/backwash-live/motion-sanitizers.json) passed.
      - [x] Validate [31 LiveSupport routines](../build/test-results/native-frame-20261216/backwash-live/production-gcc.json) including 65 child and
        nine provider continuations. All 94,865 comparisons passed,
        including 47,123 injected faults. The physical run covered
        792 calls and 6,280 writes. In 21 prefixes the CPU left the
        undefined auxiliary carry flag set after the shift at 111E53.
        The port cleared it. The next child replaces that flag before
        using it. All 48 complete linked returns matched. Preserve the
        original port behavior. [Sanitizers](../build/test-results/native-frame-20261216/backwash-live/live-sanitizers.json) passed. The
        [repeat](../build/test-results/native-frame-20261216/backwash-live/live-physical-map-helper.json) with the shared physical observer also passed.
      - [x] Check [body queries](../build/test-results/native-frame-20261216/body36.json) and [group callbacks](../build/test-results/native-frame-20261216/evt36.json), including the
        counter reads and child return sites. Run all [24 map helpers](../build/test-results/native-frame-20261216/allhandlers37.json)
        together. Normal tracing matched 317,489 comparisons, including
        45,788 faults. The counting path matched 314,502 comparisons.
        [Sanitizers](../build/test-results/native-frame-20261216/allhandlers37san.json) passed. All 72 modified controls were rejected.
      - [x] Execute the [24 helpers against original instructions](../build/test-results/native-frame-20261216/originalmap37d.json).
        Compare 183 complete returns, 201 prefixes ending at a child
        entry and 2,850 ordered stores. The record constructors execute
        both original child calls. The clock buffer is full for the
        physical run. The source comparison covers both counter reads.
        At 22B732, all 16 returns differed on the undefined auxiliary
        carry flag from a shift. Run both particle caller prefixes with
        the incoming flag set and cleared. The 32 pairs produced matching
        state, memory and writes. The [sanitized repeat](../build/test-results/native-frame-20261216/allhandlers37s2.json) passed.
      - [x] Match both [model lighting calls](../build/test-results/native-frame-20261216/backwash-effect/model-original.json) across all 168 sites,
        80 physical returns and 1,079 ordered writes. The 24 undefined
        auxiliary flag differences after D5B41 did not affect the
        replayed caller. Check both the [raw provider](../build/test-results/native-frame-20261216/backwash-effect/model-raw.json) and
        [sanitized provider](../build/test-results/native-frame-20261216/backwash-effect/model-sanitized.json).
      - [x] Check [12 world query routes](../build/test-results/native-frame-20261216/world-observed/release.json) across 946 instruction
        sites and 32 child returns. Correct the call site for an empty
        contact property list. The [sanitizer comparison](../build/test-results/native-frame-20261216/world-observed/sanitizer.json)
        and [physical checks](../build/test-results/native-frame-20261216/world-observed/physical.json) passed. The four new calls reached
        36 complete returns and 60 first-child boundaries on i386.
      - [x] Compare the three [collision probe callers](../build/test-results/native-frame-20261216/backwash-live/probe-production.json)
        including object, instance and BSP hits. The 72 i386 runs covered
        104,739 original instructions and 20,764 ordered stores. Repeat
        the differential tests under [sanitizers](../build/test-results/native-frame-20261216/backwash-live/probe-sanitizers.json).
      - [x] Trace the [remaining Headlong branch](../build/test-results/native-frame-20261216/moppfall37.json).
        All 14 visits reached the same eight instructions at 30B1DB
        through 30B1F5. The [operand probe](../build/test-results/native-frame-20261216/moppfall37e.json) found offset 4095
        with both bytes readable on separate pages. Preserve the original
        timing of the last two reads on the six-byte path.
        [Release](../build/test-results/native-frame-20261216/slab38b/report.json) and [sanitizers](../build/test-results/native-frame-20261216/slab38bsan/report.json) covered
        disjoint pages, missing inputs, callbacks and stack aliases.
      - [x] Test both 30B1DB and 30B17D with operands crossing pages.
        A [sanitizer run](../build/test-results/native-frame-20261216/moppslab38san2.json) exposed an x87 status store
        that could overwrite the low bits of a pending destination address.
        The [Clang instruction check](../build/test-results/native-frame-20261216/slab-registers38.json) found no overlapping
        registers in 14 sequences after declaring the early clobber.
        [GCC](../build/test-results/native-frame-20261216/moppslab38d.json) and [Clang with sanitizers](../build/test-results/native-frame-20261216/moppslab38san3.json)
        each matched all 576 i386 cases including 128 slab inputs, 2,140
        interrupted paths and 1,340 read faults per mode. The retained
        control still lacks 84 C1 rounding bits. The direct path matches
        the Xbox results. The [six related tests](../build/test-results/native-frame-20261216/moppwide38/tests.log) also
        passed [under sanitizers](../build/test-results/native-frame-20261216/moppwide38san/tests.log).
      - [x] Recheck the active interval on [Headlong](../build/test-results/native-frame-20261216/mapreach38.json).
        Build 38 matched all 66 state checks and sampled outputs.
        All 444 literal observations were clock samples. None of the
        520,485 entries executed translated statements. The site report
        identified 107,222 calls through the shared entry point.
    - [x] Recheck both the active interval and all seven marked phases.
      The [complete map report](../build/test-results/native-frame-20261216/map-calls38.json) records all 24 passes. The
      standard route audit and the later direct transfers are separate.
  - [x] Count the nearest instrumented caller on every executor and
    reconcile incoming counts to entries before, during and after the
    joined interval. The [accounting test](../build/test-results/native-frame-20261216/edges37/tests.log) exercises two threads, recursive
    calls and 768 exceptional exits. A decreasing edge must fail even
    if the per-function totals still balance. Uninstrumented calls may
    lie between the two observations.
  - [ ] Identify the remaining live register transfers through
    `required_entry_original`. There were 3,784,023 entries in the
    [standard audit](../build/test-results/native-frame-20261216/standard-boundaries34.json). Distinguish observable Xbox state from
    argument transport at these boundaries.
    - [x] Record changed GP registers, XMM low and high lanes, flags,
      control words and floating-point status on return and unwind in
      the accounting executable. The [42 checks](../build/test-results/native-frame-20261216/controls55m.log)
      include nested failures on independent threads. The original
      [block scan](../build/test-results/native-frame-20261216/gpScan55b.json) reached all 1,628 first block ends
      for build 51b. Two blocks exceeded the old 128-instruction limit.
      [Seven checks](../build/test-results/native-frame-20261216/dispatchControls55b.log) cover long blocks, partial
      registers, direct calls, address uses and PUSH instructions.
    - [ ] Join those changed-register counts to the final measured
      dispatches. Inspect the actual host code where the original
      continuation reads the same register. A whole-register match
      alone cannot establish a live return value.
      - [x] [Build 66](../build/test-results/native-frame-20261216/serialDispatch66.json) joined 889,159 returns,
        124,032 entries and 23,861 tails across 1,100 routes. The
        [host readers](../build/test-results/native-frame-20261216/hostGP66.json) cover 244,261 possible GP uses
        across 363 routes at 320 sites. There were 139,769 low-byte,
        2,136 low-word, 102,217 full EAX and 139 ECX overlaps. The
        [16 negative checks](../build/test-results/native-frame-20261216/hostGP66checks.json) all detected the
        changed inputs. The [other readers](../build/test-results/native-frame-20261216/hostReaders66.json)
        account for 9,711 XMM and 9,027 x87 depth overlaps, with 435
        further PUSH-only matches. This identifies candidate reads.
        Individual branches can skip the use.
      - [x] [Build 62](../build/test-results/native-frame-20261216/serialDispatch62.json) joined 1,041,979 returns,
        129,079 entries and 23,861 tails. First-block operands overlap
        changed bytes on 353,578 returns, including 325,870 GP, 18,681
        XMM and 9,027 x87 depth matches. Another 435 only push a
        changed value. The [GP review](../build/test-results/native-frame-20261216/useSerial62.json) finds EAX
        on 325,731 and ECX on 139.
      - [x] Match the [host register readers on 62](../build/test-results/native-frame-20261216/hostGP62.json).
        All 371 routes at 325 sites have line ranges and hashes.
        The 325,870 overlaps split into 196,609 low-byte, 2,136 low-word,
        126,986 full EAX and 139 ECX uses. At BD119 the first operand
        is AX but BD123 stores EAX. At EA885 the full register is masked
        to a player index. The [replay](../build/test-results/native-frame-20261216/check_host_gp.py) uses all original
        reads in the first block. It rejected [16 corruptions](../build/test-results/native-frame-20261216/hostGP62checks.json).
        The [floating-point and PUSH review](../build/test-results/native-frame-20261216/hostReaders62.json) covers
        all 30 other sites. Nine read XMM0 on 18,681 overlapping returns,
        15 used the x87 stack on 9,027 and six only pushed a changed
        value on 435. These joins establish potential uses. A caller
        can still take a branch that skips a particular read.
    - [x] Add an accounting-only scope to the innermost required
      transfer. Record bank read attempts and granted views for the
      entry ESP word and the next 16 words separately. No data is
      read by the counter. The [32 checks](../build/test-results/native-frame-20261216/controls42c.log) include
      nesting, exceptions, foreign banks, invalid rows and independent
      threads. These offsets can include caller locals, and direct
      page-pointer loads are outside this count.
    - [x] Reconcile [2,992,246 visits](../build/test-results/native-frame-20261216/dispatch45.json) across 1,239 sites
      with [the observed caller pairs](../build/test-results/native-frame-20261216/caller-summary45.json). Build 45
      removed a net [485,804 dispatcher visits](../build/test-results/native-frame-20261216/bridge45.json) since
      build 43. Gameplay, audio and sampled images agreed across
      all 44 routes. The 7,047,698 nearby scalar accesses include
      caller-owned structures. They do not count arguments alone.
    - [x] Pass three arguments and four fields directly into 304350
      from the two live call sites up to the first mutable child.
      Preserve the store order and reload mutable data on return.
      The [192 original Xbox cases](../build/test-results/native-frame-20261216/collection-update-physical47.json)
      matched 3,456 instructions and 1,728 writes through entry to
      2F36F0. The harness also stopped 64 calls at the child.
      The [wider regression](../build/test-results/native-frame-20261216/collection47a.json) covered all 19
      branches in 20,000 comparisons with 1,546 faults and 24,991,033
      ordered stores. All 35 mutations failed as expected.
    - [x] Preserve the operand order of the six scalar multiplications
      at CE074 when both operands are NaNs. The [352 facing cases](../build/test-results/native-frame-20261216/backwash-effect/facing-basis47original.json)
      matched 20,416 original instructions and 7,040 ordered stores.
      The [motion regression](../build/test-results/native-frame-20261216/backwash-effect/facing-motion47.json)
      compared 101,091 calls including 7,715 faults.
    - [x] Compare the prepared sphere query and cluster flood with
      the original routines. [128 original executions](../build/test-results/native-frame-20261216/sphere-check47/sphere-san.json)
      covered 176,906 instructions and 23,332 writes. The 632 comparisons
      included 328 direct calls, 186 injected faults and 96 invalidations.
      [Release and sanitizer outputs](../build/test-results/native-frame-20261216/sphere-check47/original-hash-comparison.json)
      agreed across the 12 controls.
    - [x] Record access width, entry stack offset and the current
      instruction cursor separately for each required call. The cursor
      may still point at an earlier operation. The [38 controls](../build/test-results/native-frame-20261216/controls48b.log)
      compare nested calls on two threads, reject lost reads and check
      that the detailed counts sum to the independent access totals.
    - [x] Verify register and flag state during interrupted BD080,
      BA970 and BAA40 stores. The [focused comparison](../build/test-results/native-frame-20261216/object-sphere48d.json)
      matched 224 injected stops on each of three routes, covered
      39 branches and rejected 32 changed implementations.
    - [x] Check the MOPP ray inputs before the shape and collector
      calls. The [release](../build/test-results/native-frame-20261216/mopp-release3/tests.log) and [sanitizer tests](../build/test-results/native-frame-20261216/mopp-san1/tests.log)
      exercised 217 cases including 50 interruptions. A child can
      change a stack argument, so the collector still reloads it when
      needed. The [shape comparison](../build/test-results/native-frame-20261216/mopp-shape-hit.json) covered
      8,000 cases and 118,912 stores.
    - [x] Take the 1D71EB body snapshot directly when its component,
      motion data, output and write policy remain valid. The [earlier
      44 routes](../build/test-results/native-frame-20261216/motion48inputs.json) made 38,576 calls here.
      [Release](../build/test-results/native-frame-20261216/motion48rel.json) and [ASan and UBSan](../build/test-results/native-frame-20261216/motion48san.json)
      matched all registers, flags, floating-point state, memory and
      2,272 ordered writes for 96 original executions through 1D8B20.
      Each mode covered 303 comparisons including 72 interruptions.
      Objects requiring a further transform still use the checked path.
    - [x] Exercise the short sphere bounds calculation at 2F4A15.
      [Release](../build/test-results/native-frame-20261216/sphere-release2/tests.log) and [sanitizers](../build/test-results/native-frame-20261216/sphere-san1/tests.log)
      covered 809 comparisons, 768 direct calls and 25 faults. The
      [motion suite](../build/test-results/native-frame-20261216/sphere-motion.json) passed 50,400 comparisons
      for each of three modes.
    - [x] Compare the complete player search and sphere query with
      stopped TU1.5 executions. The [first nine stops](../build/test-results/native-frame-20261216/sphere-check47/chain-pilot2.json)
      exposed seven interrupted register mismatches even though the
      completed searches and store prefixes matched. The [expanded test](../build/test-results/native-frame-20261216/sphere-check47/chain-all-initial.json)
      reached additional stops in 14CEA0. Recheck every defined flag and
      the interrupted floating-point stack alongside completed returns.
      The [wider run](../build/test-results/native-frame-20261216/sphere-check47/chain-all-fixed.json) passed
      64 completions and 101 interruptions in nine modes. A [separate
      rounding case](../build/test-results/native-frame-20261216/sphere-check47/chain-rounded-before.json) exposed a
      lost x87 C1 flag in 14CEA0. The [checked routine](../build/test-results/native-frame-20261216/sphere-check47/portal-specializer-scope.json)
      and direct path now match. The [sanitizer rerun](../build/test-results/native-frame-20261216/sphere-check47/chain-complete-san.json) matched
      64 completions and 101 stops. A [unit plane](../build/test-results/native-frame-20261216/sphere-check47/chain-rounded-final.json)
      reproduced the flag after the multiplication and both additions
      and cleared it after each intervening load in all nine modes.
    - [x] Pass the local view and unit directly into 168DED at 3D35A.
      The [release](../build/test-results/native-frame-20261216/models48rel.json) and [sanitizer](../build/test-results/native-frame-20261216/models48san.json)
      fixtures match 6,660 original instructions and 1,368 ordered writes
      across 96 model selection calls. Each ran 256 comparisons, including
      48 faults. Populated model callbacks can replace arguments or EBP.
      Discard the borrowed inputs before the first callback and test
      the changed frame separately. Check populated draws in the live run.
    - [x] Bind CD5B9 on the caller selected by multiplayer. On the
      [moving route](../build/test-results/native-frame-20261216/reach47.json) both 244FA5 and 2450F8 called
      the Sandbox copy of CD4A0 379 times each. All 758 CD5B9 calls
      still went to the World. The new [binding](../build/test-results/native-frame-20261216/eye48-pins.json)
      keeps the same four LiveSupport children and rejects five mutations.
      Both copies passed [release](../build/test-results/native-frame-20261216/aim48rel/tests.log) and [sanitizer](../build/test-results/native-frame-20261216/aim48san/tests.log)
      checks. Require positive direct calls in the next live run.
    - [x] Pass the 1F6D10 query inputs directly. Read the box again
      after the child. The [original comparison](../build/test-results/native-frame-20261216/collection-structure-aabb2.json)
      checked 20,000 cases, including 4,446 faults. [Release](../build/test-results/native-frame-20261216/collection-aabb-release/tests.log)
      and [sanitizers](../build/test-results/native-frame-20261216/collection-aabb-san/tests.log) also test changed
      bounds, partial XMM updates and interruptions at 1F6DAB and 1F6E5F.
    - [x] Pass the body placement matrix directly from 1D927E through
      2E4350. Preserve the private four-register save and axis table
      only on the diagonal path. The original positive branch ends in
      FSTP at 2E43A7. Its rounding direction was missing from C1.
      [Release](../build/test-results/native-frame-20261216/vectors49test-rotTool.json) and [ASan/UBSan](../build/test-results/native-frame-20261216/vectors49testSan-rotTool.json) now
      match 144 original executions, 46 positive and 98 diagonal,
      with 8,999 instructions and 1,694 ordered writes. The 333 cases
      include 63 interrupted calls. A separate verifier sampled entry
      exception flags after restoring the entry environment. Measuring
      the native flags before replay passed [8,000 comparisons and
      2,000 verifier cases](../build/test-results/native-frame-20261216/rotationOwner49b.json), including all five
      branches. Check admission in the live build.
    - [x] Pass local particle directions from 252289 and 2523AF to
      4EFA0, including the inline 176A40 route. Preserve both scratch
      stores and ECX's squared length on return. [Release](../build/test-results/native-frame-20261216/vectors49test-dirTool.json)
      and [sanitizers](../build/test-results/native-frame-20261216/vectors49testSan-dirTool.json) passed 762 comparisons
      each, including 192 original executions through both callers,
      84 interruptions, and 2,094 ordered writes across those callers.
      The direction and rotation fixtures each rejected a changed C1,
      store instruction and register. [The effect owner](../build/test-results/native-frame-20261216/effect49owner.json)
      passed 7,240 comparisons. [252100](../build/test-results/native-frame-20261216/propOwner49.json) and
      [4EFA0](../build/test-results/native-frame-20261216/normalizeOwner49.json) passed 8,000 each.
    - [x] Transfer structure and instance polygon arguments directly,
      keeping every readable stack byte for the checked path.
      [Release](../build/test-results/native-frame-20261216/polygon-typed-release5.json) and [sanitizers](../build/test-results/native-frame-20261216/polygon-typed-san2.json)
      each covered 128 original calls, 647 comparisons, 71 interrupted
      stores and all six controls. The [parent regression](../build/test-results/native-frame-20261216/polygon-child-final.json)
      passed 20,000 comparisons and rejected all 36 mutations.
    - [x] Pass object velocity, component frame and island inputs
      directly, rechecking the entity before any network notification.
      [Clang](../build/test-results/native-frame-20261216/sphere-check47/object-island-release.json),
      [GCC](../build/test-results/native-frame-20261216/sphere-check47/object-island-gcc.json) and [sanitizers](../build/test-results/native-frame-20261216/sphere-check47/object-island-san.json)
      each passed 1,076 original intervals in 26 modes. The 259
      interruptions include four differences limited to the undefined
      auxiliary flag after a shift. The caller and vehicle save paths
      now retain ESP at the original value when a PUSH fails.
    - [x] Add the multiple-body case at 1DC352. Preserve the first
      push before loading the handle even if the two addresses alias.
      [All five transfer sites](../build/test-results/native-frame-20261216/objects-47-verified.json)
      accounted for 96,030 calls on the 20 standard routes in build 47.
      This recount uses the frozen source inventory and [47 dispatch
      records](../build/test-results/native-frame-20261216/dispatch47std.json). A secondary report read a component
      source hash after the working build advanced to 48.
      [Clang, GCC and sanitizers](../build/test-results/native-frame-20261216/sphere-check47/object-final49.json)
      agreed across 1,409 original intervals, 26 configurations, 389
      interruptions and 17 aliases. The same four undefined flag
      differences were the only ones observed.
    - [x] Carry the clamped animation frame, owner and context directly
      from 1CEC4A into 1CE950. Keep every visible write and reload
      mutable arguments after the first event. [Release](../build/test-results/native-frame-20261216/seek49f.json)
      and [sanitizers](../build/test-results/native-frame-20261216/seek49fsan.json) matched 112 original
      intervals through the event boundary, 20,050 instructions and
      4,778 ordered writes. The 296 comparisons per mode included
      56 fault cases and 16 substitutions of the animation or step
      after that boundary. The [caller](../build/test-results/native-frame-20261216/seek49owner.json) and
      [callee](../build/test-results/native-frame-20261216/advance49owner.json) also passed 8,000 comparisons
      each with the typed transfer disabled.
    - [x] Read the [rotation](../build/test-results/native-frame-20261216/vectors50a-rotTool.json) and
      [direction](../build/test-results/native-frame-20261216/vectors50a-dirTool.json) constants at their individual
      addresses. The game maps adjacent words separately. Both layouts
      match TU1.5, including the [rotation](../build/test-results/native-frame-20261216/vectors50San-rotTool.json)
      and [direction](../build/test-results/native-frame-20261216/vectors50San-dirTool.json) sanitizer runs.
    - [x] Use the active presentation stack for BC190 inside 1DC270.
      Only the single and multiple body calls receive this authority.
      An incorrect entry, component, journal or watched range returns
      to checked dispatch. [Release](../build/test-results/native-frame-20261216/objects50b.json) covered 1,609
      cases in 26 modes and [sanitizers](../build/test-results/native-frame-20261216/objects50San.json) covered six.
    - [x] Reload the frame, owner, context and step after 1E5C80 can
      invoke the resource handler. [Release](../build/test-results/native-frame-20261216/seek50b-chTool.json) and
      [sanitizers](../build/test-results/native-frame-20261216/seek50San-chTool.json) matched 144 original paths,
      6,304 ordered writes and 328 comparisons per mode. Eight tests
      change all three caller words during the second lookup.
    - [x] Carry CD5A9's camera basis inputs to 11FA50.
      [Release](../build/test-results/native-frame-20261216/vectors50a-camTool.json) and [sanitizers](../build/test-results/native-frame-20261216/vectors50San-camTool.json)
      covered 192 original calls including 64 defaults and 1,600 stores.
    - [x] Test the [vehicle callers](../build/test-results/native-frame-20261216/cpu-vehicle50-summary.json),
      [effect children](../build/test-results/native-frame-20261216/sphere-check47/children50-typed.json)
      and [object scalar transfers](../build/test-results/native-frame-20261216/sphere-check47/scalar50-full.json)
      against TU1.5. The [31FBEF sweep](../build/test-results/native-frame-20261216/sphere-check47/sweep50-full.json)
      matched 19,593 writes in 110 original intervals with stops at
      all 14 reserve sites. The [sanitizer replay](../build/test-results/native-frame-20261216/sphere-check47/sweep50-san.json)
      also covers changed returns. Measure the actual caller counts.
    - [x] Map [2,634,870 build 48 visits](../build/test-results/native-frame-20261216/dispatch48.json) at 1,218
      sites. The original initial blocks flag 710,952 visits at 446
      sites as candidates. The [listener review](../build/test-results/native-frame-20261216/listener48-operands.json)
      identified 4,874 actual argument reloads after a callback among
      219,733 nearby scalar reads. The other 214,859 read collector
      fields or the virtual function table. Keep that callback boundary.
      The [51b recheck](../build/test-results/native-frame-20261216/collector55Source.md) reconciles every read
      at 185154 into the argument or the caller's collector record.
      Six field reads after possible intervening stores must remain
      ordered unless the output is demonstrably disjoint.
    - [x] Pass admitted collision records through 304C50 and 2F4990.
      [The focused checks](../build/test-results/native-frame-20261216/cpu-transfer49-summary.json) cover 617
      comparisons, 256 physical intervals, 32 direct interruptions
      and three source mutations. The three Xbox FS registration
      instructions between the intervals were checked against the
      source and bytes. They were excluded from the Linux CPU runs.
      [The remaining transform](../build/test-results/native-frame-20261216/record49pair.json) ran through its
      return in 128 contact cases. [Surface inputs](../build/test-results/native-frame-20261216/polygon49final.json)
      matched 647 comparisons, including 127 interruptions.
    - [x] Pass the 17BA85 product through the two gameplay owners.
      [Clang](../build/test-results/native-frame-20261216/sphere-check47/basis49-release.json),
      [GCC](../build/test-results/native-frame-20261216/sphere-check47/basis49-gcc.json) and
      [sanitizers](../build/test-results/native-frame-20261216/sphere-check47/basis49-sanitize.json) matched
      192 original intervals per owner. The tests exercised 224 direct
      calls, 160 overlapping inputs, 90 controls and 58 interruptions.
    - [x] Resolve read-only WORLD effect outputs in private host storage
      with the original SSE product. Revisit the full chain through
      the checked routine when adjustment or private scratch requires
      it. [Release](../build/test-results/native-frame-20261216/worldEffects49a.json) and
      [sanitizers](../build/test-results/native-frame-20261216/worldEffects49san.json) matched 15,198 original
      instructions across 128 transforms, including 96 products and
      32 copies. The controls withheld 108 unsafe requests.
    - [x] Bind CD5A9 to the perpendicular calculation for the Sandbox
      camera. Read the three components from a single view and retain
      the original scratch writes. The [release comparison](../build/test-results/native-frame-20261216/cameraBasis50b.json)
      and [sanitizer run](../build/test-results/native-frame-20261216/cameraBasis50san.json) matched 9,728 original
      instructions across 192 inputs, including 64 default-axis cases,
      1,600 stores and 13 control settings. Both inputs include the
      comparison runner's three initial stack words. The first trial
      differed in those 12 bytes before execution.
    - [x] Pass effect part arguments at 17C239 and object body selectors
      at 17C3B7 and 17C55C. [Release](../build/test-results/native-frame-20261216/sphere-check47/children50-full.json)
      and [sanitizers](../build/test-results/native-frame-20261216/sphere-check47/children50-san.json) matched 156
      original intervals with 136 direct and 20 checked calls. The 158
      separate controls per mode cover interrupted calls and argument
      replacement after callbacks against the prior port path. Live
      caller counts remain to be verified.
    - [x] Count direct reads in the ray caller, shared byte reader,
      World queries and movement fields in the measurement build.
      The [initial control](../build/test-results/native-frame-20261216/read63red.log) missed ten reads. The
      [enabled and disabled test](../build/test-results/native-frame-20261216/read63a.log) checks the offset,
      width and instruction of the actual load. It counts a granted
      view independently, excludes a foreign bank and offset 68 and
      counts each crossing provider read once. All [46 accounting](../build/test-results/native-frame-20261216/controls63b.log),
      [ten dispatcher](../build/test-results/native-frame-20261216/dispatchControls63.log) and [eight replay](../build/test-results/native-frame-20261216/ctrlClock63.log)
      checks passed. Six more owners now record direct copies in
      collision queries, component motion, effect updates and steering.
      The [46 accounting tests](../build/test-results/native-frame-20261216/controls63final.log) and [ten dispatch checks](../build/test-results/native-frame-20261216/dispatchControls63final.log)
      also pass with the new controls. Build 62 predates these changes.
    - [ ] Reconcile measured stack access with all observed dispatcher
      routes and the original instruction mapping. Review the highest
      counts against the actual host routines.
      - [x] [Build 66](../build/test-results/native-frame-20261216/stack66-closure.json) accounts for all 1,100
        dispatcher routes. The [nearby reads](../build/test-results/native-frame-20261216/stack66-roles-66.json)
        consist of 2,101,873 scalar reads and 162,969 provider or
        wider accesses. The largest group reads 1,104,253 caller
        fields. Of 30,820 view grants, 7,259 check an output alias.
        [Return-region records](../build/test-results/native-frame-20261216/stack66-returns-66.json) include
        1,021,472 loads and 15,075 grants. They count access starts.
        Of the 35,255 visits without a load starting at the return
        word, 14,592 ray calls read from four bytes below it, 20,077
        effects calls start eight bytes below, 472 forward to a
        child and 114 use a weapon span. The 619 first-block
        signatures reconcile to the host code and original instructions.
        A matching address does not prove a live argument.
        [All 16 independent changes](../build/test-results/native-frame-20261216/stack66-checks-all.json)
        invalidated the proof.
      - [x] [Build 62](../build/test-results/native-frame-20261216/stack63-62.json) measured all 1,194,919 visits
        across 1,117 routes. Of 1,663,894 nearby load events, 446,555
        use caller fields, 245,318 repeat a required read, 34,626
        access mutable slots, 51,784 read initial inputs and 719,278
        read later or repeated inputs. Review the other 166,333,
        including 68,193 with a first-block match. The 23,782 view
        grants include 7,259 output alias checks.
      - [x] [Identify 6,667 allocator events](../build/test-results/native-frame-20261216/allocatorRoles62.json)
        in that remainder. All 37 sites retain the caller PC until
        the next child. At 149DA0, 2,138 calls each load class and
        size. At 149E00, 797 calls each load pointer, class and size.
        Each offset matches the original instruction after accounting
        for the pushes. These are input reads.
      - [x] [Classify the remaining 166,333 nearby reads](../build/test-results/native-frame-20261216/stack64-roles-62.json)
        on build 62 by caller and instruction, including the allocator
        events above. Check return-word activity separately and repeat
        against the final live call set.
      - [x] [Separate return-word operations](../build/test-results/native-frame-20261216/stack64-returns-62.json)
        on 62. Of 921,060 reads with a RET cursor, 3,132 were caller
        pops while a child's cursor remained visible. The 95,859
        non-RET reads split into 59,663 native pops, 19,846 checks
        or observer reads and 16,350 return-word relocations. The
        [route table](../build/test-results/native-frame-20261216/stack64-returns.md) identifies 321 routes with
        no return sample plus 110 unsampled calls on one conditional
        route. Recheck those with direct-copy accounting.
      - [x] [Reconcile build 60](../build/test-results/native-frame-20261216/stack63-60.json) across 1,146 transfers
        and 2,241 caller links. Of 1,922,295 nearby reads, 1,755,962 have
        an identified source role. Another 68,193 matched a first-block
        operand and 98,140 fell outside that match. Keep both groups open.
        Of 23,782 granted views, 7,259 checked output destinations.
        All [12 corruptions](../build/test-results/native-frame-20261216/stack63-checks.json) failed as expected.
      - [x] Classify [1,159 routes in the accounting comparison](../build/test-results/native-frame-20261216/serialDispatch57.json).
        Of 1,576,037 visits, 764,922 used routes with only return-region
        activity, 631,867 had nearby reads or scalar access, 412 had only
        nearby view grants and 178,836 had no sample. Of 2,001,437
        nearby scalar reads, 394,372 matched the exact PC, size and
        displacement of a first-block operand. The 485,428 visits with
        possible register reuse use whole-register overlap. The next
        comparison narrows that count to individual bytes.
      - [x] Reconcile all [1,172 routes](../build/test-results/native-frame-20261216/dispatch52.json). Of 1,861,536
        visits, 937,311 used sites with observations confined to the
        return region. Another 744,977 used sites with a nearby read
        or scalar access, 412 used sites with nearby views alone and
        178,836 had no sampled access. All were measured. Of 2,533,279
        nearby scalar accesses, 629,649 matched a first-block operand.
        [The largest group](../build/test-results/native-frame-20261216/collector55Source.md) includes 214,859
        mutable collision field reads and 4,874 argument reloads.
        For 17EB76, [17,007 initial reads](../build/test-results/native-frame-20261216/contrail56-source.md) can
        use fresh native arguments. The other 36,166 follow calls that
        can change the name or object. The 28,981 calls at 17C249 had
        no stack parameters.
      - [x] Join the [observed addresses](../build/test-results/native-frame-20261216/operands50b.json) on all
        1,203 routes to their independent totals. Of 2,224,112 visits,
        1,229,121 were on routes with only a return-region access,
        815,743 on routes with nearby reads, 412 with nearby view grants
        only and 178,836 with no sample. All visits had coverage. Of
        2,814,003 nearby scalar loads, 685,859 matched the exact PC,
        width and displacement of an entry-block operand. Later EBP
        references can address records. A stale cursor may still identify
        a caller or return instruction. The [five checks](../build/test-results/native-frame-20261216/dispatchControls52.log)
        distinguish TEST from FSTP, verify widths and reject unmatched
        counts. Keep responsibility for each argument with its actual
        caller until source review confirms the transfer.

    - [x] Map [all 3,832,067 dispatcher visits](../build/test-results/native-frame-20261216/dispatch42.json).
      Build 42 used 898 direct and 316 indirect call sites, 16 tail
      transfers and 44 same-address entries. Of the 1,274 routes, 140
      required a PC remap. All visits were measured. On 80 routes
      367,399 visits read nearby stack data and 43,954 received views.
      These populations overlap. A view may include output or caller
      storage and does not by itself identify an argument.
    - [x] Reconcile [3,478,050 dispatcher visits](../build/test-results/native-frame-20261216/dispatch43.json).
      All were measured, with 254,962 visits reading near the incoming
      stack and 43,954 receiving nearby views across 78 sites. The
      [seven changed sites](../build/test-results/native-frame-20261216/bridge43.json) account for the full drop
      of 354,017 visits. Both move-node calls and all three update calls
      left the dispatcher. Each sound direction and location site still
      had 13,482 calls from a separate parent. Keep these sites open.
      Whole-process counts include startup and shutdown outside the
      measured loop. These totals must stay separate.
    - [x] Pass the six inputs at 2C308B and 2C37FB directly to 16C620.
      Check the committed caller words once and consume the prepared
      inputs only in that child. [Release](../build/test-results/native-frame-20261216/rays44b/tests.log) and
      [ASan/UBSan](../build/test-results/native-frame-20261216/rays44bsan/tests.log) passed all three tests with
      1,216 comparisons and 128 injected faults. The [contact](../build/test-results/native-frame-20261216/contact44b.json)
      and [swarm](../build/test-results/native-frame-20261216/swarm44a.json) tests also caught eight changed controls.
    - [x] Pass the committed inputs to 16C620 from two reach tests,
      aim visibility, target motion, muzzle adjustment and three
      occlusion calls. [Release](../build/test-results/native-frame-20261216/rays46b/tests.log) and
      [sanitizers](../build/test-results/native-frame-20261216/rays46bsan/tests.log) passed six tests apiece.
      The [original reach and aim callers](../build/test-results/native-frame-20261216/backwash-effect/gameplay-rays46original.json)
      and [their sanitizer checks](../build/test-results/native-frame-20261216/backwash-effect/gameplay-rays46originalsan.json)
      matched 352 comparisons across nine settings with controlled
      collision results. The [aim regression](../build/test-results/native-frame-20261216/aim46a.json) and
      [sanitizers](../build/test-results/native-frame-20261216/aim46asan.json) matched 14,724 comparisons per mode.
      The [occlusion regression](../build/test-results/native-frame-20261216/occlusion46b.json) and
      [sanitizers](../build/test-results/native-frame-20261216/occlusion46bsan.json) matched 95,274 ordered accesses
      across 662 checked calls. [37 counter tests](../build/test-results/native-frame-20261216/controls46b.log)
      cover the new reports and reject malformed totals.
    - [x] Reconcile live direct ray calls, input refusals and faults
      against the original 6,426 and 6,554 visits. [All 44 routes](../build/test-results/native-frame-20261216/transfer-report47.json)
      matched those counts with zero input refusals, policy refusals
      or faults. The 7,510 lightmap queries also passed with zero
      refusals or faults. These counters include startup.
    - [x] Share the checked 16C620 handoff with lightmap probes at
      14DB16 and 14DBA8. Preserve the secondary query's mask update
      and validate the six inputs after writing the return address.
      The projectile rewind sites are separate. The [release](../build/test-results/native-frame-20261216/rays45a/tests.log)
      and [sanitizer](../build/test-results/native-frame-20261216/rays45san/tests.log) comparisons cover 2,432
      cases per mode, with the two reference switches tested separately.
      [The lightmap fixtures](../build/test-results/native-frame-20261216/light-rays45.json) and
      [sanitizers](../build/test-results/native-frame-20261216/light-rays45san.json) matched 96,120 comparisons,
      7,862 faults and 906,103 stores. Both rejected a changed store.
      Check live usage against the 7,510 dispatcher visits at 14DB16.
    - [x] Carry the sealed display binding into the render root. Route
      lightmap rays through the original bank only when the private
      bitmap adapter is idle or complete and its owner still matches.
      [Release](../build/test-results/native-frame-20261216/projected46d/tests.log) and [sanitizers](../build/test-results/native-frame-20261216/projected46dsan/tests.log)
      passed eight tests each, including 576 projected cases per mode.
      The [bitmap comparison](../build/test-results/native-frame-20261216/bitmap46a.json) and [sanitizers](../build/test-results/native-frame-20261216/bitmap46asan.json)
      covered 453,368 cases, 53,846 faults and 7,690,417 ordered writes.
    - [x] Keep the damage marker call at B9CD8 inline in its callback
      storage. [Release](../build/test-results/native-frame-20261216/backwash-live/damage-marker-46-release.json) and
      [sanitizers](../build/test-results/native-frame-20261216/backwash-live/damage-marker-46-sanitizers.json) covered
      696 comparisons including 96 original machine-code checks.
      Check [allocations before](../build/test-results/native-frame-20261216/backwash-live/damage-marker-46-allocation-before.json)
      and [after](../build/test-results/native-frame-20261216/backwash-live/damage-marker-46-allocation-after.json) for
      construction and copies of the callback.
    - [x] Share one admission check between the secondary shadow
      callers at 134E2A and 134EE0 and their receiver. The [release](../build/test-results/native-frame-20261216/shadow-call46-release2/tests.log)
      and [sanitizer tests](../build/test-results/native-frame-20261216/shadow-call46-sanitizers.json) passed. The
      [original caller comparison](../build/test-results/native-frame-20261216/shadow-call46-physical.json) matched
      12,144 ordered writes across 384 cases. The 360 joined
      calls included both rejections and normal completions. The
      other 24 cases retained the overlap fallback.
    - [x] Carry the two steering inputs from F1482 through the finite
      37CE0C power calculation. Preserve the original return locations
      and control word. The [ordinary caller test](../build/test-results/native-frame-20261216/vehicle46c.json)
      and [sanitizers](../build/test-results/native-frame-20261216/vehicle46csan.json) passed 61,070 comparisons
      with 3,726 interruptions.
      [Release](../build/test-results/native-frame-20261216/steer-hw46c.json) and [ASan/UBSan](../build/test-results/native-frame-20261216/steer-hw46dsan.json)
      matched 896 cases and 1,760 child states. The original image
      matched all 192 runs through F1487, covering 10,976 instructions
      and 1,696 stores. The verifier detects an incorrect saved bit even
      if FNSTCW overwrites it. The original comparison uses the fast
      control-word restore. The range service is a separate boundary.
      Verify admission against the 7,238 measured calls at 37CDFA.
    - [x] Bind the live indirect agent at 2F222A only when the current
      method is 2F88D0. Keep nine ordered writes, pass both bodies
      directly and reload the threshold and recipient after callbacks.
      [Release](../build/test-results/native-frame-20261216/agent45e/tests.log) and [ASan/UBSan](../build/test-results/native-frame-20261216/agent45san/tests.log)
      passed 672 comparisons per mode, including 96 interruptions and
      64 output calls. The [original image](../build/test-results/native-frame-20261216/pair-agent45b.json)
      and [instrumented comparison](../build/test-results/native-frame-20261216/pair-agent45san.json) matched
      128 agent calls through their first transform and next virtual
      call, including the registers, floating-point status and banks.
      [The complete 2F88D0 fixture](../build/test-results/native-frame-20261216/pair-body45.json) matched 1,222
      comparisons including 707 faults, 47,921 stores and 6,293 child
      visits in release, instrumented and sanitized modes.
      Check live admission against the 6,264 calls on build 43.
    - [x] Join [all 1,283 observed build 39 routes](../build/test-results/native-frame-20261216/dispatch39.json)
      to the original image using the [World and damage remaps](../tools/audit_native_frame_dispatch.py).
      There were 905 direct and 318 indirect CALL sites, 16 tail
      transfers and 44 entries where the target names the site. For
      140 routes the instruction used the updated PC. [25 checks](../build/test-results/native-frame-20261216/dispatch39-controls.json)
      exercised source mappings and rejected moved calls, changed
      totals, bad tails and incomplete phase coverage. Of 636 targets,
      295 read above the return word before their first branch or call
      in the original. The 2,208,986 visits to these targets prioritize
      source review. This count cannot measure virtual reads in the port.
    - [x] Reconcile actual call sites, targets and tail transfers against
      the dispatcher count. [Counter tests](../build/test-results/native-frame-20261216/routes38test/tests.log) include recursion,
      concurrent throws, invalid rows and a count moved to another site.
    - [x] Connect the MapWorld 1902E0 relation checks to BCFE0 by value.
      [Release](../build/test-results/native-frame-20261216/backwash-live/ancestry-release.json) and [sanitizers](../build/test-results/native-frame-20261216/backwash-live/ancestry-sanitizers.json)
      matched 96 complete i386 calls and 32 guard cases. The 173 direct
      transfers retained 337 stack writes. Both forced reference modes
      kept all 225 calls on the dispatch route.
    - [x] Pass the five particle and effect checks at 3EB10 by value.
      [Release](../build/test-results/native-frame-20261216/backwash-live/gate-release.json) and [sanitizers](../build/test-results/native-frame-20261216/backwash-live/gate-sanitizers.json) matched 640
      i386 cases, 5,380 ordered writes and 39 additional guard cases.
      It exercised 567 direct transfers and 14 faults. Check the counts
      of the five callers independently of their match rate.
    - [x] Pass the two C100F light reconnect values into the existing
      owner after detaching the previous link. [The release proof](../build/test-results/native-frame-20261216/backwash-effect/light-reconnect.json)
      and [sanitizer repeat](../build/test-results/native-frame-20261216/backwash-effect/light-reconnect-san.json)
      each matched 4,438 calls, 191,464 writes and 406 injected faults,
      including 118 after earlier writes. The [subtree test](../build/test-results/native-frame-20261216/backwash-effect/light-reconnect-subtree.json)
      passed 14,000 comparisons. The [local timing](../build/test-results/native-frame-20261216/backwash-effect/LIGHT_RECONNECT.md)
      varied from 0.74% faster to 4.43% slower while other work ran.
    - [x] Recheck the C100E and C100F boundary after restoring direct
      access for unobserved writes. [4,438 comparisons](../build/test-results/native-frame-20261216/backwash-effect/light-reconnect41.json)
      matched 62,308 ordered events and 191,464 stores, including 1,078
      admissions and 406 factory faults. [The sanitizer repeat](../build/test-results/native-frame-20261216/backwash-effect/light-reconnect41san.json)
      matched 1,114 comparisons with 274 admissions and 106 factory faults.
    - [x] Transfer the object at B959C directly into the native node
      owner. Both [release](../build/test-results/native-frame-20261216/backwash-live/node-release.json)
      and [sanitizer tests](../build/test-results/native-frame-20261216/backwash-live/node-sanitizers.json)
      covered 728 comparisons per mode, 80 interrupted direct calls,
      288 nested callbacks and 96 original caller entries. The
      [B9460 regression](../build/test-results/native-frame-20261216/backwash-live/node-b9460-regression.json)
      passed 8,000 cases, including 1,970 faults.
    - [x] Send node matrix and bounds arguments through the native
      movement owner at BE892 and BE941. [Release](../build/test-results/native-frame-20261216/backwash-live/move-nodes-43-release.json)
      and [sanitizer](../build/test-results/native-frame-20261216/backwash-live/move-nodes-43-sanitizers.json) checks
      passed 864 cases per mode, including 192 physical caller entries,
      192 nested callbacks and 208 planned faults. Both
      [B959C repeats](../build/test-results/native-frame-20261216/backwash-live/node-rebuild-43-release.json)
      [also passed](../build/test-results/native-frame-20261216/backwash-live/node-rebuild-43-sanitizers.json).
      [Transfer-only timing](../build/test-results/native-frame-20261216/backwash-live/move-nodes-43-paired.json)
      was mixed with a mock dispatcher. Check actual admission and
      timing in the combined game.
    - [x] Include the measurement controls and transfer counts in
      [CMake validation](../build/test-results/native-frame-20261216/controls38c/tests.log).
    - [x] Keep ordinary constant, zero and absent-object results by value
      for the three effect and contrail callers of BCB70. The
      [release test](../build/test-results/native-frame-20261216/backwash-live/scalar-release.json) and [sanitizer repeat](../build/test-results/native-frame-20261216/backwash-live/scalar-sanitizers.json)
      matched 320 i386 intervals and 6,020 original writes. Retain the
      original callback for authored values, cached overrides and
      unproved memory. Fifteen injected faults matched.
      The subsequent [five-caller test](../build/test-results/native-frame-20261216/backwash-live/scalar-loop-release.json) and [sanitizer check](../build/test-results/native-frame-20261216/backwash-live/scalar-loop-sanitizers.json)
      covered 640 physical calls, 9,812 ordered stores, 90 controls and
      28 faults each. The emitter root already has four caller stores in
      the World. The transfer counter excludes those four stores.
    - [x] Carry the two caller arguments into 41970 by value on the
      current world. Keep the return slot, both real page probes and
      every stack write. The [private build 38 comparison](../build/test-results/native-frame-20261216/backwash-effect/attachment-world38.json)
      on Dune and three-player Zanzibar reached all 11,594 calls with
      no declines. It kept 23,188 probes, 46,376 probe stores and
      34,782 caller stores. The [matching fault tests](../build/test-results/native-frame-20261216/backwash-effect/attachment-fixtures.json)
      cover replacement and observers as well as physical i386 returns.
      The [measurement controls](../build/test-results/native-frame-20261216/controls39f/tests.log) check the three caller stores per
      successful preparation separately from callee acceptance.
    - [x] Correct the priority and lens call argument ownership in the
      two test doubles. At 41B0A the priority routine takes its argument
      in ESI. The next call owns all nine stacked words. [The paired
      test](../build/test-results/native-frame-20261216/backwash-effect/LENS.md) matched 64 physical paths and [5,988 ordered stores](../build/test-results/native-frame-20261216/backwash-effect/lens-pairs.json).
      It forwarded 592 argument reads. Both compilers passed 128 cases
      per mode with 20 faults, each under five controls.
    - [x] Follow the light scalar at C0756 through its real consumers.
      [GCC](../build/test-results/native-frame-20261216/backwash-live/light-release.json) and [Clang with sanitizers](../build/test-results/native-frame-20261216/backwash-live/light-sanitizers.json)
      matched the existing native C0700 owner on 160 calls and 38 controls,
      including 14 faults. The original BCB70 leaves differences in high
      EAX, XMM2 through XMM4 and retired stack space compared with that
      owner. [Tracing the enclosing paths](../build/test-results/native-frame-20261216/backwash-live/light-consumers.json)
      found no use of those bytes before replacement or exit across
      112 returns and 45,352 original instructions. The path through
      40E80 ends before 179A40. The [isolated comparison](../build/test-results/native-frame-20261216/backwash-live/light-c0700-regression.json)
      costs 229 ns against 177 ns without the real World dispatch.
      The [build 41 paired test](../build/test-results/native-frame-20261216/backwash-live/light-41-world.json)
      used the actual World dispatch. Over 47 CPU-time pairs the
      control-adjusted median saving was 98.92 ns per attachment
      in the 16 named case. [The frozen shadow comparison](../build/test-results/native-frame-20261216/backwash-live/light-41-production-comparison.json)
      verified the matching owner and production inputs.
    - [x] Compare position at 323B69 on [release](../build/test-results/native-frame-20261216/backwash-live/position-42-alias-release.json)
      and [sanitizers](../build/test-results/native-frame-20261216/backwash-live/position-42-alias-sanitizers.json). Each direct run
      covered 189 comparisons with 128 physical intervals, 3,872 ordered
      writes and 16 faults. The [full motion tail](../build/test-results/native-frame-20261216/backwash-live/position-42-motion-tail.json)
      still passed in normal, verification and census modes.
    - [x] Check both body island calls into 315C90 on
      [release](../build/test-results/native-frame-20261216/backwash-live/island-42-alias-release.json) and
      [sanitizers](../build/test-results/native-frame-20261216/backwash-live/island-42-alias-sanitizers.json). The direct run
      matched 296 comparisons with 144 physical intervals, 432 writes,
      16 parent runs and 36 faults. The body is read after both caller
      writes. A denied late read preserves those writes.
    - [x] Pass the cache block at 130D92 into the reference scan by
      value. Resolve stable rows and already clear resource fences
      before writing. Leave changing fences, aliasing, observers,
      capacity limits and unproved inputs on the original route.
      [Three release tests](../build/test-results/native-frame-20261216/scan40final/tests.log)
      and [three sanitizer tests](../build/test-results/native-frame-20261216/scan40finalsan/tests.log)
      covered 4,096 random cases and both controls.
      The [physical x86 comparison](../build/test-results/native-frame-20261216/scan-physical40.json)
      and [Clang sanitizer repeat](../build/test-results/native-frame-20261216/scan-physical40san.json)
      matched 144 calls, 286 nested queries, all four final memory banks
      and the serial for 1,554 writes. The local test averaged 418 ns
      versus 781 ns for scans reaching a resource, and 199 ns versus
      164 ns for empty scans. It omits the World dispatcher.
    - [x] Cover all sixteen distinct zero-fence outputs admitted by
      the bounded scan. Build 40 accepted 60 of 1,500 scans on the
      first Zanzibar case. Its generic window had room for only two
      resource flags besides the stack. Validate every indexed store
      and pin physical permissions before the first write. The scan
      keeps each original zero store even on repeated references.
      [Three release modes](../build/test-results/native-frame-20261216/scan-all41/tests.log) and [three sanitizer modes](../build/test-results/native-frame-20261216/scan-all41san/tests.log)
      cover the last immutable output, changing last fence and active
      observer. [192 physical intervals](../build/test-results/native-frame-20261216/scan-physical41.json) matched
      29,938 instructions, 466 queries and 2,326 stores. Twenty cases
      had 168 distinct outputs, including four complete batches.
      [Sanitizers](../build/test-results/native-frame-20261216/scan-physical41san.json) matched. All 112 cases
      reaching a resource ran faster in the isolated timing, averaging
      324 ns versus 623 ns. Empty scans averaged 163 ns versus 127 ns.
    - [x] Test the two object-sound transfers at 18FD33 and 18FD66.
      [Release](../build/test-results/native-frame-20261216/backwash-effect/object-sound41.json) and [sanitizer](../build/test-results/native-frame-20261216/backwash-effect/object-sound41san.json)
      checks matched 380 cases, including late argument changes and
      interrupted child routines. Measure their live parent separately.
    - [x] Use the current object and name at the marker call inside
      the sound owner. [Release](../build/test-results/native-frame-20261216/backwash-effect/object-sound42.json) and
      [sanitizers](../build/test-results/native-frame-20261216/backwash-effect/object-sound42san.json) each matched 580
      cases with 48 direct marker calls, 192 caller writes and 20
      faults after admission. The [original marker test](../build/test-results/native-frame-20261216/backwash-effect/object-marker42-original.json)
      still passed with both matrix modes.
    - [x] Pass the direction and location directly at 18FD15 and 18FD48.
      [GCC release](../build/test-results/native-frame-20261216/backwash-effect/object-sound43.json) and
      [Clang ASan/UBSan](../build/test-results/native-frame-20261216/backwash-effect/object-sound43san.json)
      each matched 1,064 cases in 22 modes. These include 164 comparisons
      against the instruction bodies and 24 interrupted direct calls.
      Across 21 paired CPU trials the direction median was 351 ns
      versus 408 ns and the location median 120 ns versus 386 ns.
      These fixture timings cover only the two calls.
    - [x] Carry effect update arguments directly from 179CD0. The
      [initial differential test](../build/test-results/native-frame-20261216/effect-update43-prefix-before.json)
      exposed lost registers and flags on faults at 17C61E, 17C3A4
      and 17C376. After correction, [release](../build/test-results/native-frame-20261216/effect-update43-differential.json)
      and [sanitizers](../build/test-results/native-frame-20261216/effect-update43-differential-san.json) agreed in
      14 modes with 60 cases and 16 fault cases per mode.
    - [x] Pass the effect system and iterator calls at 179E51, 179F88
      and 179FFC directly. [Release](../build/test-results/native-frame-20261216/effect-systems44-differential-gcc.json)
      and [sanitizers](../build/test-results/native-frame-20261216/effect-systems44-differential-san.json) matched the
      output and fault state. The [i386 comparison](../build/test-results/native-frame-20261216/effect-systems44-physical-gcc.json)
      and its [sanitizer run](../build/test-results/native-frame-20261216/effect-systems44-physical-san.json) include
      467 comparisons against TU1.5.
    - [x] Carry the camera product at 168F4E into 145560. The
      [release](../build/test-results/native-frame-20261216/backwash-effect/camera-product44.json) and
      [sanitized](../build/test-results/native-frame-20261216/backwash-effect/camera-product44san.json) runs covered
      660 cases including 524 original comparisons and 28 faults.
      [The caller](../build/test-results/native-frame-20261216/backwash-effect/camera-168ded44.json) matched 4,000
      cases and 254,745 ordered stores and rejected eight changes.
    - [x] Pass the attachment and marker fields at 41A21 and BAE18
      through the actual native owners. [Release](../build/test-results/native-frame-20261216/backwash-live/attachment-marker-44-release.json)
      and [sanitizers](../build/test-results/native-frame-20261216/backwash-live/attachment-marker-44-sanitizers.json)
      matched 508 calls with 66 faults. The [schedule](../build/test-results/native-frame-20261216/backwash-live/attachment-marker-44-schedule.json)
      matched 8,000 comparisons, 13,423,019 ordered stores and 1,155
      interrupted calls after fixing four early register publications.
    - [x] Check live camera, attachment, marker, update and iterator
      counts on the combined build with the direct callers disabled.
      [Build 51b](../build/test-results/native-frame-20261216/callerProof51b.json) compared two runs of every
      measured route with the direct paths enabled. All selected
      process counters agreed, including 15,655 camera products,
      10,130 camera aim calls, 176,001 attachment reservations,
      167,194 marker parent calls, 136,248 effect updates and
      470,313 direct iterator steps. These counters were zero on
      the disabled side of the same binary. The separate iterator
      handoff recorded 577 direct calls and 51 declines.
    - [x] Transfer 17C257 directly to 17C020 in the event loop.
      [The original image](../build/test-results/native-frame-20261216/effect-event45-physical.json) matched 768
      trials, including 128 faults, 992 direct calls, 928 returns and
      27,200 ordered writes through the two linked children.
      [Release](../build/test-results/native-frame-20261216/effects45b/tests.log) and [sanitizers](../build/test-results/native-frame-20261216/effects45san/tests.log)
      passed all six event and effect transfer tests.
    - [x] Bind first-person update and activity to their native owners
      at 168D55 and 16B7F5. The [release](../build/test-results/native-frame-20261216/backwash-live/first-person-45-release.json)
      and [sanitizer](../build/test-results/native-frame-20261216/backwash-live/first-person-45-sanitizers.json)
      comparisons covered 1,376 cases per mode. The direct mode included
      432 admissions, 160 interrupted calls and 384 nested callbacks.
      The [validator tests](../build/test-results/native-frame-20261216/controls45d.log) include negative controls
      for the new event, emitter and lightmap counters.
    - [x] Pass the second attachment matrix directly at 16B6E6.
      [Release](../build/test-results/native-frame-20261216/backwash-live/attachment-product-45-release.json)
      and [sanitizers](../build/test-results/native-frame-20261216/backwash-live/attachment-product-45-sanitizers.json)
      matched 568 comparisons including 80 interruptions. Across 192
      original calls, 14,784 instructions and 2,112 writes matched.
    - [x] Bind the nested emitter at 18D6FA and the location at 18EFF2.
      Restoring the child's x87 status on throw preserves its precision
      bit after an invalid return. [Release](../build/test-results/native-frame-20261216/backwash-effect/audio-frame45.json)
      and [sanitizer tests](../build/test-results/native-frame-20261216/backwash-effect/audio-frame45san.json)
      agreed on 544 comparisons per mode, including 272 original cases.
      The direct cases included 176 emitters, 240 locations, 40 faults
      and 632 calls to the typed spatial helpers.
    - [x] Pass the sound-source updates directly through 18FC9D and
      18D616. The [release](../build/test-results/native-frame-20261216/backwash-effect/audio-scalar45.json) and
      [sanitized](../build/test-results/native-frame-20261216/backwash-effect/audio-scalar45san.json) comparisons
      passed 1,586 cases per mode. The 800 original cases covered 46,738
      instructions and 12,028 ordered stores.
    - [x] Pass the portal gain operands from 140BEB through the
      qualified audio owner. [Original comparison](../build/test-results/native-frame-20261216/backwash-effect/portal-gain46original-before.json)
      exposed a loss of MXCSR flags on subnormals and NaNs in the
      existing callback. Retain the actual flags on both paths.
      [Rechecking the original](../build/test-results/native-frame-20261216/backwash-effect/portal-gain46original.json)
      matched 154 sorts, 1,694 comparisons and 10,080 ordered stores.
      [Release](../build/test-results/native-frame-20261216/backwash-effect/portal-gain46.json) and
      [sanitizers](../build/test-results/native-frame-20261216/backwash-effect/portal-gain46san.json) matched
      338 sorts in ten configurations. Reconcile against 2,268 visits.
    - [x] Pass audio marker rotations and products through the existing
      marker owner when the audio state and controls agree.
      [Release](../build/test-results/native-frame-20261216/backwash-live/marker-children-46-release.json),
      [Clang](../build/test-results/native-frame-20261216/backwash-live/marker-children-46-clang.json) and
      [sanitizers](../build/test-results/native-frame-20261216/backwash-live/marker-children-46-sanitizers.json)
      agreed on 1,536 comparisons. The unchanged 18FCE2 to 18FCF1
      sequence matched 128 original executions with 768 child inputs
      and 8,512 ordered writes.
    - [x] Pass iterator arguments from 17B8DE, 17E550 and 17A20F to
      the cluster, color and sound consumers. [The i386 comparison](../build/test-results/native-frame-20261216/effect-iterator45-physical.json)
      covered 1,152 trials with 168 interruptions, 768 consumer entries
      and 24,984 ordered stores. All 1,128 calls avoided the dispatcher.
      Inside the existing creation window 384 calls retained ordinary
      argument reads. [The sanitizer tests](../build/test-results/native-frame-20261216/iterator45san/tests.log)
      covered both transfer settings.
    - [x] Share the existing creation window at 17A20F.
      [Before](../build/test-results/native-frame-20261216/iterator46-before/tests.log), it forwarded no prepared
      sound inputs. [Release](../build/test-results/native-frame-20261216/iterator46-release/tests.log) and
      [sanitizers](../build/test-results/native-frame-20261216/iterator46-sanitizers/tests.log) now cover all
      384. The [TU1.5 trace](../build/test-results/native-frame-20261216/effect-sound46-physical.json) matched
      39,170 instructions and 1,416 selector stores, with 312 consumer
      entries, 48 interrupted calls and 24 empty cases.
    - [x] Route the five BF050 callers through the prepared node binding.
      The [paired fixture](../build/test-results/native-frame-20261216/backwash-live/node-callers-45-paired.json),
      [release tests](../build/test-results/native-frame-20261216/backwash-live/node-callers-45-release.json) and
      [sanitizer tests](../build/test-results/native-frame-20261216/backwash-live/node-callers-45-sanitizers.json)
      cover 2,136 comparisons per mode, including 744 accepted transfers,
      240 faults and 720 nested calls. The [original caller check](../build/test-results/native-frame-20261216/backwash-live/node-callers-45-b959c.json)
      covers 728 additional cases.
    - [x] Pass the emitter and request arguments directly at 18F9B0 and
      18D7FA. Preserve the service callback and reload its results.
      [Release](../build/test-results/native-frame-20261216/backwash-effect/object-audio45.json) and
      [sanitizer](../build/test-results/native-frame-20261216/backwash-effect/object-audio45san.json) comparisons
      include 816 paired cases per mode and 320 cases against original
      TU1.5 code. The latter compare 74,508 instructions' effects on
      data and registers, excluding PC and flags. The paired check
      includes both. The [sound helper](../build/test-results/native-frame-20261216/backwash-effect/object-sound45.json)
      also matched 164 original cases.
    - [x] Pass update and matrix arguments through 179EC8, 1778A1 and
      17DE06. [Original code](../build/test-results/native-frame-20261216/effect-transfer45-physical.json) matched
      768 trials, including 168 interruptions and 29,688 ordered stores.
      The [first-person branch](../build/test-results/native-frame-20261216/effect-transfer45-player.json) matched
      another 384 trials and 14,064 stores. The [first](../build/test-results/native-frame-20261216/effect-transfer45-22ac70.json)
      and [second](../build/test-results/native-frame-20261216/effect-transfer45-22acd0.json) emitter getters now
      publish the correct EAX before a throwing callback. These tests
      exclude undefined flags where the original shift leaves them
      unspecified.
    - [x] Compare 1D9F37, 315CB0 and 3165D0 to the retained TU1.5
      bodies. An absent item can complete without a second dispatch
      after the original CALL store. Actual removals, secondary
      callbacks, unknown ranges and observed writes retain their
      previous owner. Both [release](../build/test-results/native-frame-20261216/notice56b/tests.log) and
      [sanitizers](../build/test-results/native-frame-20261216/notice56bsan/tests.log) passed 1,568 comparisons
      per mode. These include 352 direct completions with the shortcut
      enabled and zero with it disabled. The [first fixture](../build/test-results/native-frame-20261216/notice56a/tests.log)
      allowed overlapping rows to remove an item twice. Restricting its
      alias case to a single entry made the expected removal unambiguous.
      [Using the installed native owners](../build/test-results/native-frame-20261216/notice56cost.json) saved
      99 ns for a detached item, 163 ns for an empty list and 292 ns
      for a miss in ten rows. The secondary callback and protected
      paths cost an additional 52 and 41 ns. These are paired process
      CPU medians, excluding the World registry. Live use remains open.
    - [x] Complete a resident PRT request directly at 2361A with the
      original EDI save, age stamp and arithmetic status. The
      [release](../build/test-results/native-frame-20261216/geo56d/tests.log) and [sanitizer](../build/test-results/native-frame-20261216/geo56dsan/tests.log)
      suites match 608 PRT cases and 1,408 acquisition cases in each
      mode. Including the [nested floating-point scope](../build/test-results/native-frame-20261216/geo56costD.json)
      reduced median CPU from 211 to 104 ns in 25 paired trials.
      None of these timings includes geometry loading or frame rendering.
    - [x] Read the geometry request at 130F56 through 130F68 using 14
      fields after allocation and preserve all eight ordered stores.
      [Release](../build/test-results/native-frame-20261216/geo45a/tests.log) and [sanitizer](../build/test-results/native-frame-20261216/geo45asan/tests.log)
      checks passed 1,280 comparisons per mode, including 96 injected
      faults. Verify acceptance and unchanged output on the live routes.
    - [x] Read the three geometry globals as separate words after
      allocation. [The moving diagnostic](../build/test-results/native-frame-20261216/reasons45b.json) observed
      122 incomplete 20-byte ranges where all three fields were readable.
      [Release](../build/test-results/native-frame-20261216/geo46a/tests.log) and [sanitizers](../build/test-results/native-frame-20261216/geo46asan/tests.log)
      covered 1,408 comparisons per mode including disjoint backing and a
      tracking callback that replaces the pool. Recheck admission
      and all remaining refusals during integrated replay.
    - [x] Route the 2361A request through the resident portion of
      130980. Preserve the CALL word, EDI save, cache age stamp and
      return flags. [Release](../build/test-results/native-frame-20261216/geo56c/tests.log) and [Clang
      sanitizers](../build/test-results/native-frame-20261216/geo56csan/tests.log) covered 608 resident-path and
      1,408 acquisition comparisons per mode, including aliases and
      refused writes. The first synthetic stack alias changed the cache
      index to an unmapped row on both paths. The corrected fixture
      exercises the intended valid alias. With the original floating-point
      scope, the [isolated call](../build/test-results/native-frame-20261216/geo56costC.json) took 98.07 versus
      251.85 ns. Omitting that scope gave [mixed results](../build/test-results/native-frame-20261216/geo56costB.json).
      Both tests exclude the World registry. Verify real admissions,
      nonresident reads and callback order on the integrated routes.
    - [x] Bind 179ABE to the prepared 17C710 Lens owner and reload the
      handle at 17CB84 after callbacks. The [paired fixture](../build/test-results/native-frame-20261216/marked-submission42.json)
      matched 42 cases with both original routines, including changed
      devices and interruptions. Correct the exceptional GP and flag
      exits in both owners and preserve the seven XMM copies preceding
      faultable reads. The [caller](../build/test-results/native-frame-20261216/marked-submission42-179a40.json)
      and [callee](../build/test-results/native-frame-20261216/marked-submission42-17c710.json) passed 16,000 source
      comparisons and rejected all 31 mutations between them. The
      early CMake tests passed in [release](../build/test-results/native-frame-20261216/mark42a/tests.log) and
      [sanitizer mode](../build/test-results/native-frame-20261216/mark42asan/tests.log).
      The final 42-case test and its controls also passed in
      [release](../build/test-results/native-frame-20261216/mark42b/tests.log) and [sanitizer mode](../build/test-results/native-frame-20261216/mark42bsan/tests.log).
    - [x] Count live cache scans by refusal reason. Build 41 admitted all
      112,047 across [both replay groups](../build/test-results/native-frame-20261216/transfer-report41.json).
    - [x] Check the full set of
      callers with the same transfers disabled. Verify light reconnect
      and effect matrix access against [the measurement controls](../build/test-results/native-frame-20261216/controls40/tests.log).
      The [44-route comparison](../build/test-results/native-frame-20261216/callerProof51b.json) reproduced
      118,129 light reconnects, 38,144 effect basis transfers
      and 40,300 effect body transfers in each direct run. None
      of the selected counters advanced in the serial control.
    - [x] Reconcile 8,871,072 instrumented entries on the 14 affected
      maps, including 1,716,428 visits to the shared entry point. On
      Backwash the flock step made 53,676 calls through it. The next
      step is to verify how many property calls take the direct path.
    - [x] Pass both property requests from 2C3840 through 176A40. The
      [Xbox comparison](../build/test-results/native-frame-20261216/swarm51b-swTool.json) and
      [ASan and UBSan](../build/test-results/native-frame-20261216/swarm51bsan-swTool.json) matched 128 original
      intervals, 536 properties and 3,975 ordered writes. The 317
      comparisons include 35 interrupted calls. A separate missing
      record at 252121 left the 14 preceding writes visible and the
      unused page clean. Measure both callers in the integrated loop.
    - [x] Check six fixed-query transfers, including live vtable
      selection before argument publication. [Release](../build/test-results/native-frame-20261216/fixed51b-release.json)
      and [sanitizers](../build/test-results/native-frame-20261216/fixed51b-san.json) checked 96 original cases
      and 420 comparisons. The [existing owner](../build/test-results/native-frame-20261216/fixed51-owner.json)
      passed 188,766 comparisons. Verify live admission separately.
    - [x] Check 12 calls to six integer queries. The
      [release](../build/test-results/native-frame-20261216/integer51-release.json) and [sanitizer](../build/test-results/native-frame-20261216/integer51-san.json)
      comparisons included 148 original calls, 196 ordered stores,
      48 aliases and 451 host comparisons. These sites accounted for
      156,013 calls in build 50. The measured count after admission
      remains open.
    - [x] Check the new 1D8B90 callers at 1DC638 and 1DC39B on the
      ordinary and presentation stacks. [Release](../build/test-results/native-frame-20261216/bodymatrix52-release.json)
      and [sanitizers](../build/test-results/native-frame-20261216/bodymatrix52-san.json) matched 80 original
      intervals and 592 host comparisons, including 296 interrupted
      store prefixes and 24 alias cases. [The isolated replay](../build/test-results/native-frame-20261216/bodymatrix52-cost.json)
      showed faster admitted calls and slower offset fallbacks under
      concurrent load. Check the actual mixture on the integrated build.
    - [x] Read the attached object's root flag at BBD50 through
      the [typed request](../src/physics/runtime/native_tu15_frame_loop_root.hpp).
      Preserve the caller's return word and the BBD56 save. Recheck
      the header, salt, parent and active observer before the direct
      access. [Release](../build/test-results/native-frame-20261216/loop53final-loopTool.json) and
      [sanitizers](../build/test-results/native-frame-20261216/loop53finalsan-loopTool.json) matched 3,864 original
      instructions across 168 calls, including 128 direct calls, 16
      non-root objects, 16 aliases and eight stale salts. The first test
      mismatch was in the two extra words written by the i386 harness
      at ESP +4 and +8 before entry. Both sides now start from the same
      bytes. Ten refusal checks include an interrupted register save.
    - [x] Carry the checked parent walk from 18EFDF into the location
      request at 18EFF2. [Release](../build/test-results/native-frame-20261216/audioroot53-release.json)
      and [sanitizers](../build/test-results/native-frame-20261216/audioroot53-san.json) matched 80 original
      cases with 7,943 instructions and 452 writes. The host tests
      compared 303 results, including 114 interrupted writes and
      16 aliases. [The caller tests](../build/test-results/native-frame-20261216/audioroot53-loop-release.json)
      also passed with the new handoff disabled. Full dispatch timing
      requires the shared entry. Measure placement alone at B95D0
      in the integrated runs so the two direct root paths stay active.
    - [x] Pass the two 2508A5 emitter orientation queries directly.
      [Release](../build/test-results/native-frame-20261216/emitterbasis53-release.json) and
      [sanitizers](../build/test-results/native-frame-20261216/emitterbasis53-san.json) each matched 766 host
      comparisons with 472 interrupted stores. The
      [caller test](../build/test-results/native-frame-20261216/emitterbasis53-owner.json) rejected six deliberate
      changes. The [earlier test](../build/test-results/native-frame-20261216/emitterbasis53-pretransfer-control.json)
      had changed a redundant restore. The replacement test restores a
      stale register snapshot after an interruption. Check integrated
      coverage for both paths.
    - [x] Feed HUD reserve data at 10573D directly to 1059C0.
      [Release](../build/test-results/native-frame-20261216/hudreserve52-release.json) and
      [sanitizers](../build/test-results/native-frame-20261216/hudreserve52-san.json) matched 80 original
      intervals, 407 host comparisons, 1,143 stores, 16 aliases and
      164 interruptions. [The isolated comparisons](../build/test-results/native-frame-20261216/hudreserve52-cost.json)
      include both direct and declined calls. Measure integrated
      coverage separately.
    - [x] Pass the control masks at 1857A6 and 185800 as native values.
      The intervening broadphase keeps its own access and FP boundary.
      [Release](../build/test-results/native-frame-20261216/cast52b-hcv.json) and [ASan and UBSan](../build/test-results/native-frame-20261216/cast52bsan-hcv.json)
      compared 256 original intervals including 384 CRT calls and 4,672
      stores. All 490 comparisons matched, including 54 interruptions.
      The 64 invalid-operation restores retained the extra status write.
      Repeat on live routes with both transfers disabled.
    - [x] Pass the wheel arguments at 20F64C and 20F685 directly into
      20FBB0. Skip 1DD710 only when its list is missing or empty and all
      reads are disjoint from the delayed writes. Pop the saved values
      again after a real child. The [caller](../build/test-results/native-frame-20261216/force54callerC.json) and
      [contact routine](../build/test-results/native-frame-20261216/hav54owner.json) passed their own checks.
      [Release](../build/test-results/native-frame-20261216/wheel54a-cotool.json) and [ASan and UBSan](../build/test-results/native-frame-20261216/wheel54san-cotool.json)
      each matched 1,032 comparisons. Of 360 direct transfers, 280
      avoided the empty lookup. The 72 original intervals covered
      4,888 instructions through the first contact predicate or energy
      calculation. The observed path matched 1,476 ordered stores.
      Later child behavior uses controlled fixtures.
    - [x] Measure both wheel callers, including the optional empty list
      branch, against the corresponding disabled path in live gameplay.
      Both [accounting](../build/test-results/native-frame-20261216/serial54.json) and [release](../build/test-results/native-frame-20261216/pilot54.json)
      matched 572 calls at each site on movement. Disabling the pair
      removed its fast-path counts. All 1,144 inputs reached the
      missing-list branch. No allocated zero-length list was seen on
      this route. These results cover this caller only. The separate
      contact comparison failed to activate on build 54.
    - [x] Compare both pairs at 229644 through 22E040. The [release](../build/test-results/native-frame-20261216/contactkey54-release.json)
      and [sanitizer](../build/test-results/native-frame-20261216/contactkey54-san.json) runs each matched 579
      cases including 186 direct calls, 3,780 direct ordered writes and
      108 interrupted prefixes. All 17 disabled controls avoided the
      handoff. The [original route](../build/test-results/native-frame-20261216/contactkey54-route.json) and
      [World regression](../build/test-results/native-frame-20261216/contactkey54-world-release.json) check the
      child order. [A focused comparison](../build/test-results/native-frame-20261216/contactkey54-cost.json)
      saved 231 to 391 ns per eligible call. Refusals cost 17 to 31 ns.
    - [x] Pass the material request at 18557E into 1F66D0. The existing
      owner and direct path matched in [release](../build/test-results/native-frame-20261216/material55-release2.json)
      and [sanitizer](../build/test-results/native-frame-20261216/material55-san2.json) fixtures. In 32 of 96
      cases both differed from the hardware in AF, undefined after
      SHL by four. All 96 states matched after the caller's TEST.
      The [complete parent](../build/test-results/native-frame-20261216/material55-parent.json) passed 8,000
      cases and detected all 14 mutations. Live coverage remains open.
    - [x] Pass the nine flock property calls at 2C3840 through typed
      inputs and results. Preserve the CALL residue, scratch writes,
      exit flags and register values. The [release fixture](../build/test-results/native-frame-20261216/flock38b/report.json)
      and [sanitizer fixture](../build/test-results/native-frame-20261216/flock38bsan/report.json) each checked 9,728 pairs
      through the flock caller and 9,728 through its child. The
      [hardware comparison](../build/test-results/native-frame-20261216/flock-hw38.json) checked both paths against 1,120
      executions of 24FFE0 and its curve evaluator, covering 77,131
      original instructions and 12,150 stores. The additional return
      word written by the flock caller was counted separately.
    - [x] Pass marker group requests from BADFF to 1E11B0 by value.
      [Release](../build/test-results/native-frame-20261216/markergroups38/report.json) and [sanitizers](../build/test-results/native-frame-20261216/markergroups38san/report.json)
      covered 4,096 searches and 224 refusals as well as the parent
      transfer. The [original i386 call](../build/test-results/native-frame-20261216/groups-physical38.json) executed 3,416
      instructions in 128 cases. The 88 accepted calls matched the
      registers, flags and 152 stack writes. Forty unsafe cases declined
      before changing state.
    - [x] Pass the marker emission frame from BAE18 to 1E1200 and
      the product at 145560 through checked native fields. The
      [520-case comparison](../build/test-results/native-frame-20261216/marker-emission-compare.json) exercised 470 typed
      calls with 6,544 stack writes, 48 ordinary calls and two missing
      service cases. It replayed 12 separate controls. [Release](../build/test-results/native-frame-20261216/marker-product/report.json)
      and [sanitizers](../build/test-results/native-frame-20261216/marker-product-san/report.json) each passed five tests.
    - [x] Verify the typed relative transform and contact normal at
      2F8929 and 2F89CD against both original caller intervals and
      the complete no-contact route. [Release](../build/test-results/native-frame-20261216/pairprod39b/report.json)
      and [sanitizers](../build/test-results/native-frame-20261216/pairprod39san/report.json) passed with 2,048 direct
      checks plus refused, faulting, reference and verification paths.
    - [x] Compare both caller intervals with [23,040 original i386
      instructions](../build/test-results/native-frame-20261216/pair-hardware39.json). All 256 cases passed
      [again with Clang and sanitizers](../build/test-results/native-frame-20261216/pair-hardware39san.json). The
      [comparison tool](../tools/validate_native_pair_transforms_tu15.py)
      checks the original child and return site, registers, flags,
      MXCSR, x87 status, final banks and write counts. The 2,176 hardware
      stores correspond to 2,944 port writes because the port splits
      each 16-byte store in two.
    - [x] Extend the same proof to the AB4B0 shape type and the
      inverse operand order at 2F49FB. The [first guard test](../build/test-results/native-frame-20261216/paircollect39a/tests.log)
      found stale parent flags on a rejected push at 2F49F2. Preserve
      the parent prefix until child entry and any later child failure.
      [Release](../build/test-results/native-frame-20261216/paircollect39b/report.json) and [sanitizers](../build/test-results/native-frame-20261216/paircollect39san/report.json)
      passed the 4,096 direct transfers and control paths. A mutation
      case forces the real type callback to replace a shape before the
      next call accesses the new backing. The four intervals matched
      [42,368 original instructions](../build/test-results/native-frame-20261216/pair-four39b.json) in 512 hardware
      cases and [again under sanitizers](../build/test-results/native-frame-20261216/pair-four39san.json). These
      changes follow the build 38 freeze. A [42-routine replay](../build/test-results/native-frame-20261216/motion39.json)
      matched 50,400 comparisons, 909 faults, 196,927 child calls and
      1,376,806 ordered writes in each of three modes. None declined.
    - [x] Test all seven shape type callers and three transform sites.
      2E8CF0, A9520 and AB4B0 return 4, 23 and 24 with unchanged flags.
      Read the current virtual slot before selecting an eligible return
      and leave the return address in its original slot. The [hardware
      probe](../build/test-results/native-frame-20261216/pair-ten39.json) and [Clang sanitizer run](../build/test-results/native-frame-20261216/pair-ten39san.json) each
      matched 1,280 comparisons across 44,672 original instructions,
      4,480 hardware stores and 5,888 native stores. Each 16-byte
      store advances the port's serial twice. [All 42 movement routines](../build/test-results/native-frame-20261216/motion-ten39.json)
      repeated the counts above in all three modes.
    - [x] Count the ten collision transfers and their fallback reasons
      in the full replay suite. [The build 39 counters](../build/test-results/native-frame-20261216/transfer-report39.json)
      recorded 62,731 relative transforms, 62,731 normal rotations,
      13,896 collection transforms and 192,677 shape queries with zero
      input, policy or write refusals. The serial controls disabled all
      ten. Attachment reservations accounted for 176,001 calls and
      352,002 probes. The 76,856 paired lens calls read 298,509 values
      without refusing a pair.
    - [x] Keep the separation, feature counts and closest-point
      output in native fields at 2F89B5. Preserve the extra distance
      spill on the second-point branch and both ordered vector writes.
      The [release validation](../build/test-results/native-frame-20261216/pair-eleven40.json)
      and [sanitizer comparison](../build/test-results/native-frame-20261216/pair-eleven40san.json)
      matched 1,408 physical intervals, 48,974 original instructions,
      5,802 original stores and 7,466 native serial increments across
      all eleven callers. [The fault and policy tests](../build/test-results/native-frame-20261216/pair-eleven40checks/tests.log)
      and [sanitizer controls](../build/test-results/native-frame-20261216/pair-eleven40checksan/tests.log)
      also compare the three branches with the retained 30D350 body.
    - [x] Pass both shape inputs at 2F898F directly to the existing
      30E930 solver. Keep the five arguments, two caller stores and
      return address visible to TU1.5. Release leases before entering
      any child. [The prepared World](../build/test-results/native-frame-20261216/pair-world41.json) compiled
      with one shared continuation and refused both source mutations.
      [Release](../build/test-results/native-frame-20261216/simplex-pair41d/tests.log) and [sanitizers](../build/test-results/native-frame-20261216/simplex-pair41san/tests.log)
      matched 64 whole calls and 112 control cases per mode. Guard and
      observer faults stop at each of the first 16 writes. A traced
      call stops at the ordinary dispatch after eight writes. A later
      estimate failure preserves the partial solver output without
      restarting. [The eleven physical comparisons](../build/test-results/native-frame-20261216/pair-eleven41.json)
      and [sanitizer repeat](../build/test-results/native-frame-20261216/pair-eleven41san.json) still matched.
    - [x] Run [the full convex pair test](../build/test-results/native-frame-20261216/pair-owner41/tests.log) with
      10,000 cases plus census, verification, sanitizers and source
      mutation checks using the new continuation.
    - [x] Pass the six arguments at 2F4ADC and the key at 2F4AF4
      to the selected World methods at 1CBE70 and 1F7C10. Check
      the actual virtual slots and all addresses that could alias
      the original pushes. After a real child, reload mutable words.
      The [release](../build/test-results/native-frame-20261216/collect-42v4/tests.log) and [sanitizer](../build/test-results/native-frame-20261216/collect-42v4san/tests.log)
      tests each passed four modes, including disabled direct calls.
      Each mode compared 201 cases with the original caller and the
      ordinary route. The checks include full register state at every
      interrupted caller store, child exceptions and redirected tables.
    - [x] Run [1,664 original instruction intervals](../build/test-results/native-frame-20261216/pair-physical42b.json)
      and a [sanitizer repeat](../build/test-results/native-frame-20261216/pair-physical42san.json), including 128 per
      new call up to the first nested CALL. Register state, FP state,
      final memory and mutation counts matched. The 8,746 physical
      stores correspond to 10,410 native writes because each MOVAPS
      commits two 8-byte halves.
    - [x] Pass both contacts and the parameter to the TU1.5 303800
      [contact test](../src/physics/runtime/native_tu15_frame_weld.hpp)
      at 304186. Keep the five caller words, two saves, scratch
      stores and verdict byte in order. Each of five configurations
      passed 173 comparisons in [release](../build/test-results/native-frame-20261216/weld43tests/tests.log)
      and [ASan/UBSan](../build/test-results/native-frame-20261216/weld43tests-san/tests.log), including 26
      interrupted or invalid accesses. The [original i386 bytes](../build/test-results/native-frame-20261216/weld-physical43.json)
      and [sanitized comparison](../build/test-results/native-frame-20261216/weld-physical43san.json) agreed on
      128 contacts, 98 rejections and 149 conditional spill stores.
    - [x] Measure admission and all refusal reasons for the contact
      test and verify gameplay and draw output with it disabled.
      [Build 47](../build/test-results/native-frame-20261216/transfer-report47.json) admitted all 45,679 tests, rejected
      41,624 contacts early and recorded zero policy, layout or guard
      refusals. The [same-executable control](../build/test-results/native-frame-20261216/verify47.json) disabled the
      transfer for all 20 standard cases and matched gameplay and output.
      The [diagnostic](../build/test-results/native-frame-20261216/weld-reason43.json) sampled 165 layout
      rejections. All had a readable four-byte threshold at 41D018
      without a direct page. Copy its bits once after the physical alias
      checks and keep the normal comparison order. [Release](../build/test-results/native-frame-20261216/weld45a/tests.log)
      and [ASan/UBSan](../build/test-results/native-frame-20261216/weld45asan/tests.log) passed five modes including
      read-only and truncated regions. The updated [i386 comparison](../build/test-results/native-frame-20261216/weld-physical45.json)
      and [sanitized run](../build/test-results/native-frame-20261216/weld-physical45san.json) matched all 128 contacts,
      98 rejections and 149 spills with the four-byte view.
    - [x] Reconcile the 62,731 calls from 2F898F across build 41.
      [62,706 direct calls](../build/test-results/native-frame-20261216/transfer-report41.json) and
      [25 ordinary visits](../build/test-results/native-frame-20261216/dispatch41.json) account for every one.
      All 25 input refusals occurred in split-screen cases.
    - [x] Identify the missed shape combination. A separate
      [diagnostic build](../build/test-results/native-frame-20261216/pair-reason43a.json) identified a bare
      3079C0 convex hull against a 2E8D40 sphere on all three refusals
      with two players and all five with three. Both sides used a
      single feature. The first support scans also bypassed the wrapper.
    - [x] Verify the bare hull at feature initialization and both
      first-shape support calls. Compare the 3077F0 register and
      scratch results to TU1.5 and recheck all split views.
      [Release](../build/test-results/native-frame-20261216/hull44b/tests.log) and [sanitizers](../build/test-results/native-frame-20261216/hull44bsan/tests.log)
      passed seven tests each with the added bare hull, both support
      stages and 64 complete hull calls. The [build 50 audit](../build/test-results/native-frame-20261216/sphere-check47/solver-audit50.json)
      confirmed 25 initializations, 25 early supports and seven later
      supports across seven Zanzibar split cases. Backwash weather had
      two views and no pair activity. The [next original comparison](../build/test-results/native-frame-20261216/sphere-check47/hull-checked51-release.json)
      and [sanitizers](../build/test-results/native-frame-20261216/sphere-check47/hull-checked51-sanitized.json)
      matched 623 stack images and all defined flags with the two
      updated write-protection files.
      The [physical comparison](../build/test-results/native-frame-20261216/sphere-check47/hull-checked-release.json)
      found seven scratch words left stale by the feature calls. Under
      aliasing, 3079C0 could read the wrong vertex. The corrected paths
      match 384 complete stages and 141 interruptions. Fourteen stops
      differed only in the undefined auxiliary flag after a shift.
      All defined flags and complete returns matched.
      [ASan and UBSan](../build/test-results/native-frame-20261216/sphere-check47/hull-checked-sanitized.json) and
      the [complete simplex tests](../build/test-results/native-frame-20261216/sphere-check47/hull-integration-checked-san.json)
      passed on the corrected paths. Recheck the live views.
    - [x] Reconcile direct solver entry
      support counts against the 44 matched routes after integration.
      Build 50 [reconciled all 44](../build/test-results/native-frame-20261216/sphere-check47/solver-audit50.json).
      There were 62,731 direct starts and 501,848 caller stores with
      zero entry failures. The first, second and later first-shape
      stages contributed 178, 143,906 and 91 pair candidates.
      Later stages declined six pair and 340 collection layouts.
      Lifetime totals included 78 more starts than the measured frame
      callers and typed agent entries. On movement, the accounting
      executable produced 8,604 ordinary calls when disabled and 8,604
      direct starts when enabled.
    - [x] Reconcile the [build 38 direct transfers](../build/test-results/native-frame-20261216/transfer-report38.json) with the
      same-binary serial controls. The 44 instrumented routes reached
      176,237 ancestry checks, 44,767 group lookups, 44,767 marker
      emissions and 251,162 indexed checks. There were no refusals at
      these four interfaces. No indexed lookup matched in this set.
      Of 266,196 direct curve calls, 57,834 were flock properties.
      All 1,277 marker continuations reached their field consumers.
    - [x] Check the live caller counts and stack residues against the
      same executable with the typed transfers switched off. The
      [counter tests](../build/test-results/native-frame-20261216/accountchecks38/tests.log) check for missing and
      inconsistent fields across multiple executors.
      [Build 51b](../build/test-results/native-frame-20261216/controlCoverage51b.json) compared 62,731 direct
      solver returns and all 1,819,199 bytes of the 29-byte caller
      records against the same executable on the original path.
      There were no declined pairs. This checks the measured return
      records only. Other stack traffic is tracked separately.
  - [x] Repeat unit movement validation after the test harness began
    sharing its differential fixture. [Release](../build/test-results/native-frame-20261216/move33.json) matched 93,315 comparisons,
    1,574,284 ordered accesses and 12,189 fault cases in each of three
    modes. [The sanitizer run](../build/test-results/native-frame-20261216/move33san.json) matched 57,315 comparisons per mode.
    Both rejected all 15 altered controls.
  - [x] Test accounting around the [complete local frame loop](../tools/native_execution_report.py).
    A second thread outside all seven phases executed two statements
    in a synthetic run. The interval kept both, excluding the two startup
    statements. A counter regression, a missing boundary and an active
    scope all fail the measurement. [The validation controls](../build/test-results/native-frame-20261216/validation33.json) also
    cover unaccounted pose requests and the selected map for every run.
  - [x] Use typed child calls for the four recursive branches at 309940
    in live collision queries. Keep each visible scratch store, grouping
    fields only under the validated memory policy. [Original x86 execution](../build/test-results/native-frame-20261216/mopp32hw2.json)
    matched 320 queries, 119,506 instructions and all 23,544 stores on
    this host. There were 384 direct calls, 192 direct returns and 64
    grouped appends. [Release](../build/test-results/native-frame-20261216/mopp32d/report.json) and [sanitizers](../build/test-results/native-frame-20261216/mopp32dsan/report.json) exercised aliasing,
    interruption and observer cases. [Paired component measurements](../build/test-results/native-frame-20261216/mopp32pair.json)
    showed median savings of 2.7% to 17.3% depending on the query.
  - [x] Extend the [original x86 comparison](../build/test-results/native-frame-20261216/mopp34hw.json) to 576 queries,
    216,859 instructions and 41,988 stores. Of 896 child calls, 832
    entered directly and 64 crossed a stack page. The direct calls
    included 384 direct returns and 256 grouped appends. A new case
    writes the enclosing frame’s saved EBP from a grandchild and
    verifies the resulting array selection. Both [sanitizer modes](../build/test-results/native-frame-20261216/mopp34san/report.json)
    passed. In [one experiment](../build/test-results/native-frame-20261216/mopp34bench.json) carrying saved registers across more
    nested calls slowed some queries by 2–9%. [Three narrower alternatives](../build/test-results/native-frame-20261216/mopp34tiny.json)
    also lacked a consistent gain. The executable retains the verified
    direct entry and restores the original words after recursion.
  - [x] Check [29 accounting and nine timing controls](../build/test-results/native-frame-20261216/validation34.json).
    Keep marked calls during setup and shutdown separate from active
    phases. Record unmarked work, unknown image names, functions with
    no literal sites and dynamic forwarding sites by owner. These
    categories overlap. Count each affected entry once in the total.
  - [x] Pass the unchanged damage request at BE557 directly to D8330
    under the original service, memory and observation policies.
    [Independent comparisons](../build/test-results/native-frame-20261216/frame-damage31/independent.json) matched the installed path in
    1,453 cases, including 178 interruptions. Original TU1.5
    instruction emulation matched 1,112 complete chains. Eighteen
    existing differences on declined inputs remain between the generated
    and installed adapters during interrupted pushes or policy changes.
    The installed route retains those cases. The isolated movement test
    removed 25,494 stack reads and 12,747 duplicate object reads while
    preserving 38,241 writes. [Focused tests](../build/test-results/native-frame-20261216/frame-damage31/release/report.json) passed.
  - [x] Pass shadow camera arguments from 134C00 to 135690 directly.
    The [private comparison](../build/test-results/native-frame-20261216/shadow-view31/independent.json) matched all 2,175 admitted cases
    with both TU1.5 bodies and 2,524 with the previous adapter. The
    [parent](../build/test-results/native-frame-20261216/shadow-view31/hardware-light_view.json) and [child](../build/test-results/native-frame-20261216/shadow-view31/hardware-view_setup.json) instruction replays separately
    covered 1,114 cases including 1,050 interruptions. Preserve all 17
    scratch words, the 111-word camera copy and 29 other stores. A cluster
    of −1, observed stores, aliasing or uncertain memory uses the existing
    path. [Focused checks](../build/test-results/native-frame-20261216/shadow-view31/checkout-release/report.json) passed. Live reach remains to be checked.
  - [x] Pass the two particle curve inputs directly at 250004. On the
    [85-tick private run](../build/test-results/native-frame-20261216/curve27bprobe.json), all 1,620 calls took this path,
    including 111 cubics. All 84 gameplay digests, command banks and
    the image matched the control. The calls preserved 17,820 observable
    writes without using the virtual slots for input or return values.
    [Release](../build/test-results/native-frame-20261216/curve29r5/report.json) and [sanitizer](../build/test-results/native-frame-20261216/curve29s5/report.json) runs covered 9,600 cases each,
    including NaN payloads, aliases, stale callbacks, interrupted writes
    and faults after return. A separate [branch and mutation check](../build/test-results/native-frame-20261216/curve29misc.json)
    covered 5,000 cases. Powered curves with additional child calls
    still use the existing implementation. The [initial 380-tick sample](../build/test-results/native-frame-20261216/curve27bfull.json)
    covered 22,577 direct calls in one execution context. Installing the
    typed provider for the other callers of the same particle routine
    brought the [private comparison on 28](../build/test-results/native-frame-20261216/curve28all.json) to all 33,391 calls at 250004,
    including 3,619 cubics. It preserved 370,753 logical writes with
    zero refusals. All 379 gameplay digests, command banks and the
    sampled image matched.
  - [x] Publish the particle parent's registers and flags on a fault.
    The [failing test](../build/test-results/native-frame-20261216/curve30before/tests.log) reproduced lost EDI at 25000C.
    [Independent before and after checks](../build/test-results/native-frame-20261216/curve30-independent.json) found that the two earlier
    adapters agreed on 732 wrong fault states. The corrected version
    matched all 9,728 cases, all 17,280 stack alias and blend cases
    and all 16,384 floating-point control cases. The parent now keeps
    the child's state if 13DE70 itself throws.
    [Release](../build/test-results/native-frame-20261216/curve30release/report.json) and [Clang ASan and UBSan](../build/test-results/native-frame-20261216/curve30ubsan/report.json) passed.
    A [separate i386 run](../build/test-results/native-frame-20261216/curve30-hardware.json) executed 231,243 unmodified instructions
    from the pinned English TU1.5 image on the host CPU. All 3,360
    cases matched the typed path, including the full output banks,
    arithmetic state, final PC and 36,448 logical writes. The
    [hardware comparison](../tools/validate_native_particle_curve_tu15.py) covers seven authored kinds and excludes
    calls out to other curve owners. These tests include the fault
    fix made after the build 29 snapshot.
  - [x] Pass the model-unit arguments directly. The 379-display movement
    run used 17,085 direct calls with zero argument pushes or reloads.
  - [x] Run all three object passes natively for 380 gameplay ticks with
    zero stack reads, refusals or recursive fallbacks. Check the original
    instruction bodies, including [natural and injected faults](../build/test-results/native-frame-20261216/tick-review-scans/report.json).
  - [x] Compare the [contact solver](../build/test-results/native-frame-20261216/slide3/report.json)
    against the TU1.5 bodies for 4,317 cases.
  - [x] Verify [horizontal and sloped movement orientation](../build/test-results/native-frame-20261216/basis6/report.json)
    against 1F9720, including the magnitude that 30BD0 leaves in ECX,
    signed zero, NaNs, rounding modes and observer fallback. Repeat
    [8,320 comparisons with sanitizers](../build/test-results/native-frame-20261216/basis7san/report.json).
  - [x] Compare the [platform motion paths](../build/test-results/native-frame-20261216/basis8/report.json)
    with 1F8B30 and its original 2D and 3D normalization bodies. Of 380
    [traced updates](../build/test-results/native-frame-20261216/motionPC.json),
    273 used the planar limit and 107 followed the slope. Some uncommon
    slopes and supporting objects still use the original path.
  - [x] Repeat the 14,800 orientation and motion comparisons with
    [GCC](../build/test-results/native-frame-20261216/basis11/report.json)
    and [Clang with sanitizers](../build/test-results/native-frame-20261216/basis11san/report.json).
    The [first Clang run](../build/test-results/native-frame-20261216/basis9san/tests.log)
    disagreed on which of two quiet NaNs survived. Execute reference
    scalar adds and multiplies in TU1.5 destination order and require
    the exact payload in the final Z and the change in Z.
  - [x] Compare [five update and orientation routines](../build/test-results/native-frame-20261216/update-axes/direct.json)
    with original normalized vectors and angle calls. Each test mode passed
    42,636 comparisons and [17,676 under sanitizers](../build/test-results/native-frame-20261216/update-axes/sanitized.json).
    Two uncommon states in 1ED880 still use the original continuation.
  - [x] Check the [motion queries](../build/test-results/native-frame-20261216/move-queries/direct.json),
    [unit movement](../build/test-results/native-frame-20261216/tu15-move-unit.json)
    and [trigger volumes](../build/test-results/native-frame-20261216/move-11ece0/specialized.json)
    with changed callbacks, interrupted reads and child continuations.
  - [x] Check four more [movement services](../build/test-results/native-frame-20261216/move-services/direct.json)
    against TU1.5. Each regular and verification run covered 33,267
    comparisons including 3,116 faults and seven resumptions after child
    calls. The [sanitized run](../build/test-results/native-frame-20261216/move-services/sanitized.json)
    repeated 13,299 comparisons in each of those modes.
  - [x] Separate [execution counts by frame phase](../tools/native_execution_report.py).
    [Accounting tests](../build/test-results/native-frame-20261216/account-phase-unit/report.json)
    cover phase totals, observer records and malformed counts.
  - [x] Measure [the 20-tick difference between 65 and 85 ticks](../build/test-results/native-frame-20261216/account7-change-65-85x2.json)
    with two samples per tick and identical initial gameplay digests.
    Placement entered zero translated bodies. Update entered 1,844,
    movement 239, late update 4, command preparation 2,111, effects 662
    and display 948. These are nested scopes and cannot be added together.
  - [x] Compare [animation control at 1D5320](../build/test-results/native-frame-20261216/frame-animation/release.json)
    in native, verification and original modes for 70,677 cases per mode.
    Exercise all 20 resumption sites and [repeat under sanitizers](../build/test-results/native-frame-20261216/frame-animation/sanitize.json).
  - [x] Check four [animation child routines](../build/test-results/native-frame-20261216/frame-animation-queries/release.json)
    with original callers and random selection state. Compare 69,721 cases
    per mode and [12,377 cases after production specialization](../build/test-results/native-frame-20261216/frame-animation-queries/specialized.json).
  - [x] Repeat [phase accounting](../build/test-results/native-frame-20261216/account9-change-65-85x2.json)
    with the movement and lens changes. All 84 gameplay digests and the
    sampled image matched between the two 85-tick runs. See the counts
    below for the remaining work.
  - [x] Compare five [update queries](../build/test-results/native-frame-20261216/update-queries/direct.json)
    in 23,492 native and verification cases each, including 3,003 injected
    failures. Compare [world and command preparation](../build/test-results/native-frame-20261216/world-command.json)
    on 33,203 inputs and repeat [under sanitizers](../build/test-results/native-frame-20261216/world-command-sanitizers.json).
  - [x] Compare the lens [setup](../build/test-results/native-frame-20261216/lens-frame-setup.json),
    [projection](../build/test-results/native-frame-20261216/lens-projection/release.json),
    [device](../build/test-results/native-frame-20261216/lens-device/direct.json) and
    [quad submission](../build/test-results/native-frame-20261216/lens-draw2/report.json)
    against the original bodies in isolated tests. Three entries retain
    continuations for less common states.
  - [x] Compare [geometry requests and texture maintenance](../build/test-results/native-frame-20261216/display2/report.json)
    against the original routines in Release and [under sanitizers](../build/test-results/native-frame-20261216/display-san/report.json).
    Include interrupted reads and stores, duplicate requests, clock wrap
    and traces started by child calls.
  - [x] Replace the empty cleanup and callback-free pressure calls
    measured in the [108-tick trace](../build/test-results/native-frame-20261216/cachePC.json).
    [Release](../build/test-results/native-frame-20261216/cache1/report.json)
    and [sanitizer](../build/test-results/native-frame-20261216/cache-san/report.json)
    tests cover 6,144 comparisons and 288 refusals without any change
    to the bank. The full queue and dynamic busy callbacks retain their
    original path.
  - [x] Eliminate cache fallbacks on the 380-tick movement case.
    [Build 15](../build/test-results/native-frame-20261216/demand15.json) completed
    759 cleanup calls, 65 pressure checks and 36 busy decisions with
    no refusals. The 252 bitmap misses all took the cache path.
    [Build 12](../build/test-results/native-frame-20261216/demand12.json)
    matched the serial result but recorded 804 refusals and 21 entries
    requiring a busy check. The new cache gate failed. [The clock binding](../build/test-results/native-frame-20261216/cacheprobe12.json)
    kept the write policy active. [The pressure path](../build/test-results/native-frame-20261216/cacheprobe12b.json)
    requested a contiguous region for eight separately stored constants
    and encountered the 12FCB0 resource callback.
    [Build 13](../build/test-results/native-frame-20261216/demand13.json)
    completed all 759 cleanup calls but refused 85 pressure calls.
  - [x] Resolve the eight thresholds individually. Preflight the exact
    12FCB0 and 4057F0 decisions, including real fence values. Compare
    10,240 results and 292 unchanged refusals. Test clock capture and
    replay with a single time sample, blocked foreign readers of the
    write window, conflicting guards and exception cleanup. [Release](../build/test-results/native-frame-20261216/clock4/report.json)
    and [sanitizers](../build/test-results/native-frame-20261216/clock4san/report.json)
    passed all three tests. The integrated cache gate remains open.
  - [x] Exercise separate retry and bias fields and the scheduler's
    fifth output range in [five tests](../build/test-results/native-frame-20261216/cache5/report.json)
    and a [sanitizer build](../build/test-results/native-frame-20261216/cache5san/report.json).
    A [69-tick probe](../build/test-results/native-frame-20261216/refuse14proxy.json)
    matched the previous image and accepted all 55 pressure calls.
    This probe used four outputs and did not clear any fences. One
    marker call exceeded two pages. Check its 16-byte output in the
    frame arena separately from the object pass's one-page lease.
  - [x] Compare the [fixed-duration event and component resets](../build/test-results/native-frame-20261216/effect-reset1/report.json)
    with 17B130 and 17DC60 on 8,192 inputs plus 448 refusals including
    random durations, unordered comparisons and observers. [Repeat with sanitizers](../build/test-results/native-frame-20261216/effect-reset1san/report.json).
  - [x] Verify direct seed selection, variable durations and the single-precision
    store with [4,096 variable and 8,192 fixed and component cases](../build/test-results/native-frame-20261216/range19c/report.json).
    The 512 refusals left caller state and memory intact. Of 300 original
    Xbox range cases, 288 used the direct route. Eight aliased calls and
    four faults stayed on the ordered path. [Repeat both suites under sanitizers](../build/test-results/native-frame-20261216/range19san/report.json).
    [An 85-tick run](../build/test-results/native-frame-20261216/ranprobe.json)
    used both variable resets and five standalone range samples without
    refusals. The sampled image matched the earlier physical-page run.
  - [x] Compare [four motion and stream entries](../build/test-results/native-frame-20261216/effect-motion-release.json)
    on 22,023 cases including 5,637 interruptions and two continuations.
    The TU1.5 memory operands in FMUL and FADD matter for extended
    exception flags. Check their [original encodings](../tools/validate_native_update_actions_tu15.py),
    [repeat 9,735 cases with sanitizers](../build/test-results/native-frame-20261216/effect-motion-sanitized.json)
    and [compile the full caller](../build/test-results/native-frame-20261216/motion19-verified.json).
  - [x] Pass interval parameters by value. The [direct comparisons](../build/test-results/native-frame-20261216/interval20b/report.json)
    matched the ordered sampler on 8,192 cases and left memory and state
    unchanged on 352 refusals. [Repeat with sanitizers](../build/test-results/native-frame-20261216/interval20san/report.json).
    Check for real use and zero fallbacks on the next movement run.
  - [x] Compare ten [contact routines](../build/test-results/native-frame-20261216/tu15-move-contacts-prepared.json)
    after specialization. The 82,595 comparisons included 22,805 faults.
    Exercise [update support](../build/test-results/native-frame-20261216/update-support/direct.json)
    and [angular motion](../build/test-results/native-frame-20261216/update-angular/direct.json)
    against their TU1.5 references and repeat with sanitizers.
  - [x] Validate the 183C50 and 32E3F8 remapped vehicle paths using the
    actual TU1.5 instruction table. [27,904 comparisons](../build/test-results/native-frame-20261216/update-support/direct.json)
    included 3,320 interruptions and eight resumptions. [Sanitizers](../build/test-results/native-frame-20261216/update-support/sanitized.json)
    passed 12,544 comparisons. Confirm live coverage in the next trace.
  - [x] Compare [29 world and map routines](../build/test-results/native-frame-20261216/frame-world-queries/release.json)
    in command preparation and updates. All 76,278 comparisons per mode
    passed, including 105 child stops, 8,655 faults, 1,656 rejected stores
    and 7,732 nested calls. [Repeat 14,838 with sanitizers](../build/test-results/native-frame-20261216/frame-world-queries/sanitize.json).
  - [x] Exercise [E9C80, E9E50, BB3E0, 2E81E0 and 10EAB0](../build/test-results/native-frame-20261216/update-actions/direct.json)
    on 38,694 inputs per mode. Check 28,391 interrupted prefixes and
    63 resumed calls, including the three reciprocal estimate sites.
    [Repeat 30,374 with sanitizers](../build/test-results/native-frame-20261216/update-actions/sanitized.json).
  - [x] Compare effect [creation and reset](../build/test-results/native-frame-20261216/effect-creation/report.json)
    in Release and [under sanitizers](../build/test-results/native-frame-20261216/effect-creation-sanitizers/report.json).
    Recheck the [nine original component fixtures](../build/test-results/native-frame-20261216/effect-creation-reference/report.json).
  - [x] Check direction, attachment, sound and zoom callers in the
    [effect request fixture](../build/test-results/native-frame-20261216/effect-creation-requests/report.json)
    and [under sanitizers](../build/test-results/native-frame-20261216/effect-creation-requests-sanitizers/report.json).
    All [14 paired and strict reference tests](../build/test-results/native-frame-20261216/effect-creation-requests-reference/report.json) passed.
  - [x] Compare 171980's [bitmap residency call](../build/test-results/native-frame-20261216/bitmap1/report.json)
    with 12F800 over 8,192 inputs, including pager and builder handoffs.
    Check all 64 fault comparisons and [repeat under sanitizers](../build/test-results/native-frame-20261216/bitmap1san/report.json).
    The [independent bitmap check](../build/test-results/native-frame-20261216/frame-bitmap/summary.json)
    covered 32 software and 3,153 pager handoffs and rejected a changed deadline.
  - [x] Verify seven [action and pose services](../build/test-results/native-frame-20261216/update-pose-service/direct.json)
    in 16,686 cases per mode, including 11 child handoffs. Repeat
    [11,310 with sanitizers](../build/test-results/native-frame-20261216/update-pose-service/sanitized.json).
  - [x] Compare [three combat effect routines](../build/test-results/native-frame-20261216/tu15-effect-combat.json)
    on 23,297 inputs per mode and exercise nine continuations.
    [Repeat 6,377 with sanitizers](../build/test-results/native-frame-20261216/tu15-effect-combat-sanitizers.json).
  - [x] Convert the [17 command routines](../build/test-results/native-frame-20261216/command-sites.json)
    remaining in LiveSupport on the measured interval and verify their
    return sites, arithmetic, services and exceptions in isolation and in play.
    The [build 16 steady interval](../build/test-results/native-frame-20261216/account16-change-65-85x2.json)
    added zero translated command statements and zero translated calls.
    - [x] Compare [eight slot and orientation routines](../build/test-results/native-frame-20261216/command-slot-release.json)
      with the original, including a corrected interruption before
      106520. All 37,414 direct and verification cases passed, with 4,640 forced
      interruptions and five resumed calls. [Repeat 12,838 with sanitizers](../build/test-results/native-frame-20261216/command-slot-sanitized.json).
    - [x] Check [four item callers](../build/test-results/native-frame-20261216/command-item-release.json)
      against 23,120 cases with 6,725 access interruptions and all 11
      child continuations. [Repeat 10,832 with sanitizers](../build/test-results/native-frame-20261216/command-item-sanitized.json).
    - [x] Verify [two resource prediction entries](../build/test-results/native-frame-20261216/frame-prediction/release.json)
      over 68,929 cases per mode with 1,305 required calls, all 12 returns
      and 523 rejected writes. [Repeat 7,489 with sanitizers](../build/test-results/native-frame-20261216/frame-prediction/sanitize.json).
    - [x] Check [three action state routines](../build/test-results/native-frame-20261216/command-state-release.json)
      over 25,097 cases including 12,761 forced interruptions and all 48
      child returns. Separate the disabled action cases from the fixtures
      that must reach a later return. [Repeat 15,881 with sanitizers](../build/test-results/native-frame-20261216/command-state-sanitized.json).
  - [x] Compare [five unit services](../build/test-results/native-frame-20261216/update-unit-service/direct.json)
    on 14,971 cases, with 19 resumed calls and eight Xbox arithmetic
    checks after correcting the speed branch. [Repeat 11,131 with sanitizers](../build/test-results/native-frame-20261216/update-unit-service/sanitized.json).
  - [x] Compare the [dynamic collision traversal](../build/test-results/native-frame-20261216/update-collision-service/direct.json)
    on 5,308 cases including 4,273 interrupted accesses, nine indirect
    method returns and both timestamp returns. [Repeat 4,540 with sanitizers](../build/test-results/native-frame-20261216/update-collision-service/sanitized.json).
  - [x] Eliminate translated work in all seven phases from the first tick.
    Verify steady execution separately and account for setup.
    - [x] Check [all 20 cases on build 27b](../build/test-results/native-frame-20261216/reach27.json).
      All 140 phase totals were zero from the first tick, including
      the worker contributions. The controls matched 1,958 gameplay
      digests, draw commands, endpoint images and applicable audio.
      The [380-tick run](../build/test-results/native-frame-20261216/account27b-380x2-execution.json) matched all 379 gameplay
      digests and the image from build 26. The seven phases remained
      at zero. The separate arena I/O poll added 13 translated
      statements between ticks 85 and 380. These checks cover the
      measured phases. They do not establish title-wide conversion
      or prove that native callees never use virtual stack slots.
    - [x] Run [moving Zanzibar to tick 380](../build/test-results/native-frame-20261216/account23-380x2-execution.json)
      on the build 23 accounting snapshot including worker scopes. All
      seven phases recorded zero translated statements from the first
      tick. The 379 gameplay digests and sampled image matched build 22.
    - [x] Repeat [380 ticks with the corrected callers](../build/test-results/native-frame-20261216/account24b-380x2-execution.json).
      All seven phases again recorded zero translated statements and
      matched all 379 digests and the image from build 23. The arena
      I/O poll accounted for 169 additional statements outside these
      phases between ticks 85 and 380. The [matching Release suite](../build/test-results/native-frame-20261216/frame24d/tests.log)
      passed 109 tests with two missing hardware fixtures. One earlier
      [adoption run](../build/test-results/native-frame-20261216/frame24c/tests.log)
      hit the 60 MiB limit and passed on the identical rerun. The
      [wider test list](../build/test-results/native-frame-20261216/frame24b/tests.log)
      exposed a fixture alias in the lift test, now corrected. The separate
      768-case original map callback bank is unavailable in this checkout
      and excluded from the rerun. Its check stays open.
    - [x] Repeat on [build 25](../build/test-results/native-frame-20261216/account25-380x2-execution.json).
      All seven phases again had zero translated statements from
      the first tick. All 379 gameplay digests and the sampled image
      matched 24b. The separate arena I/O poll executed 63 more
      translated statements between ticks 85 and 380.
    - [x] Check [seven](../build/test-results/native-frame-20261216/reach24.json)
      and [thirteen](../build/test-results/native-frame-20261216/reach24more.json)
      cases on the same Release and accounting source. All 1,958
      gameplay digests and all 20 sets of commands, endpoints,
      audio and sampled pixels matched. Twelve passed the native
      execution check. The remaining eight failed only that check.
    - [x] Close the remaining branches in Backwash, Dune, Highplains,
      Coagulation, firing with one and two players, and both audio runs.
      The largest two paths were 117,252 portal selection statements
      and 45,502 force statements across these cases.
    - [x] Keep all translated routines in each measured phase. The
      [complete firing trace](../build/test-results/native-frame-20261216/all25counts.json)
      included 48 distinct rows, with the same 4,275 statements as
      the [16-row summary](../build/test-results/native-frame-20261216/reach25.json).
      The count includes both copies of the channel lookup. The seven
      paired cases matched their outputs. Six still used translated code.
    - [x] Recheck [eight cases](../build/test-results/native-frame-20261216/reach26.json) in build 26.
      All 690 gameplay digests and the other paired outputs matched.
      Effects, geometry, Coagulation and split-screen audio reached zero
      translated statements. The strict check still failed in Backwash
      (1,338), Dune (1,792), firing (3,572) and split firing (7,210).
      The [accounting reader](../build/test-results/native-frame-20261216/account-parser27.json) now preserves
      every reported owner beyond the first 16.
    - [x] Repeat [380 moving ticks](../build/test-results/native-frame-20261216/account26-380x2-execution.json).
      All seven phases stayed at zero. All 379 state digests and the
      image matched build 25. The arena I/O poll at 217090 accounts
      for the 2,105 extra statements outside these phases from tick
      85 to tick 380.
    - [x] Compare 45 installed routines to the original instruction bodies
      in [Release](../build/test-results/native-frame-20261216/for27mat.json) and [under sanitizers](../build/test-results/native-frame-20261216/for27matsan.json).
      Each passed 136,213 comparisons with 71,342 interrupted accesses
      and 126 child resumptions. Matrix arithmetic at 145560 follows the
      original SSE operand order for NaN payloads. The fault check for
      17A4A0 uses the previously verified precise stack write order.
    - [x] Compare the world creation path in [GCC](../build/test-results/native-frame-20261216/world-birth/gcc.json)
      and [Clang](../build/test-results/native-frame-20261216/world-birth/clang.json). The 4,206 new comparisons
      per mode included 4,066 faults, 96 policy changes and 28 refusals.
      The [Release](../build/test-results/native-frame-20261216/tick-closure-27/gcc/report.json) and
      [sanitizer](../build/test-results/native-frame-20261216/tick-closure-27/clang/report.json) suites passed
      22 checks each, plus four in each accounting configuration.
      Measure the same paths in the combined executable.
    - [x] Pass the object return and fault cases for the closest-point
      child with [GCC](../build/test-results/native-frame-20261216/collection-closest/gcc-linked.json)
      and [Clang](../build/test-results/native-frame-20261216/collection-closest/clang-linked.json).
      The [i386 trace](../build/test-results/native-frame-20261216/collection-closest/closest-xbe.json)
      covered 256 calls, 42,496 TU1.5 instructions and 7,808 stores.
      The [child agent regression test](../build/test-results/native-frame-20261216/collection-closest/child-agents-historical.json)
      used a temporary copy of the historical 2F36F0 fixture. The current
      test at the old path targets a different routine.
    - [x] Verify [31,654 direct collision calls](../build/test-results/native-frame-20261216/collection-closest/closest27b-linked-380x2.json)
      in a private build across 379 gameplay digests. Every live call at
      this boundary qualified. The [paired tests](../build/test-results/native-frame-20261216/collection-closest/gcc-complete.json)
      include ten interrupted stack writes and cases where the return
      page disappears. [Clang sanitizers](../build/test-results/native-frame-20261216/collection-closest/clang-complete.json)
      and the [physical trace](../build/test-results/native-frame-20261216/collection-closest/closest-xbe-clang.json)
      passed. This call conversion alone was neutral in CPU timing.
    - [x] Resolve the polygon fields directly on [32,560 calls](../build/test-results/native-frame-20261216/collection-closest/polygon27b-linked-380x2.json)
      in a private 380-tick run. All 379 gameplay digests, the image
      and 1,384,186 writes matched. The [Xbox executable control](../build/test-results/native-frame-20261216/collection-polygon/polygon-xbe-clang.json)
      covered 256 complete calls. [Guard and fault checks](../build/test-results/native-frame-20261216/collection-polygon/clang.json)
      include 512 faults. In [64 pairs](../build/test-results/native-frame-20261216/collection-polygon/cpu-relative.json) the median
      cost of the routine fell from 744 to 246 ns per call.
    - [x] Compare first-person marker setup and all seven child returns
      with the original body in [Release](../build/test-results/native-frame-20261216/fpmarkers27.json)
      and [under sanitizers](../build/test-results/native-frame-20261216/fpmarkers27san.json).
      The collector must keep every visible write and release its
      native cursor when a child changes the calling policy.
    - [x] Test bounded reads of the immutable contrail snapshot with
      [GCC](../build/test-results/native-frame-20261216/cs27.json) and
      [Clang sanitizers](../build/test-results/native-frame-20261216/cs27asan.json).
      The [strip comparison](../build/test-results/native-frame-20261216/contrail27.json)
      passed 4,986 cases per mode including all 229 recorded strips.
      Verify admission again in the Backwash replay.
    - [x] Compare the installed portal output, including the four
      original calls, live callback changes, aliased outputs and x87
      spill order. [GCC](../build/test-results/native-frame-20261216/portal26d.json)
      passed 10,870 cases per mode, including 5,862 fault cases.
      [ASan and UBSan](../build/test-results/native-frame-20261216/portal26csan.json)
      passed 7,798 per mode. Qualify the extra direct scene binding
      to the lift owner against the remapped path, service changes
      and protected memory in [Release](../build/test-results/native-frame-20261216/lift26/tests.log)
      and [under sanitizers](../build/test-results/native-frame-20261216/lift26san/tests.log).
      [Build 26](../build/test-results/native-frame-20261216/demand26.json)
      handled 1,912 portal links and 615 lift fades without a refusal.
    - [x] Compare the [shared transition curve](../src/core/native_tu15_authored_transition.hpp)
      with the two original gameplay and lens implementations.
      [Release](../build/test-results/native-frame-20261216/atr26a.json)
      passed 8,192 cases and [sanitizers](../build/test-results/native-frame-20261216/atr26asan.json)
      passed 2,048. Each run included 1,152 interrupted or faulting cases.
    - [x] Compare the first and later support calculations and the
      30F40B transform against [448 Xbox cases](../build/test-results/native-frame-20261216/collection-math/swept-xbe-v4.json)
      covering all 16 masks, 44,852 original instructions and 6,708 stores.
      The [private 380-tick run](../build/test-results/native-frame-20261216/profile24b-collectionsweep4380.json)
      matched 379 states and the image with 10,699 transforms and no
      declined transforms.
    - [x] Compare the five additional vehicle flight functions with the
      original operation order. [GCC](../build/test-results/native-frame-20261216/vehicle-flight/direct.json)
      passed 17,498 direct and 8,768 reference comparisons. [Clang with
      sanitizers](../build/test-results/native-frame-20261216/vehicle-flight/sanitized.json)
      passed 11,162 direct and 2,432 reference comparisons after pinning
      the operand order when two NaNs reach the retained SSE path.
    - [x] Check [contrail drawing](../build/test-results/native-frame-20261216/frame-contrail/release.json)
      against all 229 captured Xbox strips. Recheck 928 partial faults
      and errors [with sanitizers](../build/test-results/native-frame-20261216/frame-contrail/sanitizer.json).
    - [x] Pin the [remaining weather calls](../build/test-results/native-frame-20261216/pcs25c.json)
      to 1,338 visits to 4303D. Lend only the color inputs covered
      by one immutable slice of the [completed snapshot](../src/rendering/effects/source_contrail_snapshot.cpp).
      Check missing and split ranges, aliases, wrapping sizes and isolation
      from live updates in [Release](../build/test-results/native-frame-20261216/cs27.json)
      and [Clang sanitizers](../build/test-results/native-frame-20261216/cs27asan.json).
      Confirm direct admission on the next accounting build.
      Recheck the [229 retail strips](../build/test-results/native-frame-20261216/contrail27.json)
      with 928 fault comparisons in each mode.
    - [x] Compare [first-person weapon and hand markers](../build/test-results/native-frame-20261216/fpmarkers27.json)
      and [repeat under sanitizers](../build/test-results/native-frame-20261216/fpmarkers27san.json).
      The latter run covered 4,672 comparisons in normal mode, 3,581
      faults and all seven child return sites. The original marker name,
      signed result count and view transform order are preserved.
    - [x] Check emitter, contrail and device calls in the
      [combat runtime](../build/test-results/native-frame-20261216/combat24e.json).
      Both normal and counting modes passed 31,015 comparisons each.
      [Sanitizers](../build/test-results/native-frame-20261216/combat24esan.json)
      covered 17,365 per mode. The [vector normalization test](../build/test-results/native-frame-20261216/normalize24d.json)
      checked the partial state on 935 faults and rejected 14 mutants.
    - [x] Run the [expanded build 22 comparison](../build/test-results/native-frame-20261216/reach22.json)
      with execution counting. All seven cases matched their output
      controls. All seven failed the zero-literal check. Counts include
      conservatively tagged instructions in partially native routines.
    - [x] Repeat the following cases with the remaining callers converted
      and complete worker coverage.
      The [accounting build 23 rerun](../build/test-results/native-frame-20261216/reach23.json)
      matched all paired output controls. Effects passed the zero
      statement check. The other six failed. Counting work on worker
      threads expands coverage. Higher counts on Backwash and split
      screen are not a measure of elapsed CPU time.

      | Case | Build 22 statements | Build 23 statements | Largest remaining sources |
      | --- | ---: | ---: | --- |
      | Effects | 838 | 0 | Resolved in this run |
      | Firing | 27,310 | 25,487 | Projectile launch, effect dispatch, birth callbacks and sound |
      | Backwash | 52,377 | 80,623 | Phantom update, effect queries and contrails |
      | Dune | 41,161 | 40,621 | Phantom update, scene devices and shadow queries |
      | Highplains | 14,563 | 14,110 | Object cleanup, phantom update and geometry queue |
      | Coagulation | 98,488 | 97,244 | Vehicle motion, update helpers and phantom update |
      | Split audio | 7,653 | 37,354 | Player commands and effect queries |

    - [x] Extend the [execution census to nine more cases](../build/test-results/native-frame-20261216/reach22more.json).
      All nine matched gameplay, commands, images and sound, with translated
      statements still present. Counts were 838 each for single, zero and audio,
      847 for endpoint, 7,653 each for split and split-single, 13,105 for three,
      13,963 for four and 41,093 for split firing.
    - [x] Compare [five firing routines](../build/test-results/native-frame-20261216/combat24a.json)
      on 253 original instruction sites including nine child returns,
      channel selection, queued state timing and surface effects.
      The eight-owner group passed [21,603 comparisons per mode](../build/test-results/native-frame-20261216/combat24b.json)
      with specialized operands and [12,003 per mode](../build/test-results/native-frame-20261216/combat24san.json)
      under Clang ASan and UBSan. All 456 sites and 18 child returns were tested.
    - [x] Confirm [direct access on moving Zanzibar in build 23](../build/test-results/native-frame-20261216/demand23.json).
      62,528 direct object iterations, 45,006 effect lookups and 9,487 resource
      queries completed with zero refusals. The renderer read 18,137 output
      nodes across 7,442 bank leases without copying inputs. Of 379 displays,
      378 scheduled the late scene job and one ran inline. The output checks passed.
    - [x] Compare object selection, weapon-effect dispatch, refresh, restart
      and the zoom-sound request with the ordered owners. Check the two
      weapon channels, a missing weapon, an aliased stack, protected writes
      and child callbacks that change observation or the returned fields.
      [Release](../build/test-results/native-frame-20261216/dispatch24b/tests.log)
      and [Clang sanitizers](../build/test-results/native-frame-20261216/dispatch24san/tests.log)
      passed. Firing admitted two refresh checks that led to creation
      and declined 19 refreshes. A [physical-page fixture](../build/test-results/native-frame-20261216/restart26pre/tests.log)
      reproduced the refusal on writable memory. Pinning just the
      destination and stack through the stores passed [Release](../build/test-results/native-frame-20261216/restart26/tests.log)
      and [ASan and UBSan](../build/test-results/native-frame-20261216/restart26san/tests.log),
      including a mixed-protection row.
      [Build 26 firing](../build/test-results/native-frame-20261216/demand26.json)
      used all 21 native refreshes including 19 restarts, with no refusals.
    - [x] Compare the active firing collector and 40 called routines in
      [Release](../build/test-results/native-frame-20261216/for27k.json)
      and [Clang ASan and UBSan](../build/test-results/native-frame-20261216/for27ksan.json).
      Each run passed 94,796 comparisons including 65,895 faults and
      123 child return addresses. Preserve the flags before each load,
      the value on the x87 stack through the successful store and the
      original return address when a child changes tracing.
    - [x] Check both weapon channel lookups and the channel-presence
      query against the original in [GCC](../build/test-results/native-frame-20261216/combat27a.json)
      and [Clang ASan and UBSan](../build/test-results/native-frame-20261216/combat27asan.json).
      The combat tests passed 30,696 comparisons per mode with 44
      continuations. The live-support copies use the same typed entry
      after checking their separate original instruction bodies.
    - [x] Check the [ten firing audio bindings](../build/test-results/native-frame-20261216/firing-audio/observed-index-gcc.json)
      and [six firing queries](../build/test-results/native-frame-20261216/frame-firing-queries/fqsyntax.json)
      through the scoped observer, including fault prefixes, stale
      executor and changed observer controls. The damage lookups matched
      [384 original Xbox code cases](../build/test-results/native-frame-20261216/damage-queries/query-xbe.json)
      through child entry. The full [GCC](../build/test-results/native-frame-20261216/damage-queries/full-gcc.json)
      and [Clang](../build/test-results/native-frame-20261216/damage-queries/full-clang.json)
      differentials cover child returns and injected faults.
    - [x] Count literal callbacks in qualified class templates.
      The first build 24 counter rejected an unrecognized 5068B repeat
      in `Frame<State>::seed_block`. [All 23 accounting tests](../build/test-results/native-frame-20261216/account-parser25.json)
      now pass, including refusal of callbacks outside a function.
    - [x] Compare the Coagulation paths for
      [color conversion](../build/test-results/native-frame-20261216/frame-color-channels/release.json),
      [animation reset](../build/test-results/native-frame-20261216/frame-animation-reset/release.json),
      [object removal](../build/test-results/native-frame-20261216/frame-object-removal/release.json)
      and [object hierarchy updates](../build/test-results/native-frame-20261216/frame-physics-nodes/release.json).
      The focused tests passed. Verify those calls in gameplay.
    - [x] Compare listener projection, rejection, sound emission and both
      weapon definition flag lookups. [GCC](../build/test-results/native-frame-20261216/listener25c.json)
      passed 11,533 comparisons per mode, including 4,554 faults and all
      five resumptions. [Clang with sanitizers](../build/test-results/native-frame-20261216/listener25csan.json)
      passed 6,073 per mode. The zero-direction test caught two incorrect
      observation addresses. Both now match TU1.5.
    - [x] Check the force-free phantom update against the
      [original code](../build/test-results/native-frame-20261216/frame-lift/release/tests.log)
      and [repeat under sanitizers](../build/test-results/native-frame-20261216/frame-lift/sanitizer/tests.log).
      The combined build needs the corrected test helper and observer
      identity from this pair of tests.
    - [x] Compare [projectile launch](../build/test-results/native-frame-20261216/frame-firing/release.json)
      and [interrupted launch](../build/test-results/native-frame-20261216/frame-firing/sanitizer.json)
      across 14,724 and 8,324 cases per mode. Check [sound and color observers](../build/test-results/native-frame-20261216/frame-firing-services-gcc.json)
      with 48,840 comparisons including 41,370 faults, then [repeat under sanitizers](../build/test-results/native-frame-20261216/frame-firing-services-san.json).
    - [x] Carry the parent frame phase into pool jobs, reverse command
      work and late lens work. Check [nested jobs with accounting](../build/test-results/native-frame-20261216/phase-jobs-accounting/report.json)
      and [production without accounting](../build/test-results/native-frame-20261216/phase-jobs-production/report.json).
      Earlier results can miss statements on worker threads. Recheck on
      the instrumented build with propagated scopes.
    - [x] Validate the [nine-word impact packet](../build/test-results/native-frame-20261216/impact23.json)
      across 29,337 cases with 14,373 interruptions and [23,193 sanitizer cases](../build/test-results/native-frame-20261216/impact23-san.json).
      Exercise 64 direct copies and 960 refusals for [both directions](../build/test-results/native-frame-20261216/copies23/tests.log)
      and [under sanitizers](../build/test-results/native-frame-20261216/copies23san/tests.log).
      Preserve ordered accesses for guards, observers and overlap.
    - [x] Measure [85 ticks](../build/test-results/native-frame-20261216/account21-85x2-execution.json)
      and [380 ticks](../build/test-results/native-frame-20261216/account21-380x2-execution.json).
      The 228,470 statements outside the seven phases were identical
      in both totals and by routine. The longer workload still reached
      translated code inside object update and command preparation.
    - [x] Check two unit updates which accounted for 12,903 of 17,294
      statements in the death-cycle unit. [17,651 cases](../build/test-results/native-frame-20261216/unit-lifecycle-release.json)
      included both copies of 1074A0, eight resumed calls and 12 Xbox
      arithmetic sites. [Repeat 8,435 under sanitizers](../build/test-results/native-frame-20261216/unit-lifecycle-sanitized.json)
      and force [378 page replacements](../build/test-results/native-frame-20261216/unit-lifecycle-rebind.json).
    - [x] Exercise [two attachment anchor services](../build/test-results/native-frame-20261216/update-anchor-service/direct.json)
      on 15,111 cases including 1,680 page replacements and 59 Xbox
      arithmetic sites. [Repeat 13,577 under sanitizers](../build/test-results/native-frame-20261216/update-anchor-service/sanitized.json).
    - [x] Check [weighted variant selection](../build/test-results/native-frame-20261216/update-choice-service/direct.json)
      on 5,157 cases including 1,601 remaps and [4,389 with sanitizers](../build/test-results/native-frame-20261216/update-choice-service/sanitized.json).
    - [x] Verify [six shape services](../build/test-results/native-frame-20261216/update-shape-service/direct.json)
      in 21,846 comparisons with nine child handoffs, plus
      [17,241 sanitizer cases](../build/test-results/native-frame-20261216/update-shape-service/sanitized.json).
    - [x] Compare [instance updates](../build/test-results/native-frame-20261216/update-instance-service/direct.json)
      on 23,812 inputs including 22,771 injected interruptions and all
      17 resumed calls. [Repeat with sanitizers](../build/test-results/native-frame-20261216/update-instance-service/sanitized.json).
    - [x] Check [three contact routines](../build/test-results/native-frame-20261216/update-contact-service/direct.json)
      on 7,379 inputs, including 4,305 interrupted calls, two return sites
      and five original arithmetic sites. [Repeat with sanitizers](../build/test-results/native-frame-20261216/update-contact-service/sanitized.json).
    - [x] Exercise [body updates](../build/test-results/native-frame-20261216/update-body-service/direct.json)
      on 12,639 cases with 11 child returns and 970 page replacements.
      [Repeat 10,335 with sanitizers](../build/test-results/native-frame-20261216/update-body-service/sanitized.json).
    - [x] Compare impact processing with TU1.5 in normal and verification
      modes. Check [9,658 impacts](../build/test-results/native-frame-20261216/update-impact-service/direct.json),
      [9,928 filters](../build/test-results/native-frame-20261216/update-filter-service/direct.json),
      [11,050 collections](../build/test-results/native-frame-20261216/update-collector-service/direct.json) and
      [9,682 proximity checks](../build/test-results/native-frame-20261216/update-proximity-service/direct.json).
      Repeat with sanitizers for [impacts](../build/test-results/native-frame-20261216/update-impact-service/sanitized.json),
      [filters](../build/test-results/native-frame-20261216/update-filter-service/sanitized.json),
      [collection](../build/test-results/native-frame-20261216/update-collector-service/sanitized.json) and
      [proximity](../build/test-results/native-frame-20261216/update-proximity-service/sanitized.json).
    - [x] Check [8,455 radial targets](../build/test-results/native-frame-20261216/update-radial-target-service/direct.json),
      [8,985 occlusion cases](../build/test-results/native-frame-20261216/update-occlusion-service/direct.json)
      and [17,399 radial updates](../build/test-results/native-frame-20261216/update-radial-service/direct.json).
      Repeat with sanitizers for [targets](../build/test-results/native-frame-20261216/update-radial-target-service/sanitized.json),
      [occlusion](../build/test-results/native-frame-20261216/update-occlusion-service/sanitized.json) and
      [updates](../build/test-results/native-frame-20261216/update-radial-service/sanitized.json).
    - [x] Compare [16,083 assembly cases](../build/test-results/native-frame-20261216/update-assembly-service/direct.json),
      [8,412 cluster cases](../build/test-results/native-frame-20261216/update-cluster-service/direct.json)
      and [8,388 compound cases](../build/test-results/native-frame-20261216/update-compound-service/direct.json)
      in each mode. This covers 24,630 interrupted paths and 61 resumed calls.
      Repeat with sanitizers for [assembly](../build/test-results/native-frame-20261216/update-assembly-service/sanitized.json),
      [clusters](../build/test-results/native-frame-20261216/update-cluster-service/sanitized.json) and
      [compound cases](../build/test-results/native-frame-20261216/update-compound-service/sanitized.json).
    - [x] Compare [seven effect and shape routines](../build/test-results/native-frame-20261216/frame-decals/shapes.json)
      on 72,282 cases per mode across all 15 shape types, including 5,993
      fault outcomes. [Repeat 14,938 with sanitizers](../build/test-results/native-frame-20261216/frame-decals/shapes-san.json).
    - [x] Check the added decal [request](../build/test-results/native-frame-20261216/frame-decals/request.json),
      [placement](../build/test-results/native-frame-20261216/frame-decals/placement.json)
      and [clipping](../build/test-results/native-frame-20261216/frame-decals/clip.json)
      paths with 74,674, 80,070 and 56,308 cases per mode. Repeat
      [17,330](../build/test-results/native-frame-20261216/frame-decals/request-san.json),
      [22,726](../build/test-results/native-frame-20261216/frame-decals/placement-san.json)
      and [27,636](../build/test-results/native-frame-20261216/frame-decals/clip-san.json) under sanitizers.
    - [x] Exercise the [full nested decal path](../build/test-results/native-frame-20261216/frame-decals/release.json)
      through geometry publication with 102,290 cases per mode and 106
      child returns. [Repeat 44,946 with sanitizers](../build/test-results/native-frame-20261216/frame-decals/sanitize.json).
    - [x] Verify [object lifetime](../build/test-results/native-frame-20261216/update-lifecycle-service/direct.json),
      [bounds](../build/test-results/native-frame-20261216/update-bounds-service/direct.json),
      [properties](../build/test-results/native-frame-20261216/update-property-service/direct.json),
      [spatial links](../build/test-results/native-frame-20261216/update-spatial-link-service/direct.json)
      and [lookups](../build/test-results/native-frame-20261216/update-lookup-service/direct.json)
      against the original routines. Repeat [7,813](../build/test-results/native-frame-20261216/update-lifecycle-service/sanitized.json),
      [5,433](../build/test-results/native-frame-20261216/update-bounds-service/sanitized.json),
      [13,149](../build/test-results/native-frame-20261216/update-property-service/sanitized.json),
      [10,898](../build/test-results/native-frame-20261216/update-spatial-link-service/sanitized.json)
      and [3,096](../build/test-results/native-frame-20261216/update-lookup-service/sanitized.json) with sanitizers.
    - [x] Check [locations](../build/test-results/native-frame-20261216/update-location-service/direct.json),
      [scaling](../build/test-results/native-frame-20261216/update-scale-service/direct.json),
      [inventory](../build/test-results/native-frame-20261216/update-inventory-service/direct.json)
      and [widget updates](../build/test-results/native-frame-20261216/update-widget-service/direct.json).
      Repeat [14,079](../build/test-results/native-frame-20261216/update-location-service/sanitized.json),
      [3,614](../build/test-results/native-frame-20261216/update-scale-service/sanitized.json),
      [3,543](../build/test-results/native-frame-20261216/update-inventory-service/sanitized.json)
      and [3,523](../build/test-results/native-frame-20261216/update-widget-service/sanitized.json) under sanitizers.
    - [x] Compare [all 42 damage routines](../build/test-results/native-frame-20261216/damage-full.json)
      across 5,521 sites. All 64,527 cases per mode passed, including
      31,626 faults and 215 callback resumptions. [Repeat 44,367 with sanitizers](../build/test-results/native-frame-20261216/damage-sanitizers.json).
    - [x] Verify [10,089 constraint cases](../build/test-results/native-frame-20261216/update-constraint-service/direct.json)
      including six descriptor branches, original x87 and SSE operations,
      and 31 continuations. [Repeat 9,321 under sanitizers](../build/test-results/native-frame-20261216/update-constraint-service/sanitized.json).
      Check [4,864 event and statistic cases](../build/test-results/native-frame-20261216/update-event-service/direct.json)
      and [2,560 with sanitizers](../build/test-results/native-frame-20261216/update-event-service/sanitized.json).
    - [x] Compare [two equipment and flag queries](../build/test-results/native-frame-20261216/combat-fields-release.json)
      in 8,825 cases with 1,927 fault outcomes. [Repeat 2,681 under sanitizers](../build/test-results/native-frame-20261216/combat-fields-sanitized.json).
      Check [both copies of the collector destructor](../build/test-results/native-frame-20261216/collector-release-release.json)
      with 12,812 cases and all eight child returns. [Repeat 6,668 with sanitizers](../build/test-results/native-frame-20261216/collector-release-sanitized.json).
    - [x] Verify five additional caller copies. The combat version of
      FF820 updates the x87 C1 rounding flag on its single-precision store,
      while LiveSupport preserves the prior bit. Check both in the
      [28,327 attachment comparisons](../build/test-results/native-frame-20261216/attachment-service-copies4.json)
      and [19,112 sanitizer cases](../build/test-results/native-frame-20261216/attachment-service-copsan.json).
      Check [command transitions](../build/test-results/native-frame-20261216/command-state-copies.json),
      [item state](../build/test-results/native-frame-20261216/command-item-copies.json)
      and [collector calls](../build/test-results/native-frame-20261216/collector-service-copies.json)
      in the death cycle and repeat with sanitizers for
      [transitions](../build/test-results/native-frame-20261216/command-state-copsan.json),
      [items](../build/test-results/native-frame-20261216/command-item-copsan.json)
      and [collectors](../build/test-results/native-frame-20261216/collector-service-copsan.json).
    - [x] Exercise [four phantom entries and vehicle constraint cleanup](../build/test-results/native-frame-20261216/phantom-full.json)
      with 14,697 cases, 26 return sites and 120 tracing fallbacks. Repeat
      [12,057 with sanitizers](../build/test-results/native-frame-20261216/phantom-sanitizers.json).
      The original hardware replay files are absent here.
    - [x] Verify [17 callbacks](../build/test-results/native-frame-20261216/callbacks-full.json)
      across physics, scene construction, the game engine and sandbox
      with 42,202 cases, 25,882 injected faults and 42 continuation PCs.
      [Repeat 30,778 with sanitizers](../build/test-results/native-frame-20261216/callbacks-sanitizers.json)
      after correcting the NaN operand order at 12191E.
    - [x] Compare two [contact handlers](../build/test-results/native-frame-20261216/combat-contact-release.json)
      over 12,166 cases, including 3,969 interruptions and five handoffs.
      [Repeat 6,022 with sanitizers](../build/test-results/native-frame-20261216/combat-contact-sanitized.json).
      For [two event handlers](../build/test-results/native-frame-20261216/combat-event-release.json), check 11,145
      cases and six resumes. [Repeat 5,001 with sanitizers](../build/test-results/native-frame-20261216/combat-event-sanitized.json).
      [Compile all four](../build/test-results/native-frame-20261216/combat19-verified.json) inside the combat caller.
    - [x] Keep the x87 rounding bit specific to each caller at 101330.
      Both owners matched their respective TU1.5 traces in
      [33,822 cases](../build/test-results/native-frame-20261216/impact-event-service-release.json)
      including 25,578 interruptions and 52 resumes.
      [Repeat 27,676 with sanitizers](../build/test-results/native-frame-20261216/impact-event-service-sanitized.json).
    - [x] Compare 24 [world construction and motion entries](../build/test-results/native-frame-20261216/frame-world-factory/motion.json)
      on 82,309 cases with 15,962 faults and 76 returns. [Repeat 24,965
      with sanitizers](../build/test-results/native-frame-20261216/frame-world-factory/motion-san.json).
    - [x] Compare [three priority and distance decisions](../build/test-results/native-frame-20261216/combat-priority-release.json)
      in 16,821 cases with 4,530 interruptions, all three child returns
      and 5,540 faults. [Repeat 7,605 with sanitizers](../build/test-results/native-frame-20261216/combat-priority-sanitized.json).
    - [x] Share the angular motion calculation. Validate the [three
      multiplications](../build/test-results/native-frame-20261216/combat-spin-ordered.json) against the Xbox
      instructions. Clang initially reversed the two NaN operands at
      100DC3. Ordered multiplication passed 10,880 comparisons across both
      callers and [4,736 with sanitizers](../build/test-results/native-frame-20261216/combat-spin-ordered-san.json).
      The constructor observes each instruction and the combat caller
      records the x87 rounding bit.
    - [x] Check [39 world owners](../build/test-results/native-frame-20261216/frame-world-factory/rigid.json)
      in 96,602 comparisons per route including 29,510 injected faults.
      [Repeat 39,258 with sanitizers](../build/test-results/native-frame-20261216/frame-world-factory/rigid-san.json).
      The [first seven setup routines](../build/test-results/native-frame-20261216/frame-world-setup/contacts.json)
      passed 75,106 comparisons per route and all 14 returns.
      [Repeat 17,762 under sanitizers](../build/test-results/native-frame-20261216/frame-world-setup/contacts-san.json).
    - [x] Verify [24 death-cycle helpers](../build/test-results/native-frame-20261216/death-constraints-full.json)
      in 116,451 cases, including 42,723 faults, 67 resumes and 576 full traces.
      [Repeat with sanitizers](../build/test-results/native-frame-20261216/death-constraints-sanitizers.json).
    - [x] Check [two world heap paths](../build/test-results/native-frame-20261216/frame-world-heap/release.json)
      against both routes on 68,691 inputs including 2,588 faults, 614
      rejections and twelve return sites. [Repeat 11,347 with sanitizers](../build/test-results/native-frame-20261216/frame-world-heap/sanitize.json).
    - [x] Verify [directional feedback](../build/test-results/native-frame-20261216/combat-direction-release.json)
      on 9,703 cases including 5,603 interruptions and all four resumes.
      [Repeat 6,631 with sanitizers](../build/test-results/native-frame-20261216/combat-direction-sanitized.json).
      The comparison covers the projected direction, two draws from the
      secondary stream and the rotated output in original scalar order.
    - [x] Match [vehicle constraint cleanup](../build/test-results/native-frame-20261216/phantom-remap-full.json)
      on 2,066 mapped inputs including 530 faults and 51,994 direct
      comparisons in the full group. All 88 incomplete or changed
      instruction mappings refused the native route. The expanded
      [sanitized run](../build/test-results/native-frame-20261216/phantom-remap-sanitizers.json)
      passed after preserving the Xbox MULSS operand order at 22D654
      for operands with differing NaN payloads.
    - [x] Verify [local player feedback](../build/test-results/native-frame-20261216/combat-feedback-release.json)
      in 11,101 comparisons including 6,992 interruptions and all 13
      resumes. [Repeat 8,029 under sanitizers](../build/test-results/native-frame-20261216/combat-feedback-sanitized.json).
      [Compile all eleven entries](../build/test-results/native-frame-20261216/combat22-verified.json)
      in the complete combat caller and check that each is bound once.
    - [x] Verify [35 physics setup routines](../build/test-results/native-frame-20261216/frame-world-setup/release.json)
      on 79,189 cases per route, including 12,506 fault cases.
      [Repeat 21,845 with sanitizers](../build/test-results/native-frame-20261216/frame-world-setup/sanitize.json).
    - [x] Exercise [18 callbacks](../build/test-results/native-frame-20261216/update-callbacks-full.json)
      across 72,441 cases and [25 update bodies](../build/test-results/native-frame-20261216/update-bodies-full.json)
      across 77,138. Repeat [34,425](../build/test-results/native-frame-20261216/update-callbacks-sanitizers.json)
      and [63,938](../build/test-results/native-frame-20261216/update-bodies-sanitizers.json) with sanitizers.
      Check [seven more entry points](../build/test-results/native-frame-20261216/frame-slices-full.json)
      on 17,582 inputs and [10,862 with sanitizers](../build/test-results/native-frame-20261216/frame-slices-sanitizers.json).
    - [x] Compare [six record operations](../build/test-results/native-frame-20261216/effect-records-release.json)
      across 32,317 cases, including 7,738 interruptions. Exercise signed
      keys, changed method tables, overlapping fields and a relocated
      array after growth. [Repeat 13,885 under sanitizers](../build/test-results/native-frame-20261216/effect-records-sanitized.json).
    - [x] Test [three binding and lifetime operations](../build/test-results/native-frame-20261216/effect-binding-release.json)
      on 21,051 cases with 8,753 interruptions and 10 resumes.
      [Repeat 11,835 under sanitizers](../build/test-results/native-frame-20261216/effect-binding-sanitized.json).
    - [x] Compare [the third rotation caller](../build/test-results/native-frame-20261216/effect-rotation-release.json)
      on 6,579 inputs including 2,483 interruptions and
      [3,507 with sanitizers](../build/test-results/native-frame-20261216/effect-rotation-sanitized.json).
      Share the rotation kernel while preserving the caller's C1 policy.
      Match [24 executions of the original XBE](../build/test-results/native-frame-20261216/rotation22-orig.json)
      with 12 full rotations, 2,484 instructions, 396 stores, registers
      and final memory. The other comparisons use translated references.
    - [x] Check [constraint normalization](../build/test-results/native-frame-20261216/constraint-axes-release.json)
      on 8,570 cases and [repeat 5,498 with sanitizers](../build/test-results/native-frame-20261216/constraint-axes-sanitized.json).
      Rerun [32,294 estimate cases](../build/test-results/native-frame-20261216/estimate22-core.json)
      and [29,894 under sanitizers](../build/test-results/native-frame-20261216/estimate22-core-san.json).
    - [x] Check [both constraint frames](../build/test-results/native-frame-20261216/constraint-frames-release.json)
      on 13,053 cases including 8,951 interruptions and six child returns.
      Cover direct and converted matrices, missing keys and overlaps.
      [Repeat 9,981 under sanitizers](../build/test-results/native-frame-20261216/constraint-frames-sanitized.json).
    - [x] Verify [contact notification and impulse dispatch](../build/test-results/native-frame-20261216/frame-impact/release.json)
      in 49,817 cases across 26 child returns. Repeat
      [21,145 with sanitizers](../build/test-results/native-frame-20261216/frame-impact/sanitize.json).
      Remap 19,097 cases, including 22,034 poisoned pages. Check remaps
      in [47,450 world construction cases](../build/test-results/native-frame-20261216/frame-world-factory/remap.json)
      and [30,037 setup cases](../build/test-results/native-frame-20261216/frame-world-setup/remap.json).
    - [x] Check [bitmap residency](../build/test-results/native-frame-20261216/bitmap-residency-frame.json)
      on 224 cases per build using release and sanitizer instrumentation.
      All 223 observed sites and 13 rejected stack store sites agreed.
    - [x] Verify [sphere preparation](../build/test-results/native-frame-20261216/update-sphere-full.json)
      with 16,560 comparisons and all five continuations. The group of
      19 entries passed 89,001 comparisons, including 30,633 faults.
      [Repeat with sanitizers](../build/test-results/native-frame-20261216/update-sphere-sanitizers.json).
    - [x] Verify the following simulation calls independently.
      The middle column counts child return sites tested in the release run.

      | Group | Comparisons | Returns | Sanitized comparisons |
      | --- | ---: | ---: | ---: |
      | Construction | [13,643](../build/test-results/native-frame-20261216/update-construction-service/direct.json) | 6 | [12,107](../build/test-results/native-frame-20261216/update-construction-service/sanitized.json) |
      | Placement | [11,132](../build/test-results/native-frame-20261216/update-placement-service/direct.json) | 8 | [7,292](../build/test-results/native-frame-20261216/update-placement-service/sanitized.json) |
      | Occupant | [8,683](../build/test-results/native-frame-20261216/update-occupant-service/direct.json) | 2 | [7,915](../build/test-results/native-frame-20261216/update-occupant-service/sanitized.json) |
      | Offer | [11,586](../build/test-results/native-frame-20261216/update-offer-service/direct.json) | 6 | [10,818](../build/test-results/native-frame-20261216/update-offer-service/sanitized.json) |
      | Inventory | [4,311](../build/test-results/native-frame-20261216/update-inventory-service/direct.json) | 1 | [3,543](../build/test-results/native-frame-20261216/update-inventory-service/sanitized.json) |
      | Scale | [5,918](../build/test-results/native-frame-20261216/update-scale-service/direct.json) | 4 | [3,614](../build/test-results/native-frame-20261216/update-scale-service/sanitized.json) |
      | Widget | [4,291](../build/test-results/native-frame-20261216/update-widget-service/direct.json) | 3 | [3,523](../build/test-results/native-frame-20261216/update-widget-service/sanitized.json) |
      | Impact event | [13,839](../build/test-results/native-frame-20261216/update-impact-event-service/direct.json) | 26 | [13,070](../build/test-results/native-frame-20261216/update-impact-event-service/sanitized.json) |
      | Impact response | [32,907](../build/test-results/native-frame-20261216/update-impact-response-service/direct.json) | 11 | [29,835](../build/test-results/native-frame-20261216/update-impact-response-service/sanitized.json) |
      | Lookup | [7,827](../build/test-results/native-frame-20261216/update-lookup-service-v2/direct.json) | 7 | [3,987](../build/test-results/native-frame-20261216/update-lookup-service-v2/sanitized.json) |
      | Model | [8,504](../build/test-results/native-frame-20261216/update-model-service/direct.json) | 2 | [6,200](../build/test-results/native-frame-20261216/update-model-service/sanitized.json) |
      | Bitmap | [7,215](../build/test-results/native-frame-20261216/update-bitmap-service/direct.json) | 6 | [5,679](../build/test-results/native-frame-20261216/update-bitmap-service/sanitized.json) |
      | Shape list | [11,221](../build/test-results/native-frame-20261216/update-shape-list-service/direct.json) | 3 | [7,381](../build/test-results/native-frame-20261216/update-shape-list-service/sanitized.json) |
      | Point query | [8,266](../build/test-results/native-frame-20261216/update-point-query-service/direct.json) | 9 | [6,730](../build/test-results/native-frame-20261216/update-point-query-service/sanitized.json) |
      | Radial input | [7,983](../build/test-results/native-frame-20261216/update-radial-input-service/direct.json) | 5 | [6,447](../build/test-results/native-frame-20261216/update-radial-input-service/sanitized.json) |
      | Item binding | [20,845](../build/test-results/native-frame-20261216/update-item-binding-service/direct.json) | 44 | [15,469](../build/test-results/native-frame-20261216/update-item-binding-service/sanitized.json) |
      | Marker link | [5,423](../build/test-results/native-frame-20261216/update-marker-link-service/direct.json) | 9 | [4,655](../build/test-results/native-frame-20261216/update-marker-link-service/sanitized.json) |
      | Light curve | [6,966](../build/test-results/native-frame-20261216/update-light-curve-service/direct.json) | 6 | [4,662](../build/test-results/native-frame-20261216/update-light-curve-service/sanitized.json) |
      | Light state | [6,303](../build/test-results/native-frame-20261216/update-light-state-service/direct.json) | 13 | [5,535](../build/test-results/native-frame-20261216/update-light-state-service/sanitized.json) |
      | Light bounds | [4,742](../build/test-results/native-frame-20261216/update-light-bounds-service/direct.json) | 5 | [3,974](../build/test-results/native-frame-20261216/update-light-bounds-service/sanitized.json) |
      | Runtime control | [10,285](../build/test-results/native-frame-20261216/update-runtime-control-service/direct.json) | 7 | [5,677](../build/test-results/native-frame-20261216/update-runtime-control-service/sanitized.json) |
      | Player event | [5,947](../build/test-results/native-frame-20261216/update-player-event-service/direct.json) | 9 | [4,411](../build/test-results/native-frame-20261216/update-player-event-service/sanitized.json) |
      | Feedback ring | [5,650](../build/test-results/native-frame-20261216/update-feedback-ring-service/direct.json) | 6 | [4,882](../build/test-results/native-frame-20261216/update-feedback-ring-service/sanitized.json) |
      | Attribution | [13,906](../build/test-results/native-frame-20261216/update-attribution-service/direct.json) | 17 | [13,138](../build/test-results/native-frame-20261216/update-attribution-service/sanitized.json) |
      | Cinematic channels | [16,432](../build/test-results/native-frame-20261216/update-cinematic-channels-service/direct.json) | 3 | [11,824](../build/test-results/native-frame-20261216/update-cinematic-channels-service/sanitized.json) |
      | Active query | [7,395](../build/test-results/native-frame-20261216/update-active-query-service/direct.json) | 3 | [4,323](../build/test-results/native-frame-20261216/update-active-query-service/sanitized.json) |
      | Equip pose | [10,010](../build/test-results/native-frame-20261216/update-equip-pose-service/direct.json) | 12 | [7,706](../build/test-results/native-frame-20261216/update-equip-pose-service/sanitized.json) |
      | Equip action | [12,234](../build/test-results/native-frame-20261216/update-equip-action-service/direct.json) | 26 | [9,930](../build/test-results/native-frame-20261216/update-equip-action-service/sanitized.json) |
      | Equip event | [7,565](../build/test-results/native-frame-20261216/update-equip-event-service/direct.json) | 26 | [6,029](../build/test-results/native-frame-20261216/update-equip-event-service/sanitized.json) |
      | Inventory offer | [5,275](../build/test-results/native-frame-20261216/update-inventory-offer-service/direct.json) | 26 | [4,507](../build/test-results/native-frame-20261216/update-inventory-offer-service/sanitized.json) |
      | Mass | [14,481](../build/test-results/native-frame-20261216/update-mass-service/direct.json) | 5 | [12,945](../build/test-results/native-frame-20261216/update-mass-service/sanitized.json) |
      | Component pose | [7,206](../build/test-results/native-frame-20261216/update-component-pose-service/direct.json) | 4 | [5,670](../build/test-results/native-frame-20261216/update-component-pose-service/sanitized.json) |
      | Constraint mask | [6,222](../build/test-results/native-frame-20261216/update-constraint-mask-service/direct.json) | 6 | [5,454](../build/test-results/native-frame-20261216/update-constraint-mask-service/sanitized.json) |
      | Color | [11,806](../build/test-results/native-frame-20261216/update-color-service-v2/direct.json) | 12 | [10,270](../build/test-results/native-frame-20261216/update-color-service-v2/sanitized.json) |

    - [x] Test [point response](../build/test-results/native-frame-20261216/point-response-release.json)
      in 5,811 cases, 1,713 interruptions and two child returns.
      [Repeat 2,739 under sanitizers](../build/test-results/native-frame-20261216/point-response-sanitized.json).
      Include an actual isotropic body and a method using the required
      owner, even when the method address equals the other direct call.
      The [specialized unit](../build/test-results/native-frame-20261216/death22-verified.json)
      compiled with all 13 new bodies.
    - [x] Compare the [receiver and component updates](../build/test-results/native-frame-20261216/effect-impulse-release.json)
      with the previous partially native implementation. Cover 14,834
      cases, 6,631 interruptions and all eleven child continuations.
      [Repeat 8,690 with sanitizers](../build/test-results/native-frame-20261216/effect-impulse-sanitized.json).
      Verify the [specialized death-cycle unit](../build/test-results/native-frame-20261216/death23.json)
      with all 15 entries. Its fallback still enters the installed helpers.
    - [x] Check [direct animation descriptors](../build/test-results/native-frame-20261216/descriptor-nodes/tests.log)
      and the parent node lookups against the translated bodies. Keep
      linked records and the surviving caller stack words identical.
    - [x] Compare [BSP point lookup](../build/test-results/native-frame-20261216/frame-placement-point-leaf.json)
      across 196,608 point and arithmetic state checks on Lockout,
      Coagulation and Zanzibar under GCC and Clang. Median time per
      lookup fell from 0.50–0.59 µs to 0.16–0.23 µs in isolation.
    - [x] Check [direct iterator arguments and row fields](../build/test-results/native-frame-20261216/iterator23/tests.log)
      for multiplayer cleanup, object flags and type broadcasts. All
      16,384 comparisons include registers, flags, storage, instruction
      position and logical write counts. The [original scan](../build/test-results/native-frame-20261216/iterator-binding-23.json)
      matched 224 Xbox cases across three bindings. Verify all 500
      refusals, including altered arguments, in the
      [combined retest](../build/test-results/native-frame-20261216/definition23b/tests.log).
      The initial sanitizer configuration omitted instrumentation for
      the iterator and BSP tests. The corrected configuration supplies
      [both compiler flags](../build/test-results/native-frame-20261216/native23c-san/instrumentation.json).
    - [x] Check [16,384 effect reference lookups and 672 refusals](../build/test-results/native-frame-20261216/definition23b/tests.log).
      The [first comparison](../build/test-results/native-frame-20261216/definition23/tests.log)
      failed because a generic logical operation cleared the auxiliary
      carry flag after 22B790. Reusing the original shift instruction
      preserves its observed value. The underlying routines matched
      [575 checks on the TU1.5 image](../build/test-results/native-frame-20261216/definition23-xbe/report.json)
      across all 95 sites, including 323 interrupted paths.
    - [x] Measure direct iteration and descriptor use on
      [build 23b](../build/test-results/native-frame-20261216/demand23b.json).
      All seven paired cases matched 818 gameplay digests, command
      order, pixels and audio. Moving Zanzibar took 62,528 direct
      iterator calls over 238,480 rows, 45,006 definition lookups,
      9,487 resource queries and 19,170 direct slot selections.
      All four reported zero declines. The two restored animation
      callers raised typed descriptor calls from 4,515 to 11,494 and
      lowered stack entries from 13,107 to 6,128. All 17,622 batches
      used direct storage. The earlier
      [integrated test](../build/test-results/native-frame-20261216/frame23/tests.log)
      caught both missing callers.
    - [x] Identify the remaining callers in the [eight paired replays](../build/test-results/native-frame-20261216/demand24.json).
      Moving Zanzibar accounted for 6,128 stack entries across 12
      return addresses. Three other addresses appeared during the
      wider checks. There were 19,206 stack entries and 28,842 typed
      calls across all eight cases. Every batch used direct storage.
    - [x] Verify all [48,048 typed descriptor calls](../build/test-results/native-frame-20261216/demand25.json)
      across the same eight cases. Stack entries, linked returns and
      declines were all zero, including 17,622 calls on moving Zanzibar.
    - [x] Verify the [individual caller counts](../build/test-results/native-frame-20261216/late27.json)
      against all 15 old stack return sites in the
      [previous trace](../build/test-results/native-frame-20261216/demand24.json). All 48,048 calls now use
      typed entry across 18 sites, without a stack entry, linked return
      or refusal. The same eight cases exercised 12,005 single and
      2,997 multiple presented transforms without a refusal.
    - [x] Compare typed entry, complete callers and the individual
      seek, fraction, record, mask, selection, delivery, step and weapon
      adapters in [Release](../build/test-results/native-frame-20261216/descriptor25b/tests.log)
      and [with sanitizers](../build/test-results/native-frame-20261216/descriptor25bsan/tests.log).
    - [x] Verify the direct replacements at all 15 addresses in gameplay
      and preserve the callback path when observation is required.
      [Build 27b](../build/test-results/native-frame-20261216/demand27.json) matched the counts at all
      15 previously observed sites in every case. It recorded 118,112
      typed calls at 18 sites overall with no callback, link or refusal.
      The same runs used 23,897 single and 7,959 grouped transform
      operations without a refusal.
    - [x] Validate the new pickup, marker projection and aim ordering
      routines through 43 continuations and 1,349 instruction sites
      across the combat harness. The [GCC comparison](../build/test-results/native-frame-20261216/combat24i.json)
      passed 47,650 cases per mode, including 19,549 interruptions
      and faults. [Clang with ASan and UBSan](../build/test-results/native-frame-20261216/combat24isan.json)
      passed 28,450 per mode after explicitly preserving scalar SSE
      destination order for distinct NaN payloads.
    - [x] Compare [slot selection](../build/test-results/native-frame-20261216/direct-slots/tests.log)
      and [repeat under sanitizers](../build/test-results/native-frame-20261216/direct-slots-san/tests.log).
      On 3,072 scans and 3,904 calls, 8,982 bitmap loads covered
      233,854 candidates. Check 13,050 avoided stack reads and 184
      guard or fault refusals.
    - [x] Compare the [prepared particle definitions](../build/test-results/native-frame-20261216/definition23-source/report.json)
      with fresh source. Check 6,324 transfers and 4,554 child entries
      across 12 routes. Reject 48 mutations and [compare all ten owners](../build/test-results/native-frame-20261216/definition23-audit.json).
    - [x] Replace the virtual argument transfers to the record search
      at 1E5810. [Build 14](../build/test-results/native-frame-20261216/account14-85x2-execution.json)
      entered it 12,628 times in the measured phases. The native body
      continued to read and write the argument area during the search.
      Build 16 made 30,778 direct calls with 112,214 field reads and
      no rejected attempts. A further 1,321 calls went through the
      indirect path. The [85-tick run at two samples](../build/test-results/native-frame-20261216/diag16.json)
      made 13,414 direct and 823 indirect calls.
      Build 17 movement made 31,343 direct calls, 113,413 field reads
      and 756 indirect overlay calls, with no declined direct calls.
      [Build 18](../build/test-results/native-frame-20261216/pre18.json) made
      32,099 direct calls and read 116,297 fields in movement. No calls
      went through the indirect path and no direct calls were declined.
      - [x] Identify [all 1,321 indirect calls](../build/test-results/native-frame-20261216/indirect16.json).
        The three nested returns accounted for 469, graph fallback for 96
        and overlay selection for 756. Verify [28,088 overlay cases](../build/test-results/native-frame-20261216/overlay17.json)
        and [15,800 under sanitizers](../build/test-results/native-frame-20261216/overlay17san.json).
      - [x] Compare the [nested lookup and channel refresh](../build/test-results/native-frame-20261216/record-choices-release.json)
        including the callback path when a direct lookup cannot run.
        12,037 cases covered all seven return points, including 3,838
        interrupted accesses. [Repeat 5,893 with sanitizers](../build/test-results/native-frame-20261216/record-choices-sanitized.json).
      - [x] Verify [two graph selection routines](../build/test-results/native-frame-20261216/graph-fallback-release.json)
        in LiveSupport, combat and the death cycle. All 18 child returns
        and 26,184 interruptions passed in 50,778 cases.
        [Repeat 32,346 with sanitizers](../build/test-results/native-frame-20261216/graph-fallback-sanitized.json).
    - [x] Keep the execution report under 1 MiB without dropping routines.
      [The first accounting build](../build/test-results/native-frame-20261216/account16/build.log)
      outgrew compact JSON. [All 20 regression checks](../build/test-results/native-frame-20261216/manifest16.json)
      passed with a shared field list, including complete hash and callback
      recovery and rejection of truncated or ambiguous rows.
    - [x] Check [the first five world contact routines](../build/test-results/native-frame-20261216/frame-world-contacts/contacts.json)
      on 70,498 cases per mode with 4,346 faults, independently sorted
      pairs and both address modes. [Repeat 13,154 under sanitizers](../build/test-results/native-frame-20261216/frame-world-contacts/contacts-san.json).
    - [x] Check [map support](../build/test-results/native-frame-20261216/frame-map-support/release.json)
      on 82,613 cases including 236 Zanzibar BSP queries at 59 spawn
      locations. [Repeat 25,269 under sanitizers](../build/test-results/native-frame-20261216/frame-map-support/sanitize.json).
    - [x] Extend [world contact coverage to 13 owners](../build/test-results/native-frame-20261216/frame-world-contacts/bindings.json)
      with 75,767 comparisons per mode and [18,423 sanitizer cases](../build/test-results/native-frame-20261216/frame-world-contacts/bindings-san.json).
    - [x] Compare [all 19 world contact routines](../build/test-results/native-frame-20261216/frame-world-contacts/release.json)
      on 85,409 cases per mode. This includes 18,267 faults, 4,213
      observer rejections and 196 activations. [Repeat 28,065 with sanitizers](../build/test-results/native-frame-20261216/frame-world-contacts/sanitize.json).
  - [x] Cover 17 more child continuations in the [attachment checks](../build/test-results/native-frame-20261216/update-attachment-service/direct.json).
    Compare 19,398 cases per mode and [repeat 15,559 with sanitizers](../build/test-results/native-frame-20261216/update-attachment-service/sanitized.json).
  - [x] Exercise the [signed node index and camouflage fields](../build/test-results/native-frame-20261216/frame-object-fields/release.json)
    on 68,674 inputs, including 1,938 interrupted accesses, 384 rejected
    stores, 23,674 attachment tails and 5,800 timer transitions.
    [Repeat 11,330 with sanitizers](../build/test-results/native-frame-20261216/frame-object-fields/sanitize.json).
  - [x] Compare the five direct 108040 call sites against the original
    callee using [8,192 inputs and 300 refusals](../build/test-results/native-frame-20261216/trigger2/report.json).
    The initial observer fixture reused the receipt identity. Correct
    the fixture and [repeat under sanitizers](../build/test-results/native-frame-20261216/trigger2san/report.json).
    [Build 14 movement](../build/test-results/native-frame-20261216/demand14.json)
    took all 217 calls directly, with no refusals.
  - [x] Check the [40 motion sites](../build/test-results/native-frame-20261216/trigger-parent1b.json)
    and [130 record sites](../build/test-results/native-frame-20261216/trigger-parent2.json)
    in their parent functions. Both release and sanitizer runs covered
    2,350 comparisons and 1,124 original child calls. Correct the test
    extractor to recognize L10387C at the next line break.
  - [x] Compare the [37 event, location and attachment routines](../build/test-results/native-frame-20261216/tu15-effect-runtime.json)
    against the prepared TU1.5 source. The ordinary route passed 71,960
    comparisons. [Repeat with sanitizers](../build/test-results/native-frame-20261216/tu15-effect-runtime-sanitizers.json).
  - [x] Reuse the native light sampling chain in the [gameplay caller](../build/test-results/native-frame-20261216/sampling-unit.json).
    Preserve its bitmap projection, dispatch sites and x87 condition bit.
    [Bitmap](../build/test-results/native-frame-20261216/sampling3-bitmap.json),
    [surface](../build/test-results/native-frame-20261216/sampling3-lightmap_hit.json)
    and [probe](../build/test-results/native-frame-20261216/sampling3g-lightmap.json)
    suites passed 315,428 comparisons and rejected three altered stores.
    The [three](../build/test-results/native-frame-20261216/sampling3san-bitmap.json)
    [sanitizer](../build/test-results/native-frame-20261216/sampling3san-lightmap_hit.json)
    [reruns](../build/test-results/native-frame-20261216/sampling3san-lightmap.json)
    passed 109,592 comparisons.
    The actual inputs compiled in build 14 passed the same 315,428
    checks and rejected all three changed stores across [bitmaps](../build/test-results/native-frame-20261216/sampling4-bitmap.json),
    [surface hits](../build/test-results/native-frame-20261216/sampling4-lightmap_hit.json)
    and [light probes](../build/test-results/native-frame-20261216/sampling4-lightmap.json).
  - [x] Verify [vehicle function values](../build/test-results/native-frame-20261216/tu15-vehicle-function-values.json)
    in both name tables, including 18,787 interrupted calls and all 34
    continuation sites per table. [Repeat with sanitizers](../build/test-results/native-frame-20261216/tu15-vehicle-function-values-sanitizers.json).
  - [x] Check selection at 1FA1A0 against the original. Run 4,268
    comparisons with [GCC](../build/test-results/native-frame-20261216/support3/report.json)
    and [Clang with sanitizers](../build/test-results/native-frame-20261216/support3san/report.json).
    Correct the equal-scale branch in F8360. The
    [380-tick trace](../build/test-results/native-frame-20261216/motionPC.json)
    includes 264 empty lists, 116 nonempty lists, four selected supports
    and three cases that applied the relative transform.
  - [x] Confirm [380 live outcomes](../build/test-results/native-frame-20261216/demand12.json).
    There were 264 empty lists and 116 scans with 152 contacts. Four
    selected a support and three applied its transform. All completed
    with zero refusals.
  - [x] Trace the remaining [vehicle parent lookup](../build/test-results/native-frame-20261216/ownerProbe11.json).
    Compare the typed lookup to B9B90 mapped to TU1.5 BACD0 on
    [8,192 paths](../build/test-results/native-frame-20261216/marker1/report.json).
    Require no state changes on 660 refusals covering incomplete maps,
    callback replacement, cycles, memory aliases and active observers.
    [Repeat with sanitizers](../build/test-results/native-frame-20261216/marker1san/report.json).
  - [x] Verify both the remapped and direct marker caller in live play.
    [Build 15](../build/test-results/native-frame-20261216/demand15.json) completed
    3,201 world and 2,058 vehicle lookups with 21,036 stores and no
    refusals. The complete 380-tick movement case passed.
    Build 13 accepted 1,882 direct lookups and refused 3,377.
    All seven comparisons matched serial outputs across 818 gameplay
    digests, with no undo writes or later requests for rejected poses.
    The marker and cache checks failed on movement. [A separate probe](../build/test-results/native-frame-20261216/refuse13.json)
    found the deeper vehicle stack and the noncontiguous retry and bias
    fields. Recheck both after correcting their access ranges.
  - [x] Check the [live effect reset](../build/test-results/native-frame-20261216/demand13.json).
    The movement run completed 568 events and 529 components, including
    two random durations, with zero refusals.
    [Build 14](../build/test-results/native-frame-20261216/demand14.json)
    also created 38 effects, initialized 24 placements and wrote 5,114
    values. No creation call resumed translated execution or was refused.
  - [x] Identify the separate effect callers. The [measured interval](../build/test-results/native-frame-20261216/account14-change-65-85x2.json)
    still included 66 translated effect calls with 2,610 statements.
    Bind 179DF0 under the unobserved render owner. Build 15 had no
    translated effect calls in the full 85-tick measurement.
    The earlier direct-call counter covered only part of the execution.
  - [x] Test the [typed collision query handoff](../build/test-results/native-frame-20261216/ray1/report.json)
    in Release and [under sanitizers](../build/test-results/native-frame-20261216/ray1san/report.json).
    Include amended inputs, tracing, child exceptions and single consumption.
  - [x] Check recursive [object service calls](../build/test-results/native-frame-20261216/update-object-service/direct.json)
    in 16,815 comparisons and [repeat 11,439 with sanitizers](../build/test-results/native-frame-20261216/update-object-service/sanitized.json).
    Cover all 21 child continuations.
  - [x] Exercise [seven nested sound services](../build/test-results/native-frame-20261216/update-sound-service-rebind-cases/direct.json)
    including memory rebinds on a foreign stack read. Compare 16,133
    cases and [repeat 10,757 with sanitizers](../build/test-results/native-frame-20261216/update-sound-service-rebind-cases/sanitized.json).
  - [x] Compare [13 multiplayer routines](../build/test-results/native-frame-20261216/frame-multiplayer-rules/release.json)
    with their reference bodies in 69,965 cases per mode, including 37
    continuations and 7,410 nested calls. [Repeat under sanitizers](../build/test-results/native-frame-20261216/frame-multiplayer-rules/sanitize.json).
  - [x] Check the [multiplayer tick](../build/test-results/native-frame-20261216/frame-multiplayer-tick/release.json)
    against 69,998 native and 69,998 reference cases, including 3,632
    forced faults, 685 observer failures and all 18 continuations.
    [Repeat under sanitizers](../build/test-results/native-frame-20261216/frame-multiplayer-tick/sanitize.json).
  - [x] Exercise all 890 original instruction sites of [FADC0](../build/test-results/native-frame-20261216/tu15-object-contact.json)
    including 16,607 interrupted cases per mode and all 24 resumption
    sites. Repeat with [Clang sanitizers](../build/test-results/native-frame-20261216/tu15-object-contact-sanitizers.json).
  - [x] Compare [vehicle commands](../build/test-results/native-frame-20261216/tu15-vehicle-command.json)
    on 33,721 inputs per mode. Exercise 11,485 fault cases and all seven
    continuations. Compare [player commands after specialization](../build/test-results/native-frame-20261216/frame-player-commands/specialized.json)
    on 21,053 inputs per mode, including all 52 continuations.
  - [x] Attribute each outgoing call of the three object passes to
    a site, target and route. Check the [call counts](../build/test-results/native-frame-20261216/tickservice/report.json)
    against the original, including changes in the callback target.
  - [x] Exercise [animation variants](../build/test-results/native-frame-20261216/update-variants/direct.json)
    including the inherited overlay return, stack faults and seven
    continuation sites. Repeat with [Clang sanitizers](../build/test-results/native-frame-20261216/update-variants/sanitized.json).
  - [x] Compare [shadow tables and lens texture access](../build/test-results/native-frame-20261216/render-tables/release.json)
    and [repeat under sanitizers](../build/test-results/native-frame-20261216/render-tables/sanitize.json).
    The cold and warm runs sampled all 34 Zanzibar plane equations
    and prepared 344 placed parts per frame.
  - [x] Account for the [36,066 nested services](../build/test-results/native-frame-20261216/demand12.json)
    in the movement run. There were 20,786 direct calls, 9,389 type
    callbacks and 5,891 routed calls across 21 site and target pairs,
    with zero omitted. These routes describe the immediate child only.
  - [x] Verify the callees and close the remaining display work. The
    [one-sample](../build/test-results/native-frame-20261216/account5-85x1-execution.json)
    and [two-sample](../build/test-results/native-frame-20261216/account5-85x2-execution.json)
    measurements isolated 24 lens routines at constant gameplay duration.
    [The combined run](../build/test-results/native-frame-20261216/reach27.json) recorded zero translated
    statements in every display phase including the split views.

- [ ] **Memory access.** Resolve object handles and original addresses to
  typed native views once per valid lifetime. Read fields directly inside
  those views. Verify that repeated field access avoids per-field address
  translation. Test stale handles, rebound memory, protected writes and
  active observers against the [memory implementation](../src/runtime/source_runtime_memory.cpp).
  Keep required checks and observations intact.
  - [x] Trace partial-page traffic to tick 380 in a [build 53 diagnostic](../build/test-results/native-frame-20261216/memoryProbe53.json).
    The final image matched. Of 21,447,365 partial read attempts, 19,218,746
    resolved through dense page tables and 3,954,232 repeated the last
    resolved address on that thread and bank. These whole-process counts
    include startup. An address match alone cannot authorize reuse of a
    value after a write, callback or remap.
  - [x] Read 2,237,826 object fields from 91,207 native views in the
    movement run. Check row reuse, bitmap replacement, invalidation and
    [temporary output isolation](../build/test-results/native-frame-20261216/fields7/report.json).
  - [x] Exercise render fields, tick, slide, lens draw, placement and
    both collection modes under Clang address and undefined-behavior
    sanitizers. [Seven tests passed](../build/test-results/native-frame-20261216/native-memory-sanitized/report.json).
  - [x] Run [155 ticks and 307 displays](../build/test-results/native-frame-20261216/profile8.json)
    with 200 direct contact and 141 normal calls, 5,241 writes, no refused
    calls and no new argument stack reads in the three object passes.
  - [x] Confirm [live movement on build 9](../build/test-results/native-frame-20261216/demand9.json)
    used 371 contact checks, 350 normal calculations with zero refusals,
    37 lens quads with 148 vertices, and 2,237,806 fields from 12,075
    table views. Commands, camera, game state and sampled image matched.
  - [x] Identify the 760 orientation refusals on [build 10](../build/test-results/native-frame-20261216/demand10.json).
    The gameplay, image and command comparisons passed using the
    fallback. All 273 planar and 107 ground motion updates used native
    code. A [live probe](../build/test-results/native-frame-20261216/basis-probe2.json)
    found the orientation pair in a protected physical allocation and
    the controller on the stack. [Four checks](../build/test-results/native-frame-20261216/basis-pinned/report.json)
    cover granting these ranges together, rejecting a protected page in
    either allocation and refusing an active per-store observer.
  - [x] Check all three ranges in a single write window. The
    [first combined run](../build/test-results/native-frame-20261216/frame11b/tests.log)
    still expected refusal at the old two-range limit. The new test checks
    three successful stores, an invalid third range and refusal of four.
    The [rerun](../build/test-results/native-frame-20261216/frame11c/tests.log)
    used the same engine source. [Five sanitizer checks](../build/test-results/native-frame-20261216/window3san/report.json)
    included policy publication, physical memory and all three affected users.
  - [x] Confirm [live movement on build 11](../build/test-results/native-frame-20261216/demand11c.json).
    All 760 orientations ran natively with 12,920 stores and zero
    refusals. The same run also covered 273 planar and 107 ground
    updates, 371 contacts and 350 normals with zero refusals. The
    sampled image, commands, camera and gameplay digests matched.
  - [x] Reproduce a stale unit view in 106510 when reading the global
    tag table replaces the unit page. Read the active mode from the
    current page after that lookup. The [new comparison](../tests/native_tu15_update_command_slot_tests.cpp)
    failed before this fix and passed in the release and sanitizer runs above.
    Build 15 was frozen before the fix.
  - [x] Compare the [native record search](../build/test-results/native-frame-20261216/search2/report.json)
    on 16,384 inputs with the TU1.5 body, including duplicate keys,
    empty results, definition pointers, 16-bit output and invalid ranges.
    All 440 refused calls left the state unchanged.
    [Repeat with sanitizers](../build/test-results/native-frame-20261216/search2san/report.json).
  - [x] Poison detached pages and replace each outstanding view on a
    foreign read or store. All 15 groups passed 170,643 ordinary comparisons
    with 11,968 page replacements. The three command suites included
    [700](../build/test-results/native-frame-20261216/rebind-command-slot/direct.json),
    [252](../build/test-results/native-frame-20261216/rebind-command-item/direct.json) and
    [312](../build/test-results/native-frame-20261216/rebind-command-state/direct.json)
    replacements.
  - [x] Verify [4,096 groups of adjacent and overlapping fields](../build/test-results/native-frame-20261216/stores2/report.json)
    in both direct and recorded modes. 960 refusals left storage, write
    counts and cursor untouched. [Repeat with sanitizers](../build/test-results/native-frame-20261216/stores2san/report.json).
    Compare [two channel setup routines](../build/test-results/native-frame-20261216/channel-setup-release.json)
    on 16,151 cases including 7,958 interrupted accesses, and
    [10,007 cases under sanitizers](../build/test-results/native-frame-20261216/channel-setup-sanitized.json).
  - [x] Locate [384 refusals on physical pages](../build/test-results/native-frame-20261216/groups17.json)
    in the 85-tick run. Hold page permissions through the last adjacent
    store and reject the entire batch if any page is protected.
    [Both protection tests](../build/test-results/native-frame-20261216/physical18/report.json)
    and the [sanitized field test](../build/test-results/native-frame-20261216/physical18san/report.json)
    passed. The [repeat probe](../build/test-results/native-frame-20261216/groups18.json)
    matched the sampled image with 1,088 groups, 5,376 fields and zero
    refusals. Build 18 was already compiling when this fix landed.
  - [x] Initialize matrix and bounds scratch storage on first access.
    The [release](../build/test-results/native-frame-20261216/backwash-live/node-storage-43-release.json) and
    [sanitizer runs](../build/test-results/native-frame-20261216/backwash-live/node-storage-43-sanitizers.json)
    matched 36,888 row comparisons and 1,359 owner cases. This
    synthetic workload initialized 49,152 of 8,388,608 bytes.
  - [x] Use the same first-access storage in BF050. The
    [GCC release](../build/test-results/native-frame-20261216/backwash-live/node-storage-43-rebuild-release.json),
    [sanitized](../build/test-results/native-frame-20261216/backwash-live/node-storage-43-rebuild-sanitizers.json) and
    [Clang release](../build/test-results/native-frame-20261216/backwash-live/node-storage-43-rebuild-clang.json)
    comparisons matched each compiler's prior owner in 2,222 cases
    including 1,734 faults. The 32 BF050 calls initialized 8,192 of
    524,288 bytes. [Comparing compilers](../build/test-results/native-frame-20261216/backwash-live/node-storage-43-rebuild-compilers.json)
    found different read order in 1,331 cases before and after this
    change. Result state, FP and ordered stores agreed.
  - [x] Count [initialized storage in build 45](../build/test-results/native-frame-20261216/transfer-report45.json).
    Node construction initialized 23,929,856 of 1,852,456,960 bytes
    and rebuilds initialized 61,863,936 of 1,919,893,504 bytes.
    The full sizes are capacities of repeated workspaces.
  - [x] Count 16 KiB initializations at entry, including calls that
    later stop. The [two storage modes](../build/test-results/native-frame-20261216/sphere-check47/eager49-release.json)
    retained the same 2,237 unchanged callers. Forcing initialization
    added 749 matrix, 610 bounds and 863 rebuild entries.
    [Sanitizers](../build/test-results/native-frame-20261216/sphere-check47/eager49-sanitize.json) passed.
    In [20 alternating component pairs](../build/test-results/native-frame-20261216/sphere-check47/eager49-paired.json)
    with counters off, the early biped-height exit cost 1.23 ns more
    at the median. The three other changes ranged from −0.74 to
    +0.40 ns per call.
  - [x] Share floating-point controls inside a validated BF050 chain.
    [Release](../build/test-results/native-frame-20261216/backwash-effect/chain-math46rel.json) and
    [sanitizers](../build/test-results/native-frame-20261216/backwash-effect/chain-math46san.json) passed 3,840
    comparisons and 185 interrupted writes. The [TU1.5 check](../build/test-results/native-frame-20261216/backwash-effect/chain-math46original.json)
    matched 9,312 stores across 960 calls. In [64 fresh process pairs](../build/test-results/native-frame-20261216/backwash-effect/chain-math46cpu-restarts.json)
    a normal 11-child chain took 292 ns versus 486 ns before.
    A [first-child signaling NaN](../build/test-results/native-frame-20261216/backwash-effect/chain-math46cpu-edges.json)
    cost 762 ns versus 490 ns, or 761 ns with the fast path disabled
    in the new executable. Keep the full fallback. This is an isolated
    component measurement. Verify live usage and frame time separately.
  - [x] Reuse both validated placement ranges for a warm 2835B0
    setup. Keep all 42 writes in order, including the last byte.
    [Release](../build/test-results/native-frame-20261216/codec-placement-rel/tests.log) and [sanitizers](../build/test-results/native-frame-20261216/codec-placement-san/tests.log)
    passed all four tests each. [32 alternating pairs](../build/test-results/native-frame-20261216/codec-placement-rel/setup-cost.json)
    reduced median setup time from 289 to 219 ns, preserving the
    serial count of 55,440,000. The timing covers this initializer
    alone with both ranges already owned.
  - [x] Use section indices for scenery and the selected material slot
    for precomputed lighting. The [21-map comparison](../build/test-results/native-frame-20261216/view-section-bindings-retail.json)
    and [sanitizer rerun](../build/test-results/native-frame-20261216/view-section-bindings-retail-san.json) matched
    the earlier lookup. The [component timings](../build/test-results/native-frame-20261216/view-section-bindings-cost.json)
    saved about 0.5 microseconds over 23 scenery owners on Zanzibar.
    This has no measured whole-frame attribution.
  - [x] Limit material writes to changed fields on a validated reusable
    allocation. [Focused tests](../build/test-results/native-frame-20261216/geometry-material-updates50-tests.json) and
    [two-view comparisons](../build/test-results/native-frame-20261216/geometry-material-updates50-differential.json)
    checked destination bytes, eviction and owner changes. A
    [Vulkan host-write replay](../build/test-results/native-frame-20261216/geometry-material-updates50-cost.json)
    based on [600 timed displays](../build/test-results/native-frame-20261216/phase48c.json) reduced the moving
    case from 615,680 to 245,040 view bytes and 162,576 to 69,424 owner
    bytes. Median CPU time fell from 47.95 to 39.00 microseconds in that
    case. Static and camera-only work cost more. Check the net effect
    with the same executable and whole-bank control during gameplay.
  - [x] Check the D5610 bitmap stamp and the drawing and lighting
    inputs on freshly validated pages. [The bitmap comparison](../build/test-results/native-frame-20261216/inline-bitmap-stamps51/summary.json)
    covers both unchanged and advanced clocks. [The field comparison](../build/test-results/native-frame-20261216/draw-field-reads51/summary.json)
    avoided 13,706 provider reads across seven entries while preserving
    the remaining read sequence, full outputs, stores and FP state.
    These are component comparisons.
  - [x] Repeat the [sphere and hull tests](../build/test-results/native-frame-20261216/sphere-check47/bound51-validation.txt)
    on the new bound callers. The [stage comparison](../build/test-results/native-frame-20261216/sphere-check47/hull-stages51-frozen-release.json)
    and [sanitizers](../build/test-results/native-frame-20261216/sphere-check47/hull-stages51-frozen-san.json)
    used all 193 frozen inputs. The [separate sphere comparison](../build/test-results/native-frame-20261216/sphere-check47/sphere51-frozen-san.json)
    covered 632 cases including 186 faults.
  - [x] Count initialized bytes on all routes and check the unchanged
    callers for additional cost.
    The [44-route control](../build/test-results/native-frame-20261216/controlCoverage51b.json) matched all
    original caller counts. Movement and rebuilds initialized the
    same 23,929,856 and 61,863,936 bytes. The remaining five callers
    initialized 16,781,312 of 919,977,984 bytes across 56,151 calls.
    There were no other eager buffers. Total initialization fell
    from 4,692,328,448 to 102,575,104 bytes. These are process totals
    with identical inputs, including startup.
    [Build 50](../build/test-results/native-frame-20261216/transfer-report50.json) matched the materialized
    movement and rebuild counts below. The 56,151 remaining eager
    calls initialized 919,977,984 bytes. [Five more callers](../build/test-results/native-frame-20261216/nodes51d.json)
    matched 185 comparisons, including 145 interruptions. Their
    on-demand frames initialized 4,608 of 3,031,040 bytes in this
    component test. [ASan and UBSan](../build/test-results/native-frame-20261216/nodes51san.json) matched.
    [Build 43](../build/test-results/native-frame-20261216/transfer-report43.json) initialized 23,929,856 of
    1,852,456,960 bytes for 113,065 movement calls and 61,863,936
    of 1,919,893,504 bytes for 117,181 rebuilds. This measures bytes
    initialized by those owners. It does not measure saved CPU time.
  - [x] Reuse the render owner's preclaimed node matrices in BF0C0.
    One range check covers a chain of parent products. The caller retains
    its policy lease while the child checks the output and pins physical
    pages. The [85-tick probe](../build/test-results/native-frame-20261216/chain21run.json)
    used 1,660 chains, 17,673 nodes and 353,460 logical writes with zero
    refusals. The sampled image matched. The [focused tests](../build/test-results/native-frame-20261216/nest21/report.json)
    and [sanitizer run](../build/test-results/native-frame-20261216/nest21san/report.json)
    compared 1,024 chains and 352 refusals, rejected a foreign thread and
    bank, and tested both pages of a protected cross-page output.
  - [x] Use the BF640 child selection mask for [deferred matrices](../src/gameplay/objects/native_tu15_deferred_nodes.hpp).
    The [release](../build/test-results/native-frame-20261216/shadowChainTests53.json) and
    [sanitizer](../build/test-results/native-frame-20261216/shadowChainTests53-san.json) fixtures included 120
    attempts. The 24 admitted chains computed 264 nodes with 5,280
    stores. The others kept the scalar path for range, arithmetic
    or policy checks. Verify the count again on the active views.
  - [x] Check the [287 deferred node refusals](../build/test-results/native-frame-20261216/modelRows57.json)
    with the active presentation journal. Accept up to two disjoint
    groups of rows only when all rows already have private backing
    and the current journal owns every affected page. Keep the gap
    untouched. The [release controls](../build/test-results/native-frame-20261216/nodes58release/tests.log)
    and [sanitizer test](../build/test-results/native-frame-20261216/nodes58sanB/tests.log) covered disabled,
    stale and wrapped observers. In the [paired replay](../build/test-results/native-frame-20261216/nodeCost58B.json)
    the two-group call took 1.06 µs versus 8.75 µs at the median.
    Verify the number of eligible calls again in live movement.
  - [x] Read contiguous portal vertices and planes directly during
    [placement](../src/gameplay/objects/native_object_factory_placement_tu15.cpp).
    The [original instruction comparison](../build/test-results/native-frame-20261216/sphere-check47/placement53-index.json)
    reached all 535 sites across 1,960 cases including repeated
    controls, 2,812,253 instructions and 64,121 ordered non-stack
    stores per mode. It covered mark-page transitions, timestamp
    wrap, distinct collision and structure data, aliased vertices
    and the 257-cluster clamp. Across 13 paired replays of 13,125
    reconnects each, median thread time fell from 37.590 to 24.751 ms
    on the private fields and 29.983 to 19.353 ms on ordinary memory.
    These timings cover just the reconnect workload.
  - [x] Verify the retained bitmap, movement, lens and placement paths
    together with protected and observed memory. The
    [17 checks](../build/test-results/native-frame-20261216/native23c-san/tests.log)
    used address and undefined-behavior sanitizers on all
    [28 compiled inputs for 15 targets](../build/test-results/native-frame-20261216/native23c-san/instrumentation.json).
    The [ten memory checks](../build/test-results/native-frame-20261216/frame-node-retained-ctest/tests.log)
    include physical guards, shared backing and recursive write refusal.
  - [x] Validate the typed [resource query](../build/test-results/native-frame-20261216/direct-query-san/tests.log)
    on 4,096 whole scans with 5,850 calls and 184 rejection and fault
    cases. Keep the resource parent and unsigned wrap checks.
  - [x] Compare [220 transform batches and 220 marker calls](../build/test-results/native-frame-20261216/frame-gather/release-final/tests.log)
    including 3,087 products, 625 quaternion conversions and 58 fallback
    scenarios. The first combined test build caught an intermediate
    reference extractor missing the scalar add helper. Repeat with the
    [matching extractor and sanitizers](../build/test-results/native-frame-20261216/frame-gather/sanitizer-final/tests.log).
  - [x] Check [direct default orientations](../build/test-results/native-frame-20261216/nodeframe23.json)
    on 85 ticks and 167 displays. The controlled relink admitted 1,570
    palettes with 18,981 rows and 151,848 stores. The
    [prior measurement](../build/test-results/native-frame-20261216/nodeframe22.json)
    had no eligible preclaimed outputs. The sampled images matched.
  - [x] Validate forward and backward 20-word stores in preflighted
    windows. [Release](../build/test-results/native-frame-20261216/clear25a/tests.log)
    and [sanitizers](../build/test-results/native-frame-20261216/clear25san/tests.log)
    cover 4,096 direct cases and 960 refusals. The
    [map owner comparison](../build/test-results/native-frame-20261216/map25a.json)
    matched 23,771 cases and rejected wrong store values and access order.
    [ASan and UBSan](../build/test-results/native-frame-20261216/map25asan.json)
    covered 22,961 cases, including 18,266 faults.
  - [x] Compare [collision segments and MOPP traversal](../build/test-results/native-frame-20261216/collection-math/direct-image-v3.json)
    with the TU1.5 image and [repeat with sanitizers](../build/test-results/native-frame-20261216/collection-math/direct-image-v3-san.json).
    In the [short integration run](../build/test-results/native-frame-20261216/profile23-collection-diagnose3b85.json)
    all 18,368 scale operations used direct access after handling a
    three-byte operand spanning two pages in one backing range.
  - [x] Publish the impact request and the presentation callee's saved
    fields in a single 11-word group on unobserved, contiguous memory.
    [Release](../build/test-results/native-frame-20261216/impact25c.json)
    covered 27,161 cases and 19,612 faults per mode. [ASan and UBSan](../build/test-results/native-frame-20261216/impact25csan.json)
    covered 21,209 and 18,070. Verify the handoff and interrupted emit
    against the two separate calls in [Release](../build/test-results/native-frame-20261216/impact25-release/tests.log)
    and [sanitizer tests](../build/test-results/native-frame-20261216/impact25-sanitized/tests.log).
  - [x] Verify all [8,604 pair-cache seeds](../build/test-results/native-frame-20261216/profile24b-collectionsweep2380.json)
    after resolving the independently mapped virtual table slots and the
    swept shapes in both orders. The private 380-tick run matched 379
    gameplay digests and the image. Integrate these changes and repeat.
  - [x] Test [shared particle material ownership](../build/test-results/native-frame-20261216/frame-particle-owner-28/report.json) against
    the original lookup on Zanzibar with both paths selected separately.
    Material selection and resource lifetime must match within a map.
  - [x] Check [single-track codec sampling](../build/test-results/native-frame-20261216/node-immediate/codec-qualified.json)
    at BF050 in a private build. The run grouped 232,611 logical
    writes. The existing ordered code handled 758 first accesses
    because the placement journal did not yet own all 16 bytes at
    510F94. The control matched all 379 state hashes and the image.
    The tests include 57 three-field admission cases, stale observers,
    partial fields, aliases and physical storage.
  - [x] Confirm typed calls on [build 29](../build/test-results/native-frame-20261216/smoke29b.json) with the movement tape.
    All 33,391 particle calls, 31,654 collision returns and 32,560
    polygon evaluations used the qualified paths. The live codec grouped
    110,249 stores and the placement codec grouped 122,362. The latter
    retained 758 ordered first accesses to the cursor.
  - [x] Compare [BSP sphere material variants](../build/test-results/native-frame-20261216/frame-bsp-resident-checks29.json)
    on the two observed Zanzibar lights across four rounding modes.
    All 1,200 selected cases matched the original, including 328
    variant reuses and 472 cold or incompatible cases. The owner
    retains at most two additional colors, checks the cache generation,
    floating-point environment and errno, and preserves the ordered
    observer path.
  - [x] Run the [44 focused memory and frame tests](../build/test-results/native-frame-20261216/san32guards/report.json)
    under Clang address and undefined-behavior sanitizers. They covered
    the command and display fields, node chains, codec, slide contacts,
    lens draw, placement, transforms, undo journal and both collision
    modes. All passed.
  - [x] Read both input matrices directly in 145560 after checking
    each live bank and cursor overlap. [Release](../build/test-results/native-frame-20261216/backwash-live/matrix-physical.json)
    and [sanitizers](../build/test-results/native-frame-20261216/backwash-live/matrix-sanitizers.json) matched 192 complete i386
    executions, 13,248 instructions and 1,728 ordered stores. The
    [paired component measurement](../build/test-results/native-frame-20261216/backwash-live/matrix-before-after.json) showed a median
    of 98.9 ns per multiply, down from 108.5 ns under compiler load.
  - [x] Group the nine default writes at 1362A0 while preserving the
    logical serial, blocked stores and the original 28-byte extent.
    The [physical test](../build/test-results/native-frame-20261216/model-defaults-physical.json) covered 180 sites,
    48 complete executions and 915 interrupted prefixes. Four child
    calls were stubbed. [All 432 writes](../build/test-results/native-frame-20261216/model-defaults-physical-fields.json)
    were checked independently. [The focused comparison](../build/test-results/native-frame-20261216/model-defaults-micro.json)
    measures these stores alone and does not estimate frame savings.
  - [x] Reuse the current model selection's validated resource ranges
    for ordered age, active and cached writes. [Build 47](../build/test-results/native-frame-20261216/model-section-stores-reach47.json)
    admitted 219,866 selections on the 20 standard routes with at
    least 1,035,399 logical stores. [The original replay](../build/test-results/native-frame-20261216/model-section-stores-cost.json)
    matched 259 cases and 4,255,403 words. Two linked requests took
    113.27 ns versus 190.63 ns in the isolated comparison. The
    [sanitized callback test](../build/test-results/native-frame-20261216/model-section-stores-integration.json)
    checked 75 cases in each mode, including link aliases, withheld
    physical access, observers and partial failures. Verify the live
    counts and frame times separately.
  - [ ] Repeat the guard, lifetime and page checks with the final builds
    and measure use of the new typed fields on the active frame paths.
    - [x] The [44-route comparison for build 66](../build/test-results/native-frame-20261216/controlCoverage66.json)
      covered 1,819,199 bytes across 62,731 direct caller returns.
      [The paired caller checks](../build/test-results/native-frame-20261216/callerProof66.json) matched all
      12 counters process by process, including 176,001 attachment
      reservations, 470,313 iterator calls and 136,248 effect
      updates. Disabling these callers zeroed each counter. The
      [124 sanitizer tests](../build/test-results/native-frame-20261216/san66guards/tests.log) passed.
      The counters include startup.
    - [x] Rerun the 44 guard and lifetime tests plus host virtual memory,
      the six collision branch checks and two validation controls. All
      [53 Clang tests](../build/test-results/native-frame-20261216/san39guards/tests.log) passed with address and undefined-behavior
      sanitizers. This includes the four typed collision transfers.
      The temporary [build directory](../build/test-results/native-frame-20261216/san39guards/report.json) was removed.
    - [x] Verify the field counters from build 38. The [combined routes](../build/test-results/native-frame-20261216/transfer-report38.json)
      used 54,381 groups for 289,829 fields with zero declines. Matrix
      inputs used 175,631 grouped and 58,924 scalar reads. Recursive
      collision transfers took 642,179 of 643,657 calls directly.
      There were 1,478 ordinary calls on seven routes.
    - [x] Test both fragments when an 84-byte child frame spans a page.
      [The release tests](../build/test-results/native-frame-20261216/mopp-pages40/tests.log)
      and [sanitizer runs](../build/test-results/native-frame-20261216/mopp-pages40san/tests.log)
      exercise all 83 split positions, both caller scopes, missing and
      read-only upper pages, write guards, cursor and program aliases
      and matching final registers. No lease crosses a recursive call.
    - [x] Read the five object fields and 13 matrix words at 17DD50
      through validated views. Preserve backwards copies, faults and
      the authored player handoff. [The physical CTest](../build/test-results/native-frame-20261216/effect-location-ct/tests.log)
      covered 138 cases. [Focused checks](../build/test-results/native-frame-20261216/effect-location-fields.json)
      and [sanitizers](../build/test-results/native-frame-20261216/effect-location-fields-san.json) covered 142
      cases per mode including 83 stopped prefixes. [Both World bindings](../build/test-results/native-frame-20261216/effect-location-batches.json)
      rejected unsealed and copied service tables. Over 16 trials of
      120,000 calls median CPU time per call fell from 279 ns to 234 ns
      with direct reads and to 187 ns with grouped scratch writes.
      Frame impact remains unmeasured.
    - [x] Count remaining ordinary child entries after the split-page
      change in the same 44 cases. Before the change, [build 39](../build/test-results/native-frame-20261216/transfer-report39.json)
      admitted 642,179 of 643,657 child calls. Of 138,129 object scale
      calls, 105,632 used direct storage and 32,497 kept guarded writes.
      Effect events admitted 172,382 field groups and refused 30.
      [Build 40](../build/test-results/native-frame-20261216/transfer-report40.json) used all 643,657 direct
      child calls and all 138,129 direct object scale calls without
      refusal. The 30 effect group refusals remained in firing,
      split-screen firing and Backwash.
    - [x] When a grouped event read is unavailable, check the next
      field at its original instruction. After a virtual read, recheck
      the backing. [Release](../build/test-results/native-frame-20261216/advance42/tests.log) and
      [sanitizer](../build/test-results/native-frame-20261216/advance42san/tests.log) tests covered direct pages,
      scalar-only views, short spans, remapping, MMX and observation
      policies on 142 original cases and 845 child boundaries per mode.
      Track denied groups, separately admitted operands and ordered
      reads in the live runs.
    - [x] Reject reentrant policy changes before taking the exclusive
      registry lock. [The previous shared path](../build/test-results/native-frame-20261216/backwash-live/frame-41-recursion.json)
      timed out when an observer tried to change its own policy. The
      new path reports the existing error in both modes. [Release](../build/test-results/native-frame-20261216/backwash-live/light-41-final-release.json)
      and [sanitizer probes](../build/test-results/native-frame-20261216/backwash-live/light-41-final-sanitizers.json)
      matched 318 cases in each mode including reentrant dispatch.
    - [x] Admit guarded writable physical output pages separately
      for each effect and contrail scale transfer. [Release tests](../build/test-results/native-frame-20261216/object-scalar-pages.json)
      and [sanitizer tests](../build/test-results/native-frame-20261216/object-scalar-pages-san.json)
      covered 674 page cases per mode. [Both fresh and restored pages](../build/test-results/native-frame-20261216/object-scalar-pages-host.json)
      matched 663 comparisons each, including dirty-page notifications,
      observer and guard events and fault prefixes. [The paired CPU test](../build/test-results/native-frame-20261216/object-scalar-pages-cpu.json)
      measured marker pairs at 270 ns versus 1,024 ns and contrail
      calls at 137 ns versus 519 ns. The six build 39 smoke routes
      had 6,017 write refusals before this change.
    - [x] Pass [53 sanitizer checks](../build/test-results/native-frame-20261216/san40guards/tests.log)
      after adding the physical output and split-frame paths.
    - [x] Read 17C140 event fields from admitted spans without retaining
      them over a write or callback. The [142 physical cases](../build/test-results/native-frame-20261216/event-fields-proof.json)
      include seven faults and two aliases. [Twelve paired passes](../build/test-results/native-frame-20261216/event-fields-compare.json) on
      the 135 completed inputs measured medians of 764.88 ns before
      and 642.81 ns after. Disabling fields in the same binary gave
      702.14 ns. These costs exclude the real child work.
    - [x] Resolve matrix inputs at 17BA85 again after every output
      that can alias them. The [original comparison](../build/test-results/native-frame-20261216/effect-basis-proof.json)
      covered 192 matrices and 336 interruption prefixes, including
      split reads and remaps. The [sanitizer test](../build/test-results/native-frame-20261216/effect-basis-san/tests.log)
      also passed. The [twelve paired passes](../build/test-results/native-frame-20261216/effect-basis-compare.json)
      averaged a 22% improvement in median adapter cost from 387.44 ns
      to 302.24 ns. The same executable measured 386.29 ns with field
      access disabled. This comparison excludes owner admission.
      The test authenticates the previous and current body hashes
      across the origin callback and census changes.
    - [x] Observe [10,577 validated field groups](../build/test-results/native-frame-20261216/demand25.json)
      without declines, 65 grouped impact requests and two weather
      blocks. All 181,244 matrix products were accounted for between
      command and display. No private pose writes needed undo.
    - [x] Verify [ordered scene transfers and dirty-page enumeration](../build/test-results/native-frame-20261216/frame-scene-projection.json)
      with 32,768 slot comparisons, [write dispatch](../build/test-results/native-frame-20261216/frame-scene-projection-ctest/report.json)
      and [transfer tests](../build/test-results/native-frame-20261216/frame-scene-projection-transfer-ctest/report.json).
    - [x] Replay the same [command publication bytes](../build/test-results/native-frame-20261216/frame-presented-scanner-timing.json)
      on both scan widths. The AVX2 path matched every field and took
      33.08 versus 37.36 microseconds per scan. The [fallback checks](../build/test-results/native-frame-20261216/frame-scene-field-isa.json)
      include a CPU without AVX2. The [portal bounds comparison](../build/test-results/native-frame-20261216/frame-presented-portal-bounds.json)
      reduced selection time from 20.81 to 15.26 ms across 2,227 walks
      per replay. These are component measurements.
    - [x] Compare [deferred node pages](../build/test-results/native-frame-20261216/pose-visibility/reserve-and-placement.json)
      including shared sphere fields, exceptional access and endpoint
      placement. Sparse synthetic use improved from 106 to 82 µs.
      With every page used the cost rose from 107 to 110 µs.
      The full 52 MiB adoption case passed in Release. It exceeded the
      60 MiB test limit with sanitizers. The smaller protected page case
      passed both.

- [ ] **Simulation and rendering.** Publish immutable previous and current
  simulation states. Keep interpolated transforms, bounds and spatial
  membership in render-owned storage. Verify that repeated displays of a
  tick no longer [install and undo poses](../src/rendering/shadows/source_presented_model_pose_tu15.cpp)
  in either the gameplay world or its private Xbox-layout copy. Return only
  the state the next tick consumes. Check deferred animation and the BSP
  query counter together with its surviving cluster marks.
  - [x] Store command and display poses in frame-owned fields. The movement
    case recorded 379 completed frames and 379 render frames, 4,534,016
    field writes and zero journal frames or undo writes.
  - [x] Compare presentation feedback and commands in the effects, split
    audio, movement, Dune cluster and Highplains geometry cases.
  - [x] Run the [full suite](../build/test-results/native-frame-20261216/baseline9.json)
    against the frozen pre-change executable. In build 9 the 20 cases
    covered 1,958 state digests and 1,958 completed frames with zero
    journal frames or undo writes. Both single and split cadence checks
    passed. This comparison used on-demand poses and independent jobs.
  - [x] Verify [command-first completion](../build/test-results/native-frame-20261216/check11c.json)
    in build 11 for movement, effects and split audio. Check 123,146
    display poses and 88,722 command poses against the original.
  - [x] Time [2,846 native placements](../build/test-results/native-frame-20261216/placement19.json) over
    85 ticks. The image matched the unmodified sample. Node rebuilding
    took 169.9 ms in total, reconnection 121.4 ms and physics updates
    78.8 ms. Keep the physical and spatial results in the same order.
  - [x] Isolate player pose completion before publication. The
    [85-tick investigation](../build/test-results/native-frame-20261216/pose-visibility/matrix-first-27b.json)
    found 88 BF640 journals outside the existing display counters.
    [Private fields](../build/test-results/native-frame-20261216/body28probe.json) absorbed 69,196 writes
    without a journal or a byte reaching the simulation bank. All
    84 gameplay digests, commands and the image matched build 27b.
    [Release](../build/test-results/native-frame-20261216/body28release/report.json) and
    [sanitizer tests](../build/test-results/native-frame-20261216/body28san/report.json) cover stack, animation
    and physical writes, rejection, nesting, failure and rebinding.
    [Release](../build/test-results/native-frame-20261216/body28r2/report.json) and [sanitizer](../build/test-results/native-frame-20261216/body28s2/report.json) retests cover
    the live receipt watch and reject unknown observers before the
    first private write.
  - [x] Keep body transforms in private storage for [eight replays](../build/test-results/native-frame-20261216/late28.json).
    The 1,171 samples produced 860,108 private writes, zero undo
    writes and zero published body writes. Draw commands, image,
    audio and the following gameplay digests matched the control.
  - [x] Match all 20 cases in [build 30](../build/test-results/native-frame-20261216/order30command.json). Command and display
    left 11,284 of 15,136 and 26,460 of 34,412 deferred matrices unused,
    respectively. All 2,261,018 completed body-pose writes stayed private.
    The two consumers accounted for 445,315 nodes. No journal or published
    write occurred in those 2,961 body samples.
  - [x] Check BSP feedback after command-side view acceptance. Hash
    BSP identity, counter and all 512 marks in order in verification
    mode. [Focused tests](../build/test-results/native-frame-20261216/bsp-visits41.json) and [sanitizers](../build/test-results/native-frame-20261216/bsp-visits41-sanitizers.json)
    cover counter rollover, the final mark, busy traversal, missing
    memory, view order and BSP changes. [The runtime compiled](../build/test-results/native-frame-20261216/bsp-visits41-syntax.json).
  - [x] Compare [build 47](../build/test-results/native-frame-20261216/verify47.json) with its serial control on
    1,958 states and 4,061 displays. All three endpoint feedback checks,
    both cadence comparisons and all command, audio and image comparisons
    matched. Of 2,261,018 body writes, none reached published state or
    the undo journal.
  - [ ] Repeat the full cadence and feedback suite on the combined build.
    - [x] On build 66 the [full-pose comparison](../build/test-results/native-frame-20261216/frameProof66poses.json)
      matched all 20 standard schedules against visibility checks and
      the starting port, with 4,061 feedback transfers, 1,958 state
      comparisons and 802 audio mixes in each arm. All 316,266
      display matrices matched. None of the 2,261,018 body writes in
      either instrumented arm went to published simulation state.
    - [x] Compare build 66 with the starting port across the
      [20 standard schedules](../build/test-results/native-frame-20261216/baseline66.json) and
      [24 map routes](../build/test-results/native-frame-20261216/allmaps66.json). [All 44](../build/test-results/native-frame-20261216/baseline-results66.json)
      agreed on sampled images, draw commands, endpoints and 4,168
      gameplay checks. The four audio routes matched 802 mixes.
      There were 8,457 feedback transfers and the same number of
      BSP counter and stamp updates. Frame-owned storage recorded
      61,696,262 writes without any journal frames or undo writes.
      The two pairs of schedules also produced the same gameplay
      state when the number of displays changed.

- [ ] **Object visibility.** Test bounds and cluster membership before
  requesting full interpolated nodes. Instrument rejected and accepted
  objects separately. Show that an object rejected by bounds incurs no
  full pose build for that query. Match the reference's ordered object lists,
  attachment behavior and draw commands for main and secondary views,
  including movement across cluster boundaries.
  - [x] Verify ordered main, light and secondary walks with zero full-pose
    requests or builds inside their rejection tests. The effects case
    requested 5,505 of 20,179 available poses on demand.
  - [x] Trace later requests for objects rejected by all measured walks.
    The [effects probe](../build/test-results/native-frame-20261216/consumer-trace.json)
    attributed all 339 requests and 118 full interpolations among 5,508
    rejected owners to the fallback vehicle renderer.
  - [x] Test [source queue admission and shadow receivers](../build/test-results/native-frame-20261216/vehicle-reject2.json)
    after the [broad camera test](../build/test-results/native-frame-20261216/vehicle-reject.json)
    failed to avoid any poses. Seven matched on/off comparisons reduced
    later requests from 2,158 to zero and full interpolations from 641
    to zero. They covered effects, split audio, movement, Dune, Highplains,
    Coagulation and Backwash. This was an opt-in test.
  - [x] Measure machine palette demand on [build 8](../build/test-results/native-frame-20261216/profile8.json).
    Of 2,149 evaluations, 1,535 deferred their palettes and only 130 of
    those needed resolution in the measured sequence.
  - [x] Verify vehicle and deferred machine palettes by default on
    [build 11](../build/test-results/native-frame-20261216/demand11c.json).
    All seven comparisons passed, including 818 matching state digests,
    draw order and images. No rejected object triggered a later pose
    request or build. Movement deferred 1,895 machine evaluations and
    resolved 65 of them.
  - [x] Repeat all [seven visibility cases](../build/test-results/native-frame-20261216/demand14.json)
    in build 14. All 818 state digests and ordered visibility comparisons
    matched, with no later requests for rejected poses. The overall
    movement case still failed the two CPU checks described above.
  - [x] Match [all 24 maps](../build/test-results/native-frame-20261216/pose-visibility/frame22-summary.json)
    on build 22. Across 4,396 displays and 2,210 steps, 83,308 of
    159,851 objects were rejected in all tested views. None requested
    or built a pose. [Per-map records](../build/test-results/native-frame-20261216/pose-visibility/frame22-coverage.json)
    preserve camera endpoints, draw order and images, and include
    224,242 main, 46,903 light and 77,370 secondary visibility tests.
    The later accounting of eager root work remains separate. The old
    counters did not distinguish 6,181 of 362,778 published rows.
  - [x] Compare [eight paired replays](../build/test-results/native-frame-20261216/demand24.json),
    including firing. The ordered commands, endpoints, gameplay, audio
    and images matched on 971 gameplay digests. The three visibility
    passes rejected 250,334 queries before requesting full poses.
    Moving Zanzibar consumed 48,600 of 291,168 deferred prop vertices.
    This does not measure pre-collection spatial work.
  - [x] Repeat [the same eight cases](../build/test-results/native-frame-20261216/demand25.json)
    on build 25. The three passes still made no full pose request or
    build for 250,334 rejected queries. Separately, 9,343 matrices
    were written for placements later rejected by collection.
  - [x] Count [all 16,082 chains](../build/test-results/native-frame-20261216/demand26.json)
    using direct output. They wrote 181,244 matrices. The first delayed
    test watched zero chains because the ownership check excluded private
    restored banks. The revised check admits uniquely owned backing under
    the private snapshot lease and keeps arbitrary shared storage eager.
    [Release](../build/test-results/native-frame-20261216/pose-visibility/snapnoderel/report.json)
    and [sanitizers](../build/test-results/native-frame-20261216/pose-visibility/snapnodesan/report.json)
    passed for private, restored and external memory.
  - [x] Check [vehicle camera policy](../build/test-results/native-frame-20261216/pose-visibility/vehicle-policy.json)
    over 10,368 layout and feature combinations. The 41 attachment
    states cover five hierarchies. The [installed map survey](../build/test-results/native-frame-20261216/pose-visibility/vehicle-map-rows.json)
    found 25 links across 11 maps. Keep the full chain in vehicle
    cameras, including the first-person gunner view.
  - [x] Test the [vehicle attachment gate](../build/test-results/native-frame-20261216/vehicle27.json)
    against six controls covering 1,034 digests. It skipped 313 of
    373 candidates on moving Zanzibar, zero of 119 in the effects
    scene, 621 on Turf, 216 on Waterworks and 512 on Street Sweeper.
    Split audio kept the original camera path.
  - [x] Identify the physical-address gate. The 5,386 input matrices
    considered on the short route reside in the 0x82D physical bank.
    A [private physical-page run](../build/test-results/native-frame-20261216/pose-visibility/matrix-physical-27b.json)
    covered 1,996 watched chains, 48 early reads and 602 delayed chains.
    It avoided 1,741 command matrices and 352 display matrices with the
    same state, commands and image. Verify the full suite before enabling.
  - [x] Verify that a range check alone leaves pending node data
    untouched. The [Release](../build/test-results/native-frame-20261216/pose-visibility/pendingnoderel/report.json) and [sanitizer](../build/test-results/native-frame-20261216/pose-visibility/pendingnodesan/report.json)
    tests cover physical and host aliases. A true read must still
    materialize the requested fields.
    The [full palette comparison](../build/test-results/native-frame-20261216/pose-visibility/pending-model-tests.json) exercised
    1,088 cases with real compact and compound models, 448 direct
    admissions and fallbacks for absent fields, ranges and policies.
  - [x] Run [Zanzibar movement with delayed placement](../build/test-results/native-frame-20261216/late28.json).
    Of 40,708 matrices, 29,204 were built immediately and 11,504
    deferred. No reader needed 5,122 command and 511 display matrices.
    The main, light and secondary lists kept reference order. Of 373
    eligible vehicle attachment checks, 313 avoided the extra work.
  - [x] Verify delayed placement in [eight live cases](../build/test-results/native-frame-20261216/late28.json).
    Of 181,244 matrices, 18,631 command and 33,172 display matrices
    were deferred. No consumer needed 14,779 command and 12,526
    display matrices. The root and early readers stayed eager.
    Vehicle attachment qualification avoided 735 of 1,079 poses.
    Both forced finishing orders also skipped 16,694 matrices each.
  - [x] Validate the node bank extent before reading the palette.
    [Physical and palette checks](../build/test-results/native-frame-20261216/pose-visibility/pending-world-28-tests.json) cover 1,152 physical cases and
    1,088 palette cases. [The 85-tick replay](../build/test-results/native-frame-20261216/pose-visibility/pending-world-28-summary.json) skipped 770 command
    and 770 display matrices with a 12-node minimum, including the
    root in that threshold. Both [CPU cost sweeps](../build/test-results/native-frame-20261216/pose-visibility/pending-world-28-cost-summary.json) favored deferral
    at this size for each backing type. Shorter chains now run eagerly
    by default. The replay skipped 1,741 per consumer with the
    threshold removed.
  - [x] Test the [11-node and 12-node boundary](../build/test-results/native-frame-20261216/pose-visibility/presentation-threshold.json) on ordinary and
    physical storage, including forced reference, observation and the
    reserve fallback.
  - [x] Reproduce [an undersized authored vehicle sphere](../build/test-results/native-frame-20261216/pose-visibility/vehicle-skin-bounds.json).
    The Scorpion cannon reached 2.704 units around a 2.2-unit bound.
    In two staged LOD 4 views the tip covered one and 31 sample centers
    before depth and material tests. This is a geometry counterexample,
    not a live frame comparison. The new bound enclosed all 53,211,216
    checked vertices. [The endpoint and projection fixture](../build/test-results/native-frame-20261216/extent30final.json)
    also checks different camera axes and tangency. A changed hierarchy
    with no proven bound keeps the ordinary draw.
  - [x] Check the chassis separately. The [Ghost probe](../build/test-results/native-frame-20261216/pose-visibility/vehicle-root-30.json)
    found 118 pixel centers in selected triangles even after both tests
    rejected the tag sphere. This demonstrates a geometric risk before
    occlusion. Apply the six-LOD bound to the chassis too and allow one
    physical pixel for c11 and 1/16-pixel truncation. Keep changing
    hierarchies and unverified geometry on the ordinary draw path.
    [Release](../build/test-results/native-frame-20261216/extent31trace.json) and [ASan and UBSan](../build/test-results/native-frame-20261216/extent31tracesan.json) passed the focused cases
    with visibility tracing. Count fallback submissions separately while
    preserving the original queue rejection counts.
  - [x] Exercise [the expanded bounds](../build/test-results/native-frame-20261216/pose-visibility/vehicle-guard-31.json) across the six LODs,
    eight chassis unions and two Scorpion poses. All 18,816 rejections
    kept the resident points outside one clip plane after the viewport
    adjustment and 1/16-pixel truncation. The guard kept 37,632 edge
    and 28,224 mixed-W cases, including the Ghost and Scorpion controls.
    These are staged geometry checks before occlusion.
  - [x] Identify independent vehicle draws with a [post-selection probe](../build/test-results/native-frame-20261216/vehicle31diag.json).
    On the effects route all 454 eligible tag spheres intersected
    the camera. Every one had a projected vertex in view, before
    occlusion. Require retention on this route. On the other four routes
    1,166 moving checks could reject the current mesh with an exact
    centered sphere. The actual production bound includes all six LODs.
  - [x] Test the original tag first. For changing unframed chassis,
    [evaluate local bone motion](../src/gameplay/multiplayer/multiplayer_presentation.cpp)
    and propagate scale, stretch and distance without a child WORLD
    palette. Moving framed attachments retain the draw. [The production
    probe](../build/test-results/native-frame-20261216/pose-visibility/vehicle-dynamic-32.json) checked 1,568 stock poses, 19,200 adversarial
    trials and 720 concurrent requests. All 117,342,036 admitted skinned
    points were inside the bound. [Release](../build/test-results/native-frame-20261216/extent32trace.json) and [address and undefined-behavior
    checks](../build/test-results/native-frame-20261216/extent32tracesan.json) tested a three-node arc that reaches beyond both endpoints.
  - [x] Defer placement products for 12 to 32 nodes on up to two
    adjacent private pages. The [first-reader audit](../build/test-results/native-frame-20261216/backwash-effect/MATRIX.md)
    retained the eager 33-node path. All 448 uses needed a value.
    The [private build 37 comparison](../build/test-results/native-frame-20261216/backwash-effect/matrix-frame37-qualified.json)
    skipped 1,652 of 9,076 display products on Dune and 1,652 of
    21,621 in three-player Zanzibar. Both reference runs restored
    the original counts. The four runs matched gameplay, visibility,
    draw banks and sampled pixels. [Guard, alias and fault checks](../build/test-results/native-frame-20261216/backwash-effect/matrix-private-qualified.json)
    and the [sanitizer runs](../build/test-results/native-frame-20261216/backwash-effect/matrix-sanitizers/report.json) passed.
  - [x] Check split-screen validation using the full pending descriptor
    without forcing all 110 early reads found in the private build.
    In [three-player Zanzibar](../build/test-results/native-frame-20261216/order38command.json), 44 earlier accesses
    remained. The command and display consumers skipped 1,596 and
    3,192 products respectively. Skipping 1,540 more display products
    than the earlier private build accounts for all 110 chains with
    14 non-root products each. All 75 gameplay checks, three views,
    ordered commands and sampled images matched the serial run.
    This replay disables audio. The firing split, audio, audio split and
    weather routes exercise the mixer.
  - [x] Verify the identity and ordered effects of merged secondary
    rows. Dune and Highplains previously counted 100 and 137 merges
    without including them in the decision hash. [248 original cases](../build/test-results/native-frame-20261216/secondary-visibility41.json)
    exercised 1,488 decisions and 528 merges. [Fault prefixes](../build/test-results/native-frame-20261216/secondary-visibility41-prefixes.json),
    [sanitizers](../build/test-results/native-frame-20261216/secondary-visibility41-sanitizers.json) and [disabled statistics](../build/test-results/native-frame-20261216/secondary-visibility41-disabled.json)
    matched. Compare ordered streams per executor independent of
    thread exit order. Preserve the earlier order field.
  - [x] Check ordered cluster membership and decisions for each
    camera, object and pass. [Release](../build/test-results/native-frame-20261216/visibility-proof46-release/report.json),
    [sanitizers](../build/test-results/native-frame-20261216/visibility-proof46-sanitizers/report.json) and
    [negative controls](../build/test-results/native-frame-20261216/visibility-proof46-python.json) passed.
    A [static fixture](../build/test-results/native-frame-20261216/visibility-proof46-objects.json) matched
    11,698 decisions and 18,198 memberships on 337 queries. Verify the
    moving and split-camera transitions in the live suite.
  - [x] Check all [20 view scenarios on build 47](../build/test-results/native-frame-20261216/verify47.json).
    Ordered queries, cluster stamps and the command banks matched across
    338,036 main, 66,571 light and 200,237 secondary rejections. On the
    movement route, 64 later builds on 24,056 rejected rows all belonged
    to a separate vehicle request.
  - [x] Compare the [linear cull and mask publisher](../build/test-results/native-frame-20261216/cull50-summary.json)
    with 136 TU1.5 cases. Reuse requires identical adjacent inputs
    and arithmetic state within a single walk. Check all 65,536 mask
    patterns and callback changes before skipping unchanged blocks.
    The [shadow return tests](../build/test-results/native-frame-20261216/shadow-rejection-fp50-release/report.json)
    preserve observations, store order and x87 status on rejected
    objects. The [240 isolated pairs](../build/test-results/native-frame-20261216/shadow-rejection-fp50-cost.json)
    do not establish a live frame-time improvement.
  - [ ] Recheck all views with the complete set of CPU and memory changes.
    - [x] [Build 66](../build/test-results/native-frame-20261216/frameProof66views.json) matched gameplay,
      command banks, endpoint state, images, audio and view order in
      the [20 visibility comparisons](../build/test-results/native-frame-20261216/verify66.json) and the
      comparison with the starting port. On 6,212 cameras the main,
      light and secondary walks rejected 338,036, 66,571 and
      200,237 candidates. The bounds checks requested and built zero
      poses. [Independent counters](../build/test-results/native-frame-20261216/verify-results66.json) recorded
      6,378 subsequent requests after a rejection, including 1,858
      builds. Each had a consumer. Eight point crossings occurred,
      including one shared by the main and secondary walks. The suite
      exercised 5,656 attachment requests and 18,441 independent
      requests.

## High

- [ ] **Multithreading.** Schedule independent preparation as native jobs
  over immutable inputs. Merge results in camera and command order. Measure
  [worker waits and overlap](../src/gameplay/multiplayer/local_presentation_executor.hpp)
  and show that gameplay can resume earlier on matched runs. Force gameplay
  to finish first, then repeat with rendering finishing first. Compare both
  with serial execution and check for races and stale feedback. The MCC
  trace establishes no fixed worker count for Classic multiplayer.
  - [x] Dispatch camera and geometry jobs over completed inputs. Of 1,491
    scheduled camera jobs in the movement case, 1,198 ran on workers.
  - [x] Exercise [command first](../build/test-results/native-frame-20261216/native5-cmd.json)
    and [display first](../build/test-results/native-frame-20261216/native5-display.json)
    with serial comparison. Check [exception handoff and floating-point state](../build/test-results/native-frame-20261216/camera-context-sanitizers-verified.json).
  - [x] Reverse completion order in [build 11](../build/test-results/native-frame-20261216/frame11c.json).
    In each of [command first](../build/test-results/native-frame-20261216/check11c.json)
    and [display first](../build/test-results/native-frame-20261216/check11cd.json)
    the requested side finished first on all 742 displays. Both orders
    matched serial commands, camera, gameplay and sampled images.
  - [x] Measure [18 interleaved runs of build 12](../build/test-results/native-frame-20261216/timing12.json)
    with extra verification disabled. At one display per tick the median
    time from display start to gameplay release was 6.575 ms on the
    original build, 5.774 ms with inline jobs and 5.950 ms with workers.
    At two displays per tick it was 5.363, 5.054 and 5.635 ms respectively.
    Jobs did not reduce the time to release in either comparison with
    inline execution. Move work off this dependency before closing the goal.
  - [x] Check [eight interleaved runs of build 18](../build/test-results/native-frame-20261216/timing18.json)
    under concurrent compiler load. Neither cadence established a
    consistent advantage over inline jobs. Discard [the initial timing probe](../build/test-results/native-frame-20261216/stages19b.json)
    because it used a test target's flags without decals and contrails.
    Its sampled image differed from the [game target](../build/test-results/native-frame-20261216/paths19.json).
    On the latter, the first 240 placement scopes spent 35% of relocation
    time on vehicles with multiple bodies in one group and 24% on player
    bodies. Preserve the original order when updating cluster lists.
    The [corrected timing probe](../build/test-results/native-frame-20261216/stages19c.json) matched the
    [unmodified executable's image](../build/test-results/native-frame-20261216/plain19.json). After ten
    warm-up displays, model collection averaged 1.922 ms, placement
    1.809 ms and shadow preparation 1.204 ms under concurrent load.
  - [x] Measure [174 display samples](../build/test-results/native-frame-20261216/sections12.json)
    after warm-up in a separate instrumented run. Median time before the
    first view was 2.14 ms and median model collection took 3.56 ms.
    Collection contains culling, command selection and shadow phases.
  - [x] Split [build 13 preparation](../build/test-results/native-frame-20261216/split13run.json)
    at 23 boundaries. Before gameplay release, 179 frames spent 622 ms in
    collection and 188 ms in placement. The sample matched build 12.
  - [x] Separate [build 15 collection costs](../build/test-results/native-frame-20261216/collect15.json)
    across the same 179 displays. The main cull, commands and shadows
    took 252 ms, model collection 150 ms, light packet output 83 ms
    and retained main draws 50 ms. The sampled image matched build 13.
  - [x] Prepare new immutable samples while the display owner adopts a
    scene. Check [three executor tests](../build/test-results/native-frame-20261216/scene-sample-overlap-verified/report.json)
    and [32 thread-sanitized and 10 address/undefined-behavior runs](../build/test-results/native-frame-20261216/scene-sample-sanitizers.json).
    The combined runtime still needs a matched measurement.
  - [x] Compare the [sampled player, projectile and model data](../build/test-results/native-frame-20261216/scene-sample-differential-normal.json)
    on 640 synthetic frames per mode, including 40,960 model comparisons.
    Deliberate changes in observation and rounding required 25 of 148
    parallel launches to retry inline. Repeat with [thread](../build/test-results/native-frame-20261216/scene-sample-differential-tsan.json)
    and [memory](../build/test-results/native-frame-20261216/scene-sample-differential-asan.json) checks.
  - [x] Measure scene sampling in the [build 16 movement case](../build/test-results/native-frame-20261216/demand16.json).
    All 379 jobs were adopted without retries. Of 28.63 ms of sample
    preparation, 24.48 ms overlapped display preparation and waiting
    took 0.86 ms. This does not measure total gameplay release latency.
  - [x] Isolate [raw draw preparation](../build/test-results/native-frame-20261216/light16.json).
    At two samples per tick, 2,326 model bindings cost 86.95 ms over
    179 displays. Preparing the same 2,326 ranges again cost 7.97 ms.
    The final sampled image matched the build 15 collection run.
  - [x] Check [detached model light preparation](../tests/source_bsp_effect_lights_tests.cpp)
    with the Lockout TU1.5 model and light fixtures. The first test exposed
    a brightness change since preload. Admit all three shader variants on
    the display owner and compare four ranges mixed with 27 immediate draws.
    Both [thread](../build/test-results/native-frame-20261216/light17tsan-cc.json)
    and [address and undefined-behavior sanitizer probes](../build/test-results/native-frame-20261216/light17san-cc.json)
    passed. The probes instrumented the changed binding and lighting units.
  - [x] Measure model light jobs on the combined runtime. Verify ordered
    light output before the first camera packet reads it.
    The [first movement run](../build/test-results/native-frame-20261216/pre18.json)
    scheduled 75 jobs covering 2,090 commands and 2,090 light ranges.
    The ordered commands and sampled image matched inline execution.
    [Build 20b](../build/test-results/native-frame-20261216/demand20.json)
    reproduced these counts with seven matching comparisons. The
    final timing and both completion orders remain separate checks.
  - [x] Compare [sealed shadow draws](../build/test-results/native-frame-20261216/frame-shadow-worker-jobs.json)
    in serial and both completion orders. Exercise six caster and twelve
    receiver descriptors, 25 ordered ranges and 21 palette matrices,
    including thread, address and undefined-behavior sanitizer runs.
  - [x] Check [retained model skinning](../build/test-results/native-frame-20261216/frame-unit-late-skin.json)
    for three owners with 39,540 selected records. The isolated admission
    measurements exclude completion after feedback and need combined
    timings before drawing conclusions about gameplay release.
  - [x] Compare [scene packet preparation](../build/test-results/native-frame-20261216/frame-scene-packets.json)
    before and after the feedback boundary. All four byte comparisons
    matched, with 351,234 bytes per Zanzibar machine and scenery pair
    and 720,662 per Lockout block pair. Include both shifted and fixed
    poses. Combined execution remains a separate check.
  - [x] Exercise the [combined shadow and skin workers](../build/test-results/native-frame-20261216/demand22.json).
    Across seven cases, 1,933 jobs handled 25,143 shadow draws.
    767 skinning operations covering 273,927 vertices ran after
    feedback. The renderer borrowed 11,410 collector poses and 2,535
    vehicle poses. The split-screen audio case kept its ordered path.
  - [x] Compare [four interleaved pairs at each fixed cadence](../build/test-results/native-frame-20261216/interleaved22.json)
    with verification disabled. Average preparation time before release
    was 11.67 ms in the starting port and 10.85 ms on build 22 at one
    display per tick. At two it was 10.85 and 9.84 ms. These overlapping
    tests shared the machine with other work. Presentation on the
    virtual display took 45–47 ms by itself. Measure FPS separately.
  - [x] Stress [overlapping camera jobs with ordered scene work](../build/test-results/native-frame-20261216/frame-scene-camera-join.json)
    on copied first-person histories and read-only WORLD replay. A
    worker wait could leak EAGAIN after a failed job. Restore errno
    through wait and notify and repeat with thread and memory sanitizers.
  - [x] Overlap independent immutable camera work with scene work.
    The [paired run](../build/test-results/native-frame-20261216/frame-scene-camera-timing.json)
    matched gameplay, draw commands and image on 229 displays.
    Across 639 camera jobs, 12.62 ms overlapped scene work. The
    [render-page comparison](../build/test-results/native-frame-20261216/frame-render-page-retire.json)
    verified mixed ownership and partial tails. Together these changes
    reduced retirement from 97 to 57 microseconds per display during
    that run under load. Repeat timing with compilers idle.
  - [x] Separate the worker pool control from the dedicated display lane.
    The original serial switch disables both. Its first trial had an
    inline executor and is excluded from the comparison. The pool-only
    switch passed four checks in [Release](../build/test-results/native-frame-20261216/executor-pool28/report.json)
    and [Clang sanitizers](../build/test-results/native-frame-20261216/executor-pool28san/report.json).
    The [timing tests](../build/test-results/native-frame-20261216/handoff28tests.json)
    cover fixed cadence, paired commands, endpoint image checks and
    context for each long frame.
  - [x] Index immutable branch coverage rows for the
    [shadow fade](../build/test-results/native-frame-20261216/frame-shadow-branches-3d7e0.json)
    and [caster](../build/test-results/native-frame-20261216/frame-shadow-branches-333f0.json)
    jobs. The [component comparison](../build/test-results/native-frame-20261216/frame-shadow-branches-microprobe.json)
    measured median savings of 561 and 421 ns per call respectively.
    The 20,000 Release checks included 2,387 fault cases.
  - [x] Check [shadow arithmetic](../build/test-results/native-frame-20261216/frame-shadow-hardware-checks.json)
    at the original x87 and SSE instructions. Keep the m32 operands
    of the shadow fade in their original order and pin operand order
    in the caster reference. This affects which NaN payload survives.
  - [x] Check [parallel animation eligibility](../build/test-results/native-frame-20261216/frame-material-eligibility28.json)
    across 167 actual displays. Of 3,681 passes, 1,380 were pure
    projections. Median inline time was 5.98 µs, versus 11.99 µs
    with two jobs plus 9.31 µs of input gathering. Keep this work
    inline for the measured workload.
  - [x] Compare [depth material owner copies](../build/test-results/native-frame-20261216/frame-depth-owner-comparison28.json)
    using four disjoint ranges of immutable slots. Median elapsed time
    fell from 94.49 to 79.27 µs on the warmed sample. The job version
    won 148 of 172 adjacent comparisons with equal slot counts. The
    display executor still checks metadata and accepts owners in order.
    The implementation keeps batches below 96 slots inline.
  - [x] Run [four alternating comparisons](../build/test-results/native-frame-20261216/fixed28s1.json) at one display
    per tick on build 28. Gameplay release averaged 3.347 ms compared
    with 4.121 ms on the starting port, 3.732 ms with inline stages
    and 3.380 ms with the worker pool disabled. The difference from
    disabling the pool was small and changed sign across runs.
    Total preparation fell from 5.081 to 4.828 ms with the pool,
    with a gain in all four pairs. Endpoint images matched.
  - [x] Repeat at [two displays per tick](../build/test-results/native-frame-20261216/fixed28s2.json) on build 28.
    Gameplay release averaged 2.968 ms per display, compared with
    3.646 ms on the starting port, 3.293 ms with inline stages and
    3.044 ms with the pool disabled. Commands were ready in 2.651 ms
    for stepped and 3.379 ms for repeated displays. The starting
    port lacks separate command-ready counters. Total preparation
    fell from 4.705 to 4.280 ms with the pool in four matching pairs.
    [Depth helper validation](../build/test-results/native-frame-20261216/frame-depth-owner-checks28.json) passed the release controls and
    sanitizer checks. The complete build still needs its own timings.
  - [x] Repeat both orders on build 34 in all 20 scenarios. All
    4,061 [command-first](../build/test-results/native-frame-20261216/order34command.json) and 4,061 [display-first](../build/test-results/native-frame-20261216/order34display.json)
    completions followed the requested order. Each run matched 1,958
    gameplay checks. The two orders had identical gameplay hashes,
    endpoints, command banks, audio and samples.
  - [x] Force [command first](../build/test-results/native-frame-20261216/order30command.json) and [display first](../build/test-results/native-frame-20261216/order30display.json)
    in all 20 cases on build 30. Each order was observed 4,061 times
    and never reversed. Every gameplay digest, command bank, endpoint
    image and applicable audio stream matched. The command-first run
    recorded 29,494 camera jobs on workers and 1,845 reused light variants.
  - [x] Finish allocating job results before sharing the next task.
    Close each generation on join. [Release](../build/test-results/native-frame-20261216/pool31b/report.json) and [sanitizer](../build/test-results/native-frame-20261216/pool31bsan/report.json)
    runs rejected 32 oversized submissions and executed the next 128
    tasks, including the caller-owned first task.
  - [x] Release discarded task exceptions on the original submitter
    outside the pool locks. Waiting until the next submission could
    deadlock when a destructor submitted work. Preserve the first failure
    in job order, floating-point flags and errno on both executors.
    [All 220 focused runs passed](../build/test-results/native-frame-20261216/thread32/pool.json), including 152 with ThreadSanitizer.
    The two-caller stress test covered 65,536 generations, 1,355,776
    tasks, 5,968 oversized rejections and 5,056 ordered catches.
  - [x] Reduce the ordered work before display release by evaluating
    identical sibling image programs once under the borrowed display
    owner. Compare complete inputs and preserve the original order of
    all output writes. [Release](../build/test-results/native-frame-20261216/hud-images/report.json), [sanitizers](../build/test-results/native-frame-20261216/hud-images-san/report.json)
    and [960 CPU comparisons](../build/test-results/native-frame-20261216/hud-images-cpu.json) covered five maps, one to four
    players, both species and all rounding modes. All 168,096 vertices,
    material values, sensor images and FP boundaries matched. Median
    time saved per fresh composition ranged from 16 to 52 microseconds.
  - [x] Start immutable secondary draw work while the scene is prepared.
    In single views the display thread can run the lone dependent BSP
    job after scene completion. [Release](../build/test-results/native-frame-20261216/shadow-early-single-jobs-release/report.json),
    [address and undefined behavior sanitizers](../build/test-results/native-frame-20261216/shadow-early-single-jobs-san/report.json)
    and [ThreadSanitizer](../build/test-results/native-frame-20261216/shadow-early-single-jobs-tsan.json) passed.
    The [component benchmark](../build/test-results/native-frame-20261216/shadow-early-combined-bsp-cost.json)
    used a controlled scene delay and a fixed draw packet. Full frame
    timing is still required.
  - [ ] Repeat both completion orders on the combined build. Compare
    gameplay release and ready times against inline jobs and the baseline
    with verification disabled. Separate stepped and repeated displays.
    - [x] Force [command completion first](../build/test-results/native-frame-20261216/order66command.json),
      then [display first](../build/test-results/native-frame-20261216/order66display.json) on build 66.
      [The five comparisons](../build/test-results/native-frame-20261216/frameProof66.json) agreed on all 20
      scenarios. Each forced order had 1,958 stepped displays,
      2,103 repeated displays and 6,212 camera packets. Both scheduled
      29,494 camera jobs, 6,181 BSP jobs and 5,555 shadow jobs.
      The number picked up by workers varied by one. Gameplay, view
      decisions, audio, commands, sampled images and final state matched.
    - [x] Run [20 command-first routes](../build/test-results/native-frame-20261216/order38command.json) with 4,061 displays,
      29,494 camera jobs, 6,181 BSP jobs and 5,555 shadow jobs on
      build 38. All 1,958 gameplay checks and both cadence comparisons
      matched. The four sound-enabled routes also matched mixer output.
    - [x] Reverse the order on [the same 20 routes](../build/test-results/native-frame-20261216/order38display.json).
      In all 4,061 displays the display work finished first. The
      1,958 gameplay comparisons passed. Both orders had the same
      command banks, sampled frames, audio, state and endpoints.
      All 2,261,018 body writes stayed private in each order.
    - [x] Repeat on build 40. Both orders matched gameplay, command
      banks, sampled displays, audio and endpoints. Each recorded
      445,315 pre-collection placement nodes and 2,261,018 private
      body writes, with zero published body writes and zero
      inconsistent stores.
    - [x] Add opt-in per-frame timing to identify work between draw
      starts. The [joined timing test](../build/test-results/native-frame-20261216/frame-latency-join.json)
      accounted for 1,020 synthetic intervals with four executor orders.
      In the forced command-first order there were no late commands.
      In display-first all 255 commands ended after display cleanup.
      The timestamps are controlled test data.
    - [x] Measure the intervals on [two open-cadence runs](../build/test-results/native-frame-20261216/lat39pilot.json)
      in build 39, with the additional timing option enabled. Among
      3,074 displays, command work extended past cleanup by an average
      of 7.82 ms on 600 gameplay frames and 0.007 ms on 2,474 other
      displays. The preceding draw call took 31.20–31.23 ms at tick
      63. Gameplay advancement extended past cleanup by 22.38–25.74 ms
      at tick 107. The timing run used hidden windows and is separate
      from the real-window comparison.
    - [x] Distinguish changes in the displayed tick from gameplay
      commands that execute after release. Earlier fixed-cadence totals
      still measure the complete release interval. Their stepped and
      repeated buckets used the work submitted to the pipeline and
      cannot stand in for displayed tick changes. The revised counters
      passed [packet tests](../build/test-results/native-frame-20261216/handoff-cadence/report.json) and [sanitizers](../build/test-results/native-frame-20261216/handoff-cadence-san/report.json).
      [Thirteen parser tests](../build/test-results/native-frame-20261216/handoff-cadence-parser.json) distinguish the two formats.
      Re-reading 40 earlier runs preserved their original totals.

## Measured translated work on Zanzibar

The instrumented builds replayed the same moving inputs for 65 and
85 ticks with two samples per tick. Subtraction removes shared startup
work. The values count literal statements in the longer run beyond those
in the shorter run. They exclude separately identified service observations.
These are execution counts, not time measurements. Events during startup
and rare branches need separate checks.

| Build | Object update | Object movement | Late update | Command preparation | Effects | Placement | Display |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| [Build 7](../build/test-results/native-frame-20261216/account7-change-65-85x2.json) | 64,208 | 8,699 | 34 | 38,742 | 17,933 | 0 | 41,161 |
| [Build 9](../build/test-results/native-frame-20261216/account9-change-65-85x2.json) | 56,641 | 56 | 34 | 38,694 | 17,933 | 0 | 305 |
| [Build 10](../build/test-results/native-frame-20261216/account10-change-65-85x2.json) | 33,826 | 56 | 34 | 34,489 | 17,933 | 0 | 293 |
| [Build 11](../build/test-results/native-frame-20261216/account11b-change-65-85x2.json) | 26,890 | 0 | 34 | 33,843 | 15,248 | 0 | 86 |
| [Build 12](../build/test-results/native-frame-20261216/account12-change-65-85x2.json) | 14,522 | 0 | 20 | 19,764 | 11,892 | 0 | 74 |
| [Build 13](../build/test-results/native-frame-20261216/account13-change-65-85x2.json) | 9,079 | 0 | 20 | 3,258 | 2,610 | 0 | 14 |
| [Build 14](../build/test-results/native-frame-20261216/account14-change-65-85x2.json) | 4,623 | 0 | 20 | 1,093 | 2,610 | 0 | 20 |
| [Build 15](../build/test-results/native-frame-20261216/account15-change-65-85x2.json) | 275 | 0 | 0 | 259 | 0 | 0 | 0 |
| [Build 16](../build/test-results/native-frame-20261216/account16-change-65-85x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 17](../build/test-results/native-frame-20261216/account17-change-65-85x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 18](../build/test-results/native-frame-20261216/account18-change-65-85x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 19](../build/test-results/native-frame-20261216/account19-change-65-85x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 20](../build/test-results/native-frame-20261216/account20-change-65-85x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 21](../build/test-results/native-frame-20261216/account21-change-65-85x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 22](../build/test-results/native-frame-20261216/account22-change-65-85x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 23](../build/test-results/native-frame-20261216/account23-change-65-85x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 24b](../build/test-results/native-frame-20261216/account24b-change-65-85x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 25](../build/test-results/native-frame-20261216/account25-change-65-85x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 26](../build/test-results/native-frame-20261216/account26-change-65-85x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 27b](../build/test-results/native-frame-20261216/account27b-change-65-85x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 28](../build/test-results/native-frame-20261216/account28-change-65-85x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 29](../build/test-results/native-frame-20261216/account29-change-65-85x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 30](../build/test-results/native-frame-20261216/account30-change-65-85x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 31](../build/test-results/native-frame-20261216/account31-change-65-85x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 32](../build/test-results/native-frame-20261216/account32-change-65-85x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 34](../build/test-results/native-frame-20261216/account34-change-65-85x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 38](../build/test-results/native-frame-20261216/account38-change-65-85x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 39](../build/test-results/native-frame-20261216/account39-change-65-85x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |

The [build 10 trace](../build/test-results/native-frame-20261216/account10-85x2-execution.json)
matched all 84 state digests and the sampled image of build 9. Clock-based
cache pressure checks ran eight times on build 10 and ten times on build 9.
This affects the display count. [Build 11](../build/test-results/native-frame-20261216/account11b-85x2-execution.json)
matched all 84 gameplay digests and the sampled image from build 10.
Movement and placement had zero extra literal statements in the measured
interval. The 86 remaining display statements came from cache cleanup and
pressure. [Build 12](../build/test-results/native-frame-20261216/account12-85x2-execution.json)
matched all 84 gameplay digests and the sampled image from build 11.
[Build 13](../build/test-results/native-frame-20261216/account13-85x2-execution.json) matched the same
84 gameplay digests and sampled image from build 12.
[Build 14](../build/test-results/native-frame-20261216/account14-85x2-execution.json) matched all 84
gameplay digests and the sampled image from build 13.
[Build 15](../build/test-results/native-frame-20261216/account15-85x2-execution.json) matched all 84
gameplay digests and the sampled image from build 14.
[Build 16](../build/test-results/native-frame-20261216/account16-85x2-execution.json) matched
all 84 gameplay digests and the sampled image from build 15. All seven
phases reached zero additional translated statements between ticks 65
and 85. This does not include earlier setup or less frequent events.
[Build 17](../build/test-results/native-frame-20261216/account17-85x2-execution.json)
preserved all 84 digests, the sampled image and the seven zero counts.

### Extended run from 85 to 380 ticks

The [full 380-tick replay](../build/test-results/native-frame-20261216/account15-380x2-execution.json)
matches the first 84 digests of the shorter run. Including the opening,
its seven phases contain 456,426 literal statements after excluding service
observations. The table isolates the subsequent 295 ticks. The later events
include 96,309 LiveSupport, 37,220 physics world, 32,974 damage and
25,019 map-support statements. Movement also reenters four animation
routines. Keep this longer measurement as an acceptance check.

| Build | Object update | Movement | Late update | Command | Effects | Placement | Display |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| [Build 15](../build/test-results/native-frame-20261216/account15-change-85-380x2.json) | 152,688 | 800 | 507 | 56,196 | 0 | 0 | 0 |
| [Build 16](../build/test-results/native-frame-20261216/account16-change-85-380x2.json) | 97,552 | 800 | 507 | 31,953 | 0 | 0 | 0 |
| [Build 17](../build/test-results/native-frame-20261216/account17-change-85-380x2.json) | 41,881 | 0 | 507 | 19,989 | 0 | 0 | 0 |
| [Build 18](../build/test-results/native-frame-20261216/account18-change-85-380x2.json) | 28,514 | 0 | 471 | 12,314 | 0 | 0 | 0 |
| [Build 19](../build/test-results/native-frame-20261216/account19-change-85-380x2.json) | 21,926 | 0 | 0 | 6,364 | 0 | 0 | 0 |
| [Build 20](../build/test-results/native-frame-20261216/account20-change-85-380x2.json) | 10,520 | 0 | 0 | 2,463 | 0 | 0 | 0 |
| [Build 21](../build/test-results/native-frame-20261216/account21-change-85-380x2.json) | 4,494 | 0 | 0 | 701 | 0 | 0 | 0 |
| [Build 22](../build/test-results/native-frame-20261216/account22-change-85-380x2.json) | 601 | 0 | 0 | 195 | 0 | 0 | 0 |
| [Build 23](../build/test-results/native-frame-20261216/account23-change-85-380x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 24b](../build/test-results/native-frame-20261216/account24b-change-85-380x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 25](../build/test-results/native-frame-20261216/account25-change-85-380x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 26](../build/test-results/native-frame-20261216/account26-change-85-380x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 27b](../build/test-results/native-frame-20261216/account27b-change-85-380x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 28](../build/test-results/native-frame-20261216/account28-change-85-380x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 29](../build/test-results/native-frame-20261216/account29-change-85-380x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 30](../build/test-results/native-frame-20261216/account30-change-85-380x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 31](../build/test-results/native-frame-20261216/account31-change-85-380x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 32](../build/test-results/native-frame-20261216/account32-change-85-380x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 34](../build/test-results/native-frame-20261216/account34-change-85-380x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 38](../build/test-results/native-frame-20261216/account38-change-85-380x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| [Build 39](../build/test-results/native-frame-20261216/account39-change-85-380x2.json) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |

[Build 16](../build/test-results/native-frame-20261216/account16-380x2-execution.json)
matched all 379 gameplay digests and the sampled image from build 15.
The count fell to 296,992 across all seven phases including startup and
130,812 in the last 295 ticks. Three phases had zero remaining translated
statements throughout the run, covering effects, placement and display.
Observer records are counted separately.
[Build 17](../build/test-results/native-frame-20261216/account17-380x2-execution.json)
matched all 379 digests and the sampled image from build 16. The total
including startup was 181,208. The last 295 ticks contributed 62,377.
Movement had zero remaining literal statements in that interval.
[Build 18](../build/test-results/native-frame-20261216/account18-380x2-execution.json)
matched all 379 gameplay digests and the sampled image from build 17.
The run fell from 181,208 to 144,970 literal statements. The last
295 ticks fell from 62,377 to 41,299 with no damage routines left
in the literal trace. LiveSupport and World account for 124,526 of
the remaining statements across the whole run.
[Build 19](../build/test-results/native-frame-20261216/account19-380x2-execution.json) matched all 379
digests and the sampled image from build 18. It executed 118,000
literal statements, 89,710 by tick 85 and 28,290 over the remaining
295 ticks. LiveSupport had 63,121 statements, World 42,448, death
10,860, combat 1,348 and the remaining five owners 223.

[Build 20](../build/test-results/native-frame-20261216/account20-380x2-execution.json) matched all 379
digests and the sampled image from build 19. The 45,618 remaining
statements included 32,635 by tick 85 and 12,983 over the last 295 ticks.
LiveSupport had 21,099, World 16,196, death 7,021, combat 1,079 and
five smaller owners 223. The accounting executable was built before
the 20b trace correction.

[Build 21](../build/test-results/native-frame-20261216/account21-380x2-execution.json)
matched all 379 digests and the sampled image. It reached 13,099
statements by tick 85 and 5,195 over the last 295 ticks. The 18,294
total included 10,795 LiveSupport, 6,683 death cycle, 796 combat
and 20 in vehicle constraint cleanup. Movement, effects, placement
and display were at zero throughout. Late update executed 70 statements
before tick 85, then zero. Command preparation executed 10,622 and
object update 7,602. These totals exclude separately recorded service
observations. The accounting report lists 451 unresolved rows
across the entire process. A zero frame count alone cannot establish
that every interface is native.

[Build 22](../build/test-results/native-frame-20261216/account22-380x2-execution.json)
matched all 379 digests and the sampled image from build 21. It reached
838 statements by tick 85 and 796 more through tick 380. The 1,634
total included 830 in update and 804 in command preparation. Five
other phases recorded zero after separating the observation callbacks.
1CD7F0 and B98B0 accounted for 689 and 300, C0270 for 609. The last
36 came from a native loop copying nine words four times. The counter
conservatively counts each emulated word transfer. The 85- and
380-tick runs differed outside the measured phases by 1,942 statements
in the 217090 arena I/O poll during startup.

The two [build 23 windows](../build/test-results/native-frame-20261216/account23-380x2-execution.json)
also had zero translated statements through ticks 65 and 85. The
difference outside all seven phases between ticks 85 and 380 was
102 statements in the same arena I/O poll. These runs include startup
before the first gameplay tick.

The separate [85-tick call probe](../build/test-results/native-frame-20261216/edges22a.json)
observed 14,451 calls to 145560, 12,672 to BCEE0 and 12,646 to 178070.
It retained site and target pairs with at least three calls per thread.
The run includes startup and uses a diagnostic relink. Its times include
the cost of instrumentation.

## First milestone completed on Zanzibar

CPU execution and memory access changed at the TU1.5 model submission
call `136CE0 → 2CBD0`. The [caller](../src/rendering/native_tu15_model_draw_submission.hpp)
passes a typed argument block directly to the
[receiver](../src/physics/physics_live_world_tu15.cpp). A validated section
retains its native views and publishes the required final local and argument
words once, including on a partial exit. The observed path still exposes each
write. Set `HALO2_REFERENCE_DIRECT_MODEL_UNITS=1` to use the prior route.

The [frozen baseline](../build/test-results/native-frame-20261216/baseline.json)
and [first conversion](../build/test-results/native-frame-20261216/direct1.json)
matched through 379 steps and 379 displays in the
[moving case](../build/test-results/native-frame-20261216/direct-moving.json).
Gameplay digests, final player and camera state, ordered command banks and
the sampled image matched. Audio was muted. The
[transfer counters](../include/halo2/detail/native_tu15_model_unit_stats.hpp)
cover this call only.

| Route | Argument pushes | Receiver reads | Typed calls | Final section writebacks |
| --- | ---: | ---: | ---: | ---: |
| Baseline | 17,085 | 17,085 | 0 | Per call |
| Direct | 0 | 0 | 17,085 | 6,925 |

## Early execution and visibility checks

The [three object passes](../src/physics/runtime/native_tu15_frame_tick_kernel.hpp)
now share native table views until the next write or child call. The update
pass hands a full datum directly to the recursive object and type routines.
The [1,176 comparisons](../build/test-results/native-frame-20261216/tick-review-scans/observations.txt) cover
rebound tables, changes to the next handle, child arguments, fault prefixes,
write counts, final storage and arithmetic state.

The [155-tick reference](../build/test-results/native-frame-20261216/profile2b.json)
checked 1,140,874 accesses and 23,978 child boundaries against the TU1.5
instruction bodies. The [native run](../build/test-results/native-frame-20261216/profile5.json)
used the [tick build](../build/test-results/native-frame-20261216/tick5.json)
and reached the same sampled image, 3,551 object updates and 2,952 type
chains. It read 880,327 table fields through retained views. The three
passes had zero refusals and recursive fallbacks. Their 17,475 remaining
service calls need separate execution accounting.

The same run submitted 307 displays from 154 command samples. Both
consumers used [frame-owned fields](../src/runtime/source_runtime_render_fields.inc)
with zero undo writes. The earlier command consumer alone had undone
1,073,268 writes. The [fixed comparison](../build/test-results/native-frame-20261216/fields2checked.json)
covered effects, movement, Dune and Highplains before converting that
command consumer. The [visibility and job comparison](../build/test-results/native-frame-20261216/frame3compare.json)
also includes a split-screen audio trace. These intermediate checks
cover different builds. Use a matched final build for acceptance.

## How to verify progress

Use the presentation validator's `moving` case on Zanzibar first. Include
repeated displays between ticks, split screen and the
[Dune and Highplains regression cases](LOCAL_PRESENTATION_WORLD_20261216.md#native-memory-and-feedback)
(`cluster-visits` and `geometry-queue`).
The [December 16 pipeline](LOCAL_PREPARATION_PIPELINE_20261216.md#what-can-run-independently)
already overlaps late preparation with gameplay in eligible offline matches.
Record which modes exercise each change and which still use earlier paths.

For each item, link the source and build identities, the measured change
and the matching reference results before checking it off. Compare gameplay
digests, camera endpoints, ordered command bytes, audio and sampled images
at identical inputs and cadence using the
[presentation validator](../tools/validate_local_presentation_world.py).
Measure throughput separately with verification disabled, separating
display-only frames from frames with simulation steps. Follow the
[test storage workflow](TEST_STORAGE.md) for all validation.
