# Complete native replacement checklist

Active goal set 2026-11-08: finish porting every remaining emulated or
statically translated **production** function to faithful native kernels or
native subsystem implementations. This includes campaign, multiplayer,
rendering, audio, UI, loading, and their runtime/platform dependencies.
Original executable execution and translated bodies can remain explicitly
selected reference/oracle tools until their replacements are proved.
All production variants remain in scope, including conditionally selected
MapPack11 owners. The default MCC/TU1.5 route and its qualification cohort do
not establish that legacy compiled paths are offline-only. Record exact image,
CLI/API conditions and unproved dynamic edges in
[the legacy reachability ledger](native_replacement/LEGACY_IMAGE_REACHABILITY.md).

The goal is active. Source acceptance and launcher runtime qualification are
tracked separately. On December 12 the selected Linux engine is
`bin/engine-builds/916beb43cbee4e2cbfe74731268060f2/halo2_native`
(397,378,240 bytes, SHA-256
`bfc0d358da16ed24b08feea6133a94b86d91bb5e9283ca8f1d205f82728ad29d`).
The R30 freeze used the earlier `3b1488c3c6bf486e867d1f3c72125019`
selection (322,317,816 bytes, SHA-256
`494a8c5e2199003fade4bb7a2598d9f715cebf0454f496f485553235625caf4b`).
The native-only and Original-frame gates remain open.

Current work since R24:

- [x] Replace nine translated CRT bodies in the December 12 Linux Release
  source census. The UTF-16 compare and fixed-width copy, unsigned
  quotient-only division, and thread-local random kernels pass physical
  comparisons in TU1.5 and MapPack11. All five changed configured providers
  pass generation and compiler checks. This pass brings the incremental
  count to 8,272.
  [Census and compiler checks](../build/test-results/native-crt-production-20261212/qualification.json),
  [CRT checklist](native_replacement/TODO.md)
- [x] Remove eight more translated bodies through the binary64 classifier,
  UTF-16 length and search, and CRT free tail. The verified incremental
  Linux Release source count is 8,264. The configured CRT free tail has
  two TU1.5 replacements. MapPack11's fixed World dispatcher reaches the
  existing native DeathStartup free owner in the linked original comparison.
  [Binary64 source census](../build/test-results/native-crt-double-category-20261212/configured-census-accounting.json),
  [UTF-16 provider checks](../build/test-results/native-crt-utf16-length-20261212/combined-production-bindings.json),
  [Free provider checks](../build/test-results/native-crt-free-tail-20261212/production-bindings.json)
- [x] Replace four CRT clock and time-import bodies in LiveSupport and
  DeathStartup. Both original-image comparisons and all three compiler
  inputs pass. The incremental source count is 8,260.
  [Clock census](../build/test-results/native-crt-time-20261212/census-delta.json),
  [Original comparison](../build/test-results/native-crt-time-20261212/physical-asan.json)
- [x] Replace four more bodies through the observer-aware stack probe in
  AIFrame, PlayerDeparture and ShadowFrame and the ASCII comparison in
  AIFrame. Both CRT routines match the two original images. AIFrame's
  public locale-gate comparison passes and all six configured stack-probe
  aliases account for zero translated literal sites. The incremental
  Linux Release source count is 8,256.
  [Source census](../build/test-results/native-crt-ascii-compare-20261212/census-delta.json),
  [AIFrame locale gate](../build/test-results/native-crt-ascii-compare-20261212/linked-caller.json),
  [Stack-probe accounting](../build/test-results/native-crt-stack-probe-20261212/alias-accounting.json)
- [x] Replace 12 copies of the bounded byte-copy body. Frozen raw and
  selected compiler inputs pass for all providers, including the three
  legacy ownership modes. The incremental source count is 8,244.
  [Byte-copy census](../build/test-results/native-crt-bounded-string-20261212/census-delta.json),
  [Legacy public ABI proof](../build/test-results/native-crt-bounded-string-20261212/legacy-public.json)
- [x] Replace the locale wrapper in AIFrame and six TU1.5 x87 integer
  conversion bodies. Both build modes compile, and the incremental source
  count at this checkpoint was 8,237.
  [Locale and x87 source census](../build/test-results/native-crt-ftol2-20261212/census-delta.json),
  [x87 production input checks](../build/test-results/native-crt-ftol2-20261212/production-bindings.json)
- [x] Preserve x87 sticky precision on a failed integer store. GCC and
  Clang ASan/UBSan pass 1,104 comparisons per image, including four genuine
  page faults and a throwing observer after a successful store. Both
  compilers also accept the final wrappers in all 12 production inputs.
  [Original and provider fault checks](../build/test-results/native-crt-ftol2-20261212/physical-faults-asan-r3.json),
  [Final wrapper checks](../build/test-results/native-crt-ftol2-20261212/provider-wrapper-recheck.json)
- [x] Replace the reverse byte search in CampaignCompletion. The original
  comparisons pass in both images, including repeated scan prefixes and
  real memory faults. Both frozen compiler modes report zero translated
  sites in the replacement. The incremental source count is 8,236.
  [Original comparison](../build/test-results/native-crt-reverse-byte-search-20261212/physical.json),
  [Reverse-search source census](../build/test-results/native-crt-reverse-byte-search-20261212/census-delta.json)
- [x] Replace the single-byte widening routine in CombatAction. Five
  original page faults exercise the read and write boundaries in each
  reference image. Both frozen compiler modes report zero translated
  sites. The incremental source count is 8,235.
  [Original widening comparison](../build/test-results/native-crt-single-byte-widen-20261212/physical-readonly.json),
  [Widening source census](../build/test-results/native-crt-single-byte-widen-20261212/census-delta.json)
- [x] Replace MapPack11 x87 integer conversion `32909C`. The original
  64-bit spill and ordered split read pass through DeathStartup and all
  four configured caller sites. Configured Release compiles and
  execution accounting pass. The incremental source count is 8,234.
  [Public-provider checks](../build/test-results/native-crt-ftol2-20261212/mappack-provider-r3.json),
  [MapPack11 conversion census](../build/test-results/native-crt-ftol2-20261212/mappack-census-delta.json)
- [x] Replace 92 formatter emission and cleanup sites in LiveSupport.
  Both frozen compiler modes compile the receiving partition and match
  14 original formatter returns through both native entry points. The
  parser has 515 translated sites at this checkpoint, with zero body removals.
  [Frozen production formatter checks](../build/test-results/native-crt-formatter-parser-20261213/production-emission-frozen.json)
- [x] Replace the TU1.5 boot-mode reader in Sound SDK and the CRT short
  sort in CombatAction. The configured providers compile and report zero
  translated sites for both entries. The registered sound-manager test
  and the short-sort original comparisons pass. The incremental source
  count is 8,232.
  [Sound SDK census](../build/test-results/native-sound-boot-mode-reader-20261212/census-delta.json),
  [Short-sort census](../build/test-results/native-crt-short-sort-20261212/census-delta.json)
- [x] Replace the CombatAction and fixed MapPack11 DeathStartup millisecond
  clocks. Each configured route matches 33 original cases in each observer
  mode and reports zero translated sites. The incremental source count is
  8,230 at this checkpoint.
  [Public clock comparisons](../build/test-results/native-millisecond-clock-20261212/production-r2.json),
  [Clock source census](../build/test-results/native-millisecond-clock-20261212/combat-fixed-census-delta.json)
- [x] Replace the LiveSupport millisecond clock. Both generated owning
  partitions compile and both public-entry slices match 33 original
  cases with each observer policy. The exact clock bodies have zero
  translated accounting sites. The incremental source count is 8,229.
  [LiveSupport clock source census](../build/test-results/native-millisecond-clock-20261212/livesupport-census-delta.json)
- [x] Verify both installed formatter stages together. The raw and
  selected LiveSupport partitions compile and the focused parser passes
  14 original cases. The two native stages replace 140 sites, with 467
  translated sites remaining in the parser body.
  [Combined formatter production check](../build/test-results/native-crt-formatter-parser-20261213/production-frame-emission-frozen-r2.json)
- [x] Install the formatter grammar and literal output stages. Both
  LiveSupport partitions compile and match 17 original formatter cases,
  including malformed size, `%I64` and `%I32`, and two-byte locale output.
  Native stages now cover 269 sites. The parser body retains 338 sites.
  [Three-stage formatter production check](../build/test-results/native-crt-formatter-parser-20261213/production-grammar-frame-emission-frozen.json)
- [x] Install and verify both widths of the formatter `%n` count store.
  Both actual LiveSupport partitions compile and match 17 original
  returns across all four native stages. The parser now uses native
  kernels for 281 sites, with 326 converted-input sites remaining.
  [Four-stage formatter production check](../build/test-results/native-crt-formatter-parser-20261213/production-count-grammar-frame-emission-frozen.json)
- [x] Install integer normalization and digit construction in the
  formatter. Both LiveSupport compiler modes match 18 original returns,
  including both integer entries, both continuation addresses and the
  native quotient/remainder call. Native stages cover 366 sites. The
  parser still has 241 translated sites.
  [Five-stage formatter production check](../build/test-results/native-crt-formatter-parser-20261213/production-integer-count-grammar-frame-emission-frozen.json)
- [x] Install floating-point staging in the TU1.5 formatter. Both actual
  receiving partitions compile and match 23 original returns, including
  five using the registered float methods and the real allocation fallback.
  Native stages cover 441 sites and the parser retains 166 translated sites.
  [Floating-point formatter production check](../build/test-results/native-crt-formatter-parser-20261213/production-float-and-parser-stages-frozen-r2.json)
- [x] Install counted text, character finalization and result-length
  handling. Both actual compiler inputs match 25 original returns,
  including narrow and wide descriptors and the null-text fallback.
  The native parser stages cover 477 sites, with 130 translated sites
  remaining.
  [Counted-text formatter production check](../build/test-results/native-crt-formatter-parser-20261213/production-counted-text-and-parser-stages-frozen.json)
- [x] Install the formatter integer radix and argument setup. Both
  actual LiveSupport inputs match 26 complete original cases, including
  hex, octal, pointers and unsigned decimal. The parser now uses native
  kernels for 504 sites, with 103 translated sites remaining.
  [Radix formatter production check](../build/test-results/native-crt-formatter-parser-20261213/production-radix-and-parser-stages-frozen.json)
- [x] Replace all 607 sites of TU1.5 LiveSupport formatter `32D258`.
  Both configured partitions compile and have zero translated parser
  sites. The focused linked comparison matches 27 original returns,
  54 results and 49,564 physical i386 steps. The incremental source count
  is 8,228. Public runtime linkage and MapPack11 registered float routes
  remain open.
  [Complete formatter source check](../build/test-results/native-crt-formatter-parser-20261213/production-full-parser-frozen.json),
  [Formatter source census](../build/test-results/native-crt-formatter-parser-20261213/census-delta.json)
- [x] Run native execution accounting on both complete LiveSupport aliases
  and compile their instrumented parser partitions. Both report zero
  translated parser sites and dynamic instruction forwarders.
  [LiveSupport execution accounting](../build/test-results/native-crt-formatter-parser-20261213/full-parser-accounting-census.json)
- [x] Verify the actual public LiveSupport parser and bounded-output
  entries with a focused link. Both compiler modes match 27 original
  parser returns and 27 bounded-output returns. The bounded-output check
  also covers all 36 wrapper prefixes and two cold float dispatch
  boundaries. Whole World routing and the live UI caller remain open.
  [Public LiveSupport ABI checks](../build/test-results/native-crt-formatter-parser-20261213/production-full-parser-public-frozen-r3.json)
- [x] Replace the 45-site bounded wide formatter wrapper in CombatAction.
  GCC Release and Clang ASan/UBSan each match 172 comparisons per
  original image, including all 45 prefixes and four genuine memory
  faults. Raw and selected CombatAction compile with zero translated
  wrapper sites. The incremental source count is 8,227. The wide parser
  and public ProfileBinding caller remain open.
  [Original comparisons](../build/test-results/native-crt-bounded-wide-formatter-20261212/clang-asan.json),
  [Bounded wide formatter census](../build/test-results/native-crt-bounded-wide-formatter-20261212/census-delta.json)
- [x] Replace four more CombatAction bodies through the wide character
  writer and its character, repeat and span emitters. The two configured
  compiler modes report zero translated sites across these 139 sites.
  The shared native `%n` handler removes 12 more sites from the wide
  parser, leaving 591 sites in that body. The incremental count is 8,223.
  [Original emitter comparisons](../build/test-results/native-crt-wide-output-20261212/sanitized.json),
  [Wide output source census](../build/test-results/native-crt-wide-output-20261212/census-delta.json)
- [x] Verify the bounded wide formatter through the real ProfileBinding
  caller and both direct CombatAction callers. Each compiler mode
  matches 95 original cases, including two real caller faults and six
  `%n` and `%hn` returns. The linked test exercises the native wrapper,
  writer, emitters and count-store stage with the existing flush owners.
  [Public and direct caller checks](../build/test-results/native-crt-wide-profile-binding-20261212/public-and-direct-r4.json)
- [x] Bind the native wide parser frame, counted-text finalization and
  stream flush. Both configured inputs account for zero translated
  sites in the 112-site flush and 507 remaining sites in the parser.
  The incremental source count is 8,222. Actual linked descriptor
  routes remain open.
  [Wide flush and parser census](../build/test-results/native-crt-wide-flush-20261213/census-delta.json)
- [x] Bind wide parser radix, argument collection and digit conversion.
  The two configured compiler inputs preserve both continuation routes.
  The wide parser now has 211 native sites and 392 translated sites.
  [Wide integer original checks](../build/test-results/native-crt-wide-parser-integer-20261213/sanitized.json),
  [Configured wide integer checks](../build/test-results/native-crt-wide-parser-integer-20261213/configured-selected/production.json)
- [x] Bind the wide parser floating-point, grammar and emission stages.
  Both configured modes pass. The wide parser runs 492 sites natively
  and retains 111 sites in conversion and byte-length calculation.
  [Configured wide parser check](../build/test-results/native-crt-wide-parser-grammar-20261213/configured-selected/production.json)
- [x] Replace all 603 translated sites in the TU1.5 wide parser. The
  remaining conversion and byte-length stages pass both original images.
  Both configured aliases compile and report zero translated sites or
  instruction forwarders in `32DB25`. The incremental count is 8,221.
  [Original conversion checks](../build/test-results/native-crt-wide-parser-conversion-20261213/asan-frozen.json),
  [Complete wide parser census](../build/test-results/native-crt-wide-parser-conversion-20261213/census-delta.json)
- [x] Verify the full native wide parser through all three original callers
  and the registered floating-point methods. Both compiler modes match
  191 original cases and 205 cross-owner calls, including 12 live float
  returns and 27 method prefixes.
  [Fully native wide parser caller checks](../build/test-results/native-crt-wide-profile-binding-20261212/public-and-direct-r6-final.json)
- [x] Compile the full accounting-enabled CombatAction object in raw
  and selected mode. Both instrumented inputs have zero literal sites
  or dynamic forwarders at `32DB25`. The raw object also runs the public
  wide formatter in a scoped link and reports one native parser return
  with zero translated executions. The selected-mode retry links the
  identical parser body from the later provider source at `-O0` with the
  current physical-allocation callback owner and confirms the same counters.
  [Configured object checks](../build/test-results/native-crt-wide-parser-accounting-20261213/configured-object-receipt.json),
  [Raw runtime accounting](../build/test-results/native-crt-wide-parser-accounting-20261213/production-r6/raw/combat-action.json),
  [Selected runtime accounting](../build/test-results/native-crt-wide-parser-accounting-20261213/selected-runtime/selected/runtime-counters.json)
- [x] Link the 21,936-file Release snapshot with the complete narrow
  formatter and bounded wide wrapper. All 50 selected multiplayer
  smokes and both campaign startup tests pass. This snapshot precedes
  the complete wide parser.
  [Release and smoke results](../build/test-results/native-replacement-full-formatter-release-20261212/integration.json)
- [x] Run all 50 scripted 4K frame comparisons for the 21,936-file
  snapshot against the launcher-selected engine. All 46 completed
  captures are byte-identical. Both builds stop on Needle (last logged
  tick 11) and Street Sweeper (last logged tick 20) at one and four
  players when the active-camouflage pickup material requires unresolved
  original shader inputs. The first staging attempt omitted the adjacent
  EOS worker. The completed run uses the verified worker and a shader
  path relocation confined to the read-only string.
  [4K frame comparisons](../build/test-results/native-replacement-full-formatter-release-20261212/all-map-frame-parity-adjacent-worker.json)
- [x] Qualify the shared active-camouflage pickup material on Needle and
  Street Sweeper. Both maps select the existing native plasma-shield
  program. The source audit identifies the cooked material instance as the
  missing admission. The adjacent glass material needs its own typed
  color-input proof. The dynamic object scene fails while assembling the
  real model material prior to frame capture. The existing projector
  verifies the same full active-camouflage profile against both owned
  source caches, including its 17 authored curves and bitmap roles. The
  glass profile and both remaining powerup passes qualify as well.
  [Dynamic object material admission](../src/gameplay/objects/source_object_geometry.cpp#L111),
  [Original material owner audit](../build/test-results/native-mcc-camouflage-pickup-20261213/owner-audit.json)
- [ ] Close scripted 4K parity on the four affected map and player
  combinations after material admission.
- [x] Measure bounded frame timing for both builds on Lockout and
  Coagulation at one and four players. All eight runs sampled 60 visible
  frames after warmup, with 4K internal rendering and 1080p presentation.
  Candidate mean frame intervals were 5.43/18.73 ms on Lockout and
  7.24/93.67 ms on Coagulation for one/four players. Reference intervals
  were 5.67/22.13 ms and 13.27/32.04 ms. Other validation overlapped this
  run, so the four-player Coagulation result needs an isolated repeat.
  The test owner removed its scratch.
  [Frame timing samples](../build/test-results/native-replacement-full-formatter-release-20261212/bounded-frame-timing-intervals.json)
- [x] Repeat four-player Coagulation timing after the frame and accounting
  suites finish. Use two runs per build on the same display with alternating
  build order. The two reference runs average 62.10 ms per frame and the
  candidate runs average 53.58 ms. The earlier slowdown did not recur in
  this bounded repeat. The owner removed the extra staged executable and
  all timing scratch.
  [Isolated timing report](../build/test-results/native-replacement-full-formatter-release-20261212/isolated-coagulation-4p-timing.json)
- [x] Build the 21,961-file Release snapshot with execution accounting
  and measure translated calls across all 50 selected multiplayer
  workloads and Armory. This snapshot includes both complete CRT parsers,
  the wide-stream cold records and the divider stack-store correction.
  All 51 workloads produced valid accounting reports, with 242,402,917
  literal statements in 1,770 observed function rows. LiveSupport
  `1E6570` contributes 148,761,293 statements across the matrix.
  The supporting source-qualified queue
  covers 50 workloads. The runtime receipt includes the final four-player
  Zanzibar run, which completed as that collector's source tree was
  removed. The zero-translated-execution gate remains open.
  [Accounting build and runtime measurements](../build/test-results/native-replacement-full-crt-accounting-20261212/accounting-runtime.json),
  [Source-qualified remaining work queue](../build/test-results/native-replacement-full-crt-accounting-20261212/qualified-fallback-queue.json)
- [x] Port the observed Arena CRC table writer at actual TU1.5
  `166AE0` and the fixed MapPack11 DeathStartup writer at `165700`.
  The Arena catalog uses the legacy symbol `165700` for its remapped
  TU1.5 entry. Optimized GCC and Clang and Clang ASan/UBSan match all 23
  original sites and the complete 256-entry table. Both configured modes
  compile with zero translated sites or dynamic forwarders in both
  providers. The incremental count is 8,212.
  [CRC table physical comparison](../build/test-results/native-arena-crc32-table-20261213/physical-final-asan.json),
  [CRC table source census](../build/test-results/native-arena-crc32-table-20261213/census-delta.json)
- [x] Verify the CRC table's linked cold and warm public caller
  `1656A0` with the real compiled Arena and fixed DeathStartup inputs.
  The 48 comparisons match the full checksum and ordered memory
  writes. Cold calls build 256 table entries. Warm calls reuse the
  caller's existing table.
  [Linked CRC caller](../build/test-results/native-arena-crc32-table-20261213/linked-public-final.json)
- [x] Replace the complete Arena and fixed DeathStartup CRC update bodies
  at canonical entry `1656A0`. Both configured modes account for zero
  translated sites or dynamic forwarders in either owner. Linked raw,
  selected and fixed internal startup routes match 294 original-image
  comparisons, including cold initialization, warm reuse and real faults.
  The incremental count is 8,210.
  [CRC update census](../build/test-results/native-arena-crc32-update-20261213/census-delta.json),
  [Linked CRC update comparisons](../build/test-results/native-arena-crc32-update-20261213/linked.json)
- [x] Replace MultiplayerEngines variadic formatter `32A895`. Both
  configured modes compile with zero translated sites and forwarders.
  The unchanged TU1.5 and MapPack11 images match all 36 sites in the
  wrapper, including seven real fault cases per image. The incremental
  count at this step was 8,209.
  [Variadic formatter census](../build/test-results/native-crt-variadic-formatter-20261213/census-delta.json),
  [Original sanitizer comparison](../build/test-results/native-crt-variadic-formatter-20261213/sanitized.json)
- [x] Qualify the variadic formatter through `1562D0` and the actual
  LiveSupport parser and flush bodies in both linked compiler modes.
  The 42 comparisons cover the cold float boundary, parser entry and
  a forced terminator flush. A whole World launch remains separate.
  [Linked variadic caller comparisons](../build/test-results/native-crt-variadic-formatter-20261213/linked-public-r4.json)
- [x] Replace the MapPack11 CRT initialization-lock acquire and release
  wrappers `32A866` and `32A86F` using the existing native lock services.
  Four configured checks account for zero translated sites and forwarders.
  GCC and Clang ASan/UBSan each match 288 original frame comparisons,
  including the real child entry and 16 physical stack-write faults
  across the two images. The incremental count is 8,207.
  [Initialization-lock source census](../build/test-results/native-crt-initialization-lock-20261212/census-delta.json),
  [Original lock-call and fault comparison](../build/test-results/native-crt-initialization-lock-20261212/physical-r2.json)
- [x] Replace the eight actual-address TU1.5 CRC table providers at
  `166AE0`. Each raw and selected compiler input has zero translated
  sites and forwarders. Each mode covers 360 linked comparisons or
  observer checks. The selected fast path was reached in 16 cases. The
  original translated body is available in an explicit test build. The
  incremental count is 8,199.
  [Eight-provider census](../build/test-results/native-tu15-crc32-existing-owners-20261213/census-delta.json),
  [Raw linked checks](../build/test-results/native-tu15-crc32-existing-owners-20261213/raw-native-final/evidence.json),
  [Selected linked checks](../build/test-results/native-tu15-crc32-existing-owners-20261213/selected-native-final/evidence.json)
- [x] Refresh the full configured Release source inventory at 8,199.
  The frozen 21,993-file source produces the same 178 generated providers
  and 222 compiler input aliases. The registered execution-accounting test
  passes. The only changes from the prior ledger snapshot are the eight
  CRC table owners above.
  [Full compiler-input inventory](../build/test-results/native-replacement-configured-refresh-r3-20261212/inventory.json)
- [x] Qualify eight additional TU1.5 CRC update bodies at `166A80`, each
  calling its own native initializer. Both configured modes account
  for zero translated sites and forwarders. Each mode matches 392
  linked original update cases including cold, warm, alias and fault
  cases. After the array destruction wrappers below, the incremental
  count is 8,189.
  [CRC update source census](../build/test-results/native-tu15-crc32-existing-owners-20261213/crc-update-census-delta.json),
  [Raw linked update checks](../build/test-results/native-tu15-crc32-existing-owners-20261213/raw-update-frozen/evidence.json),
  [Selected linked update checks](../build/test-results/native-tu15-crc32-existing-owners-20261213/selected-update-frozen/evidence.json)
- [ ] Qualify the LiveSupport and EffectParticleFrame CRC update
  providers at `166A80` through their World route to the folded Arena
  initializer. The two configured modes retain 29 sites per provider.
  Exact original cold, warm and child-entry comparisons cover eight
  calls from `1888A0` and `22C440`. The native World route still needs
  a matching linked cohort.
  [CRC update route inventory](../build/test-results/native-tu15-crc32-existing-owners-20261213/crc-update-provider-coverage.json),
  [Original outer caller boundaries](../build/test-results/native-tu15-crc32-external-20261213/boundary.json)
- [x] Replace SceneDeviceConstructor's generic CRT array destruction
  wrappers `32CE01` and `32CE49`. Both configured modes remove all
  28 sites and account for zero literal statements or forwarders in
  these bodies. The 828 original-image comparisons cover the real
  destructor on its no-GPU route, exception frame setup and retirement,
  and stack faults. The positive-capacity graphics free and actual
  exception unwinding through `32CDA3` remain open.
  [Array destruction source census](../build/test-results/native-crt-array-destruction-20261213/census-delta.json),
  [Original sanitizer comparison](../build/test-results/native-crt-array-destruction-20261213/sanitized.json)
- [x] Replace the World CRT remaining-array destruction entry `329233`
  (`32CDA3` in TU1.5). Both configured modes account for zero literal
  statements and forwarders at all 14 sites. The 990 original-image
  comparisons cover the real frame children, ordered destructor calls,
  both TU1.5 observer address modes and ten physical faults per image.
  The incremental count is 8,188. Whole World and thrown-exception
  qualification are separate.
  [World array destruction source census](../build/test-results/native-crt-remaining-array-destruction-20261213/census-delta.json),
  [World array destruction sanitizer comparison](../build/test-results/native-crt-remaining-array-destruction-20261213/sanitized.json)
- [x] Qualify the scoped public World cleanup route in both compiler
  modes. The 336 linked comparisons use the native frame helpers and
  the actual SceneDeviceConstructor destructor. The required-owner
  origin `329251`, return `32CDC4` and ECX payload match in both TU1.5
  observer address modes. OS exception unwind and GPU-backed teardown
  remain open.
  [Linked World cleanup comparison](../build/test-results/native-crt-remaining-array-destruction-20261213/linked-public.json)
- [x] Recount the 8,188 translated bodies at this checkpoint from the configured Linux
  Release engine link inputs. The frozen 21,994-file source yields 178
  generated providers and 222 compiler aliases. Every remaining entry
  matches the incremental ledger. The registered accounting component
  passes, the frozen manifest is unchanged, and the disposable owner is
  removed. Current whole-engine execution qualification stays open.
  [Final configured source inventory](../build/test-results/native-replacement-configured-closure-20261212/inventory.json)
- [x] Replace the mapped vehicle runtime stack probe at canonical
  `326AF0` (TU1.5 `32A660`). Both configured modes remove all 27
  translated sites and preserve the vehicle provider's canonical observer
  addresses. GCC and Clang ASan/UBSan each match 332 comparisons across
  both images, including all 27 prefixes and three physical faults per
  image. The incremental count is 8,187.
  [Configured source census](../build/test-results/native-crt-vehicle-stack-probe-20261212/census-delta.json),
  [Original sanitizer comparison](../build/test-results/native-crt-vehicle-stack-probe-20261212/physical-clang-asan.json)
- [x] Verify the linked vehicle probe through the full public provider.
  Both compiler modes match 152 original comparisons across both images.
  The real vehicle caller reaches the original continuation with the correct
  selected return address, callback order, ABI, and stack bytes.
  [Linked vehicle caller comparison](../build/test-results/native-crt-vehicle-stack-probe-20261212/linked-public.json)
- [x] Replace World CRT forward array construction and cleanup at
  canonical `3292F1` and `32933B` (TU1.5 `32CE61` and `32CEAB`).
  Both configured World inputs compile with 30 translated sites removed.
  The 1,530 original-image comparisons cover all prefixes, actual memory
  faults and observer mutation. A further 520 linked comparisons exercise
  the public TU1.5 entries with the existing World constructor and Scene
  destructor. The incremental count is 8,185. OS exception unwind,
  graphics resource release and full-game qualification remain open.
  [Configured source census](../build/test-results/native-crt-array-construction-20261213/census-delta.json),
  [Linked World comparison](../build/test-results/native-crt-array-construction-20261213/linked-public.json)
- [x] Replace the MapPack11 DeathStartup initialization-lock finalizer at
  `32753E`. Both configured modes compile the native wrapper with the
  existing critical-section child. The linked MapPack11 route passes 15
  original comparisons of recursive release, full release and wake behavior.
  The incremental count is 8,184.
  [Configured source and link checks](../build/test-results/native-crt-lock-finalizer-20261213/configured-link.json),
  [Original lock comparisons](../build/test-results/native-crt-lock-finalizer-20261213/installed-physical.json)
- [x] Replace the World CRT allocation retry loop at canonical `32684B`
  (TU1.5 `32A3BB`). Both configured modes remove all 16 translated
  sites. Optimized and sanitizer comparisons cover the original success,
  registered retry, memory fault and external failure boundaries in both
  images. The incremental count is 8,183. The external exception owner
  and OS unwind remain open.
  [Configured allocator census](../build/test-results/native-crt-throwing-allocation-20261213/census-delta.json),
  [Sanitizer comparison](../build/test-results/native-crt-throwing-allocation-20261213/sanitized.json),
  [Linked allocator comparison](../build/test-results/native-crt-throwing-allocation-20261213/linked-public.json)
- [x] Replace the MapPack11 CRT exit-registration status wrapper at
  `327544`. Both configured modes compile with eight translated sites
  removed. Twelve linked public calls match the original registration
  table, actual lock operations and returned ABI. The incremental count
  is 8,182.
  [Configured source proof](../build/test-results/native-crt-exit-registration-20261213/configured-alias-continuity.json),
  [Original linked comparison](../build/test-results/native-crt-exit-registration-20261213/installed-physical.json)
- [x] Replace all eight fixed TU1.5 `33B3AC` virtual allocation wrapper
  bodies. Both Linux Release configurations compile with 152 translated
  sites and the detached references removed. GCC and Clang ASan/UBSan
  each pass 116 original i386 comparisons, including the import and status
  frames, callback mutations and memory faults. The linked transparent
  constructor matches each original fill in both modes with 22,551 ordered
  writes and 196,608 allocation bytes per case. The incremental count
  is 8,174 at this checkpoint.
  [Configured source census](../build/test-results/native-virtual-alloc-wrapper-20261212/census-delta.json),
  [Linked constructor comparison](../build/test-results/native-virtual-alloc-wrapper-20261212/transparent-public.json)
- [x] Replace the CacheStartup language query `33A4A6` and its local
  settings import thunk `2E101C`. Both Linux Release configurations remove
  25 translated sites. The original-image comparisons cover platform
  statuses, both roots, faults and live observer changes. The linked aliases
  also exercise the actual native language service. The incremental count
  is 8,172. Other provider copies of the import thunk remain open.
  [Configured source census](../build/test-results/native-cache-language-20261213/census-delta.json),
  [Linked language service proof](../build/test-results/native-cache-language-20261213/linked-public-r3.json)
- [x] Replace nine constant-return World virtual methods, including
  `9DDC0` and `A0120`, which appear in both campaign and multiplayer
  accounting. Both full World inputs compile with 18 translated sites
  removed. The 432 scoped linked original comparisons preserve the two
  public observation modes and both images. The incremental count is 8,163.
  [Configured World and original comparison](../build/test-results/native-world-constant-queries-20261212/qualification.json)
- [x] Replace the remaining `33785C` virtual allocation wrapper bodies
  in fixed MapPack11 DeathStartup and mixed-image PhysicsPoolStartup.
  Both configured modes remove 38 translated sites. The linked public
  providers match 284 original comparisons, including live observer
  changes and the fixed DeathStartup status and TLS update on failure.
  The incremental count is 8,161.
  [Configured source and link checks](../build/test-results/native-legacy-virtual-alloc-20261213/configured-link.json),
  [Linked original comparison](../build/test-results/native-legacy-virtual-alloc-20261213/installed-physical.json)
- [x] Qualify the two external CRC update callers in the linked World.
  LiveSupport `1F4700` and EffectParticleFrame `22C440` reach the native
  MapWorldSupport initializer through the existing World owner order.
  Cold, warm and observer-interrupted comparisons match the original ABI
  and all ordered stores. Both native `166A80` update bodies record zero
  translated statements in this fixture.
  [Linked World CRC comparison](../build/test-results/native-tu15-crc32-external-20261213/actual-world-r4.json)
- [x] Replace both external `166A80` CRC update copies in the configured
  LiveSupport and EffectParticleFrame owners. Both Linux Release modes
  compile with all 58 translated sites removed. The incremental count
  is 8,159.
  [Configured CRC source census](../build/test-results/native-tu15-crc32-external-20261213/production-census-delta.json)
- [x] Recount 8,159 translated bodies from the current frozen Linux Release
  configuration. The 22,010-file snapshot reproduces all 178 providers and
  222 compiler inputs. Every remaining entry matches the incremental
  ledger, and the registered accounting test passes.
  [Current configured source inventory](../build/test-results/native-replacement-configured-final-20261212/inventory.json)
- [x] Run the frozen Linux Release engine across 15 campaign startup
  windows and 50 four-frame multiplayer smokes. The registered MapPack11
  startup and accounting tests both pass. All 50 multiplayer cases pass
  at one and four players across 25 maps. Ten campaign windows reach
  120 ticks. Accounting is valid for all 65 cases and records
  1,043,428,386 literal statements including startup and teardown.
  This 21,994-file snapshot predates the latest component ports.
  [Frozen runtime matrix](../build/test-results/native-replacement-integrated-20261212/qualification.json),
  [Source-qualified execution queue](../build/test-results/native-replacement-integrated-20261212/qualified-fallback-summary.json)
- [ ] Qualify campaign startup and the native-only gate in the frozen
  engine. The Oracle, Regret, Quarantine Zone and High Charity reach the
  unowned cinematic clone call `BAF4C → BA7E0`. Quarantine Zone also
  reaches vehicle shape creation at `1DD9A0`. The Great Journey reaches
  the unbound `1A3B70` animation reader and missing backing at `48C33C`.
- [x] Replace the production BSP surface visit at TU1.5 LiveSupport
  `1E6570` and fixed MapPack11 DeathStartup `1E1CB0`.
  This routine accounts for 822,099,099 literal statements in the frozen
  matrix. The existing semantic placement kernel has scoped collision
  fixtures. Both original images have a single direct caller. The native
  binding needs to track the caller frame, ordered writes, live projection
  table reads and the selected-image point-to-segment child.
  The unchanged executable comparison covers all 242 visit sites per
  image, 68 normal returns and 120 observer interruptions.
  The native adapter matches all 188 cases in each of three observation
  modes. Both selected public links also match the original callers
  and their actual child boundaries, as do the raw public links.
  Both configurations remove 484 translated sites across two bodies.
  Registered selected accounting passes, and the incremental count is
  8,143.
  [Placement kernel and fixture scope](native_object_factory_tracks/placement.md),
  [Physical original reference](../build/test-results/native-bsp-surface-visit-original-20261212/report.json),
  [Raw public caller comparison](../build/test-results/native-bsp-surface-visit-original-20261212/public-raw.json),
  [Selected public caller comparison](../build/test-results/native-bsp-surface-visit-original-20261212/public-selected.json),
  [Both-image activation accounting](../build/test-results/native-bsp-surface-visit-original-20261212/public-accounting.json),
  [Configured BSP census](../build/test-results/native-bsp-surface-visit-original-20261212/binding-delta.json),
  [Frozen full-provider compilation](../build/test-results/native-bsp-surface-visit-original-20261212/configured.json),
  [Source-qualified accounting](../build/test-results/native-replacement-integrated-20261212/qualified-fallback-summary.json)
- [x] Verify TU1.5 `1E6570` in full-engine campaign and multiplayer
  accounting. All 85,703 activations record zero translated statements.
  [Full-engine execution accounting](../build/test-results/native-replacement-runtime-next-20261212/execution-summary.json)
- [x] Repeat four 4K Original-mode frame checks on the frozen engine.
  Four-player Coagulation and one-player Lockout match the selected
  engine byte for byte. Both engines stop at the same authored
  active-camouflage shader on Needle and Street Sweeper.
  [Frozen frame comparison](../build/test-results/native-replacement-runtime-next-20261212/render-qualified.json)
- [x] Measure two 60-frame Coagulation runs per engine in interleaved
  order at 4K. The mean frame intervals range from 206.7 to 376.0 ms
  for the selected engine and 198.1 to 249.9 ms for the frozen build.
  This was a loaded Xvfb test of the combined changes. Isolated BSP
  timing and the full frame and performance gates remain open.
  [Bounded Coagulation timing](../build/test-results/native-replacement-runtime-next-20261212/render-qualified.json)
- [x] Qualify configured `1E64D0` and `1E1C10`, the native two-dimensional
  BSP sweep callers of the surface visit. Both images match all 52 sites
  and 96 original cases apiece in each of three observer modes under
  GCC and Clang with sanitizers. Both configured modes remove 104
  translated sites across the two bodies.
  [Both-image GCC comparison](../build/test-results/native-bsp-projected-tree-20261212/branch.json),
  [Both-image Clang comparison](../build/test-results/native-bsp-projected-tree-20261212/branch-clang.json),
  [Configured observer and compiler check](../build/test-results/native-bsp-projected-tree-20261212/configured.json)
- [x] Seal the shared `1346C0` RGB unpack and `1349E0` RGB pack owners.
  The frozen configured source has two bodies each in LiveSupport and
  ModelRender and one unpack body in LensDraw. Validate public and
  internal caller routes, x87 status, scratch aliases and observer stops.
  The registered component matches all 216 original RGB returns under
  GCC and under Clang with address and undefined-behavior sanitizers.
  The configured public links match 226 comparisons across both modes,
  including genuine callers, x87 expression prefixes and interruptions
  after stores. All five entries record zero translated statements.
  The incremental count is 8,137.
  [GCC comparison](../build/test-results/native-model-color-20261212/registered/evidence/native-tu15-model-lighting-leaves.json),
  [Clang sanitizer comparison](../build/test-results/native-model-color-20261212/asan/evidence/native-tu15-model-lighting-leaves.json),
  [LensDraw and ModelRender public links](../build/test-results/native-model-color-20261212/public-render-providers.json),
  [LiveSupport public link and compiler checks](../build/test-results/native-model-color-20261212/qualification-live.json),
  [Configured RGB census](../build/test-results/native-model-color-20261212/census-delta.json)
- [ ] Qualify RGB write-fault delivery at the host exception boundary.
  Three unmapped-destination probes reached the original fault. Their
  delivered MXCSR or EFLAGS differed from the provider's boundary state.
- [x] Qualify the mapped object heap-pressure query and statistics child
  in World, DeathWorldScheduler and UnitObjectRuntime. The frozen World
  query `148740` at TU1.5 `149AD0` records 2,740,350 literal statements.
  Both configured Release modes remove six bodies and 228 sites. The
  scoped public links pass 2,580 comparisons across both original images,
  including all four classifications and 50 rejected writes. The
  incremental count is 8,153.
  [Configured heap-pressure parity](../build/test-results/native-object-heap-pressure-20261212/qualification.json),
  [Checkpoint composition regression](../build/test-results/native-object-heap-pressure-20261212/checkpoint-composition.json)
- [x] Qualify the CRT power-of-two, binary64 load and floating-point
  control-word helpers in LiveSupport, AIFrame and CampaignDOFRecipe.
  The configured raw public links match 2,592 comparisons across both
  original images. The selected public links match the same cases under
  Clang with sanitizers. The CampaignDOF caller also matches 336 ordered graphics
  commands for each mode at the CPU boundary. Both configured Release
  modes remove eight bodies and 107 translated sites. The incremental count
  is 8,145.
  [Raw public links](../build/test-results/native-crt-pow-20261213/raw-both-images.json),
  [Selected sanitizer links](../build/test-results/native-crt-pow-20261213/selected-focused-hardware.json),
  [Configured CRT census](../build/test-results/native-crt-pow-20261213/census-delta.json),
  [Frozen compiler and original-image qualification](../build/test-results/native-crt-pow-20261213/qualification-current-guard.json),
  [CampaignDOF caller](../build/test-results/native-crt-pow-20261213/campaign-doF-recipe.json)
- [x] Replace LiveSupport `332030` and the `37CFD1` classifiers in
  LiveSupport and CampaignDOFRecipe. Raw and selected compiler inputs
  remove three translated bodies and 70 sites. The two original images
  pass 4,964 linked comparisons under GCC and Clang with sanitizers.
  These include actual reporter child calls, x87 rounding status and
  observer interruptions. The incremental count is 8,134.
  [Configured CRT census](../build/test-results/native-crt-pow-exception-20261213/census-delta.json)
- [ ] Port and qualify the remaining CRT math exception paths for
  `33216D`, `37CDE8` and `37CE0C`. Establish
  the exception reporters, indirect children and control-word restore
  paths in each configured provider.
- [x] Replay the 65 workloads on the frozen Release engine. All 50
  multiplayer cases and ten campaign windows pass. The same five known
  campaign stops reproduce. All reports have valid accounting. The engine
  executes 823,812,658 fewer translated statements, a 78.95% reduction.
  The replay supplies the launcher package's EOS support files in scratch.
  The selection files and selected executable retain their hashes.
  [Frozen Release build and registered checks](../build/test-results/native-replacement-runtime-next-20261212/cmake/report.json),
  [65-workload replay](../build/test-results/native-replacement-runtime-next-20261212/replay.json)
- [x] Replace the BSP three-dimensional traversal at LiveSupport
  `1E6150` and fixed DeathStartup `1E1890`. The largest remaining entry
  in the replay's 64-workload per-provider ranking accounts for
  17.67 million translated statements. Reuse the native projected-tree
  children and preserve its straddle stack and ordered projection stores.
  The new shared parent matches 1,748 unchanged original comparisons
  across both images and all 260 sites per image. Both configured modes
  compile and report zero translated sites and forwarders in the parent.
  [Source-qualified ranking](../build/test-results/native-replacement-runtime-next-20261212/execution-summary.json),
  [3D traversal physical and configured comparison](../build/test-results/native-bsp-sphere-tree-20261212/combined-qualified.json)
- [x] Replace the two TU1.5 `120FA0` segment/sphere copies in LiveSupport
  and AIFrame. Both modes compile with zero translated sites and forwarders
  and match 1,944 physical original comparisons. These two and both 3D
  bodies remove 672 translated sites. The incremental count is 8,106.
  [Original segment comparison](../build/test-results/native-tu15-segment-sphere-production-20261212/native-aliases.json),
  [Combined compiler and accounting census](../build/test-results/native-bsp-sphere-tree-20261212/combined-qualified.json)
- [ ] Qualify full-engine runtime activation for the two 3D traversal
  parents and the TU1.5 segment child, including transitive native-only
  execution.
- [x] Replace the outer BSP query initialization callers `1E60C0` and
  fixed `1E1800`. Their 840 matched physical comparisons cover all 70
  parent sites and the actual native descendants. Both configured aliases
  pass compiler and zero-site accounting checks. The count is 8,094.
  [Outer BSP caller physical comparison](../build/test-results/native-bsp-sphere-tree-20261212/query-parent-prepared.json),
  [Configured outer BSP callers](../build/test-results/native-bsp-sphere-tree-20261212/query-parent-configured-current.json)
- [x] Replace SceneDeviceConstructor's `B9A70` scenario-placement identity
  query. It represented 7.52 million translated statements in the replay
  ranking. Both configured compiler inputs remove 95 sites and the
  original-image tests pass 804 comparisons across both modes, including
  the four real caller statements. The
  incremental count is 8,116.
  [Configured scenario-placement census](../build/test-results/native-scenario-placement-identity-20261212/census-delta.json),
  [Original caller comparisons](../build/test-results/native-scenario-placement-identity-20261212/physical-callers.json)
- [x] Replace `180C10` in LiveSupport and MapWorldSupport. The LiveSupport
  copy accounted for 9.40 million translated statements in the replay
  ranking. Both configured parent copies remove 862 sites, with zero
  translated sites or forwarders. The final kernel matches 340 physical
  comparisons, 582 original child boundaries across all seven call sites,
  and rejected writes. The earlier configured object proof and final
  strict compilation use identical generated aliases. The count is 8,098.
  [Final physical comparison](../build/test-results/native-bsp-surface-scan-20261212/physical-final.json),
  [Configured census](../build/test-results/native-bsp-surface-scan-20261212/configured.json),
  [Final four-input compiler validation](../build/test-results/native-bsp-surface-scan-20261212/post-binding-final.json)
- [x] Replace both `2439E0` polygon-clipping children of `180C10`. The
  LiveSupport child accounted for 5.03 million translated statements.
  The native implementation matches 404 original comparisons, including
  exact partial repeated word copies and stack probe entry/return frames.
  Both raw and selected configured inputs compile and account for zero
  translated sites and forwarders. The incremental count is 8,089.
  [Polygon clipping physical comparison](../build/test-results/native-bsp-polygon-clip-20261212/physical-final.json),
  [Configured clip and parent accounting](../build/test-results/native-bsp-polygon-clip-20261212/configured.json)
- [x] Qualify `123150`, the projected XYZ publication child of `180C10`,
  in LiveSupport and MapWorldSupport. Four compiler modes pass 448 physical
  comparisons across all 36 source sites. Configured raw and selected
  objects retain zero translated sites and forwarders in both providers.
  This removes two more bodies and brings the incremental count to 8,086.
  [Original projection comparison](../build/test-results/native-bsp-surface-unproject-20261212/physical.json),
  [Configured projection accounting](../build/test-results/native-bsp-surface-unproject-20261212/configured.json)
- [x] Finish original CRT composition for the two `11F910` angle entries.
  Both providers compile with native bodies and zero translated sites in
  both modes. The native CRT arccosine now captures the original FPATAN C1
  flag before the compiler can spill its result. The linked policy-one
  corpus passes 936 comparisons across all 50 angle sites and the genuine
  CRT entry, including both forced second clamp routes. The exact configured
  compiler inputs pass, including the partitioned LiveSupport input.
  This retires two more entries and brings the incremental count to 8,081.
  [Configured angle accounting](../build/test-results/native-normalized-direction-angle-20261212/retry/configured.json),
  [Complete linked angle comparison](../build/test-results/native-normalized-direction-angle-20261212/fpatan-authorized.json)
- [x] Qualify World `303E30` (`307E30` on TU1.5) and its native convex
  extents child. The measured Release replay attributed 504,660 translated
  statements to the 15-site centered parent. The native graph matches
  568 cases per compiler across both original images, including aliased
  bounds, four rounding modes and interrupted accesses. The configured
  inputs report zero translated sites. The subsequent World property
  preparation also compiles the final centered bounds store observer in
  both modes. The incremental count is 8,084.
  [GCC comparison](../build/test-results/native-centered-convex-bounds-20261212/physical.json),
  [Clang sanitizer comparison](../build/test-results/native-centered-convex-bounds-20261212/physical-clang.json),
  [Configured accounting](../build/test-results/native-centered-convex-bounds-20261212/configured.json)
- [x] Replace World body property append `318A90` (`31C5E0` on TU1.5).
  The measured Release replay attributed 1,232,092 translated statements
  to the 35-site parent. The native implementation keeps duplicate-key
  early return, the exact reserve-call frame, and ordered key and value
  publication after reloading the count and backing. The raw and selected
  inputs compile and record zero translated sites and forwarders. The
  physical proof compares 510 cases per compiler across both images, including 16
  original reserve handoffs and 16 original continuations with specified
  returned registers and relocated backing. End-to-end composition with
  genuine allocation in this observed World route remains open. The
  incremental count is 8,083.
  [Original body and reserve handoffs](../build/test-results/native-observed-body-property-20261212/physical.json),
  [Original reserve continuations](../build/test-results/native-observed-body-property-20261212/with-continuation.json),
  [Clang sanitizer comparison](../build/test-results/native-observed-body-property-20261212/with-continuation-clang.json),
  [Configured property accounting](../build/test-results/native-observed-body-property-20261212/configured.json)
- [x] Port the LiveSupport weapon-slot selector `D0390`. The
  measured LiveSupport entries account for 3,474,566 and 4,182,066
  translated statements respectively. The TU1.5 image confirms all 92
  selection sites and its `CFB80` child.
  The LiveSupport selector has a native kernel with 816 Clang sanitizer
  comparisons across all 92 sites, including signed-index interruption.
  The configured check covers the public entry, dispatch and four direct
  callers in raw and selected Release mode. The eligibility child is
  tracked below.
  [Configured selector and weapon graph](../build/test-results/native-weapon-slot-graph-20261212/configured-current/configured.json),
  [Selector differential](../build/test-results/native-weapon-slot-selection-20261212/physical-clang.json),
  [Original sites and measured owners](../build/test-results/native-replacement-weapon-slot-frontier-20261212.json)
- [x] Qualify the native `CFB80` eligibility kernel. GCC and Clang with
  sanitizers each match 402 original-code comparisons across all 81 sites, including the conditional
  `1123B0` child handoff. Its public entry, dispatch and five direct
  callers use the native kernel. Both configured modes contain zero
  translated sites or forwarders. Together with `BA870`, this brings
  the incremental count to 8,075.
  [Weapon eligibility differential](../build/test-results/native-weapon-eligibility-20261212/physical-clang.json),
  [Configured eligibility and physics disconnect](../build/test-results/native-weapon-eligibility-20261212/configured/configured.json)
- [x] Qualify both `D1220` copies. The shared native parent matches
  610 original-code comparisons per compiler across all 103 sites. The cases execute
  the `B7E50`, `D0EF0` and `D0390` children. LiveSupport and CombatAction
  preserve their separate local and dispatch routes. Raw and selected
  compiler inputs pass with zero translated sites and forwarders.
  The incremental count is 8,073.
  [Weapon removal differential](../build/test-results/native-weapon-removal-20261212/physical-clang.json),
  [Configured compiler inputs](../build/test-results/native-weapon-removal-20261212/current/configured.json)
- [x] Qualify the native `1123B0` equip-label wrapper around `1D46A0`.
  The replacement retains the original query symbol scope and resolver
  stack frame. Clang with sanitizers matches 108 original comparisons
  across all 27 sites, including 36 child handoffs and 18 continuations
  with declared child results. Raw and selected compiler checks report
  zero translated sites. The incremental count is 8,071.
  [Equip-label handoffs and continuations](../build/test-results/native-equip-label-match-20261212/physical-continuation-clang.json),
  [Configured compiler inputs](../build/test-results/native-equip-label-match-20261212/configured/configured.json)
- [x] Port World `2EBFE0` (`2EFA90` on TU1.5). It was the highest
  remaining body in the frozen 64-workload ranking after filtering out
  subsequently qualified ports, with 4,290,020 translated statements.
  Both original images have 165 sites, including the recursive call,
  four shape-name lookups and the collision-agent diagnostic formatter.
  The shared registration kernel matches 200 original comparisons under
  Clang sanitizers across both images. All 165 sites are covered, including
  recursion, the shape-name lookups and controlled diagnostic returns.
  Both configured inputs compile with zero translated sites or forwarders.
  The TU1.5 diagnostic adapter matches 84 additional original comparisons
  at the native bounded formatter handoff and return. The MapPack11
  formatter remains a separate required owner.
  The incremental count is 8,072.
  [Grid registration differential](../build/test-results/native-world-manager-grid-20261212/physical-continuation-clang.json),
  [TU1.5 diagnostic adapter](../build/test-results/native-world-manager-grid-20261212/format/physical.json),
  [Configured compiler inputs](../build/test-results/native-world-manager-grid-20261212/final/configured.json)
  [Original World bodies and measured ranking](../build/test-results/native-replacement-world-manager-frontier-20261212/original.json)
- [ ] Port both `182BB0` copies and LiveSupport `FADC0`. The original
  TU1.5 audit pins both routines. The frozen replay measured 3,250,306
  and 2,492,408 translated statements respectively. The two routines have
  eight and 24 call sites. Both `182BB0` owners call the 230-site `180830`
  child, whose `123210` route differs by provider.
  [Original bodies and call sites](../build/test-results/native-replacement-world-manager-frontier-20261212/post-grid.json)
- [x] Qualify the LiveSupport `FC9E0` projectile spin child of `FADC0`.
  The native port preserves the original thresholds, normalized axis,
  per-tick x87 sine and cosine, and all three caller routes. Clang with
  sanitizers matches 166 original-code comparisons across all 69 sites,
  including 29 interrupted cases per callback mode. Both configured modes
  compile with zero translated sites and forwarders. The incremental count
  is 8,053.
  [Projectile spin original-code comparisons](../build/test-results/native-projectile-spin-20261212/physical-clang.json),
  [Projectile spin compiler inputs](../build/test-results/native-projectile-spin-20261212/configured/configured.json)
- [x] Qualify LiveSupport `184C50`, which converts the two resolved conveyor
  coordinates to a surface vector. The native body keeps both `355D0`
  calls, their argument order and the original scalar operation order.
  Clang with sanitizers matches 484 original-code comparisons across all
  62 sites, including lookup failures, both child handoffs, aliased output
  and 48 interrupted accesses per callback mode. Both configured modes
  compile with zero translated sites and forwarders. The incremental count
  is 8,040.
  [Surface vector original-code comparisons](../build/test-results/native-projectile-surface-vector-20261212/physical-interrupted-clang.json),
  [Surface vector compiler inputs](../build/test-results/native-projectile-surface-vector-20261212/configured/configured.json)
- [x] Qualify LiveSupport `FBE40`, the projectile contact effect publisher
  called by `FADC0`. The native body retains the authored intensity clamp,
  hit-object selection, and original four child frames. Clang with sanitizers
  matches 672 original-code comparisons across all 112 sites, including the
  four handoffs and continuations with declared child results. Both configured
  modes compile the native entry with zero translated sites and forwarders.
  The incremental count is 8,042.
  [Projectile contact effect original-code comparisons](../build/test-results/native-projectile-contact-effects-20261212/physical-clang.json),
  [Projectile contact effect compiler inputs](../build/test-results/native-projectile-contact-effects-20261212/configured/configured.json)
- [x] Qualify LiveSupport `BAC00`, the object-relative node lookup called
  by `FADC0` and seven other call sites. The native kernel keeps both
  signed fields and the original 52-byte stride. Clang with sanitizers
  matches 106 original-code comparisons across all 11 sites, including
  signed limits and 18 interrupted reads per mode. Both configured modes
  compile with zero translated sites and forwarders. The incremental count
  is 8,039.
  [Object node original-code comparisons](../build/test-results/native-bac00-object-node-20261212/physical-clang.json),
  [Object node compiler inputs](../build/test-results/native-bac00-object-node-20261212/configured/configured.json)
- [x] Qualify LiveSupport `145200`, the local-space point transform called
  by `FADC0` and the other physics routes. The native body keeps the
  original zero and unit-scale tests, ordered scalar arithmetic and
  publication under overlapping inputs and outputs. Clang with sanitizers
  matches 610 original-code comparisons across all 61 sites, including
  71 interrupted accesses per mode and masked floating-point edge values.
  Both configured modes compile with zero translated sites and forwarders.
  The incremental count is 8,037.
  [Local point original-code comparisons](../build/test-results/native-projectile-local-point-20261212/physical-clang.json),
  [Local point compiler inputs](../build/test-results/native-projectile-local-point-20261212/configured/configured.json)
- [x] Port the LiveSupport `1A8850` spatial marker filter. The frozen
  replay measured 2,070,096 translated statements. The
  native filter matches 430 original comparisons across 98 sites, with
  SSE distance, x87 vertical tolerance and 48 access interruptions. The
  last three sites require a positive retained distance. A separate Clang
  sanitizer comparison supplies the same observed distance to both implementations
  and covers all 101 sites across 432 comparisons. Both configured
  compiler inputs account for zero translated sites and forwarders.
  The incremental count is 8,070.
  [Spatial filter comparison](../build/test-results/native-spatial-marker-filter-20261212/physical.json),
  [Controlled retained-distance comparison](../build/test-results/native-spatial-marker-filter-20261212/physical-observed-clang.json),
  [Configured compiler inputs](../build/test-results/native-spatial-marker-filter-20261212/configured/configured.json)
- [x] Qualify TU1.5 `123210` in LiveSupport, AIFrame and ShadowFrame.
  All three bind the same native implementation with the original observed
  addresses. Raw and selected configured compiler inputs pass with zero
  translated sites and forwarders. The incremental count is 8,067.
  Clang with sanitizers matches 1,376 original-code comparisons across both
  images, including all 31 sites per image, stack aliases and interrupted
  reads and writes.
  [Dominant-axis original-code comparisons](../build/test-results/native-dominant-axis-20261212/physical-clang.json),
  [TU1.5 configured compiler inputs](../build/test-results/native-dominant-axis-20261212/configured/configured.json)
- [x] Qualify the MapPack11 `121F70` dominant-axis production provider.
  Its original body is byte-identical to TU1.5. The shared native kernel
  reports MapPack11 addresses for this entry. Both configured builds pass
  the provider check with zero translated sites and forwarders. The
  incremental count is 8,066.
  [Configured checks across all four providers](../build/test-results/native-dominant-axis-20261212/four-providers/configured.json)
- [x] Qualify the two `180830` projected sweep transform copies. The native
  code preserves the ordered transform copy, axis selection, projected
  coordinates, and final determinant. LiveSupport keeps the direct child
  call at `1808A6` and MapWorldSupport keeps its dispatch. Clang with
  sanitizers matches 588 original-code comparisons across all 230 parent
  sites and 31 child sites, including aliases and 114 interrupted cases per
  callback mode. Both providers compile with zero translated sites and
  forwarders in both configured modes. The incremental count is 8,064.
  [Projected transform original-code comparisons](../build/test-results/native-bsp-projected-transform-20261212/physical-clang.json),
  [Projected transform configured checks](../build/test-results/native-bsp-projected-transform-20261212/configured/configured.json)
- [x] Qualify the two `183AF0` packed-normal entries used by `183C10`.
  The shared native kernel carries the original component clamp,
  truncation correction and signed 11/11/10-bit layout. The two
  providers retain the `183FD8` caller and return word `183FDD`.
  Clang with sanitizers matches 852 original-code comparisons across all
  73 sites, including 138 interrupted cases in each callback mode. Both
  configured providers have zero translated sites and forwarders in both
  modes. The incremental count is 8,062.
  [Packed-normal original-code comparisons](../build/test-results/native-bsp-packed-normal-20261212/physical-clang.json),
  [Packed-normal configured checks](../build/test-results/native-bsp-packed-normal-20261212/configured/configured.json)
- [x] Qualify the two `1839F0` surface contact-chain entries used by
  `183C10`. The shared native body keeps the x87 radius, traversal call,
  authored contact pool, and link allocation in original order. Both
  providers retain their own route to `14D0E0` and `17FF90`. Clang with
  sanitizers matches 40 original-code comparisons across all 71 sites,
  including both child handoffs and declared child outcomes. Both configured
  providers compile with zero translated sites and forwarders in both modes.
  The incremental count is 8,056.
  [Surface contact-chain original-code comparisons](../build/test-results/native-bsp-contact-chain-20261212/physical-clang.json),
  [Surface contact-chain compiler inputs](../build/test-results/native-bsp-contact-chain-20261212/configured/configured.json)
- [x] Qualify both `17FF90` contact duplication entries called by
  `1839F0`. The native kernel copies the source row, restores the allocated
  datum's salt and preserves both driver counters and allocator/insert
  child frames. Clang with sanitizers matches 452 original-code comparisons
  across all 43 sites, including forward and reverse copies, aliasing,
  allocation failure, both original child handoffs and 152 interrupted
  cases per callback mode. Both providers compile with zero translated
  sites and forwarders in both configured modes. The incremental count is
  8,050.
  [Contact duplication original-code comparisons](../build/test-results/native-bsp-contact-clone-20261212/physical-clang.json),
  [Contact duplication compiler inputs](../build/test-results/native-bsp-contact-clone-20261212/configured/configured.json)
- [x] Qualify both `17FC90` contact insertion entries. The native kernel
  initializes the contact links, updates the old head's backlink when
  present, and publishes the new head. The `17FE30` and `17FF90` callers
  retain their original frames. Clang with sanitizers matches 206
  original-code comparisons across all 29 sites, including 49 interrupted
  cases per callback mode. Both providers compile with zero translated
  sites and forwarders in both configured modes. The incremental count is
  8,048.
  [Contact insertion original-code comparisons](../build/test-results/native-bsp-contact-insert-20261212/physical-clang.json),
  [Contact insertion compiler inputs](../build/test-results/native-bsp-contact-insert-20261212/configured/configured.json)
- [x] Qualify both `17FE30` contact creation entries called by `183C10`.
  The native implementation preserves the contact owner record, retention
  counters, random state advancement and the allocation, reclamation and
  insertion frames. Clang with sanitizers matches 634 original-code
  comparisons and all four child frames, including 61 interrupted accesses
  per mode. The masked owner index leaves `17FF64` and `17FF66`
  unreachable. Both providers compile with zero translated sites and
  forwarders in both configured modes. The incremental count is 8,046.
  [Contact creation original-code comparisons](../build/test-results/native-bsp-contact-create-20261212/physical-interrupted-clang.json),
  [Contact creation compiler inputs](../build/test-results/native-bsp-contact-create-20261212/configured/configured.json)
- [x] Qualify both `17FCF0` contact-retention entries used by `17FE30`.
  The native loop scans the original occupancy bitmap, advances the random
  state on eligible rows, and clears retained flags along the linked rows.
  Clang with sanitizers matches 342 original-code comparisons across all 103
  sites, including 159 interrupted cases per mode. Both providers compile
  with zero translated sites and forwarders in both configured modes. The
  incremental count is 8,043.
  [Contact trimming original-code comparisons](../build/test-results/native-bsp-contact-trim-20261212/physical-clang.json),
  [Contact trimming compiler inputs](../build/test-results/native-bsp-contact-trim-20261212/configured/configured.json)
- [x] Qualify the LiveSupport `184A70` instance contact material group lookup.
  Its native body preserves the missing-tag exits, ordered table fill, signed
  material indices and default group writes. Clang with sanitizers matches
  662 original-code comparisons across all 87 sites, including 307
  interrupted cases per callback mode. Both configured modes compile the
  native entry with zero translated sites and forwarders. The incremental
  count is 8,045.
  [Contact material original-code comparisons](../build/test-results/native-contact-material-groups-20261212/physical-clang.json),
  [Contact material compiler inputs](../build/test-results/native-contact-material-groups-20261212/configured/configured.json)
- [x] Qualify both `D6D10` scenario contact vector entries called by `183C10`.
  The native body keeps the three default vector stores and the original
  query and apply frames. Clang with sanitizers matches 56 original-code
  comparisons across all 31 sites, including the missing scenario,
  failed query, output aliasing and both child handoffs. Both providers
  compile with zero translated sites and forwarders in both configured
  modes. The incremental count is 8,032.
  [Scenario vector original-code comparisons](../build/test-results/native-bsp-contact-scenario-vector-20261212/physical-clang.json),
  [Scenario vector compiler inputs](../build/test-results/native-bsp-contact-scenario-vector-20261212/configured/configured.json)
- [x] Qualify the LiveSupport `184B90` material group search called by
  `184920`. The native body keeps both missing-value stores, the signed
  per-object mapping and the selected layer check. Clang with sanitizers
  matches 260 original-code comparisons, including 120 interrupted cases
  per mode. The scan index stays nonnegative when it reaches the match,
  leaving `184C1E` and `184C20` unreachable. Both configured modes compile
  with zero translated sites and forwarders. The incremental count is 8,038.
  [Material group search original-code comparisons](../build/test-results/native-contact-material-search-20261212/physical-clang.json),
  [Material group search compiler inputs](../build/test-results/native-contact-material-search-20261212/configured/configured.json)
- [x] Qualify LiveSupport `134730`, the orientation blend called by
  `183C10`. The native direct and cyclic paths keep the original three
  conversion frames, x87 comparison and ordered scalar products. Clang with
  sanitizers matches 720 original-code comparisons across all 84 sites,
  including both paths, aliasing and all three child handoffs. Both
  configured modes compile with zero translated sites and forwarders.
  The incremental count is 8,036.
  [Orientation blend original-code comparisons](../build/test-results/native-bsp-contact-orientation-blend-20261212/physical-clang.json),
  [Orientation blend compiler inputs](../build/test-results/native-bsp-contact-orientation-blend-20261212/configured/configured.json)
- [x] Qualify the World small array allocator at MapPack11 `313C90` and
  TU1.5 `3177E0`. The native body preserves the thread registration,
  aligned cursor reservation and backing-allocator call. Clang with
  sanitizers matches 44 original-code comparisons across all 49 sites
  in each image. Both configured modes compile with zero translated
  sites and forwarders. The incremental count is 8,041.
  [MapPack11 original](../build/test-results/native-world-small-array-20261212/physical-mappack11-clang.json),
  [TU1.5 original](../build/test-results/native-world-small-array-20261212/physical-tu15-clang.json),
  [World allocator compiler inputs](../build/test-results/native-world-small-array-20261212/configured/configured.json)
- [x] Qualify World shape-pair registration at MapPack11 `2EC2A0` and
  TU1.5 `2EFD50`. The native body keeps ordered rule compaction, optional
  allocation growth and the call into the native grid updater. Clang with
  sanitizers matches 92 original-code comparisons across all 97 sites in
  each image. Both configured modes compile the native entry with zero
  translated sites and forwarders.
  [MapPack11 original](../build/test-results/native-world-shape-pairs-20261212/physical-mappack11-clang.json),
  [TU1.5 original](../build/test-results/native-world-shape-pairs-20261212/physical-tu15-clang.json)
- [x] Qualify World grid range replacement at MapPack11 `2EC3C0` and TU1.5
  `2EFE70`. The native body replays saved rules, compacts matching ranges,
  and rebuilds the affected cells using the original child frames. Clang
  with sanitizers matches 238 original-code comparisons across all 97
  sites in each image. Both entries compile with zero translated sites and
  forwarders in both configured modes. The incremental count is 8,034.
  [MapPack11 original](../build/test-results/native-world-grid-range-20261212/physical-mappack11-clang.json),
  [TU1.5 original](../build/test-results/native-world-grid-range-20261212/physical-tu15-clang.json),
  [Range and shape-pair compiler inputs](../build/test-results/native-world-grid-range-20261212/configured/configured.json)
- [x] Qualify World grid reset at `2EBEE0` / `2EF990` and recursive range
  merge at `2EC230` / `2EFCE0`. The native reset initializes all 1,024
  cells in source order. The native range merge preserves the bitmap
  write and child recursion frame. Clang with sanitizers matches three
  complete grid resets across all 31 sites and 33 merges across all
  36 sites in each original image. The configured raw and selected
  compiler inputs report zero translated sites and forwarders for both
  entries. The incremental count is 8,030.
  [MapPack11 reset](../build/test-results/native-world-grid-helpers-20261212/physical-reset-mappack11-clang.json),
  [TU1.5 reset](../build/test-results/native-world-grid-helpers-20261212/physical-reset-tu15-clang.json),
  [MapPack11 merge](../build/test-results/native-world-grid-helpers-20261212/physical-merge-mappack11-clang.json),
  [TU1.5 merge](../build/test-results/native-world-grid-helpers-20261212/physical-merge-tu15-clang.json),
  [Grid helper compiler inputs](../build/test-results/native-world-grid-helpers-20261212/configured/configured.json)
- [x] Qualify World array growth at `2DF780` / `2E3250`, shared by the
  range and shape-pair registrations. The native body keeps the capacity
  calculation, exact copy length, and all three allocation and copy
  frames. Clang with sanitizers matches 336 comparisons across all 46 sites
  in each original image. The three original child frames use declared
  outcomes for the parent comparisons. Both compiler inputs report zero
  translated sites and forwarders.
  [MapPack11 growth](../build/test-results/native-world-array-growth-20261212/physical-mappack11-clang.json),
  [TU1.5 growth](../build/test-results/native-world-array-growth-20261212/physical-tu15-clang.json),
  [Growth and transfer compiler inputs](../build/test-results/native-world-byte-ops-20261212/configured/configured.json)
- [x] Qualify World byte copy and fill at `2DF360` / `2E2E30` and
  `2DF390` / `2E2E60`. The native entries preserve the direction flag,
  DWORD and byte-tail order, and partial progress at interrupted stores.
  Clang with sanitizers matches 502 original-code comparisons over all
  14 copy sites and 19 fill sites in each image. Both configured compiler
  inputs report zero translated sites and forwarders. The incremental
  count is 8,027.
  [MapPack11 copy](../build/test-results/native-world-byte-ops-20261212/physical-copy-mappack11-clang.json),
  [TU1.5 copy](../build/test-results/native-world-byte-ops-20261212/physical-copy-tu15-clang.json),
  [MapPack11 fill](../build/test-results/native-world-byte-ops-20261212/physical-fill-mappack11-clang.json),
  [TU1.5 fill](../build/test-results/native-world-byte-ops-20261212/physical-fill-tu15-clang.json),
  [Growth and transfer compiler inputs](../build/test-results/native-world-byte-ops-20261212/configured/configured.json)
- [x] Qualify explicit World array reserve at `2DF710` / `2E31E0`.
  The native path preserves the requested capacity, live copy length, both
  allocator calls, and the borrowed-storage path. Clang with sanitizers
  matches 336 original comparisons across all 42 sites in each image,
  including the three child frames with declared outcomes. Both compiler
  inputs report zero translated sites and forwarders. The incremental
  count is 8,026.
  [MapPack11 reserve](../build/test-results/native-world-array-reserve-20261212/physical-mappack11-clang.json),
  [TU1.5 reserve](../build/test-results/native-world-array-reserve-20261212/physical-tu15-clang.json),
  [Reserve compiler inputs](../build/test-results/native-world-array-reserve-20261212/configured/configured.json)
- [x] Run the configured World reserve, growth, and copy routines through
  the composed array ABI suite. All 9,216 comparisons across the three
  providers and two modes pass. For World, 320 additional cases execute
  the original TU1.5 routines with a declared backing allocator. The World
  production routes use the native kernels in both test modes.
  [Configured array ABI suite](../build/test-results/native-world-array-reserve-20261212/array-abi.json)
- [ ] Qualify LiveSupport `306690`, projected box bounds. Preserve the
  ordered SSE operands, both translation rereads, output aliasing, and the
  observable stack and register state at the `306760` caller.
  All 320 original-code comparisons passed. The configured compiler checks
  were canceled when the goal paused.
  [Projected box bounds physical comparisons](../build/test-results/native-projected-box-bounds-20261212/physical.json)
- [ ] Qualify LiveSupport `306760`, the convex bounds caller. Compare the
  original x87 radius addition, spill, child frame, and final publication
  through the native `306690` projection.
  All 356 original-code comparisons passed across the caller and child.
  The configured compiler checks were canceled when the goal paused.
  [Convex bounds graph physical comparisons](../build/test-results/native-convex-box-bounds-frame-20261212/physical.json)
- [ ] Qualify LiveSupport `1D3270`, the Havok record reset. Reuse the native
  factory's ordered stores and preserve the observed scale load, all 56
  writes, and the two direct calls and tail entry.
  The physical comparison was stopped before native verification finished.
- [x] Qualify `D04D0` weapon slot ordinal retrieval at the LiveSupport
  public, dispatch and `EA69F` direct call sites. The native kernel covers
  the absent slot and the signed ordinal in an authored unit record.
  GCC and Clang each match 246 comparisons across all 12 original sites.
  Both configured compiler inputs report zero translated sites and forwarders.
  [Weapon slot ordinal comparison](../build/test-results/native-observed-weapon-slot-20261212/physical-clang.json)
- [x] Qualify the LiveSupport `D7FB0` weapon action selector. The native
  body preserves the signed route bytes, the stock variant bitmask, and
  the `D76C3` caller inside `D75A0`. Clang with sanitizers matches 698
  original-code comparisons across all 26 sites. Both configured modes
  compile with zero translated sites and forwarders. The incremental
  count is 8,061.
  [Weapon action selector original-code comparisons](../build/test-results/native-weapon-action-route-20261212/physical-clang.json),
  [Weapon action selector compiler inputs](../build/test-results/native-weapon-action-route-20261212/configured/configured.json)
- [x] Qualify LiveSupport `120920` and `1447E0`. The native caller
  extracts the two Euler basis rows used by `D75A0`, and the child keeps
  the source's x87 trigonometry, scalar arithmetic and spill order.
  Clang with sanitizers matches 240 original-code comparisons across all
  99 sites, with precision modes, aliases and interruptions represented.
  Both configured modes compile the native entries with zero translated
  sites and forwarders. The incremental count is 8,054.
  [Euler basis original-code comparisons](../build/test-results/native-euler-basis-20261212/physical-checked-store-clang.json),
  [Euler basis compiler inputs](../build/test-results/native-euler-basis-20261212/configured/configured.json)
- [x] Qualify the LiveSupport `D75A0` effect action. The measured replay
  attributes 1,321,876 translated statements to this body. The native
  entry keeps all four original child routes, the special game-mode table,
  and the definition, color and attachment writes. Clang with sanitizers
  matches 238 original-code comparisons across all 157 sites, including
  genuine child handoffs and declared child outcomes. Both configured modes
  compile with zero translated sites and forwarders. The incremental count
  is 8,052.
  [Effect action original-code comparisons](../build/test-results/native-effect-action-20261212/physical-clang.json),
  [Effect action compiler inputs](../build/test-results/native-effect-action-20261212/configured/configured.json)
- [x] Qualify the LiveSupport `D0EF0` weapon slot sequence and `B7E50`
  entity dirty update together. The parent proof matches protected game
  mode, rollover, ordered stores and the original attached-entity call
  frame. The production binder routes the child to the existing native
  entity kernel. A separate physical comparison matches 384 raw and
  selected cases through the full graph, including the active entity
  write. Clang with sanitizers matches the same 384 comparisons across 50
  executable sites. The 4-bit mask makes the `D0F29` sentinel branch
  unreachable with ordinary register state. Both configured compiler inputs
  pass with zero translated sites or forwarders. The four weapon-related
  entries bring the incremental count to 8,077.
  [Parent and child handoff](../build/test-results/native-weapon-slot-sequence-20261212/physical.json),
  [Composed weapon slot update](../build/test-results/native-weapon-slot-graph-20261212/physical-clang.json)
- [x] Qualify the native `180790` edge-to-plane distance child. Its
  native kernel passes 840 original comparisons. Both prepared modes
  compile with zero translated sites or forwarders in LiveSupport and
  MapWorldSupport. The incremental count is 8,113.
  [GCC leaf comparison](../build/test-results/native-bsp-surface-distance-20261212/physical.json),
  [Clang sanitizer leaf comparison](../build/test-results/native-bsp-surface-distance-20261212/physical-clang.json),
  [Configured compiler and census](../build/test-results/native-bsp-surface-distance-20261212/configured.json)
- [x] Replace `14CE30` oriented-plane copies in LiveSupport and AIFrame.
  The shared implementation passes 388 physical comparisons across both
  signs, overlapping reads and writes, and all 37 sites. Both modes
  compile and account for zero translated sites and forwarders in each
  copy. The count is 8,096.
  [Oriented-plane physical comparison](../build/test-results/native-bsp-oriented-plane-20261212/physical-final.json),
  [Configured oriented-plane census](../build/test-results/native-bsp-oriented-plane-20261212/configured.json)
- [x] Replace `14CDB0` packed BSP leaf queries in LiveSupport, AIFrame and
  VehicleEnvironmentState. The full configured public proof matches 1,842
  original comparisons with zero translated statements across 117 replaced
  sites. The original GCC and Clang sanitizer comparison covers all 39
  sites. The incremental count is 8,091.
  [Configured BSP leaf public links](../build/test-results/native-observed-attachment-refresh-20261212/bsp-point-leaf-configured-final.json),
  [BSP leaf physical comparison](../build/test-results/native-observed-attachment-refresh-20261212/bsp-point-leaf-final-sanitized.json)
- [x] Match the complete `11E600` parent and native `14CDB0` child graph
  in 303 physical comparisons, including 50 interrupted cases. The
  registered BSP-leaf suite passes 18,132 cases across `14CDB0` and
  `14CE30`.
  [Composed native graph](../build/test-results/native-observed-attachment-refresh-20261212/bsp-point-leaf-native-closure-direct.json),
  [Registered leaf regression](../build/test-results/native-observed-attachment-refresh-20261212/bsp-point-leaf-registered/report.json)
- [x] Replace the `10F960` scenery lightmap lookup in LiveSupport. The
  authored 12-byte row search matches 488 physical comparisons at all
  70 original sites. Both configured compiler modes pass and record zero
  translated sites and forwarders. The incremental count is 8,088.
  [Original scenery lookup comparison](../build/test-results/native-scenery-lightmap-20261212/physical.json),
  [Configured scenery lookup census](../build/test-results/native-scenery-lightmap-20261212/configured.json)
- [x] Replace the three configured convex extent bodies `1D1C00` in World,
  Contact and VehicleMotion. The shared native kernel matches 2,232 physical
  comparisons against MapPack11 `1D1C00` and TU1.5 `1D64C0`, including
  overlapping output and geometry, masked exceptional SSE inputs and
  interrupted reads and stores. Each raw and selected input compiles and
  reports zero translated sites and forwarders. The incremental count is
  8,110. Full-engine convex activation accounting remains open.
  [GCC and original comparisons](../build/test-results/native-convex-extents-20261212/physical.json),
  [Clang sanitizer comparison](../build/test-results/native-convex-extents-20261212/physical-clang.json),
  [Configured convex extent census](../build/test-results/native-convex-extents-20261212/configured.json)
- [x] Replace `145070` point transforms and `BC330` root-location queries
  in LiveSupport and SandboxSpecial. The four bodies remove 148 translated
  sites. Both public modes in both providers pass 972 transform and 572
  location comparisons with zero translated statements. The incremental
  count is 8,102.
  [LiveSupport public comparison](../build/test-results/native-observed-attachment-refresh-20261212/point-and-root-public-final.json),
  [SandboxSpecial public comparison](../build/test-results/native-observed-attachment-refresh-20261212/point-and-root-public-sandbox.json)
- [x] Replace `11E600` point location in LiveSupport and
  VehicleEnvironmentState. Both modes pass 992 configured public and
  physical comparisons, including genuine `14CDB0` child frames, and
  remove 54 translated parent sites. The incremental count at that
  checkpoint was 8,100. The separate `14CDB0` port is recorded above.
  [LiveSupport proof](../build/test-results/native-observed-attachment-refresh-20261212/location-from-point-live-final.json),
  [VehicleEnvironmentState proof](../build/test-results/native-observed-attachment-refresh-20261212/location-from-point-vehicle.json)
- [x] Recount the 178 configured providers in the new frozen engine.
  They contain 8,138 translated bodies. The incremental ledger adds
  fifty subsequently qualified replacements.
  [Frozen configured census](../build/test-results/native-replacement-runtime-next-20261212/configured-census.json)
- [x] Keep the frame benchmark usable when the renderer omits optional
  thread CPU samples. The parser reports that phase as unavailable and
  still validates frame intervals and dimensions. The regression and a
  short playback run on the launcher-selected engine pass.
  [Selected engine benchmark smoke](../build/test-results/native-replacement-runtime-next-20261212/selected-timing-parser-smoke.json)
- [x] Qualify the MapPack11 SegmentCollision `11FD00` child through the
  existing observed segment/sphere kernel. The original child bytes
  match TU1.5 `120FA0`. Both configurations remove one body and 76 sites.
  The linked public MapPack11 entry and shared TU1.5 kernel pass 1,944
  comparisons, including denied reads and writes and after-store unwinds.
  The incremental count is 8,142.
  [Configured SegmentCollision qualification](../build/test-results/native-mappack-segment-sphere-20261212/qualification.json)
- [x] Verify the native MapPack11 BSP surface visit through the linked
  required `11FD00` SegmentCollision child with both entries accounted.
  All 282 comparisons pass. Each of three observer modes records 83
  native `1E1CB0` visits and 208 native `11FD00` calls with zero
  translated statements, including the observer unwinds.
  [Linked MapPack11 parent and child](../build/test-results/native-bsp-surface-visit-original-20261212/public-mappack-native-child.json)
- [x] Match the native `BA7E0` frame at all 37 parent instruction sites.
  GCC Release and sanitizer runs pass 4,520 comparisons including
  before-instruction and after-store interruptions, full retained banks
  and child entry ABI. Eleven mutations are rejected. The test substitutes
  deterministic ABI stubs for the two children.
  [Disconnect frame proof](../build/test-results/native-disconnect-observed-20261212/observed-and-mutations.json)
- [x] Match the native `BA7E0` graph through `C0F60`, `BBD10`, `C5250`,
  `1D30F0` and `16E8A0` in the unchanged executable comparison. Raw GCC
  and selected Clang sanitizer modes pass 868 comparisons, with 72 full
  returns from the detachment paths, 282 instruction prefixes, and eight
  entries into placement at `C3750`. The retained World now routes the
  authenticated `BAF4C` call to the native disconnect.
  [Compound disconnect comparison](../build/test-results/native-observed-object-disconnect-20261212/qualification.json)
- [x] Match all 73 sites of native `C3750` placement at the original
  callback boundary. The combined attachment corpus passes 636
  comparisons, with 81 normal returns and 144 interrupted prefixes
  across the real spatial unlink and light reconnect call frames.
  [Placement boundary comparison](../build/test-results/native-observed-attachment-refresh-20261212/physical-placement.json)
- [x] Exercise completed placement through the `BA7E0` disconnect. The
  unchanged executable and both native compiler modes match 1,042
  comparisons, including 80 full returns, 353 instruction prefixes and
  71 of the 73 placement sites. The caller's actual zero cleanup argument
  suppresses the other two sites.
  [Compound disconnect and placement](../build/test-results/native-observed-object-disconnect-20261212/placement.json)
- [x] Remove five LiveSupport attachment and disconnect bodies. The
  configured `BA7E0`, `C0F60`, `BBD10`, `C5250` and `C3750` bindings
  remove 246 translated sites. Both Release compiler modes account
  for zero translated sites and forwarders in those bodies.
  [Disconnect compiler inputs](../build/test-results/native-disconnect-observed-20261212/configured.json),
  [Attachment and placement compiler inputs](../build/test-results/native-observed-attachment-refresh-20261212/configured.json)
- [x] Replace TU1.5 `1D30F0`, MapPack11 `1CE830` and UnitObjectRuntime's
  fixed `16D4C0` child. Both compiler modes match 896 original comparisons.
  Their exact aliases match configured compiler and accounting receipts,
  with 162 translated sites removed. The incremental count is 8,118.
  [Complete partition qualification](../build/test-results/native-observed-partition-removal-20261212/qualified.json)
- [x] Seal the two `BBD10` siblings in AIFrame and ShadowFrame. Both
  public aliases match 64 original paths and ten prefixes per provider
  and mode. Accounting records 884 native activations with zero
  translated statements. The incremental count is 8,132.
  [Sibling public links and accounting](../build/test-results/native-observed-attachment-refresh-20261212/siblings.json)
- [x] Replace the original datum-delete bodies in AIFrame,
  EffectParticleFrame and PhysicsPoolStartup. Both configured modes
  contain zero translated sites or forwarders. All 624 linked original
  comparisons pass, including both PhysicsPoolStartup images and the
  canonical store sites. The incremental count is 8,129.
  [Configured datum copies and physical comparisons](../build/test-results/native-observed-datum-copies-20261212/current.json)
- [x] Replace VehicleEnvironmentState datum delete `16E8A0`. Both
  configured compiler modes contain zero translated sites or forwarders.
  The public entries pass 156 original comparisons across all 62 sites.
  The incremental count is 8,128.
  [Configured VehicleEnvironmentState proof](../build/test-results/native-observed-vehicle-datum-20261212/current.json)
- [ ] Replay the five cinematic clone campaign startup failures with
  the native World binding and verify the downstream placement and
  light owners in live campaign execution. The first frozen Release links
  and passes three of four registered tests. World-memory ownership caught
  a duplicate `48C488` decoder allocation already supplied by the renderer.
  The mapping now uses its existing writable owner. The next clean build
  found two missing direct includes in the new 3D BSP header. The header
  has those includes. The third freeze failed at the AIFrame segment
  partitioner, and the corrected segment wrapper passed the same accounted
  partition rule. The fourth build passed the four registered checks and
  replayed all 15 campaign maps. Five reached the native clone guard with
  the wrong retained caller offset. The guard now uses `ESP+0x150`, from
  the original frame reservation and six pushes. Eight physical original
  calls confirm the corrected location. The fifth build linked and three
  registered checks passed. Accounting failed because the old `14CDB0`
  test expected a runtime fallback which the native binding removed.
  The test now uses the current binding and a standalone reference fixture,
  and all 18 focused accounting cases pass. The next frozen run includes
  this test repair and the new inline-sphere bounds bindings.
  [First frozen build and test failure](../build/test-results/native-replacement-campaign-closure-20261212/cmake/tests.log),
  [Second frozen build failure](../build/test-results/native-replacement-campaign-repaired-20261212/qualification.json),
  [Third frozen build failure](../build/test-results/native-replacement-campaign-final-20261212/qualification.json),
  [Fourth frozen campaign replay](../build/test-results/native-replacement-campaign-current-20261212/qualification.json),
  [Original disconnect caller frames](../build/test-results/native-clone-disconnect-caller-20261212/physical.json),
  [Fifth frozen build and test result](../build/test-results/native-replacement-campaign-followup-20261212/cmake/tests.log),
  [Current campaign qualification](../build/test-results/native-replacement-campaign-bounds-20261212/qualification.json)
- [ ] Finish the registered operand-specializer suite against current
  sources. Five focused tests pass for projectile, device, MapWorld, hull
  and lookup bindings. Their source-local checks exercise the reusable
  operand pass. Full canonical CLI checks remain separate, along with
  malformed-source controls and full-suite revalidation.
  [Five focused specializer checks](../build/test-results/native-replacement-specializer-current-20261212/query-scope/checks.log),
  [Earlier full-suite failures](../build/test-results/native-replacement-specializer-20261212/registered.log)
- [x] Replace LiveSupport `C4D30` light reconnect. Its native parent
  matches 948 original comparisons across all 262 sites, including 231
  interrupted prefixes. The comparison measures the 11 child entry
  frames before returning deterministic fixture values. Both modes
  compile with zero translated sites and forwarders in the parent.
  The incremental count is 8,115. Live child composition remains open.
  [Light reconnect physical comparison](../build/test-results/native-observed-attachment-refresh-20261212/light-reconnect-prefixes.json),
  [Configured light reconnect census](../build/test-results/native-observed-attachment-refresh-20261212/configured-light-reconnect.json)
- [x] Replace the `1DD9A0` vehicle shape parent. The configured raw and
  selected LiveSupport objects compile with the native parent and the
  selected accounting removes 162 translated sites. The comparison passes
  328 parent cases and 576 child boundaries through all 162 sites,
  including both constructors and explicit original cleanup inputs.
  The incremental count is 8,117.
  [Configured vehicle shape census](../build/test-results/native-vehicle-shape-refresh-20261212/census-delta.json),
  [Configured selected compiler input](../build/test-results/native-vehicle-shape-refresh-20261212/selected-configured-compile.json),
  [All original parent sites](../build/test-results/native-vehicle-shape-refresh-20261212/physical-all-parent-sites.json)
- [ ] Qualify the live vehicle shape graph in Quarantine Zone and any
  downstream World and Havok children reached by the mission. The fourth
  replay reached `318020`, where the factory lacked the compound-shape
  bounds owner `306170`. The new route uses an aligned factory scratch
  frame and the existing native kernel with recursive native child lookup.
  The campaign matrix recorded 140 native `1DD9A0` activations with zero
  translated statements. Original inline compound construction at
  `20D810` identifies bounds owner `306DE0`. Its native factory kernel
  passes 530 physical comparisons across two compilers. Live factory
  closure remains open.
  [Original compound bounds comparisons](../build/test-results/native-factory-compound-source-20261212/report.json),
  [Inline-sphere bounds physical comparison](../build/test-results/native-factory-inline-sphere-20261212/physical.json)
- [x] Replace LiveSupport `306DE0` at its public and dispatch entries.
  The observed native body matches 344 physical comparisons across 76
  original sites, including nine distinct rejected-write prefixes per
  compiler and observer mode. The kernel preserves the original two
  ordered eight-byte events for each 16-byte output store. Both configured
  inputs compile with zero translated sites and forwarders. The count is
  8,085.
  [Observed inline-sphere bounds comparison](../build/test-results/native-factory-inline-sphere-20261212/observed-physical.json),
  [Configured inline-sphere bounds accounting](../build/test-results/native-factory-inline-sphere-20261212/observed-configured.json)
- [ ] Replay The Great Journey with the World animation provider bound
  to `device_set_position_track` and the missing read-only decoder words
  mounted. The script host regression passes. The two root-decoder
  triples in each format row are authenticated against the original
  TU1.5 image. Full campaign startup and actual decoder child coverage
  remain open.
- [x] Verify cold animation table ownership and legacy checkpoint admission
  in the compiled data owners. Formats zero and two have their immutable
  words, while the alternate format-eight triple retains its renderer
  owner and write policy. Both the registered cold data test and focused
  older-checkpoint check pass.
  [Registered cold data validation](../build/test-results/native-decoder-cold-20261212/cmake/report.json),
  [Decoder checkpoint comparison](../build/test-results/native-decoder-cold-20261212/focused.json)
  [Native campaign script host test](../build/test-results/native-device-position-track-20261212/host-test/report.json)
- [x] Compare bounded 4K Original-mode frames of the frozen diagnostic
  build and the selected engine at tick 60. Coagulation at four players
  and Lockout at one player match byte for byte. Both engines stop before
  capture on the authored active-camouflage shader in Needle and Street
  Sweeper. The candidate used its own frozen shader bank with the compiled
  directory literal relocated in an owned scratch copy.
  [4K engine regression comparison](../build/test-results/native-replacement-integrated-20261212/frozen-rendered-frame-comparison-r2.json)
- [x] Restore the three active-camouflage powerup materials used by Needle
  and Street Sweeper. Each MCC material now projects its complete authored
  parameter banks into the authenticated TU1.5 template. The glass bank
  preserves the original order of its middle two color roles. The export
  check authenticates all 100 profiles with 97 existing profiles identical.
  A component link with the updated projector prepares all six map/material
  pairs through the normal dynamic material entry. The rendered gate is
  separate.
  [Source profile qualification](../build/test-results/native-camouflage-material-admission-20261212/profile-source.json),
  [Material admission on both maps](../build/test-results/native-camouflage-material-admission-20261212/current-profile.json)
- [x] Render Needle and Street Sweeper in Original mode at one and four
  players. The profile relink captures Street Sweeper at tick 60 at both
  player counts. Needle now advances past camouflage and exposed
  `needler_ammo_glow`. The source-authenticated Dune plasma-alpha program
  and original authored material are in the 101-profile registry. The
  follow-up material relink captures Needle at tick 60 at both player
  counts. The selected engine stops before capture on all four cases,
  leaving the pixel comparison open.
  [Street Sweeper 4K captures](../build/test-results/native-camouflage-material-admission-20261212/older-frame/frame-regression.json),
  [Needler ammo source qualification](../build/test-results/native-camouflage-material-admission-20261212/ammo/profile-source.json),
  [Needle 4K captures](../build/test-results/native-camouflage-material-admission-20261212/ammo/frame/frame-regression.json)
- [x] Clear the campaign clone physics disconnect at `BB51D → BA870` and
  its conditional `1D9510` component-removal child. The campaign replay
  validates accounting for all 15 cases. The five previously affected
  windows now advance through the disconnect call. Quarantine Zone also
  advances through transformed factory bounds at `2E8870`.
  The `318020` factory route now calls the existing native bounds kernel and
  borrows 64 aligned scratch bytes across child calls. The Release compile
  passes. The `BA870` native parent matches 126 original comparisons,
  including 27 component-removal handoffs. Four original cinematic callers
  confirm the retained stack frame. Both configured LiveSupport inputs
  contain zero translated sites in the parent. The frozen Release build
  includes the World route to the typed Havok removal kernel, passes all
  four registered tests and reaches tick 120 without faults in 13 missions.
  The generic LiveSupport `1D9510` route has its own qualification below.
  [Campaign diagnostics](../build/test-results/native-replacement-campaign-bounds-20261212/authorized/replay.json),
  [Factory compiler result](../build/test-results/native-factory-transformed-bounds-20261212/compile.log),
  [Disconnect differential](../build/test-results/native-clone-physics-disconnect-20261212/physical.json),
  [Original cinematic stack](../build/test-results/native-clone-physics-disconnect-20261212/caller.json),
  [New campaign build and replay](../build/test-results/native-replacement-campaign-disconnect-20261212/qualification.json)
- [x] Replay the cinematic clone attachment refresh at `BB802 → C0F60`.
  The source route checks
  the original caller and five arguments before invoking the native
  LiveSupport attachment refresh and checks its callee stack cleanup.
  The Oracle and The Great Journey both reach tick 120 without script
  faults. The latest frozen Release replay supplies valid accounting for
  all 15 windows, and all 15 reach tick 120 without script faults. It
  records 87,813,872 translated statements and passes all four registered
  tests. The launcher selection and engine hashes match their pre-run values.
  [Campaign attachment refresh replay](../build/test-results/native-replacement-campaign-refresh-20261212/qualification.json),
  [Registered tests](../build/test-results/native-replacement-campaign-refresh-20261212/cmake/tests.log)
- [ ] Replay all 65 measured workload windows with the contact and effect
  kernels in one frozen Release build. Record the remaining translated
  statement totals by source and function, together with native contact
  activations and the campaign results. Use this matrix to update the
  execution priority for `182BB0`, `FADC0`, `1D5320` and `183C10`.
  All four registered tests, 15 campaign startup windows, and 30 multiplayer
  smoke cases passed with valid accounting before the goal paused. The
  completed windows recorded 114,338,072 translated statements, including
  85,279,786 in campaign. Twenty multiplayer cases remain for this replay.
  [Frozen Release build and replay](../build/test-results/native-replacement-contact-matrix-20261212/qualification.json)
- [x] Qualify the generic LiveSupport `1D9510` physics component removal body.
  The authenticated TU1.5 body has 218 sites and 11 child call sites.
  The shared native kernel preserves the constraint list, entity and
  listener removal, attached-object wake, allocation release and phantom
  removal. The production entry retains the existing child owners. Clang
  with sanitizers matches 116 original-code comparisons across all 218
  sites, including all 11 genuine child handoffs and continuations with
  declared child outcomes. Both configured modes compile with zero
  translated parent sites and forwarders. The incremental count is 8,060.
  [Component removal original-code comparisons](../build/test-results/native-component-removal-20261212/physical-clang.json),
  [Component removal compiler inputs](../build/test-results/native-component-removal-20261212/configured/configured.json)
- [x] Qualify the `315D60` and `315DA0` listener removals called by
  `1D9510`. The shared native implementation preserves the two array
  offsets, the search and the original sentinel write when the listener
  is absent. Clang with sanitizers matches 304 original-code comparisons
  across all 25 sites of each entry, including interrupted accesses.
  Both configured modes compile the native entries with zero translated
  sites and forwarders. The incremental count is 8,058.
  [Listener-removal original-code comparisons](../build/test-results/native-component-listener-removal-20261212/physical-clang.json),
  [Listener-removal compiler inputs](../build/test-results/native-component-listener-removal-20261212/configured/configured.json)
- [x] Measure bounded 4K Original-mode timing on Coagulation at four
  players. Two runs per engine each provide 60 measured frames after
  30 warmup frames. Mean frame intervals are 144.3 ms for the selected
  engine and 136.5 ms for the frozen diagnostic build on the same Xvfb
  display. The benchmark parser rejected an empty optional host CPU
  metric, so the report validates the complete frame timing columns
  directly. The full performance gate stays open.
  [4K diagnostic timing](../build/test-results/native-replacement-integrated-20261212/frozen-render-timing-summary.json)
- [x] Qualify the native low 64-bit CRT multiply at the configured
  multiplayer entry `32ACD0`. The component matches 134 original returns
  and 130 interruption cases per image in each callback mode, covering
  all 19 sites. Both configured inputs compile and account for zero
  translated sites and dynamic forwarders. The incremental count is 8,220.
  [Physical multiply comparison](../build/test-results/native-crt-multiply-low-20261212/physical-asan.json),
  [Multiply census](../build/test-results/native-crt-multiply-low-20261212/census-delta.json)
- [x] Qualify all three configured owners of the shared CRT quicksort
  `32B560`. GCC and Clang Release and Clang ASan/UBSan pass all 231 sites
  against both original images, with real comparators and seven genuine
  page faults per image. CombatAction, LevelHandles and AIFrame build in
  both compiler modes. Each input accounts for zero translated sites in
  the quicksort body. The incremental count is 8,217.
  [Private quicksort comparison](../build/test-results/native-crt-quick-sort-20261213/physical.json),
  [Quicksort sanitizers](../build/test-results/native-crt-quick-sort-20261213/sanitized.json),
  [Quicksort production census](../build/test-results/native-crt-quick-sort-20261213/census-delta.json)
- [x] Qualify the live short and long quicksort routes with the original
  AIFrame and LevelHandles comparators. The signed row comparator
  `26CF00` passes 948 physical comparisons across the two images, including
  real read and caller stack-write faults. The LevelHandles `1A61E0`
  comparator and `1A5E30` row lookup match 1,644 original comparisons
  across both images. In a scoped link, the real Coagulation World
  starts, runs all three directly and sorts both 12-row sets. It retains
  every row identity and executes 100 nested original lookup frames.
  [Signed row comparator proof](../build/test-results/native-crt-signed-row-comparator-20261213/sanitized.json),
  [LevelHandles comparator and lookup proof](../build/test-results/native-level-handle-comparator-20261213/sanitized.json),
  [Public World quicksort routes](../build/test-results/native-crt-quick-sort-20261213/world-public-r7-report.json)
- [x] Port LevelHandles' separate fixed-DWORD binary search
  `140850` and the three-site comparator `1A6010`. The original
  MapPack11 counterparts are `13F4E0` and `19FD60`. GCC, Clang and
  Clang ASan/UBSan match both images, including all 44 sites, six live
  mutations and 11 physical faults per image.
  [Fixed-DWORD search and comparator proof](../build/test-results/native-dword-binary-search-20261213/sanitized.json)
- [x] Qualify the fixed-DWORD binary search and comparator through the
  registered TU1.5 World routes. The live World matches five public
  returns and ten ordered comparator frames from unchanged i386,
  including empty, first, duplicate, last and missing keys.
  [Public World binary search](../build/test-results/native-crt-quick-sort-20261213/world-public-binary-search-report.json)
- [x] Qualify the complete LevelHandles `1A6020` caller with populated
  source-layout rows. The prepared Coagulation World builds the real
  campaign pool and calls the original entry through `1A59D0`. The
  fixture matches four ordered inserts, four searches, six comparator
  return stores and two co-op marks. Campaign mission loading remains
  a separate gate.
  [Public LevelHandles caller](../build/test-results/native-crt-quick-sort-20261213/world-public-campaign-level-handles-report.json)
- [x] Qualify the configured native signed quotient at
  MultiplayerEngines `32AE70`. The two-image sanitizer comparison passes
  all 70 sites, the signed overflow result and three real divide-fault
  cases per image. Both configured inputs compile and have zero translated
  sites and dynamic forwarders. The incremental count is 8,216.
  [Original signed-quotient comparison](../build/test-results/native-crt-signed-divide-20261212/physical-asan.json),
  [Signed quotient source census](../build/test-results/native-crt-signed-divide-20261212/census-delta.json)
- [x] Verify stack-write fault behavior for the CRT multiply, signed
  quotient, unsigned quotient and quotient/remainder entries. Both images
  match on unmapped and cross-page writes and on an observer-redirected
  successful store. The unsigned quotient now uses the same fault-safe
  push as the other arithmetic leaves.
  [Multiply fault checks](../build/test-results/native-crt-divide-stack-20261213/faults-multiply-low.json),
  [Signed quotient fault checks](../build/test-results/native-crt-divide-stack-20261213/faults-signed-quotient.json),
  [Unsigned quotient fault checks](../build/test-results/native-crt-divide-stack-20261213/faults-quotient-only.json),
  [Quotient/remainder fault checks](../build/test-results/native-crt-divide-stack-20261213/faults-quotient-remainder.json)
- [x] Replace the 16-site lock cleanup at MapPack11 DeathStartup
  `32D045`. The original matches in both images, including entry into
  the free child and continuation with a declared child result. Both
  configured inputs account for zero translated sites. The incremental
  count is 8,215. The actual heap-owner startup-failure test stays open.
  [Original cleanup comparison](../build/test-results/native-crt-lock-cleanup-20261212/physical-asan-r2.json),
  [Lock cleanup source census](../build/test-results/native-crt-lock-cleanup-20261212/census-delta.json)
- [x] Replace MultiplayerEngines substring search `32B8C0` and its
  internal single-byte tail. Both configured inputs compile and have
  zero translated sites. The original comparisons cover all 153 sites
  in both images, with 6,288 optimized and sanitizer comparisons. The
  incremental count is 8,214.
  [Substring original comparison](../build/test-results/native-crt-substring-search-20261213/sanitized.json),
  [Substring source census](../build/test-results/native-crt-substring-search-20261213/census-delta.json)
- [x] Identify the original MapPack11 floating-point registration,
  constructor, cold cells and registered method targets. The audited
  multiplayer startup skips the constructor and originally sent both
  narrow callers through the four-format compatibility handler.
  [MapPack11 registration and routing audit](../build/test-results/native-crt-mappack11-float-registration-20261213/audit.json)
- [x] Qualify the standalone native MapPack11 CRT registrations
  `329050` and constructor `329088`. GCC Release and Clang ASan/UBSan
  each match 61 original cases. They cover all 14 sites, five real faults
  and the continuation after the genuine nonzero FP initializer.
  [Registration and constructor proof](../build/test-results/native-crt-mappack11-float-registration-20261213/clang-asan-ubsan.json)
- [x] Qualify MapPack11 decimal insertion `32DEF5`, fractional trimming
  `32DF4D` and the sign test `32DF98` in the existing shared native
  formatter kernels. Each compiler passes 180 comparisons per image
  including the genuine character routines.
  [MapPack11 native method tests](../build/test-results/native-crt-mappack11-float-registration-20261213/methods-clang-asan-ubsan.json)
- [x] Qualify the standalone MapPack11 default formatter `32E2A0` and
  its alias. Both compiler runs match 124 completed calls and 45
  prefixes per image through the original numeric child chain and
  native memmove. The corpus visits 968 of the 1,055 formatter sites.
  Nested edge coverage and installed startup admission remain open.
  [Default formatter comparison](../build/test-results/native-crt-mappack11-float-registration-20261213/default-clang-asan-ubsan.json)
- [x] Qualify the standalone MapPack11 parse/encode method `32DFB2`.
  GCC and Clang ASan/UBSan each match 148 completed calls and 48
  entry prefixes per image, including the original binary32 and binary64
  outputs. The fixtures reach 1,137 of the 1,226 parse/encode sites.
  Additional nested edges and installed startup admission remain open.
  [MapPack11 parse/encode comparison](../build/test-results/native-crt-mappack11-float-registration-20261213/parse-clang-asan-ubsan.json)
- [x] Qualify the complete optional MapPack11 constructor initializer
  `32B1F3` through its original x87 control sequence. GCC and Clang
  ASan/UBSan each match 260 cases, including all 154 initializer and
  registration sites, 36 full nonzero constructor returns and five
  physical stack faults. Same-image formatter callers and installed
  startup routing remain open.
  [Optional constructor initializer](../build/test-results/native-crt-mappack11-float-registration-20261213/initializer-clang-asan-ubsan.json)
- [ ] Qualify every production route for the MapPack11 narrow parser `3296E8` and public
  wrapper `327F10`. The original control-flow audit pairs all 607 sites.
  GCC Release and Clang ASan/UBSan each match 25 original returns per
  image and reach 561 sites with live registered methods. The private
  heap and scoped public proofs below cover further routes.
  [Original parser operand audit](../build/test-results/native-crt-mappack11-float-registration-20261213/narrow-parser-static-audit.json),
  [Private narrow parser comparison](../build/test-results/native-crt-mappack11-float-registration-20261213/narrow-parser-clang-asan-ubsan.json)
- [x] Exercise the MapPack11 parser's heap-backed precision path through
  actual release and the bounded wrapper in a private composition. The
  GCC and Clang ASan/UBSan each match 77 cases per image, including 69 complete
  returns, 38 genuine flush calls and two completed native heap frees.
  The configured compatibility handler is still tracked separately.
  [Heap branch comparison](../build/test-results/native-crt-mappack11-float-registration-20261213/narrow-parser-heap-clang-asan-ubsan.json),
  [Original wrapper and flush audit](../build/test-results/native-crt-mappack11-float-registration-20261213/narrow-wrapper-heap-static-audit.json),
  [Bounded wrapper, flush and release proof](../build/test-results/native-crt-mappack11-float-registration-20261213/narrow-wrapper-clang-asan-ubsan.json)
- [x] Exercise the isolated MapPack11 bounded formatter adapter in raw
  and literal modes. GCC matches 77 comparisons in each mode. The guarded
  constructor accepts the original pointer at `469448` and six cold cells.
  GCC and Clang each match 262 original-image cases, covering both
  constructor branches and their ordered registration stores.
  [Adapter comparison](../build/test-results/native-crt-mappack11-float-registration-20261213/narrow-wrapper-compose-gcc.json),
  [Guarded constructor comparison](../build/test-results/native-crt-mappack11-float-registration-20261213/guarded-registration-clang.json)
- [x] Replay the two original MapPack11 startup caller frames at `11E0FF`
  and `1C7EAD`. GCC and Clang each match 22 cases through the wrapper,
  including the cold integer/string cases and two floating-point cases
  with the registered table. This compares the caller templates in isolation.
  [Original caller-frame comparison](../build/test-results/native-crt-mappack11-float-registration-20261213/narrow-wrapper-fixed-callers-clang.json)
- [x] Qualify native routing for the two authenticated MapPack11 startup
  calls at `11E0FF` and `1C7EAD`. The linked DeathStartup adapter matches
  28 complete original calls, including 18 cold calls and eight cases
  at or near the buffer limit. This replaces a host-format shim for the
  two qualified routes and changes no translated-body count.
  [Linked startup owner and truncation proof](../build/test-results/native-crt-mappack11-float-registration-20261213/startup-owner-linked-final-r2.json)
- [x] Run the original MapPack11 startup-file fixture with fresh configured
  DeathStartup, dispatcher, runtime-memory and image-loader objects.
  The scoped link matches 1,052,864 ordered stores, 52,655,544 final-bank
  bytes, two actual 4,239,360-byte save files and native worker stop/join.
  The earlier mixed-object link failed during shutdown. The fresh
  DeathStartup objects resolve that failure in the same fixture.
  [Qualified startup-file fixture](../build/test-results/native-crt-mappack11-float-registration-20261213/startup-official-fixture-fresh-generated-link.json),
  [Earlier mixed-link diagnostic](../build/test-results/native-crt-mappack11-float-registration-20261213/startup-official-fixture-scoped-link-diagnosis.json)
- [ ] Qualify the clean whole MapPack11 runtime and installed registration.
  The broader wrapper's heap join `329AE3 → 3293A6`, return `329AE8`,
  and release through `32B221` remain open. General narrow and wide
  parser admission stays open. The separate clean CMake build was stopped
  after the scoped startup-file fixture passed. Its CTest did not run.
  [Shared-bank precision ownership audit](../build/test-results/native-crt-mappack11-float-registration-20261213/startup-owner-allocation-gap-audit.json),
  [Clean build status](../build/test-results/native-crt-mappack11-float-registration-20261213/configured-startup/report.json)
- [x] Link the December 12 frozen Linux Release engine and pass all four
  bounded Lockout and Coagulation smoke cases at one and four local
  players. The source manifest survived the build unchanged. The owner
  removed the engine and test tree after qualification. This snapshot
  precedes the later ports and was kept private.
  [Frozen engine and smoke report](../build/test-results/native-replacement-crt-release-retry-20261212/integration.json)
- [x] Build the next Linux Release snapshot and pass all 50 smokes on
  the 25 selected maps at one and four players. Armory startup and
  rendered Introduction pass. Scripted 4K Lockout and Coagulation frames
  match the selected engine byte-for-byte in all four cases. The build
  includes 281 native formatter sites, and both launcher selections
  retain their original hashes.
  [Frozen engine and all map smoke results](../build/test-results/native-replacement-current-release-20261212/integration.json),
  [Scripted frame hash comparison](../build/test-results/native-replacement-current-release-20261212/bounded-frame-parity.json)
- [x] Run the 120-tick campaign startup survey across all 15 prepared
  campaign maps on the launcher-selected runtime. Ten complete without
  a script fault. The Oracle, Regret and High Charity complete the window
  with the common weapon-clone script fault. Quarantine Zone stops at
  tick 67 and The Great Journey stops at tick 0.
  [Campaign startup matrix](../build/test-results/native-replacement-campaign-stock-20261212/startup-matrix.json)
- [ ] Close the five campaign startup failures, then verify mission
  progression, scripted transitions, co-op and rendered frames in a
  qualified current build. The exact faults are `BAF4C → BA7E0` weapon
  clone in `04b_floodlab`, `05b_deltatowers`, `06b_floodzone` and
  `07b_forerunnership`, shape construction `1DD9A0` in `06b_floodzone`,
  and resource read `1A3B70` and missing `48C33C` backing in `08b_deltacontrol`.
- [x] Trace the common `BAF4C → BA7E0` failure through the current
  cinematic clone caller and World provider. The existing World ABI
  reaches native detach and partition removal for its admitted mode.
  The clone caller can supply a live store observer, which triggers
  the World provider's retained translation. Directly wiring that provider
  would leave a translated production route. The checklist keeps the
  observer-aware native call and campaign rerun open.
  The clone child returns to `BAF51` with the outer `13F059` return
  at stack offset `0x158`. The required `C0F60` call at `BA80B`
  always reaches `BBD10` in this mode. Its other detach calls depend
  on authored data. The partition child `1D30F0` runs at `BA829`.
  [Campaign disconnect route audit](../build/test-results/native-crt-mappack11-float-registration-20261213/campaign-disconnect-route-audit.json)
- [x] Install hull initialization `313560` after exact original/retained/private source checks, registered 4/4 and independent Clang; private all 14 feedback modes and eight controls pass. Final installed 8/9 and independent Clang passed within scope; full catalog timed out at 1,500 seconds without an assertion failure. Supplemental full catalog passes in 1,853.98 seconds on its later exact source with unchanged Init context; both owners removed.
- [x] Install translation interpolation `2962F0` in the two exact source owners after both-compiler proof, including a known include placement that preserves hull initialization. Combined installed closure is recorded below.
- [x] Install the actual Primary hull line `3136A0` and sampler `313300` defaults and shared public value facades. Both independently qualified raw, retained and value domains, with exact whole source and unchanged sibling owners. All eight installed owner tests, the real selector, operand integration and the independent GCC routes have passed; the frozen full catalog check remains in progress. Receipts: `native-solver-hull-line-sample-bound-official-20261110/`.
- [x] Qualify the private hull facet minimum `3131B0` physical and value views under both sanitizer compilers. All 76 original sites, 96 complete physical calls and 1,998 full pre-I/O packets per compiler pass. Two private tests are registered; retained-source defect qualification and installed binding remain open. See `native_replacement/3131b0_solver_hull_minimum.md`.

- [x] Install and validate Zero/Box defaults and public DATA reuse; combined registered 8/8 plus independent Clang.
- [x] Install packed rotation in its three exact owners; registered 6/6 plus independent Clang and catalog checks.
- [x] Reuse the object-body kernel in public storage/creation; registered 2/2 plus independent Clang.
- [x] Qualify the private object-body source transport; registered 2/2, both sanitizer compilers and five defects each.
- [x] Regenerate exact UnitView contexts and compile the private routing candidate; 16 whole C++ checks and 56 context refusals.
- [x] Execute the private prepared routing candidate with both sanitizer compilers; 13,688 default calls, 512 normal calls with zero retained statements, 4,008 exact handoffs and 24 untouched refusals per compiler.
- [x] Reject four compiled owner/guard defects per compiler and install the first exact UnitView route; final registered 9/9 plus independent Clang pass.
- [x] Preserve retained store observer selection when Memory installs an observer mid-write; authentic counterexample, affected 7/7 and independent Clang pass.
- [x] Bind the second exact object-material lookup helper; registered 3/3 plus independent Clang, context/relocation and catalog checks pass.
- [x] Install the callback-free Arena initializer; official 8/8, independent Clang and both real public bootstrap variants pass; permanent public regression 1/1 passes.
- [x] Qualify the private callback-bearing Arena route through the real public World constructor: all seven native/reference policy pairs pass ABI, file, worker, cursor and guard invariants with genuine children. Preserve measured bank/trace variation; owned runtime/tree are removed. Closure: `native-arena-public-world-continuation-closure-20261110/report.json`.
- [x] Cover the five remaining Arena child-return/backing-publication revocation boundaries with genuine children under both sanitizer compilers; all 28 authenticated continuation labels now have positive coverage. Closure: `native-arena-world-frontier-union-closure-20261110/report.json`.
- [x] Qualify the actual World/Arena producer route: twelve native/reference pairs and both real removal/restoration controls pass with stable generated inputs and all owned trees removed. Exact production binding is inserted; installed acceptance follows below. `native-arena-world-actual-public-closure-20261110/report.json`.
- [x] Close the installed callback-bearing Arena World route: registered 11/11 with no skips and independent Clang sanitizer plus four rejected defects; exact frozen source `1255697e20973f55a61364bb7ce12ca97171a672d19c01cfdf198f4d7b0dcff0`, owner removed. `native-arena-world-initialize-closure-20261110/report.json`. Coherent runtime and inherited child closure remain open.
- [x] Install Primary313390 support-pair and public DATA reuse; installed 6/6, independent Clang and catalog 33/33 pass within its declared child/provider frontier.
- [x] Authenticate current/fresh SceneDevice, SandboxSpecial and ParticleDraw lookup copies; all 12 raw/prepared contexts and 24 complete C++ syntax checks pass, with exact identity-only projection to the qualified source transport.
- [x] Qualify the six actual lookup candidates under both sanitizer compilers: 41,064 comparisons per mode, 1,536 ordinary zero-retained calls, 12,024 exact handoffs and four compiled owner defects each; install the three exact defaults.
- [x] Close their registered sanitizer/release/generation checks (3/3 in 333.08 seconds), installed independent Clang and catalog validation; all recorded test owners are removed.
- [x] Close the reproduced absolute-file-loading sibling-import gap in generic/material binders; file-relative loading passes registered 3/3 in 65.55 seconds, including 12 operand tests and isolated copied siblings. C++ subjects are unchanged.
- [x] Close the reproduced provider-exception/handoff identity gap in the shared lookup source transport; both compilers preserve 96 actual provider exceptions across 128 focused cases, the compiled catch defect rejects, and all 12 affected registered tests pass in 743.78 seconds. All recorded owners are removed.
- [x] Authenticate canonical DirectDamage/Vitality lookup contexts and their actual TU1.5 observation mapping; both original executables/full CFGs, eight complete owner contexts and 16 whole-file syntax checks pass.
- [x] Close canonical prepared-route transport proof: both sanitizer compilers pass 27,376 comparisons per mode, 1,024 ordinary zero-retained calls, 8,016 authentic handoffs and four executed guard defects each; all recorded owners are removed.
- [x] Reject exact native switches moved away from function entry in lookup binders; end/nested/late moves, wrong/mixed tags and nonuniform callback forms reject across 14 private raw/prepared contexts. Qualified patch applied; old failures remain preserved.
- [x] Separate raw lookup callback behavior from prepared literals with explicit template tags; both sanitizer compilers pass 9,856 source-stream comparisons, including callback-free raw entry followed by actual callback installation. Registered format sanitizer/Release checks pass 2/2, including both compiled guard defects.
- [x] Insert DirectDamage/Vitality native lookup defaults and their final generator hooks; seven installed owners pass 12/12 routes/generation checks, independent canonical Clang and four focused catalog regressions.
- [x] Reject combined missing-include and stray native-prefix cases; registered format 2/2 and four affected generation gates 4/4 pass. Closure: `native-object-lookup-format-closure-20261110/report.json`; superseded private probes are retired.
- [x] Close the older Boundary/Scene include-order integration exposed by the final catalog run (37/38); its exact known-sibling correction passes registered routes/generation/full catalog 3/3, including all 38 catalog methods. Its owned build is removed; original body/context pins and C++ bytes remain unchanged.
- [x] Validate isolated copied canonical helper packages through the registered operand-specialization regression (1/1 in 41.21 seconds); its owned build is removed.
- [x] Make packed-codec policy inputs an explicit specialization dependency; registered real CMake/Ninja incremental regression passes 1/1 in 87.28 seconds, with the temporary build removed.
- [x] Close installed three-owner codec translation: official 3/3, five physical/six source defects and full installed 325,008-comparison Clang source matrix pass; owned copy is removed. Closure: `native-codec-translation-closure-20261110/report.json`.
- [x] Close the two-owner codec scalar-copy defaults; official 3/3, independent Clang physical/four defects and full installed eight-context 215,904-comparison Clang source proof pass. All owned files are removed. Closure: `native-codec-scale-closure-20261110/report.json`.
- [x] Authenticate hot10DE40's 43-site original/source CFG and ordered type-inheritance callback provenance; shared typed controller is drafted and unbound.
- [x] Prove its first private callback-free frame domain: both sanitizer compilers pass 464 comparisons each against 64 original returns and 168 stopped provider prefixes, covering 34/43 parent sites and rejecting four compiled defects. All owned scratch is removed; callback execution and default binding remain open.
- [x] Extend the private physical frame to all 43 parent sites with genuine E0900 callbacks: both sanitizer compilers pass 592 comparisons each and four defects; registered sanitizer/Release pass 2/2. The finite callback corpus covers 52/76 E0900 sites; seven other callback owners and complete child domains remain open. Closure: `native-object-type-query-frame-closure-20261110/report.json`.
- [ ] Finish 10DE40's complete inherited callback coverage and public DATA scope. The parent default is installed; its eight genuine callback owners have separate gates. See `native_replacement/10DE40_object_type_query.md`.
- [x] Qualify its private prepared retained-provider source frame: both sanitizer compilers pass 33,136 comparisons, all 24 resume boundaries, 8,028 handoffs, 2,740 provider/observer failure prefixes and five compiled defects each. All owned scratch is removed. Closure: `native-object-type-query-source-frame-closure-20261110/report.json`.
- [ ] Qualify TypeQuery's remaining callback owners and domains, public DATA and full runtime. Raw callback-bearing entry still uses the retained parent path.
- [x] Authenticate TypeQuery's four whole current/fresh raw/prepared contexts and eight full C++ syntax checks. Five callback targets are local; three retain the exact external required-provider edge. Mapping provenance does not qualify the seven unexecuted callback owners.
- [x] Install the distinct VehicleEnvironment lookup owner after raw/public/generation proofs; the eight simple/canonical defaults and Vehicle default are installed. Other public owners/images and coherent runtime qualification remain open.
- [x] Prove the private TypeQuery owner admission baseline with GCC sanitizers: three control modes, 3,109 comparisons per mode, all 24 handoffs and 24 untouched refusals. Owned scratch removed; `native-object-type-query-owner-first-20261110/report.json`.
- [x] Qualify TypeQuery private owner admission with both sanitizer compilers and five compiled defects each. All three modes pass 3,109 comparisons/compiler; default has 384 ordinary zero-retained calls, all 24 handoffs and 24 untouched refusals. Owned scratch removed; `native-object-type-query-owner-both-20261110/report.json`.
- [x] Bind exact TypeQuery current/fresh raw/prepared candidates and pass registered admission plus installed generation checks before final acceptance.
- [x] Prove VehicleEnvironment's actual MathState raw callback transport using the shared typed lookup view, including retained integer/stack/I/O callbacks and observers. Default insertion follows below.
- [x] Pass VehicleEnvironment's first GCC sanitizer raw transport proof: 20,960 comparisons, 512 ordinary calls, all 35 original callback sites, 235,416 provider/observer and 270,368 raw callback packets, 1,464 provider/observer and 240 callback failure prefixes. Owned scratch removed; `native-vehicle-object-lookup-raw-r3-20261110/report.json`.
- [x] Qualify VehicleEnvironment's raw view with both sanitizer compilers and five rejected compiled defects each; counts match the first GCC proof and both owners are removed. `native-vehicle-object-lookup-raw-both-20261110/report.json`.
- [x] Authenticate VehicleEnvironment's complete current/fresh candidate contexts: four whole C++ syntax checks, sixteen strict refusals, exact inverse/idempotence and all 25 neighboring functions preserved. `native-vehicle-object-lookup-candidates-first-20261110/report.json`.
- [x] Finish VehicleEnvironment actual public API proof, corrected registered dependency-hash checks and final generator/default insertion. Installed acceptance and its one absent historical fixture are recorded below.
- [x] Authenticate TypeQuery's four exact candidate contexts with eight whole C++ syntax checks, 92 strict refusals and raw/prepared retag reversal; first actual-prefix GCC sanitizer execution passes all three modes and all 24 suffixes. `native-object-type-query-candidates-r2-20261110/report.json`, `native-object-type-query-candidate-routes-first-20261110/report.json`.
- [x] Close TypeQuery actual-prefix both-compiler routing defects with the corrected complete dependency map: immutable `6d40f7d081aab4c3a9ab44cfde9e64ffb7012e5e3236f96eb444496a554ae66e`, all three modes and three defects/compiler, source/test/aux unchanged and owned tree removed. `native-object-type-query-candidate-routes-frozen-r2-20261110/report.json`.
- [x] Close corrected TypeQuery registered owner checks 2/2 with explicit original input, complete dependency maps, retained inner reports and removed owned build; 228.37 seconds total. `native-object-type-query-owner-official-r3-20261110/report.json`. Corrected frozen actual-prefix gate remains pending.
- [x] Close corrected VehicleEnvironment registered raw/generation/Release checks 3/3 in 161.33 seconds, retain all three inner reports and remove the owned build. Private closure: `native-vehicle-object-lookup-private-closure-20261110/report.json`; later installed/public receipts follow.
- [x] Close the frozen installed AI/Edge final eight checks: all 8 pass in 2,207.58 seconds, including strict copied helpers, selector and full catalog. Manifest `a7c4589f159d535b38008fe01845f0d48d5ab907fac06a375d585405b23bf5c4`; owned source/build removed. `native-solver-hull-edge-ai-installed-official-20261110/report.json`.
- [x] Insert the exact TypeQuery parent default, generator/spec/catalog integration and copied pure helper; reversal preserves all previous bytes, all 2,025 neighboring functions and all original child bodies/dispatch/public entry. `native-object-type-query-insertion-20261110/report.json`.
- [ ] Complete corrected TypeQuery installed acceptance plus independent Clang in a new coherent cohort. Failed immutable `f544c6b0a6edffbc10da5be80382b26d6fd0f0ee3e5608a92fa2aee9a0198e66` stays preserved; complete child/public/runtime scopes remain separate. `native-object-type-query-installed-final-20261110/report.json`.
- [x] Record TypeQuery final cohort's terminal 7/8 result with all five owner/route/generation gates, selector and full catalog green; the old codec-translation copied-helper round trip alone failed. All source/test/aux maps stayed unchanged and the owner is removed. Independent Clang was not run after the failure. This is partial acceptance, not final eight-check closure.
- [x] Close the exact codec-translation/interpolation include composition repair: three focused current/raw/prepared/copied-helper tests and registered whole operand specialization 1/1 pass (327.72 seconds). Old/new known-header positions are exact; duplicate/moved/unknown siblings refuse. No kernel or body/context pins change. `native-codec-translation-known-sibling-repair-20261110/report.json`.
- [x] Port genuine child100E70 to a private five-selector typed controller and qualify its physical frame; no source/default/public binding yet. Initial fixture/compile/AF diagnostics remain separately failed.
- [x] Qualify child100E70's private physical frame with both sanitizer compilers: 96 original returns +242 provider prefixes, all91sites, 676 comparisons/7,246 complete pre-I/O packets and five rejected defects/compiler. Owned tree removed. Source/public/default and broader observer/FP domains remain open. `native-projectile-function-query-frame-both-prefixes-20261110/report.json`.
- [x] Close VehicleEnvironment actual public API proof: both full sanitizer baselines and separate four compiled public defects, 16 real pre-load refusals and 24 valid opaque MMX returns per finite compiler/mode. All owners removed; `native-vehicle-object-lookup-public-20261110/closure.json`.
- [x] Insert VehicleEnvironment's exact raw native lookup and final owning generator hook; all 25 other functions and complete public context reverse to identical prior bytes. Installed current/fresh generation and scoped catalog test pass. `native-vehicle-object-lookup-insertion-20261110/report.json`.
- [x] Close VehicleEnvironment installed cohort and independent Clang, frozen `a571d4635a7ba847cfd24435edb27aa25301f103760498d972bb69b519bd1b6a`: twelve pass, one historical original-environment regression skips because its fixture is absent. All six new lookup checks pass, full source/test/aux hashes remain unchanged, owned source/build removed. `native-vehicle-object-lookup-installed-final-20261110/report.json`.
- [x] Locate and SHA-verify the historical `u5-native.json` inside the preserved archive (136,040,617 bytes, `dc61dc5869698e7e8d5394f22184b7e062807abf5175c2a6481b76f969e51503`).
- [x] Reproduce the legacy Vehicle trace regression without skipping. At case2478, the trace recorded 73 versus 86 events; all 13 missing callbacks came from BBE70. See the completed three-route diagnosis and installed repair below. No persistent fixture restore.
- [x] Close child100E70 extended physical FP proof: 608 original returns, all91sites, 1,216 comparisons/23,362 full packets/compiler across rounding and FTZ/DAZ modes, both sanitizers; official SAN/Release/selector3/3 pass and owners removed. Broader alias/observer and source/public/default remain open. `native-projectile-function-query-frame-extended-fp-20261110/report.json`, `native-projectile-function-query-frame-official-20261110/report.json`.
- [x] Qualify child100E70's physical observer ABI and retired-write throws: both sanitizers pass 608 original returns, 242 provider stops, 1,776 after-store stops, 5,252 comparisons, 77,058 pre-I/O and 10,608 observer packets/compiler; six compiled defects rejected/compiler, all owners removed. `native-projectile-function-query-frame-observers-extended-20261110/report.json`.
- [x] Compare child100E70's first raw/prepared source view with the complete CombatAction body and actual live symbol service: GCC Release passes 1,152 ordinary calls and 2,189 failure prefixes across all91sites and twelve modes. Owned tree removed; `native-projectile-function-query-source-first-20261110/report.json`.
- [x] Authenticate child100E70's exact current/fresh raw/prepared binding: four whole-file syntax checks, 42 strict refusals, exact identity projection, inverse and retag, and owner cleanup. `native-projectile-function-query-binding-private-20261110/report.json`.
- [x] Close private projectile CMake source/binding registration 2/2 using the committed local peer dependency; the first configure attempt stopped before tests because an external fetch could not resolve. `native-projectile-function-query-private-registration-r2-20261110/report.json`.
- [x] Resolve the 100F61 NaN payload discrepancy against unchanged original execution: two different NaNs retain destination payload `7fc0a55a`. Ordered native and retained candidate operations pass full Clang Release (7,296 calls, 2,189 failure prefixes) and four whole-file binding contexts; no other body/context changes. `native-projectile-function-query-ordered-mul-authority-20261110/report.json`, `native-projectile-function-query-source-ordered-clang-20261110/report.json`.
- [x] Close the frozen ordered projectile proof: both sanitizer compilers pass 7,296 normal calls, 2,189 failure prefixes, 480,702 complete packets and five compiled defects each; four binding contexts/46 strict controls. Exact source/test/aux unchanged, owned tree removed. `native-projectile-function-query-ordered-frozen-20261110/report.json`.
- [x] Install projectile query 100E70 in exact CombatAction with final generator hook, prepared retag, copied helper, catalog, and registered source/binding/public checks. Exact raw and prepared inverse preserves all 452 other bodies; only the authored multiply order changes in the retained control. `native-projectile-function-query-insertion-20261110/report.json`.
- [x] Pass installed projectile current/fresh generation, four whole C++ contexts, late retag and copied-helper/catalog regressions. All completed owners removed. `native-projectile-function-query-binding-installed-20261110/report.json`.
- [x] Requalify the installed Projectile and MapWorld binders after strict namespace/include checks. Each passes four genuine current/fresh raw/prepared whole C++ contexts and 58 refusal controls; both owners removed. `native-projectile-function-query-binding-alias-hardening-20261110/report.json`, `native-map-world-property-query-binding-alias-hardening-20261110/report.json`.
- [x] Pass the linked CombatAction public API CTest in the frozen `855895c91ec07ad90bdb74ae12c908f916eaa2dc9a208e4bf670f412145f3361` cohort. Default, own-reference and unrelated-reference streams match across 384 returns, 1,136 failure prefixes and 41,364 events per route; only the own reference records zero native entries. `native-projectile-function-query-public-linked-20261110/report.json`.
- [x] Record frozen Projectile result 8/9: all query and focused regression checks passed; catalog alone timed out at 1,500.08 seconds. Owner removed. The post-CTest independent Clang stage did not run. `native-projectile-function-query-installed-final-20261110/report.json`.
- [x] Pass the independent installed Projectile Clang stage on R29 source: all 91 sites, 7,296 returns, 2,189 stopped prefixes and 480,702 complete packets. Owner removed. `native-projectile-function-query-installed-clang-r29-20261110/report.json`.
- [x] Pass Projectile's longer-limit catalog in R29 (1,301.46 seconds). Six owning runtime/symbol files match the earlier installed cohort exactly, and R29 uses the separately qualified stricter binder. The earlier 8/9 remains recorded. `native-projectile-query-catalog-r29-supplement-20261110/report.json`.
- [x] Authenticate TU1.5 MapWorld child 1DB800 (34 childless sites) and caller 11E490 (30 sites, genuine child call). Same-address MapPack11 routines differ and remain open.
- [x] Pass the first private 1DB800 physical gate under GCC sanitizers: all34 sites, 144 original returns and 105 provider stops, 498 comparisons/1,668 packets, owner removed.
- [x] Close 1DB800 GCC/Clang physical proof: each passes 498 comparisons/1,668 packets and rejects five compiled defects. Register the bounded physical test; owned trees removed. `native-map-world-property-query-both-20261110/report.json`.
- [x] Close private 1DB800 raw/prepared source proof: both sanitizers pass 1,728 normal calls, 875 instruction/provider/observer stops and 37,990 packets/compiler; four defects rejected/compiler. Owned trees removed. `native-map-world-property-query-source-both-20261110/report.json`.
- [x] Compose genuine 11E490/1DB800 physical paths: all64 sites, 144 returns, 560 original provider stops and 288 genuine child entries; 1,408 comparisons/17,670 packets per sanitizer compiler. No child result supplied. Owner removed. `native-map-world-property-caller-both-r2-20261110/report.json`.
- [x] Pass first full raw/prepared source comparison of the 11E490/1DB800 composition: GCC Release, 1,728 returns, 2,895 stop prefixes, 202,119 packets, all64 sites and twelve modes. Owner removed. `native-map-world-property-caller-source-first-20261110/report.json`.
- [x] Authenticate exact 11E490/1DB800 current and freshly generated raw/prepared contexts; all four whole C++ candidates and 44 strict refusals pass, exact inverse and retag. `native-map-world-property-query-binding-private-20261110/report.json`.
- [x] Close 11E490/1DB800 composed source under both sanitizer compilers: 1,728 returns, 2,895 prefixes, 202,119 packets and four rejected defects/compiler. Owners removed. `native-map-world-property-caller-source-both-20261110/report.json`.
- [x] Install both exact MapWorld defaults and keep the genuine child edge; exact raw/prepared inverse preserves all 191 other bodies. Both frames, both source gates, binding and real selector pass 6/6; focused copied-helper/catalog pass. `native-map-world-property-query-insertion-20261110/report.json`, `native-map-world-property-query-installed-components-20261110/report.json`.
- [x] Pass the actual linked MapWorld caller and leaf in all five R29 route controls. Each matched 1,152 returns, 1,990 failure prefixes and 86,752 events; own-reference switches isolate the intended entry. Owner removed. `native-map-world-property-linked-public-r29-20261110/report.json`.
- [ ] Qualify the installed MapWorld pair in the whole runtime. Physical observer authority remains a separate private scope. `native_replacement/1DB800_map_world_property_query.md`.
- [x] Authenticate E0900's exact 76-site Primary leaf and its two named symbol lookups (`flight`, `flying_speed`); draft the private typed controller and physical frame with genuine x87 squared length/FSQRT/division/spill. `native-e0900-object-query-audit-20261110/report.json`.
- [x] Pass E0900 first GCC sanitizer physical comparison: all76 sites, 144 returns, 570 provider stops, 1,428 comparisons/16,948 packets, including the original live x87 speed state. Owner removed.
- [x] Close E0900 GCC/Clang physical observers and defects: 144 original returns, 570 before-provider and 360 after-store stops; 2,148 comparisons, 26,980 pre-I/O packets, 2,232 observer packets and five rejected defects per compiler. Owner removed. `native-flight-property-query-frame-both-20261110/report.json`.
- [x] Isolate the genuine archived VehicleEnvironment regression in the same built test. Default and BCDF0 force-reference fail at the identical BBE70 13-callback gap; exact BBE70 prefix removal passes 16,381 original cases, 3,651,499 instructions and 613,055 writes without skips. All owned builds/extracted banks removed. `native-vehicle-legacy-root-trace-diagnosis-closure-20261110/report.json`.
- [x] Install only the VehicleUpdate BBE70 callback-capable root, with its own reference control. The exact five-path overlay preserves other owners. `native-vehicle-render-root-installation-20261110/report.json`.
- [x] Pass installed VehicleUpdate BBE70 archived default and own-reference runs without skips: 16,381 cases, 3,651,499 instructions and 613,055 writes each in frozen `83a10a5c553397e008afa8134393ef479e010bb8b9b9aaccf085aa22044e37d0`.
- [x] Close the installed VehicleUpdate cohort: all five registered runs pass without skips, including operand specialization, the full 46-case catalog and 423 original render transfers. Both scratch owners removed; no archive fixture restored persistently. `native-vehicle-render-root-closure-20261110/report.json`.
- [x] Pass first complete E0900 GCC Release source comparison: current/fresh raw/prepared, all76 sites, 6,912 calls, 17,446 failure prefixes, 988,484 packets and 48 witnesses that distinguish the two x87 source profiles. Owner removed. `native-flight-property-query-source-first-20261110/report.json`.
- [x] Audit the separate DeathCycle E0900 current/fresh raw/prepared copies. Current uses 22 raw identity operands, fixed selector keys and the status spill helper; fresh uses the named symbol service, nine explicit C1 clears and the same spill helper. Both are actual local/public DeathCycle routes. `native-e0900-death-cycle-source-audit-20261110/report.json`.
- [x] Close both E0900 source policies under GCC and Clang sanitizers on `d1d8e8d7b011233a90466b51281247c2012b2180e272c5fed7cc8686585fc35b`. Per compiler, Primary passes 988,484 packets and six defects; DeathCycle passes 973,324 packets and seven defects. Owners removed. The earlier JSON packet run reached its test time limit; the accepted run compares complete typed packets. `native-flight-property-query-source-policies-both-20261110/report.json`.
- [x] Install both exact E0900 defaults with separate reference controls and owning generator hooks. Raw and prepared inverse preserves 2,025 Primary and 310 DeathCycle neighbors; exact actual specializer and catalog proofs pass. `native-flight-property-query-dual-insertion-20261110/report.json`.
- [x] Pass installed E0900 registered 11/11 and focused operand/catalog on `f7bf45c5532686b781cd0016601268c08fefb212326e4ad64bc9997e94c9f783`. The later public build was terminated before either test; owner removed, component receipts preserved. `native-flight-property-query-installed-component-preservation-20261110/report.json`.
- [x] Diagnose E0900's linked CTest failure in both owners. Their native and reference routes produce byte-identical guest and full host streams. The existing host scope allows the same x87 C1 changes in all modes; the assertion wrongly required the bit never to change. Primary matches 576 returns, 1,448 stops and 68,722 events per control; DeathCycle matches 576, 1,183 and 50,895. Eight owning inputs match the original linked attempt exactly; owner removed. `native-flight-property-query-host-fenv-diagnostic-r2-20261110/report.json`.
- [x] Pass both registered E0900 linked tests in R31 with guest and full host streams compared separately. The earlier absolute-FP assertion failures remain recorded. `native-flight-property-query-linked-supplement-r2-20261110/report.json`, R31 `cmake/tests.log`.
- [x] Authenticate the next inherited MapWorld leaf, 10BE20: 171 childless sites, 40 identity operands, and five exact compiled-symbol joins. `native-10be20-object-query-audit-20261110/report.json`.
- [x] Pass first private 10BE20 original physical comparison: all171 sites, 384 returns and 542 provider stops, 1,852 comparisons and 24,592 packets under GCC sanitizers. Owner removed. `native-device-property-query-physical-first-20261110/report.json`.
- [x] Close 10BE20 original retirement under both sanitizers: 1,102 retired stores, including nine with live x87; 4,056 comparisons, 55,314 pre-I/O and 6,700 observer packets per compiler, six rejected defects each. Owner removed. `native-device-property-query-physical-observers-20261110/report.json`.
- [x] Pass 10BE20 first GCC Release source: genuine current/fresh raw/prepared, all171 sites, 19,968 returns, 30,558 stops and 2,211,408 packets. Owner removed. `native-device-property-query-source-first-r2-20261110/report.json`.
- [x] Pass 10BE20 under GCC and Clang source sanitizers: each matches all 171 sites, 19,968 returns, 30,558 stops and 2,211,408 packets and rejects six compiled defects. Frozen inputs unchanged; owner removed. `native-device-property-query-source-both-20261110/report.json`.
- [x] Pass exact private 10BE20 binding for four whole current/fresh raw/prepared C++ contexts and 54 refusal controls. Owner removed. `native-device-property-query-binding-private-r2-20261110/report.json`.
- [x] Install 10BE20 in the exact MapWorld owner with its own reference switch, generator, late retag, and catalog hooks. The raw/prepared inverse preserves both MapWorld sibling defaults and all 191 other bodies. `native-device-property-query-insertion-20261110/report.json`.
- [x] Pass the installed Device and MapWorld component regression on frozen `44e714c02697d75f891c5ab6fc8bb11bbdd011d4ee9736fdbf63aa014fb6c72b`: all eight registered checks and four focused operand/catalog tests, no skips or source drift. Owner removed. `native-device-property-query-installed-components-20261110/report.json`.
- [x] Pass the linked MapWorld API with all three native owners. The prior diagnostic matched guest state and located a native-only host x87 C1 change. After the local guard, all seven routes match both guest and host streams across 2,688 returns, 4,844 prefixes and 239,708 events each; Device runs natively 4,390 times by default and zero on its own reference. The exact MapWorld object was relinked against preserved R29 inputs; owner removed. `native-device-property-query-linked-r29-overlay-r5-20261110/report.json`.
- [x] Pass the registered Device linked check in R31.
- [ ] Qualify Device's inherited dispatch routes and coherent runtime.
- [x] Close installed Line/Sample: all 11 registered Clang checks and independent GCC source routes pass on `1e0db2a1bc81b196b36142cd86efb14fe6aef062d49581f5ee9c1e3e1b612f4a`. Each compiler passes 10,304 Line and 2,848 Sample route cases; full inventory passes. Owner removed. `native-solver-hull-line-sample-bound-official-20261110/report.json`.
- [x] Close private Hull Minimum registered 3/3, four whole source checks, and both sanitizer retained comparisons and five defects each. Each compiler passes 6,464 cases and 2,580 stopped prefixes across 24 frontiers. Owner removed; no default. `native-solver-hull-minimum-private-cohort-r2-20261110/report.json`.
- [x] Install the exact Hull Minimum default and narrow hull-owner marker hardening. The immutable installed suite passed 6/7, plus independent GCC source. Only the full catalog timed out at 3,600.06 seconds. Owner removed. `native-solver-hull-minimum-bound-official-20261110/report.json`.
- [ ] Close the full catalog for installed Hull Minimum. The earlier timeout remains recorded.
- [x] Close private Hull Basis 313790 all148 sites under both sanitizers: 96 original paths, 1,440 real child entries and three rejected defects per compiler; registered 2/2. Owners removed; source and default open. `native-solver-hull-basis-private-official-20261110/report.json`.
- [x] Qualify private Hull Clear 314870 physical and public value gates plus real selector, 3/3. Its separate exact raw/prepared source gate passes both sanitizers, all 12 frontiers, 114 handoffs, 72 strict API refusals, and three defects per compiler. Owners removed. `native-solver-hull-clear-private-official-20261110/report.json`, `native-solver-hull-clear-source-frozen-20261110/report.json`.
- [x] Qualify and install Hull Clear's exact current/fresh overlay. The private proposal passes registered 4/4, the focused catalog/operand checks, and both-compiler legacy Clear and unchanged Clip. The live rebase reverses the whole Primary and public source and preserves 303800 and Hull Minimum. `native-solver-hull-clear-installation-rebased-r2-20261110/live-reversal.json`.
- [x] Close installed Hull Clear: registered 4/4, focused operand and raw/prepared catalog, independent GCC installed source, and adjacent Clang Clip value all pass. Owner removed. `native-solver-hull-clear-bound-official-20261110/report.json`.
- [x] Qualify the exact Hull Clip 3147D0 proposal: all five registered checks, both legacy public routes, focused operand/catalog checks and independent GCC source routes pass. The later rebase also passes its selector, operand and catalog checks. `native-solver-hull-clip-installation-private-r2-20261110/report.json`, `native-solver-hull-clip-installation-rebased-r2-20261110/report.json`.
- [x] Install the exact Hull Clip default. Whole live raw, prepared and public source reverse exactly, preserving Hull Clear and the intervening 165590 changes. `native-solver-hull-clip-installation-rebased-r2-20261110/live-reversal.json`.
- [x] Close installed Hull Clip on frozen `992a7b70897950d2dd17f532297c0d4f6e7ea4fbc6e57d24c863708ef75f67fb`: all five registered checks, focused catalog/operand, independent GCC source, and both legacy Clip/Clear suites pass. Owner removed. `native-solver-hull-clip-bound-official-20261110/report.json`.
- [ ] Qualify Hull Clip's inherited callers and the separate allocator path.
- [x] Close the private 313AB0→314D80→314A30 raw and retained compositions. Both raw sanitizers pass 48 genuine returns; the retained compilers pass 96 returns and 3,540 stopped prefixes each. GCC's three test-only original ordering corrections have separate unchanged-i386 witnesses; no production order changed. `native-solver-hull-tetrahedron-source-20261110/gcc-ordered-cross-r4.json`, `native-solver-hull-tetrahedron-source-20261110/clang-unmodified-r1.json`.
- [x] Qualify private 313BB0 through the 118-site count classifier, 55-site seed transition, 41-site search setup, 90-site search iteration and 56-site refresh. Both sanitizers match real returned or stopped children at each bounded stage. The refresh stops at real 149E00 allocator entry; it supplies no allocator outcome. See `native-solver-hull-seed-route-frame-20261110/`, `native-solver-hull-search-iteration-frame-20261110/` and `native-solver-hull-search-refresh-frame-20261110/`.
- [x] Pass the private 313BB0 whole frame under both sanitizers: 72 real calls, 647 of 742 parent sites, 1,454 genuine descendant entries and 8,851 packets per compiler. Separate exit tests cover the final 13 sites, including 16 actual degenerate RET4 exits, bringing the union of unchanged original runs to all 742 sites. Owners removed. `native-solver-hull-owner-frame-20261111/`, `native-solver-hull-owner-exit-20261111/`.
- [x] Register the two private 313BB0 checks with one additive CMake include.
- [x] Pass both registered private 313BB0 checks on frozen c472f89e9d0f0cbda70c7692f178a1a217d08a4ce85305f53dcc279d64055366; owners removed. `native-solver-hull-owner-frame-official-20261111/report.json`.
- [x] Compose the private 314710 wrapper with 313BB0 under both sanitizers: 72 genuine complete calls and clock inputs across three profiles, all 53 wrapper sites, 647 solver sites, 11,443 pre-I/O packets and 1,526 real child entries per compiler. Owners removed. `native-solver-hull-context-composed-20261111/`.
- [ ] Qualify 313BB0 dynamic allocator outcomes, retained source and default.
- [x] Compose private 30DE60's real 314710/313BB0 child through seed copyback and compaction. Both sanitizers match all 244 parent sites in this scope and 13,282 packets each. The 45 original seed calls are separate from eight declared six-vertex copyback states that exercise actual 30DC10 descendants. Owners removed. `native-simplex-hull-compact-frame-20261111/`.
- [x] Match the original 30E235 reduction table across all 11 real destinations and ten sites, under both sanitizers: 120 backed prefixes, 560 pre-I/O packets and 120 hostile comparisons each. Owners removed. `native-simplex-hull-reduction-route-20261111/`.
- [x] Cover all 725 unique original 30DE60 sites across separately scoped physical runs with both sanitizers. The final plane phase covers all five entries and three exits; repeat dispatch reaches all 11 original destinations. Owners removed. `native-simplex-hull-plane-20261111/`, `native-simplex-hull-redispatch-20261111/`.
- [x] Match 45 actual 30DE60 entry-to-RET16 calls and eight separately declared compaction starts under both sanitizers: 612 sites in this composed corpus and 14,800 packets. Owners removed. `native-simplex-hull-owner-20261111/`.
- [x] Compose the first 30E930 fallback with genuine 30DE60 results. Both sanitizers match 45 complete hull children and six overlap cap paths across all 28 scoped parent sites; 14,750 packets per compiler. Owners removed. `native-simplex-fallback-frame-20261111/`.
- [x] Match the private complete 30E930 frame under both sanitizers: 60 genuine RET20s, 990 whole-entry sites, 23,504 packets and 2,822 real child entries per compiler. Ten calls return through 30DE60→314710→313BB0 with actual support and hull descendants. Owner removed. `native-simplex-owner-20261111/`.
- [x] Reach all 1,020 original 30E930 sites through whole entries under both sanitizers. The base and geometry corpora total 188 actual returns, 58,584 packets and 3,980 genuine child entries per compiler. Owners removed. `native-simplex-owner-20261111/`, `native-simplex-owner-support-geometry-20261111/`.
- [x] Pass both simplex frame registrations in the private configured module. Both tests pass; the owned tree is removed. `native-simplex-owner-module-private-20261111/report.json`.
- [x] Register both simplex frame gates in the live CMake module and cohort selector. The additive changes reverse byte for byte; this registers tests only. `native-simplex-owner-module-private-20261111/installed-registration.json`.
- [x] Pass both installed simplex frame gates and the exact selector under Clang sanitizers in a frozen build. All three tests pass; the outer and build owners are removed. `native-simplex-owner-module-registered-20261111/report.json`.
- [x] Match the private 30DE60 retained view on 45 complete returns and 21 genuine failure prefixes under both sanitizers, including the original AF value and partial write and observer state. Owners removed. `native-simplex-hull-retained-view-20261111/`, `native-simplex-hull-retained-faults-20261111/`.
- [x] Locate a distinct retained-source difference at 30EE76 inside 30E930. Six original runs agree on GP, XMM, live x87 values and integer flags, but differ in x87 C1. The physical pass does not close the source binding. `native-simplex-owner-source-normal-20261111/clang-smoke-r1.json`.
- [ ] Qualify all retained simplex source contexts, dynamic allocator paths and the simplex defaults.
- [x] Close combined installed codec interpolation 2962F0/296620: official 6/6, independent Clang physical/defects, and 284,160 translation plus 140,832 scale Clang source comparisons. Owners removed. `native-codec-translation-interpolation-closure-20261110/report.json`, `native-codec-scale-interpolation-closure-20261110/report.json`.
- [x] Qualify the private codec row-copy sources for 2963D0, 296410 and 2CEC60. Clang passes all three modes; independent GCC own-reference and unrelated-reference runs each pass 135,376 comparisons. The earlier GCC default comparator passed before its wrapper timed out, and the independent both-sanitizer defect/refusal run is terminal. Owners removed. `native-codec-copy-rows-private-source-closure-20261110/report.json`.
- [x] Install the exact grouped Primary and ModelRender row-copy defaults. Exact reversal preserves the prior owner bytes, and the real selector accepts 435 exact names while rejecting 870 controls on frozen `7f8e6dc00e96670378d165802fe606d920dc1d691bf137362d2c534d4225c5ba`. `native-codec-copy-live-binding-20261110/report.json`.
- [x] Close the installed row-copy component cohort: all five registered checks, independent Clang physical rows and scale, installed Clang full default (135,376 comparisons), and focused operand/catalog checks pass. Owner removed. `native-codec-copy-installed-final-20261110/report.json`.
- [x] Prove the first complete private 283E10 raw frame across all 196 original parent sites. The first run observes 130 paths, 632 real returned-child packets and 54 publication prefixes. No default; owner removed. `native-codec-transform-publication-first-20261110/report.json`.
- [x] Close the private expanded 283E10 raw and retained publication gates under both sanitizers. The raw frame passes 582 original paths, 538,768 packets and 2,568 actual child returns; the four retained suffixes pass 5,344 comparisons per compiler. Owners removed. `native-codec-transform-chain-private-closure-20261110/report.json`.
- [ ] Qualify 283E10's exact source owner and its real parent routes before any default.
- [x] Close private 2835B0 initialization and mode join. Both sanitizers cover the mode join's 856 original paths, 140 reached sites and 127,216 packets each. Owners removed. `native-codec-model-initialize-mode-private-closure-20261110/report.json`.
- [x] Close 2835B0's next private setup through before the actual selector CALL or at the real bypass join. Both sanitizers pass 960 original paths, all 83 new sites, 186,220 packets and four defects each; owner removed. `native-codec-model-selector-setup-private-closure-20261110/report.json`.
- [x] Close 2835B0's genuine first 283942 CALL and selector handoff. Both sanitizers pass 1,058 original paths, 230,640 packets, 166 stops at 18 real tail targets, 158 bypasses, 288 short returns and five defects each. CALL pre-write and retired states match; no decoder tail executes. Owners removed. `native-codec-model-first-selector-private-closure-20261110/report.json`.
- [x] Close private 284D30 with genuine row-8 and row-1 returning decoder children. Both sanitizers pass 928 row-8 and 172 row-1 original paths, including independent post-child stops and real joins back to 283947. The corrected comparator rejects early stack retirement; historical failure and cleanup preserved. `native-codec-sparse-decode-private-closure-20261110/report.json`.
- [x] Close the private 2835B0 zero-secondary route through actual RET28: row 8 gives 265 real returns and row 1 gives eight, with all seven epilogue sites under both sanitizers. Owner removed. `native-codec-parent-ret28-private-closure-20261110/report.json`.
- [x] Close the separate nonzero AL0 route through the real transform and second selector/decoder. Both compilers cover 77 parent sites; row 8 gives 264 real RET28s and row 1 gives eight. The genuine no-row and rejected-row transforms are separate witnesses; owners removed. `native-codec-model-secondary-final-20261110/closure.json`.
- [x] Qualify the genuine AL1 format-four path to the actual 293290 entry. Both sanitizers pass 340 original paths, 545,340 packets, 64 actual tail stops and three defects each. No 293290 body execution or parent return claimed; owners removed. `native-codec-model-format-four-20261110/closure.json`.
- [x] Qualify the private direct 293290 decoder under both sanitizers: 688 original paths, 320 real decoder returns, 368 interruptions and all 256 opaque masks. Six genuine child return sites and 555 repeated translation stores to the same offset are included. Each compiler passes 519,848 packets and rejects five compiled defects; owner removed. `native-codec-format-four-decode-20261111/direct-closure.json`.
- [x] Compose the genuine AL1 293290 return with the 2835B0 parent. Both sanitizers pass 484 original paths, 64 actual parent RET28s, 420 interrupted paths, 997,868 packets and two defects each. A separate witness stops at 283A3C after the decoder consumes the original return word. Owner removed. `native-codec-format-four-decode-20261111/parent-closure.json`.
- [x] Identify both retained 293290 owners, Primary and CombatAction. All 127 selected CombatAction operands resolve identically in TU1.5, and that projection gives the literal Primary body byte for byte. Neither source owner is bound. `native-codec-format-four-decode-20261111/source-owner-audit.json`.
- [x] Close the private 293290 source comparisons in both real source owners. Each sanitizer compiler passes 18,432 comparisons across the three reference environments and rejects four compiled defects. Owners removed. `native-codec-format-four-source-20261111/source-capsule-closure.json`.
- [x] Pass the linked 284290→293290 route through both actual exports. Each control matches 288 calls, including 96 interruptions, 1,080 genuine child returns and 294 repeated translation groups. Default and unrelated-reference modes each enter the native kernel 288 times; own reference enters it zero times. Owners removed. `native-codec-format-four-source-20261111/current-linked-stage/report.json`.
- [ ] Rebase and install the exact live 293290 binding against the installed 3EB10 source.
- [ ] Qualify 2835B0's genuine decoder compositions before changing any default.
- [x] Qualify private World 303800 on both physical and source sanitizer compilers. The exact staged default preserves current and fresh source owners, retags, and authenticates catalog entries. The final live preimage guard refused concurrent source edits; the stage is being rebased before any live write. `native-contact-predicate-private-qualification-closure-20261110/report.json`.
- [x] Install the exact World 303800 default after the codec changes. Its five-path overlay reverses byte for byte, and the installed qualification copy is frozen at `9dc0b800d873da476986ccda1d2177f8ee041e7d054711bc8ba08a979e18a227`. `native-contact-predicate-installed-overlay-20261110/report.json`.
- [x] Close the installed World 303800 default in actual current and fresh raw/prepared owners. Each sanitizer compiler passes 3,564 comparisons and 108,087 event packets per route, all 25 continuations, 912 stops, and five defects per source context. All owners removed. `native-contact-predicate-installed-frozen-20261110/report.json`.
- [x] Register World 303800's original frame, source routes and exact fresh-owner checks. Installed sanitizer and private Release each pass 3/3 with no skips; all 15 scoped owners removed. `native-contact-predicate-production-closure-20261110/report.json`.
- [ ] Compose World 303800 with the real caller. The optional separate public value change remains private.
- [x] Record R28's interruption and verified cleanup, frozen `5c119eb66adcc8a1b3dc517ae3cc9dde3b25f14f7b4f51868a38308a1366fa00`. Configuration and component target build succeeded. CTest was interrupted; no accepted component or engine/replay result. `native-execution-r28-interruption-20261110/report.json`.
- [x] Authenticate AI lookup's four current/fresh raw/prepared contexts with genuine references and eight whole C++ syntax checks; its complete LiveState and sign-extension helper match the qualified transport, with correlated resolver/dispatcher/public-entry pins.
- [x] Qualify the AI lookup candidate: 16 whole C++ syntax checks, 104 context/label refusals, and both sanitizer compilers passing 13,688 default/reference comparisons per mode, 512 normal zero-retained calls, 4,008 handoffs and four compiled guard defects.
- [x] Install the exact AI lookup default and final generator hook, preserving all 690 other complete functions and every unrelated source byte by exact overlay reversal. Receipt: `native-object-lookup-ai-insertion-20261110/report.json`.
- [ ] Close the expanded installed lookup routing/generation/format/copied-helper/catalog checks; eight lookup owners now need 16 raw/prepared contexts. This addition postdates R27.
- [x] Close failed R25 with its 251/255 results and diagnostics intact; remove its owned tree and qualify the four fixture corrections.
- [x] Qualify R26's frozen component suite (258/258) and full engine build.
- [x] Close R26's eight replays and comparison/census; all eight frames match R24/R21/R14, with the complete owned tree removed.
- [x] Close failed R27's 282/285 component results and three diagnosed integration failures; all have separate focused repairs and the owned tree is removed. No engine build/runtime replay ran.
- [x] Freeze R29 with the later installed defaults, manifest `2d9d14737d28379e17fa174970e1323afc0d4642ef9732f30dabd66636200c06`. Exact selector preflight passes 413 names and rejects 826 non-matching names; frozen worker streams CTest progress. Source writers released.
- [x] Record R29's terminal 330/332, including the full catalog. The two timed-out tests both passed exact standalone replays; R29 built no engine and ran no replays. Owner removed. `native-execution-r29-failure-closure-20261110/report.json`.
- [x] Freeze R30 at `dd6179bb56ff6cec2e957d40aee4c7acf21364eb43ad2deda4081160cbd6f252`, including the later defaults and corrected Flight tests. Run at most two CTests together, with the two R29 timeout cases scheduled alone and their time limits unchanged. Source writers released.
- [x] Record R30's exit 143 during component compilation. CTest, the engine build and replays did not run. The interruption cause is unestablished and the owner was removed. `native-execution-r30-interruption-20261110/report.json`.
- [x] Freeze R31 at `86e6ac1eb6bbca1c5197680bec35d022ff515ba8584ec838400ae6bfd97402d1` with the Node default, corrected catalog regression, and 303800 registration. Source writers released.
- [x] Build R31's registered component targets; CTest began with 361 registered cases. This snapshot predates the 165590 and Clip defaults.
- [x] Pass R31's full migration inventory and the serial MOPP ray diagnostic with their existing limits. The earlier R29 timeout remains recorded.
- [x] Pass all 361 registered R31 component tests on its frozen source. The final serial checks pass with the same limits: MOPP diagnostic 46.26 seconds and Hull Append generation 130.49 seconds. `native-execution-engine-r31-20261110/cmake/tests.log`.
- [x] Record R31's terminal engine-build failure (exit 2): the frozen multiplayer renderer omits the required lighting center argument at line 7376. The live source already supplies `draw.sphere.center`; it requires a new build. R31 ran no replays and its owner is removed. `native-execution-r31-failure-closure-20261111/report.json`.
- [x] Freeze R32 at `8b2435125c3fc7cca41945e02228f88c4a92d14f06260f00339fc961d43e5f61`, including the corrected multiplayer call and later installed defaults through C9070. Run the full engine build before the component suite so failures outside the component targets are visible early. Source writers released. `native-execution-engine-r32-20261111/report.json`.
- [x] Build the full R32 engine successfully from the frozen source. The corrected multiplayer renderer compiles and `halo2_native` links. The component suite and replays remain separate.
- [ ] Close the confirmed R32 component failures before a new coherent run. Two diagnostic World checks reject the later D3950 route, and the Release hull-clip source test reports an exact copied route mismatch. R32 is frozen; remaining tests continue for evidence.
- [x] Reconcile the diagnostic source gate with the exact installed D3950 sibling. Removing its single 138-byte route recovers the previously authenticated complete method; no production World code changes. The two registered regression tests are running separately.
- [x] Repair 12 of R32's 16 failures in binder tooling only; no C++ or generated source changes. File-relative loading replaces the bare 107140→1046C0, D3950→C9070 and specializer→3EB10 sibling imports. D3950 now accepts only the exact include chain 107140→Flight→effect symbols, so proofs that strip 107140/Flight first still authenticate. Arena World authenticates R32's World with exactly the two D3950 admission siblings removed and keeps their bytes. The R31 and R32 Worlds were rebuilt exactly from `b7b0c381` plus feature hunks, matching hashes `7140a0f0…` and `b8fafd60…`. Both pass Arena round-trip and mutation checks, and four moved, partial, duplicate or foreign D3950 controls are refused. The live tree passes BSP leaves, three codec operand tests, record-ratio binding/source, Flight binding/source, TypeQuery source-frame/owner/candidate routes and C9070 binding (GCC Release).
- [ ] Re-pin diagnostic logger World and Arena World after the in-flight campaign-AI World routes (behavior 129, HS command, lifecycle, area perform, decal residency, C7D70, placement and lighting) are qualified. Both binders correctly refuse the current live World.
- [x] Replicate Hull Clip 3147D0's original `mulps xmm0,xmm1` exactly. Compiled `_mm_mul_ps` may commute, so with paired NaNs it returned xmm1's payload (`4290917462`) instead of unchanged i386's xmm0 payload (`2143363909`). The native source frame, the installed retained continuation at 3147EE and the route oracle now use one ordered MULPS. The binder reverses it before the unchanged canonical body pins are checked. The live Primary changed at exactly that site, and whole-file reversal recovers the previous bytes. Passing checks: GCC and Clang Release routes; GCC sanitizer routes with whole syntax and all four compiled defects; registered Clang sanitizer CTest; operand, catalog, legacy Clip/Clear and record-ratio regressions. `native-solver-hull-clip-ordered-mulps-20261113/`.
- [ ] Hull Clip frame and value checks fail independently of this change. The frame's observer anchor in `tools/observe_native_campaign_ai_vector_math_tu15.cpp` changed with today's campaign-AI work. The value check fails identically with the MULPS change reverted; it never compiles the Primary or source frame. Cause: shared `joint_constraint_numeric::Memory` now decides observation once, before the write, matching translated `w()`. The public clip view and its pinned predecessor both build on that `Memory`. Both therefore stopped reporting a store to an observer installed mid-write, but the test still requires the old public empty-preimage event. Hull Clear keeps that public contract in its own View. Needs a decision: keep the old public contract for Clip (a local View store plus a predecessor compiled against the qualified old `Memory`), or adopt the translated policy and update both public assertions.
- [ ] Pass the new coherent component suite and eight selected-map replays.
- [x] Rerun R29's timed-out MOPP diagnostic using the same frozen source, original, arguments and 90-second observer limit outside the CTest pool. All 3,124 original cases and 11,752 native comparisons per compiler pass; owner removed. R29's own CTest timeout remains recorded. `native-r29-mopp-ray-diagnostic-timeout-replay-20261110/report.json`.
- [x] Replay R29's Hull Append generation outside the CTest pool on the exact frozen inputs. It passes in 128.09 seconds and the owner is removed. The registered attempt timed out at 300.02 seconds and stays recorded. `native-r29-hull-append-generation-timeout-replay-20261110/report.json`.
- [x] Authenticate C9070's actual 144-site Primary body and four original direct calls: one D3750, two D3950, one 1046C0. The source has local and external owner edges; complete children and the parent port remain open. `native-c9070-object-query-audit-20261110/report.json`.
- [x] Run unchanged C9070 across all 144 sites: 84 genuine returns and one descendant stop inside 1046C0→107140. The four original CALL starts/returns are 4/4, 4/4, 4/4 and 7/6 respectively, with the actual stack and live output pointers. Owners removed. `native-c9070-original-20261111/report.json`.
- [x] Pass C9070's private actual World link in raw and prepared forms, each with default and own-reference and with and without observation. All eight routes match 84 original returns; the observed routes also match the real descendant stop and 425 ordered writes. The installed D3750, D3950 and AIFrame owners execute through real World services alongside retained 1046C0. Linked owner removed. `native-c9070-parent-private-20261111/report.json`.
- [x] Close C9070's independent GCC/Clang source-frontier gate and private binder: 264 childless returns, 76 genuine first-child stops, 2,032 controlled source prefixes and 73,188 packets per compiler. Current/fresh raw and prepared source pass exact C9070/D3950 reversal, specialization and 84 refusal controls. All 13 owners removed. `native-c9070-parent-private-20261111/closure.json`.
- [x] Stage and qualify the exact C9070 native default. Both linked source formats match six actual World runs; production accounting records zero C9070 retained statements in native mode and positive counts in own-reference. The real inherited 1046C0 path returns from installed 107140 and matches unchanged i386. All 11 private owners removed. `native-c9070-binding-stage-20261111/closure.json`.
- [x] Install the exact C9070 default. Whole reversal preserves 2,025 other Primary bodies, including D3950, 107140 and retained 1046C0. All 17 after-hashes match the private proposal. `native-c9070-installed-20261111/insertion.json`.
- [x] Pass both installed C9070 checks on frozen `cc7e4ba5d54e83b940aee99332d1bf8ba01ecf0d08213d8e511093f1068cab94`: all four raw/prepared current/fresh syntax and inverse checks, 84 strict refusals, and the real selector. Owners removed. `native-c9070-installed-20261111/closure.json`.
- [ ] Pass C9070's public CTest in the fully linked R32 cohort and qualify the coherent runtime.
- [x] Trace C9070's first child frontier. D3950 has two required calls to 1CF0E0. Its only generated body is in AIFrame and calls the genuine 1E3150 descriptor lookup at 1CF108. AIFrame has a direct switch case and a local caller, but its live ownership predicate does not admit 1CF0E0; the external D3950 route remains open. D3750's generated body belongs to VehicleUpdate; VehicleEnvironment forwards to it. `native-c9070-child-frontier-20261110/report.json`.
- [x] Close D3750's private physical, exact source and binder gates under both sanitizers. The generated D26C0 body is unique to VehicleUpdate; the Phantom chain forwards to it through six genuine owner exports. `native-vehicle-effect-ratio-binding-frozen-private-20261110/source.json`.
- [x] Preserve D3750's first failed actual linked VehicleUpdate gate. Default and own-reference match ordered reads and trace but fail full ABI at the read following D378A. `native-vehicle-effect-ratio-vehicle-update-linked-private-20261110/report.json`.
- [x] Reproduce the first D3750 mismatch with byte-identical original fixtures: at D378D, only AF differs (`0x216` original versus `0x206` in retained and native source). The one-site private correction then passes both actual linked VehicleUpdate modes, each with 168 returns, 162 stopped prefixes and full ABI/FP/banks. Owners removed. `native-vehicle-effect-ratio-linked-prefix-diagnosis-r3-20261110/report.json`, `native-vehicle-effect-ratio-vehicle-update-linked-ordered-private-20261110/report.json`.
- [x] Close D3750's corrected expanded dual-sanitizer defect gate, specialization-off actual VehicleUpdate and actual linked PhantomWorld. The bounded Phantom link replaces one exact VehicleUpdate member in copied R31 archives, and both modes match 168 original returns, 162 stopped prefixes, 5,753 callbacks and 2,745 reads. Owners removed. `native-vehicle-effect-ratio-phantom-r31-private-r3-20261110/report.json`.
- [x] Install D3750's exact VehicleUpdate default and preserve the prior BBE70 receipt through whole raw/prepared reversal. Both sanitizer compilers pass the frozen installed current/fresh exact checks at `07d147595d9e16242d4732f0d2afb0975eca4787c964d9c10cb5b0c04f423855`; owners removed. `native-vehicle-effect-ratio-installed-overlay-20261110/report.json`.
- [x] Register D3750's permanent original frame and exact installed-source checks. The staged Release and sanitizer suites each pass both tests with no skips. The exact live registration is frozen at `04db71c8be5ad3719039957145f192574cbd2e407dc7d2fcc93f83a6afb05e1f`. `native-vehicle-effect-ratio-registration-overlay-20261110/report.json`.
- [x] Close the frozen installed D3750 registration: both actual sanitizer CTests pass, no skips, and the exact selector passes. Owners removed. `native-vehicle-effect-ratio-registration-installed-20261110/report.json`.
- [ ] Qualify a coherent runtime with the D3750 default. The bounded Phantom relink did not change R31.
- [x] Pass the first frozen private 1CF0E0 source comparison with the real 1E3150 child: all 34 parent sites, 56 executed child sites, 500 normal calls, 3,755 stopped prefixes and 212,606 packets. Owner removed. `native-device-property-query-installed-components-20261110/node-source/report.json`.
- [x] Pass the private 1CF0E0 physical frame with GCC and Clang sanitizers: all 34 parent sites, 100 original returns, 215 before-provider stops, 3,037 full packets and 167 genuine child entries per compiler. The combined wrapper stopped after this pass on a scratch path collision; the source suite runs in a separate owner. `native-node-progress-query-both-20261110/frame/report.json`.
- [x] Pass 1CF0E0 under both source sanitizers: 500 normal calls, 3,755 stopped prefixes, 212,606 complete packets and five rejected compiled defects each. All 52 pinned physical inputs match; owners removed. `native-node-progress-query-source-both-r2-20261110/report.json`.
- [x] Authenticate 1CF0E0 in all four current/fresh raw/prepared AIFrame contexts, including the complete genuine local 1D63C0 caller and the public switch. The live ownership predicate omits it; the separate D3950 route is still open. Owner removed. `native-node-progress-query-owner-audit-r2-20261110/report.json`.
- [x] Pass the private 1CF0E0 binder in all four whole C++ files with exact reversal, 690 neighboring bodies preserved, and 40 strict refusals. Owner removed. `native-node-progress-query-binding-private-20261110/report.json`.
- [x] Trace the genuine local AIFrame caller 1D63C0 on unchanged original hardware: all 25 caller sites, 100 returns, 38 real node and descriptor entries, and 38 real returns to 1D63DE. Owner removed. `native-node-progress-ai-local-original-20261110/report.json`.
- [x] Pass the private exact 1CF0E0 candidate through the genuine local caller. Default, own-reference and unrelated-reference each match 500 returns, 2,010 stopped prefixes and 132,343 packets. Default enters the native bridge 1,353 times, own reference zero. Owner removed. `native-node-progress-ai-local-candidate-20261110/report.json`.
- [x] Install the AIFrame-only 1CF0E0 default with exact raw/prepared reversal, 690 neighboring bodies preserved, and unchanged external admission. `native-node-progress-query-insertion-20261110/report.json`.
- [x] Pass all five installed AIFrame registered tests, including the binding and local route. One separate focused catalog assertion failed because the older 1E3150 binder refuses prepared source with or without the Node overlay. Its corrected check verifies both outcomes and the exact Node route. `native-node-progress-query-installed-components-20261110/report.json`.
- [x] Close Node's corrected focused operand and catalog checks, 2/2, with unchanged inputs and scratch removed. `native-node-progress-query-installed-focused-r2-20261110/report.json`.
- [ ] Qualify the older 1E3150 descriptor binder's prepared catalog scope separately.
- [x] Trace D3950 unchanged: 100 returns across all 37 sites, with 14 genuine 1CF0E0 calls from each of D3998 and D39B3 and 28 genuine 1E3150 child entries. Owner removed. `native-d3950-function-progress-original-20261110/report.json`.
- [x] Pass D3950's first complete GCC source composition: both native parent and native parent/child routes match 500 returns, 3,351 failure prefixes and 212,157 packets each, with 70 genuine required calls and returns per original PC. This private provider does not establish live external admission. `native-d3950-function-progress-source-first-r2-20261110/report.json`.
- [x] Pass D3950 under both source sanitizers with the same complete comparisons, plus the first native/original parent and genuine child composition on i386: 100 returns, 172 prefixes and 1,932 full packets. Owners removed. `native-d3950-function-progress-source-both-20261110/report.json`, `native-d3950-function-progress-physical-first-20261110/report.json`.
- [x] Confirm D3950's missing admission through the actual R31 World export: an absent-object control returns, while the genuine D3998 and D39B3 calls stop with `1CF0E0` missing and the correct D399D/D39B8 return addresses already pushed. Owner removed. `native-d3950-world-live-admission-before-20261110/report.json`.
- [x] Install and replay the exact D3950 World admission for those two non-tail TU1.5 calls. All 100 actual linked World rows return, with 14 real AIFrame returns at each site, 347 ordered writes and 500 memory comparisons. Two actual invalid roots and 72 predicate controls refuse the other routes. Exact installed World source is the sole replaced object against copied R31 archives; owners removed. The D3950 parent remains retained. `native-d3950-world-live-admission-installed-20261110/report.json`.
- [x] Qualify the private native D3950 parent against the installed live admission: eight actual World modes cross independent parent and child controls, 100 complete rows per mode, with 14 genuine calls per site and 347 stores per observed mode. All four exact whole source contexts pass with 108 structural refusals. Owners removed. `native-d3950-parent-bridge-private-20261110/report.json`.
- [x] Install the exact D3950 parent and permanent World checks. Whole Primary reversal preserves 107140 and all other neighbors; the installed copy is frozen at `3cf858ce1799b51fb53e06155efbe2bc96edcc2a1dc513c3389f9a584ee21c71`. `native-d3950-parent-bridge-private-20261110/installed-insertion.json`.
- [x] Close D3950's installed checks: eight actual World linked routes repeat byte for byte with independent controls, genuine fresh generation and raw/prepared catalog pass, and real CTest registration resolves both old and new cases. All 12 owners removed. `native-d3950-parent-bridge-installed-20261110/closure.json`.
- [x] Match both inherited C9070→D3950 routes through the actual World dispatcher in the bounded private link: four genuine returns at each original site per route. `native-c9070-parent-private-20261111/report.json`.
- [ ] Qualify a coherent runtime with the D3950 default.
- [x] Pass the first private original 165590 comparison under GCC, all 23 childless sites, 96 returns and 248 stopped prefixes. The 1655F0 sibling is separate and calls 24B430. `native-165590-definition-mode-first-20261110/report.json`.
- [x] Pass 165590 under both original sanitizers, including 96 retired-store stops and three defects per compiler, and under both source sanitizers (2,688 returns, 4,884 stops, 128,064 packets and four defects per compiler). Owners removed. `native-165590-definition-mode-physical-both-20261110/report.json`, `native-165590-definition-mode-source-both-20261110/report.json`.
- [x] Pass four whole CombatAction binding contexts and 40 strict refusals, then install the exact 165590 default. Reversal preserves Projectile and all 452 other complete bodies. `native-165590-definition-mode-binding-private-20261110/report.json`, `native-165590-definition-mode-insertion-20261110/report.json`.
- [x] Close installed 165590/Projectile source and frame regressions: 7/7 registered, 4/4 focused, and linked driver syntax on frozen `2875f86be87a299ec89c9867205614c8f81e625dae9523173c3ca149b92f7520`. Owner removed. `native-165590-definition-mode-installed-20261110/report.json`.
- [x] Pass the actual linked 165590 and Projectile checks with exact new CombatAction and public-driver objects against independently copied R31 libraries. For 165590, all three modes match 384 returns, 588 stops and 14,688 events; native entry counts are 972/0/972. The old CombatAction archive member was not extracted; owner removed. `native-165590-definition-mode-linked-r31-overlay-20261110/report.json`.
- [ ] Include the 165590 default in a new coherent runtime. Its inherited 1046C0 routes through real World are qualified with 1655F0 below; R31 predates these defaults.
- [x] Authenticate 107140's complete 36-site childless body and both 1046C0 CALLs in current/fresh raw/prepared Primary. Original call PCs are 104815 and 104B6C. Owner removed. `native-107140-object-record-ratio-owner-audit-20261110/report.json`.
- [x] Pass 107140's private i386 comparison under both sanitizers: 192 returns, 399 provider stops, 192 retired-store stops and 15,318 full pre-I/O packets per compiler, with four compiled defects each. Owners removed. `native-107140-object-record-ratio-physical-both-20261110/report.json`.
- [x] Close 107140's private retained source and binding. Both sanitizers pass 5,376 returns, 14,428 stopped prefixes, 473,640 packets and four defects each; all four whole Primary contexts preserve 2,025 neighboring bodies, pass GCC/Clang syntax and reject ten structural controls each. Owners removed. `native-107140-object-record-ratio-source-both-r3-20261110/report.json`, `native-107140-object-record-ratio-binding-private-20261110/report.json`.
- [x] Isolate both 107140 shift flag differences against unchanged original. The shift-four witness stops at 107168 with EFLAGS `0x212` original versus `0x202` modeled; the shift-six witness returns with `0x297` original versus `0x287` modeled. Only AF differs in those packets. Both compilers reject each modeled-shift control; owner removed. `native-107140-object-record-ratio-shift4-witness-20261110/report.json`.
- [x] Qualify the scoped original shift behavior on the native and retained 107140 routes. Both sanitizers pass the complete source domain and six defects each, including both modeled shifts; MapPack uses the unchanged policy. The exact four whole contexts pass both compilers and 12 structural refusals each. Owners removed. `native-107140-object-record-ratio-ordered-source-r2-20261110/report.json`, `native-107140-object-record-ratio-ordered-binding-private-r2-20261110/report.json`.
- [x] Install the exact 107140 default and both scoped shifts. Whole raw/prepared reversal preserves all other 2,025 bodies and prior native receipts. Fresh Primary generation installs and specializes the same owner. `native-107140-object-record-ratio-insertion-20261110/report.json`.
- [x] Pass installed 107140 on `170b59c6027a505f13baac57151cb078424eba1d84b21f9d9a38ceb7fb51816e`: all three registered sanitizer checks, exact selector, and raw/prepared catalog. Owners removed. The earlier configure-path failure stays preserved. `native-107140-object-record-ratio-installed-r2-20261110/report.json`.
- [x] Trace both genuine 1046C0→107140 routes on unchanged TU1.5: 48 actual returns from each CALL, 170 reached sites, and 4,536 complete packets. Owner removed. `native-1046c0-107140-original-routes-20261110/report.json`.
- [x] Pass the actual linked 107140 check and both real 1046C0 paths. One copied Primary shard uses the exact installed child while all other linked inputs come from R31. Three modes match unchanged TU1.5 across 192 returns, 20 provider stops and 22,316 events each; native entries 212/0/212. Owner removed; permanent linked test registered for a later coherent cohort. `native-107140-object-record-ratio-linked-r31-overlay-r2-20261110/report.json`.
- [x] Close the adjacent Flight/TypeQuery composition after 107140. The older proofs strip the exact 107140 overlay before removing their Flight prerequisite; focused operands, Flight binding/source and TypeQuery owner audit pass on the same frozen inputs. Owner removed. `native-107140-flight-type-composition-20261110/report.json`.
- [ ] Qualify the coherent runtime with 107140.
- [x] Authenticate the 34-site CombatAction 24B430 leaf and its real 1655F0 CALL at 165602 in all four current/fresh raw/prepared owners. First GCC physical pass covers 192 returns and 8,088 full pre-I/O packets. Owners removed. `native-24b430-object-table-ratio-owner-audit-20261110/report.json`, `native-24b430-object-table-ratio-physical-first-20261110/report.json`.
- [x] Close 24B430's full private physical suite under both sanitizers: 192 returns, 324 stopped prefixes, 8,088 packets and four rejected defects each. Owner removed. `native-24b430-object-table-ratio-physical-both-20261110/report.json`.
- [x] Trace unchanged 1655F0 through all eight parent sites and all 34 child sites: 96 original returns, 72 actual 24B430 calls and returns, and 1,215 packets. Owner removed. `native-1655f0-object-table-ratio-original-20261110/report.json`.
- [x] Close private 24B430 and 1655F0 retained source with both sanitizers in all four exact owner contexts. Each compiler passes 329,344 leaf packets and 257,438 packets for each parent route (native and genuine retained child), with 1,296 real child entries and returns per parent route and five defects. Owners removed. `native-24b430-1655f0-object-table-ratio-source-both-20261110/report.json`.
- [x] Authenticate and install exact 24B430/1655F0 defaults. All four private whole contexts pass both compilers and 12 strict refusals each. The live raw/prepared inverse preserves all 451 neighboring bodies, including 165590 and Projectile. `native-24b430-1655f0-object-table-ratio-binding-private-20261110/report.json`, `native-24b430-1655f0-object-table-ratio-insertion-20261110/report.json`.
- [x] Close the installed 24B430/1655F0 and adjacent CombatAction tests on `49d201d198476ef2817b87fe818efc679e3b9cf4ac867bf46e5e6e7db397a705`: all nine sanitizer CTests, exact selector, four-owner raw/prepared catalog and focused operand checks pass. Owner removed. `native-24b430-1655f0-object-table-ratio-installed-20261110/report.json`.
- [x] Trace both inherited CombatAction routes from unchanged 1046C0: 48 returns at each of its four 165590/1655F0 call sites, 96 genuine 24B430 returns, and 5,307 complete packets across 169 reached sites. Owner removed. `native-1046c0-combat-ratio-original-routes-20261110/report.json`.
- [x] Pass the linked CombatAction queries and inherited Primary calls against unchanged TU1.5 in five modes: 288 returns, 12 stops, 192 real required-owner calls and 27,296 events per mode. Each own-reference switch disables only its entry. The exact installed CombatAction object is linked with copied R31 libraries; owner removed. `native-24b430-1655f0-object-table-ratio-linked-r31-overlay-20261110/report.json`.
- [x] Build the installed World and CombatAction objects in the independent actual World link. The first comparison harness stopped while parsing linker dependency labels after successful link; no behavior verdict from that run. Owner removed. `native-24b430-combat-ratio-live-world-20261111/report.json`.
- [x] Qualify the actual live World forwarding with exact installed World and CombatAction objects. Five modes each match 96 unchanged TU1.5 returns, all four inherited caller sites and the 96 local child returns. Observed modes match all 1,248 ordered writes and each own-reference switch disables only its kernel. Owner removed. `native-24b430-combat-ratio-live-world-r2-20261111/comparison.json`.
- [ ] Qualify a coherent runtime with the CombatAction pair.
- [x] Pass the private 1046C0 setup through before its first key comparison: 48 authentic joins at 104700, all 19 setup sites, 208 provider stops and 240 retired stores under GCC. Owner removed. `native-1046c0-object-ratio-setup-physical-first-20261110/report.json`.
- [x] Close private 1046C0 setup under both sanitizers: 6,848 complete packets and four rejected defects per compiler. Owner removed. `native-1046c0-object-ratio-setup-physical-both-r2-20261110/report.json`.
- [x] Pass the first private 1046C0 selector composition: all 32 setup/selector sites, 48 authentic joins across all six initial continuations, 180 provider stops and 4,320 complete packets. No parent return claimed; owner removed. `native-1046c0-object-ratio-initial-dispatch-first-20261110/report.json`.
- [x] Close 1046C0's private initial selector under both physical and retained source sanitizers. Physical tests cover 48 joins, 240 provider stops and 288 retired-store stops. Source tests cover all 32 sites and six continuations, 1,728 joins, 20,488 prefixes and 608,028 packets per compiler. Both suites reject four compiled defects each; owners removed. `native-1046c0-object-ratio-initial-dispatch-both-20261110/report.json`, `native-1046c0-object-ratio-initial-dispatch-source-both-20261110/report.json`.
- [x] Pass the first private 1046C0 middle record branch through both authentic RET16 exits: 48 original returns, 36 genuine 107140 child returns, 318 provider stops, and 17,312 packets. Includes backed output aliases; owner removed. `native-1046c0-object-ratio-middle-record-first-20261110/report.json`.
- [x] Close the middle record physical branch under both sanitizers: 48 returns, 36 real child returns, 318 provider stops, 492 retired-store stops and 32,408 packets per compiler, with four defects each. Owners removed. `native-1046c0-object-ratio-middle-record-both-20261111/report.json`.
- [x] Pass the first extended record branch through the other real child CALL. GCC matches 42 original returns, 24 genuine 107140 returns, three vector and three scalar maxima entry stops, 368 provider stops and 25,202 packets. Owner removed. `native-1046c0-object-ratio-extended-record-first-20261111/report.json`.
- [x] Close the private extended record branch under both sanitizers: 42 original returns, 24 genuine child returns, 368 provider stops, 522 retired-store stops and 45,930 packets per compiler. Four defects each; owner removed. `native-1046c0-object-ratio-extended-record-both-20261111/report.json`.
- [x] Pass the first private maximum-loop composition: 48 returns, 28 actual 107140 returns, four groups of four and seven scalar remainder iterations. GCC matches 54,082 packets and 753 provider stops across 182 combined sites; owner removed. `native-1046c0-object-ratio-maximum-first-20261111/report.json`.
- [x] Close the maximum-loop composition under both sanitizers: 753 provider stops, 552 retired-store stops and 77,710 pre-I/O packets per compiler. Both reject four compiled defects, including reuse of a value the original reads again. Owner removed. `native-1046c0-object-ratio-maximum-both-20261111/report.json`.
- [x] Diagnose the first private high-key mismatch on unchanged TU1.5: the clock-digit IDIV instructions change original arithmetic flags before the next scale read. For 19, 104CB5 starts at 0x202 and 104CB7 observes 0x212; GP, x87 and SSE match the first candidate. Owners removed. `native-1046c0-object-ratio-high-first-20261111/report.json`, `native-1046c0-clock-idiv-witness-20261111/report.json`.
- [x] Diagnose the next original high-key difference: 104C7F starts with flags 0x297 from its CMP and publishes 0x296 at 104C82. Real IMUL clears CF/OF on the backed indices while preserving the other compared bits. The candidate that captured unrelated host flags is rejected. Owners removed. `native-1046c0-object-ratio-high-first-r2-20261111/report.json`, `native-1046c0-record-imul-witness-20261111/report.json`.
- [x] Close 1046C0's high and upper-middle keys under both sanitizers. Across 88 unchanged original returns and 140 reached sites, both compilers match all three RET16 sites, 823 provider stops, 656 retired-store stops and 39,026 pre-I/O packets. Six compiled defects rejected per compiler; owner removed. `native-1046c0-object-ratio-high-both-r3-20261111/report.json`.
- [x] Close the private low and signed-ratio keys under both sanitizers. Each compiler matches 120 returns, 318 combined sites, 1,751 provider stops, 988 retired-store stops, 86,608 pre-I/O packets, and five defects. Both FC510 sites return eight times; the real 107140 sites return four and eight times. Owner removed. `native-1046c0-object-ratio-low-both-20261111/report.json`.
- [x] Pass the first private 1046C0 CombatAction branch comparison: 48 original returns, 104 genuine nested returns across all five call sites, 195 combined sites and 52,578 packets under GCC. Owner removed. `native-1046c0-object-ratio-combat-first-20261111/report.json`.
- [x] Close the private 1046C0 CombatAction branches under both sanitizers: 48 returns, 104 actual child returns, 1,004 provider stops, 560 retired-store stops, 75,158 packets and five defects per compiler. Owner removed. `native-1046c0-object-ratio-combat-both-20261111/report.json`.
- [x] Pass the first complete private 1046C0 frame: 352 original returns, all 406 parent sites, 520 combined sites, 190 real child returns across all nine call sites, 2,690 provider stops and 148,878 pre-I/O packets under GCC. Owner removed. `native-1046c0-object-ratio-whole-first-20261111/report.json`.
- [x] Pass the complete private 1046C0 frame under both sanitizers: 352 returns across all 406 parent sites, 190 genuine child returns, 2,690 provider stops, 3,248 retired-store stops, 246,634 pre-I/O packets and four rejected defects per compiler. Owner removed. `native-1046c0-object-ratio-whole-both-20261111/report.json`.
- [x] Pass the first private retained-source gate in current/fresh raw/prepared Primary. GCC matches 11,792 childless returns, 5,104 pre-child boundaries, 8,024 event prefixes and 1,720,860 packets; no child result supplied. Owner removed. `native-1046c0-object-ratio-source-first-20261111/report.json`.
- [x] Pass the first returning source comparison across all four contexts. GCC matches 16,896 returns, 7,904 real child returns across five owners, 9,392 event prefixes and 2,272,232 packets. The adapters invoke the genuine child kernels; the real World dispatcher is a separate gate. Owner removed. `native-1046c0-object-ratio-source-returning-first-20261111/report.json`.
- [x] Compile and link the first private 1046C0 replacement shard against copied R32 World libraries. The first guard stopped after link on an ambiguous archive member basename; no World behavior verdict. Owner removed. `native-1046c0-object-ratio-world-linked-r32-20261111/report.json`.
- [x] Replay the exact prepared 1046C0 candidate through the actual World owner against independently copied R32 archives. Eight modes each match 352 original returns, 190 genuine child returns and full escaped ABI and banks; observed modes match 3,248 ordered writes. Default and unrelated reference modes record zero retained 1046C0 statements; own reference records 22,035. Owner removed. `native-1046c0-object-ratio-world-linked-r32-r2-20261111/world.json`.
- [x] Pass the genuine inherited C9070→1046C0→107140 World return in all eight independent reference combinations. The escaped packet matches unchanged i386. Each owner returns once; defaults record zero retained statements, and each own reference records positive statements only for that owner. Owner removed. `native-1046c0-object-ratio-inherited-r32-20261111/world.json`.
- [x] Pass the private 1046C0 binding structural gate: four exact current/fresh raw/prepared forms, repeat specialization, 72 strict refusals, and eight whole-source compiler syntax checks. C9070 and 107140 remain independently authenticated. Owner removed. `native-1046c0-object-ratio-binding-stage-20261111/report.json`.
- [x] Pass both sanitizer comparisons of the complete retained 1046C0 source. Each compiler matches 16,896 returns, 7,904 real child returns, 9,392 event prefixes and 2,272,232 packets; four defects rejected per compiler. Owner removed. `native-1046c0-object-ratio-source-returning-both-20261111/report.json`.
- [x] Verify four configured 1046C0 CTest registrations, the updated C9070 command, the focused inventory catalog, and the 468-name exact cohort selector. Owner removed. `native-1046c0-object-ratio-registration-stage-r3-20261111/report.json`.
- [x] Install the exact 1046C0 Primary default. All 14 live after-hashes match the validated proposal and the whole patch reverses cleanly. `native-1046c0-installed-20261111/insertion.json`.
- [x] Replay the installed 1046C0 source binding across four source forms. Clang matches 16,896 returns, 7,904 genuine child returns and 9,392 interruption cases. Owner removed. `native-1046c0-installed-source-20261111/report.json`.
- [ ] Pass the installed 1046C0 component gates in a coherent runtime. R32 predates the insertion.
- [x] Authenticate BCB70 as a hot retained Primary owner. Both sanitizers match 56 whole original returns across all 138 sites, including four genuine recursive calls. Four ordered immediate shifts preserve the observed flag packets, and eight actual memory faults qualify separately. Owners removed. `native-bcb70-original-20261111/report.json`, `native-bcb70-frame-private-20261111/`.
- [x] Qualify BCB70's private source adapter under both sanitizers in exact current/fresh raw/prepared contexts. Full source callbacks, four recursive returns, existing C9070/10DE40 routes and independent controls pass. Owners removed. `native-bcb70-source-binding-private-20261111/closure.json`.
- [x] Qualify BCB70 from the genuine linked 1704C0 producer and original/MCC cache leases. All five process replies match; BCB70 returns four times per process with zero retained statements by default and 144 in reference modes. Owner removed. `native-bcb70-linked-r32-private-20261111/report.json`.
- [x] Pass BCB70's post-1046C0 generation, specialization and catalog checks, including independent C9070 and 10DE40 inverses. The 1046C0 inverse recovers both exact linked R32 source forms. Ten owners removed. `native-bcb70-linked-r32-private-20261111/closure.json`.
- [x] Install BCB70's exact 11-path native default. Every after-hash matches the tested patch and the whole patch reverses cleanly. `native-bcb70-installed-20261111/insertion.json`.
- [x] Pass BCB70's permanent test module in private CMake configurations. Sanitized frame and selector pass 2/2; the Release test with accounting passes the genuine producer 1/1. Owners removed. `native-bcb70-permanent-tests-private-20261111/closure.json`.
- [x] Install the permanent BCB70 regression module. The joined selector accepts 476 exact names and rejects 952 controls; all eight live files match the validated patch. `native-bcb70-installed-20261111/registered-insertion.json`.
- [ ] Qualify a coherent runtime with the installed BCB70 default and permanent tests.
- [x] Authenticate the retained ParticleDraw 1770C0 body and its eight direct calls. Of its distinct child owners, 3EB10, 17DE60 and 1772C0 still need a native production route. `native-particle-draw-1770c0-audit-20261111/`.
- [x] Match 3EB10 on both unchanged original images, TU1.5 and Map Pack 1.1. Each image covers all 25 sites, 144 actual returns, 395 provider and retired-store stops, 5,760 pre-I/O packets per compiler and four defects per compiler. The exact four global addresses are image specific. Owners removed. `native-3eb10-indexed-datum-gate-tu15-layout-both-20261111/report.json`, `native-3eb10-indexed-datum-gate-mappack-both-20261111/report.json`.
- [x] Authenticate ten genuine 3EB10 source forms: current and freshly generated raw/prepared Primary and ParticleFrame, plus current and freshly generated raw Map Pack DeathStartup. DeathStartup has no operand specializer. The first compile exposed missing harness dependencies and did not run behavior. Owner removed. `native-3eb10-indexed-datum-source-first-20261111/report.json`.
- [x] Pass all ten 3EB10 retained-source forms under both sanitizers. Each compiler matches 7,776 returns, 7,706 interruption cases and 299,370 packets, and rejects three compiled defects. Owner removed. `native-3eb10-indexed-datum-source-both-r3-20261111/report.json`.
- [x] Pass 3EB10 through all three actual linked exports, using independently copied R32 archives and exact owner objects. Archived, native and forced-reference packets match for 294 returns and three interrupted calls per owner. Native mode records zero retained statements; the two reference modes each record 4,889 per owner. Owner removed. `native-3eb10-indexed-datum-link-r32-20261111/report.json`.
- [x] Pass exact 3EB10 generation, reversal, catalog, 50 refusal controls, and 20 whole-source syntax checks across the ten forms. All four CTest commands and their exact selector are configured. Owner removed. `native-3eb10-indexed-datum-stage-20261111/report.json`.
- [x] Install 3EB10 in genuine Primary, ParticleFrame and DeathStartup, preserving the authenticated image layout for each. All 11 after-hashes match the tested patch, and the whole patch reverses cleanly. `native-3eb10-installed-20261111/insertion.json`.
- [x] Return from unchanged original 1770C0 through four real child call sites in each of 64 cases. The gate returns AL=0 in 48 cases and AL=1 in 16, and the caller takes the corresponding branches. There are 1,120 ordered writes. Owner removed. `native-1770c0-indexed-gate-original-r3-20261111/report.json`.
- [x] Match inherited 1770C0 through linked World in the archived, native and forced-reference modes. All 64 original returns, escaped ABI and 1,120 ordered writes agree. The actual Primary 3EB10 child returns 64 times and records zero retained statements by default versus 1,176 in each reference. Owner removed. `native-1770c0-indexed-gate-linked-r32-r2-20261111/report.json`.
- [ ] Pass the registered 3EB10 tests in a coherent runtime cohort.
- [x] Authenticate 17DE60's two return paths and its sole direct call at 17DE7D to the already native BCDF0 object lookup. The private frame composes the actual child kernel. `native-particle-draw-1770c0-audit-20261111/report.json`.
- [x] Pass the first 17DE60 whole physical gate under Clang sanitizers: 144 genuine parent and BCDF0 returns, all 62 combined sites, and 27,706 pre-I/O packets. Owner removed. `native-17de60-particle-type-filter-first-20261111/report.json`.
- [x] Pass the complete 17DE60 physical gate with GCC and Clang sanitizers. Both compilers match the genuine BCDF0 child, all 62 combined sites and store observations, and reject four compiled defects each. Owner removed. `native-17de60-particle-type-filter-both-20261111/report.json`.
- [x] Pass the first 17DE60 retained-source comparison across current and freshly generated raw/prepared ParticleDraw. Clang matches 6,912 returns, 25,756 interruption cases and 1,461,228 event packets with the actual local BCDF0 child. Owner removed. `native-17de60-particle-type-filter-source-first-20261111/report.json`.
- [x] Qualify 17DE60's retained source under both sanitizers: 6,912 returns, 25,756 stopped prefixes, 1,461,228 packets and three compiled defects per compiler. The earlier failed run predates its final validator. `native-17de60-particle-type-filter-source-both-20261114/`.
- [x] Install 17DE60 as the ParticleDraw default. Only `run_17de60` changes among 73 bodies, raw and prepared reverse exactly, and fresh generation reproduces the installed bytes. Generator, specializer, prefix registry, cohort selector and CMake are wired. Frame: 144 returns, 62 sites, 598 provider prefixes, 720 retired stores and four defects per sanitizer compiler. Installed source passes `--require-binding`. Registered Clang sanitizer CTests 3/3; lookup-copy routes/generation and whole raw/prepared GCC/Clang syntax pass. `native-17de60-particle-type-filter-installed-20261114/`.
- [x] Accept the later physical observer's exact escaped-site report in `validate_native_tu15_prt_helpers.py`. The new optional observer inputs default to the old behavior; every physical frame was blocked without this.
- [x] Port and qualify 252EC0, ParticleDraw's particle envelope leaf under 1772C0: 30 sites, read-only, scalar SSE. Physical frame under both sanitizer compilers: 144 returns, 30 sites, 207 provider prefixes, 702 comparisons, 3,704 packets and five defects each. Source under both: 2,880 returns, 9,510 prefixes, 159,164 packets and three defects each. SUBSS/ADDSS/MULSS keep the original destination operand. `native-252ec0-particle-envelope-frame-20261114/`, `native-252ec0-particle-envelope-source-both-20261114/`.
- [x] Install 252EC0 as the ParticleDraw default with exact raw/prepared reversal, unchanged 17DE60/BCDF0 authentication and byte-identical fresh generation. Whole raw/prepared GCC/Clang syntax passes. `native-252ec0-particle-envelope-installed-20261114/`.
- [ ] Migration inventory 54/55: `test_simplex_boundary_both_actual_contexts` rejects Scene, because the campaign-AI command include now sits between the BCDF0 lookup and closest-segments includes. The boundary binder needs that known sibling sequence once the campaign work settles.
- [x] Port and qualify 1E4C0, ParticleDraw's 64-site particle record append under 1772C0. It has REP MOVSD/MOVSB with the direction flag, byte stores, pool overflow, and a plane distance with ordered SSE. IMUL/SHR flags come from the original instructions; the compiled `modeled-shift` defect proves the translator's modeled SHR flags differ from hardware. The physical driver counts one packet per original step (one per REP iteration, plus the empty-REP step); a write-stopped string step has no source read, and an observed iteration has retired. Frame under both sanitizer compilers: 144 returns, 64 sites, 834 provider prefixes, 1,644 retired stores, 5,244 comparisons and five defects each. Source under both: 3,456 returns, 43,492 prefixes, 2,981,600 packets and three defects each. `native-1e4c0-particle-record-frame-20261114/`, `native-1e4c0-particle-record-source-both-20261114/`.
- [x] Install 1E4C0 as the ParticleDraw default; its installed retained body and the source oracle execute the original IMUL/SHR. Only `run_1e4c0` changes, raw and prepared reverse exactly, fresh generation is identical, and all four ParticleDraw families authenticate. Registered Clang sanitizer CTests 7/7 (17DE60, 252EC0, 1E4C0 frame and source, plus selector); lookup-copy routes pass. `native-1e4c0-particle-record-installed-20261114/`.
- [ ] Port the 1772C0 parent (349 sites, 14 calls including a vtable call and recursion), then 1770C0.

R27 is frozen at
`f7c4abc3ed8356892f4c05b9d05d3f7a1905b41c5e1c39dfc4d539974ce2ef32`.
Its component suite failed 282/285 before engine/runtime work. Its complete
owned source/build tree is removed; all source writers were held through the
manifest and released afterward. Selected launcher runtimes are preserved.
Three component integration failures are now confirmed: the older Edge raw
defect helper's text anchor (already repaired and requalified separately), and
empty optional sanitizer arguments in Arena schedule/bootstrap registration.
Both Arena registrations now pass default and sanitizer checks (4/4), with
owned trees removed; closure: `native-arena-optional-argv-closure-20261110/report.json`.
R27 remains immutable. Failure closure:
`native-execution-r27-failure-closure-20261110/report.json`. Its failed output
did not reach active-owner component compaction/budget acceptance; original
bounded-per-file diagnostics remain preserved, with no large binary/capture
artifacts. R28 was interrupted after building the component targets. R29
finished 330/332, then removed its owned tree without building an engine.
Its catalog passed and both timeout cases passed separate exact replays.
R26 remains the latest coherent checkpoint.

Latest coherent checkpoint **R26** passes 258/258 components, the full engine
and all eight exact-input Coagulation/Zanzibar static/moving 1p/4p workloads.
All eight frame hashes match R24, R21 and R14. It records 3,022,959 fewer literal
observations than R24, 18,340,238 fewer than R21 and 53,850,272 fewer than R14.
There are 2,733 observed fallback functions and 65 unresolved owner identities;
all 20,863,845 entries reconcile to returns/unwinds with zero active scopes.
The complete source/build/capture owner and 336,883,544-byte diagnostic runtime
are removed. Runtime SHA-256:
`4335041b002cb831deae306b0e1cb7df76b4f64afa1df38b391744761f49fe3e`.
Source manifest:
`e4783108af13ae69247431ed1b7179767d6e6ed80b1e63ee146804dc7d0dcc2a`.
The closure retains 3,254,815 bytes of JSON metadata and bounded text logs;
no large binary/capture artifacts remain. See
[closure](../build/test-results/native-execution-r26-closure-20261110/report.json),
[R24 comparison](../build/test-results/native-execution-r24-r26-comparison-20261110/report.json)
and [remaining queue](../build/test-results/native-execution-hot-queue-r26-20261110/hot-queue.json).
Later observer, object-material, Arena, support-pair and three lookup-copy
changes are outside this freeze. Counts are not timing or Original-frame
qualification; launcher selection remains preserved.

Previous coherent checkpoint **R24** passes 240/240 components, the full engine
and eight exact-input Coagulation/Zanzibar static/moving 1p/4p runtime/accounting
runs. All eight frame hashes match R21 and R14. It records 15,317,279 fewer
literal observations than R21 and 50,827,313 fewer than R14; 2,736 observed
literal-fallback functions and 65 unresolved owner identities remain. All
20,864,105 recorded entries reconcile to returns/unwinds with zero active
scopes. The complete source/build/capture owner is removed, retaining 3,078,861
bytes of bounded metadata and no large artifacts. Source manifest:
`6a5305a827691f30767aa871356c11e547bd444c84ce2c0cdc48e8b01b07194f`.
The diagnostic runtime was 336,664,536 bytes, SHA-256
`132c19d706f00d22989a707945e660f26ab5d76dbc7c6be5d80567ff559fd8d8`;
its rebuildable binary was removed with the owner.
The [R21 comparison](../build/test-results/native-execution-r21-r24-comparison-20261110/report.json),
[R14 comparison](../build/test-results/native-execution-r14-r24-comparison-20261110/report.json)
and [remaining queue](../build/test-results/native-execution-hot-queue-r24-20261110/hot-queue.json)
preserve exact source/input/control identities. These observations are not
timing measurements or Original-framebuffer qualification. Later Zero/Box
source defaults and publication corrections are outside this freeze; Primary
is explicitly marked as current-source drift. The launcher selection was not
changed by this qualification.

R22 froze at
`161fa0179732de58fd58c11485165307f96c5fcb18d17dc009bc7c955ae47a51`
and stopped during accounting-alias preparation, before CTest, engine or
runtime work. The instrumenter rejected the logger getter's two retained
reference callbacks because their host-FP scope was outside its guarded-call
grammar. The failed report is preserved and its complete owner is removed.
A narrow grammar repair now passes all twelve accounting regressions,
including the actual getter's native/reference paths with live and empty
services. It counts both reference instructions with empty callbacks and
leaves native-service classification unchanged. The frozen registered
alias/accounting preflight passes 1/1 and all 12 regressions: 210 canonical
units, 9,114 functions and 276 alias variants, with no canonical source drift.
Both owned trees are removed; closure:
`native-scoped-accounting-closure-20261110/report.json`.

R23 froze at
`0f2ef07f69736b46107f366b97db3e4569df66d73035f024a2e9a505bae45903`
and was cancelled after a private support-pair helper was found to have reused
a tracked legacy validator filename, breaking the selected context-value
initializer import before numerical execution. The exact earlier file matches
both HEAD and R21 and has been restored in the working tree; the new helper
has a distinct filename. Both affected registered checks subsequently passed
before R24.
The frozen R23 source was not patched. Its in-flight receipt/logs are retained
with `cancellation.json`, the outer runner returned 143, and the complete
`.local/test-scratch/native-execution-engine/halo2-test-yu296pjx` owner is removed.
The standalone returned-ABI FP regression is now permanent and included:
registered 2/2 plus independent Clang and three defects pass; all five owned
trees are removed. This supplements the already-installed BACD0 caller and
does not widen its MMX domain. Source writer holds are released after the R23
manifest; R24 is the latest completed runtime checkpoint.

R24 is frozen at
`6a5305a827691f30767aa871356c11e547bd444c84ce2c0cdc48e8b01b07194f`
and passes all 240 component checks, its full engine and all eight
runtime/accounting workloads. The exact
legacy restoration and renamed private pair gate pass 2/2; all five correction
owners are removed (`native-support-pair-helper-collision-20261110/closure.json`).
The complete owner
`.local/test-scratch/native-execution-engine/halo2-test-ra16v4ni` is removed;
writer holds were released after the manifest. Lossless compaction preserves all 206 JSON
report identities while reducing their stored bytes from 6,976,625 to
1,405,734; the unchanged runner receipt and new 114,520-byte manifest remain.
R24 is the latest completed runtime.

R25 froze at
`b894f52f713cc8c3bfd63f483cffa460dad7f4b241ee1faf12c14d59842c789c`
and stopped with 251/255 component checks passing.
It includes the later Zero/Box, packed-rotation and public object-body DATA
changes. Append and Box route/generation validators failed exact overlay
reconstruction after later hooks prepended includes. Numerical and Packed
checks passed. The narrow fixture correction passes all four focused gates;
it restores only each owner's include to its original offset and requires
every other byte unchanged. No engine build or runtime replay ran. The complete
`.local/test-scratch/native-execution-engine/halo2-test-xpx_uwi0` owner is
removed. Its immutable failure/logs remain, with 9,574,060 bytes of bounded
metadata and no large artifacts. Closure:
`native-execution-r25-failure-closure-20261110/report.json`.
R26 later completed the corrected component/engine/runtime sequence.

R26 is now frozen at
`e4783108af13ae69247431ed1b7179767d6e6ed80b1e63ee146804dc7d0dcc2a`
with the four R25 fixture corrections and the first UnitView lookup default.
Its 258/258 components, full engine and eight replays pass; frame comparisons
against R24/R21/R14 and the refreshed census pass. Its complete
`.local/test-scratch/native-execution-engine/halo2-test-4lqez4so` owner is removed.

The childless `BCDF0` salted object-body kernel has its first exact UnitView
TU1.5 production default plus public storage/creation DATA reuse.
Both sanitizer compilers pass 732 original paths (128 returns and 604 declared
read/write stops), all 35 sites, 1,464 ordinary/hostile-provider comparisons,
9,052 full pre-I/O packets and six compiled defects each.
An exact opcode check repairs Capstone's missing read flag for the authored
type-mask TEST; no original instruction or result is changed. The initial
fixture compilation and metadata diagnostics are retained, and all recorded
completed probe owners are removed. Ten static source leads in five whole-body
groups are recorded; UnitView and the older ModelRender route have separate
contracts. Remaining source owners, other-image/FP and runtime gates are open. See
[the entry proof](native_replacement/BCDF0_object_body_lookup.md).

The private object-body component is now registered: sanitizer/defect and
Release gates pass 2/2 in 94.25 seconds, with no skips. A separate local
source-provider mode matches the retained two-PUSH helper's six
preimage/write/observer failure cases per compiler; the raw physical mode stays
distinct. Eight recorded completed owners are removed, and the temporary
coordinator is retired. Closure:
`native-object-body-frame-component-closure-20261110/report.json`.

The object-body public DATA view is installed and passes registered 2/2 plus
independent Clang sanitizers: 4,045 comparisons, 2,803 provider-failure prefixes,
79,783 complete provider calls and 27 normal request initializations per
compiler. Its existing storage API admits a backed record at address zero,
while the CPU frame uses zero EDI as its failed-lookup sentinel. The candidate
keeps those view contracts distinct, including a compiled wrong-sentinel
control. Provider order, exceptions, mutable table feedback and the request
initializer agree with the exact complete predecessor. All five owners are
removed (`native-object-body-value-closure-20261110/report.json`). Whole
source-binding also needs instruction-policy changes at
real provider frontiers, not an assumption that store-observer policy makes
the memory provider immutable.

The private exact unit-view lookup transport passes an initial 6,844 source
comparisons and 2,004 actual retained-suffix handoffs per sanitizer compiler.
A stronger five-control run failed when a proposed physical-undefined-flags
change had no observable difference in that corpus. Its failed receipt is
retained; a separate positive normal-return check passes. Explicit all 35 sites,
13 provider sites and 256 normal returns now pass both sanitizer compilers,
with five observably different compiled defects rejected each. The permanent
registered pair passes 2/2 in 88.35 seconds after R25's freeze; all ten recorded
owners are removed. Closure:
`native-object-body-source-frame-closure-20261110/report.json`.
The later UnitView installation is qualified separately below. One of the ten
static leads is the preexisting
ModelRender lighting native default; its existing contract needs individual
audit before replacing that route.

The first UnitView current/fresh/raw/prepared contexts now reproduce exactly.
A private guard/binder candidate compiles all eight original/candidate contexts
with both compilers (16 complete C++ checks) and rejects 56 context drifts.
Its standalone copied build helper also passes in an isolated interpreter.
Actual current/fresh prepared routes then pass both sanitizer compilers:
13,688 default and 13,688 positive-reference comparisons each, 512 normal
calls with zero retained statements, 4,008 provider-driven suffix handoffs
and 24 untouched entry refusals. All recorded terminal owners are removed;
four compiled owner/guard defects pass per compiler. The first UnitView
default, final owning-wrapper hook, specializer receipt, standalone copied
helper and catalog row are installed. Final registered acceptance passes
9/9 in 168.92 seconds with no skips; independent installed Clang and the
catalog's two positive/seven drift checks pass. All 13 final acceptance and
diagnostic owners are removed. Closure:
`native-object-body-installed-closure-20261110/report.json`.
The first installed fixture error and missing-reference skips remain recorded;
the final run corrects the fixture and supplies the authenticated image.
Other owners, opaque MMX, other images, hostile host FP feedback and coherent
runtime qualification remain open.
Before R26, authentication was tightened to reject continuation-label movement:
all 48 relocation controls across four bound contexts and all 12 catalog
relocations reject, alongside the existing context controls. The installed
labels were already correct and all C++ subjects match the final nine-test
acceptance. Bounded addendum:
`native-object-body-installed-closure-20261110/continuation-auth-correction.json`.

A later authentic observer-install case exposed an extra completed-store
notification: retained `w()` selects its no-observer branch before calling
Memory, while the generic frame rechecked presence afterward. The local
object-body SourceFrame now preserves that entry branch without changing
shared Frame/State. Both sanitizer compilers pass 24 branch cases with 18
actual install/clear/rebind events; the compiled old behavior rejects.
Affected source/route/generation and new permanent gates pass 7/7 in 193.33
seconds, plus independent Clang full routes/owner defects. All 12 recorded
owners are removed. Closure:
`native-object-body-observer-correction-closure-20261110/report.json`.
R26 is immutable and predates this broader observer-object frontier correction.

The second object-material lookup owner is installed: its original caller D1878
authenticates the full two-entry module, all four current/fresh/raw/prepared
contexts project to the exact qualified lookup through identity-selected
operands, and eight original/candidate contexts pass 16 complete C++ syntax
checks plus 104 strict context/relocation refusals. Final registered 3/3 in
158.78 seconds and independent Clang pass 13,688 default/reference comparisons,
512 normal calls with zero retained statements, 4,008 authentic handoffs,
24 untouched refusals and four owner defects per compiler. Catalog identity,
include-position and 12 label-relocation controls pass. All nine owners are
removed; no large artifacts retained. Closure:
`native-object-material-lookup-closure-20261110/report.json`.
Public18B4C0 parent, other lookup owners and runtime remain separate. This
installation postdates R26.

The callback-free Arena default is installed with its exact const-table Borrow,
producer and standalone idle schedule. Official8/8, installed Clang/seven
defects, fresh17-owner generation and actual public bootstrap2/2 pass. The new
permanent isolated bootstrap CTest also passes1/1 (both driver invocations),
with its two owners removed. Closures:
`native-arena-initialize-closure-20261110/report.json` and
`native-arena-public-bootstrap-registration-closure-20261110/report.json`.
The original full systems/Rust sanitizer-link failure and stale declaration
count diagnostic remain preserved. Callback-bearing World still refuses and
is under a separate genuine retirement/REP-continuation port.

Primary313390 support-pair and shared public DATA reuse pass final installed
6/6 plus independent Clang and catalog33/33. Exact rollback, all other owners,
legacy import compatibility and complete label placement are qualified;
all scratch is removed. Closure:
`native-solver-hull-support-pair-20261110/closure.json`.
Parent feedback/source handoffs do not certify hostile-policy behavior inside
its native children or full FP/partial-vector domains. Next313470 is private.

The `296180` packed-rotation replacement is installed in its three exact TU1.5
owners and passes all six registered component gates in 267.45 seconds.
Independent installed-source Clang hardware, policy, public and all twelve
route checks also pass, and the owned tree is removed. A generation fixture exposed
an include-position reconstruction assumption after owning wrappers prepend
their includes; that failed receipt is retained and the fixture correction
was rerun successfully. This is
post-R24 work included in failed R25; it has no completed coherent runtime
qualification yet.

The narrow marker-owner child handoff fence passes its final
registered 3/3 and independent compiler gates, including all thirteen defects;
all nine owned trees are removed
(`native-marker-owner-fp-fence-closure-20261110/report.json`).
Lossless storage for new component JSON evidence is now
registered in the cohort coordinator, with original decoded hashes and runner
receipts preserved. Its registered gate passes 2/2, thirteen focused checks
and the eight-run R21 metadata replay pass, and all recorded owners are removed
(`native-component-evidence-storage-closure-20261110/report.json`). Historical
R21 evidence is unchanged. The final R22 selector also passes all 296 names,
592 excluded names and seven malformed controls. The R22 owner
`.local/test-scratch/native-execution-engine/halo2-test-jcul0_yv` is removed.
All source writer holds were released after the manifest was recorded. R21 remains the
latest completed runtime checkpoint.

Component scopes are also tracked independently: the shared
[live cursor policy repair](native_replacement/INSTRUCTION_CURSOR_POLICY.md)
passes both compilers and its registered gate; the
[instanced-ray child provider](native_replacement/24DEC0_instanced_ray_child.md)
now has authenticated raw/prepared native defaults in both copies (registered
4/4 checks, explicit zero native literal-body counts); and
[polygon support](native_replacement/1F6610_polygon_support.md) now passes its
registered sanitizer/Release/full-generation gate with authenticated defaults
in both TU1.5 copies and the shared public DATA implementation. Polygon-feature
expansion also has native defaults in both copies. MapPack support now passes its own
original-image and installed-route proof, with all five registered both-image
checks passing. The simplex parent's seven qualified private stages cover 661
of 1,020 sites; the complete parent remains unbound. These later receipts do
not expand runtime acceptance beyond the explicitly captured r18 workloads.

The later source checkpoint R20 captures 212 units / 9,151 bodies, 205
configured units and 38 exact native-prefix families with generation/check
agreement. Its files remain immutable; subsequent integration repairs and
private stages belong to later source cohorts. Source inventory is
separate from runtime acceptance.

R16 passed 131/135 component checks and stopped before engine/runtime work.
Its four integration failures were strict repeat-specialization attribution
and frozen reference-bank path recovery. The repaired focused gates pass 7/7
and 2/2 respectively, preserving all original body, resolver, dispatcher,
bank and executable pins. R17 used immutable source inventory
`87757b203cfa9c403bcb7032cf0830456788a5c9974003e95353d5be93e4330b`.
All 138 components, the full engine and six complete accounting analyses
passed. Metadata retention then reached its unchanged 8 MiB aggregate budget;
the owner was removed and the remaining two analyses were not certified.
The six common cases match r14 frame hashes and remove 4,258,561 literal
observations. The passing metadata repair preserves decoded hashes and reader
semantics; its eight-report storage fixture fits in 5,851,271 bytes. Historical
R17 remains failed. R18 now completes that full component, engine and
eight-runtime sequence; its lossless metadata fits the unchanged budget.

The camera [admission](native_replacement/CAMERA_INSTANCE_ADMISSION.md) now
passes its registered sanitizer/Release/full-generation gate across all three
copies; bitmap expansion `186E30` also passes its three registered tests and
independent original-instruction/source routing checks in both copies. These
close their own leaf/default scopes. The real `16B9A0` publication and `120FA0`
segment/sphere predicate now also pass their three registered default/public/
generation tests and independent original-execution checks. The
[complete camera query](native_replacement/16C000_camera_instance_query.md)
has a shared public DATA facade, native defaults in both copies and all four
registered acceptance checks passing and selected runtime coverage in r18.
Returned instanced-ray callback defaults are accepted after r18 in their own
installed family scope; complete MOPP and simplex parents remain open. Triangle
`30D3F0` now has qualified World, Contact and actual-PC Scene defaults, with
the real caller handoff and all three generators preserved. The parent simplex
routine still has 359 unported sites beyond its 661-site private-stage union.

### Source work after r18

These entries are updated as each source change and acceptance gate finishes.
They are outside the immutable r18 runtime checkpoint. R19 is now frozen at
`62e3f58b4eff954443e732ea9cfe85597dbdead1e2525b655a1f28c1c96aab64`
and finished 187/189 component checks. Two older fixture integrations failed
before engine/runtime work: retained-callback prefix canonicalization and a
triangle include-position roundtrip. The callback repair passes its registered sanitizer/Release pair; the
triangle repair passes in the final five-test closest-segments cohort.
The failed R19 receipt is preserved and its complete owner is removed. R20 is
now frozen at `54e33b77fa0646e8e2bb786bd5f7ae3565b85f068930c93c8b912d46fde11b9c`
and finished 195/196 component checks. The affine-inverse generation fixture failed on a later marker prefix. Its tool-only exact composition repair passes the registered focused gate 1/1, preserves the original whole-source baseline and all 29 C1 sites, and rejects four real composition mutations. No engine or runtime work ran, and the complete owner is removed.

R21 is now frozen at `fd842427aa6843ecf4c0d7571f7f2d81eee5b37596ae20e94f23538f4c6f108c`
with accepted BSP admission and paired-simplex defaults, the exact Motion
validator repair and registered private sphere/composition gates. All 206 components, the full engine and all eight runtime/accounting workloads
now pass; the complete owner is removed. It is the latest completed runtime
checkpoint, with its exact scope and comparison above.

| Owners | Current source status | Accepted evidence / remaining work |
| --- | --- | --- |
| `171070`, Shadow and ParticleDraw | Native defaults and public fog-membership DATA facade installed | Official 5/5 sanitizer, Release, public-value and full-generation tests pass; independent installed Clang passes. All 41 sites / 1,008 physical paths. Closure: `native-fog-membership-closure-20261109/report.json`. Next runtime cohort pending. |
| `30D1A0`, Primary and Death | Native refinement defaults installed; shared standalone DATA facade qualified | Official core/routes/value/specialization 4/4 and independent Clang pass. All eight complete current/fresh raw/prepared translation units pass generation and syntax. The separately registered generation gate also passes 1/1; the installed refinement scope is closed, with all 33 recorded scratch owners removed. The standalone face-selection CPP is not currently linked into the engine; full `30D5D0`/simplex parent closure remains open. |
| `144090` / canonical `142D00`, five World/Motion/animation contexts | All five inverse defaults and public inverse facade installed | Expanded TU1.5 private gate passes both compilers: 3,808 paths / 102,144 native comparisons per compiler. Both MapPack numerical/source suites also pass; its enclosing prebinding report rejects later tool drift. The fixed-MapPack animation State also passes both compilers: 1,904 paths / 8,512 native + 896 reference comparisons and 54 guards, with its software-MMX ABI preserved. Exactly 29 unrelated Motion FSTP C1 sites are independently qualified in both original images (11,136 cases per compiler) and synchronized, closing the generation gap. All five defaults are accepted: final registered 8/8 pass, independent installed Clang TU1.5/MapPack/animation proofs pass, and projection/shadow/original-normalizer regressions pass 3/3. Whole World477, Motion80 and animation219 generation is byte-identical; AI/MapWorld inverse/context identity and complete unit syntax are proved with unrelated historical differences explicit. All completed owners are removed; next coherent runtime coverage remains pending. |
| `24DEF0` and `24DF20`, Primary and AI | Both paired callback defaults and common generator hook inserted | Complete returned collector proof passes 408 calls + 521 interruptions and all 62 sites. Four raw/prepared source variants pass six GCC/Clang tests: 6,625 comparisons, 5,288 native-source calls with zero callback retained events, plus 3,264 real retained-reference calls per compiler. Installed callback-family scope is closed: frozen registered sanitizer + Release pass with all four real mutant rejections, and corrected separate registered generation passes 1/1 with all four complete raw/prepared unit syntax checks. Closure: native-instanced-ray-callbacks-closure-20261109/report.json. Historical candidate/source-drift and frozen 2/3 reports remain failed; no whole-query/runtime closure is claimed. |
| `30D5D0`, face-selection parent | Native defaults in World and Contact; installed family scope closed | Official 4/4 core, routes and generation gates pass, plus installed Clang. Both compilers compare all 189 parent + 131 real refinement-child sites, 1,204 nested prefixes, three compiled mutants and 15 hostile-provider cases. All six current/fresh raw/prepared routes pass 1,152 calls per control with zero parent literals; World477 and Contact82 generation is byte-identical. Actual observation PCs and canonical child-dispatch sites remain distinct. All 25 scratch owners are removed. Closure: native-simplex-face-select-closure-20261109/report.json. Next coherent runtime qualification remains pending. |
| `135970`, Shadow and ParticleDraw | Native geometry-admission defaults and shared public policy installed; component scope closed | Official 7/7 passes: all five geometry checks plus affected allocator binding/value regressions. Installed Clang passes. Both compilers cover 1,324 original paths, all 115 parent sites, 10,028 source transfers / 552,413 full native packets, 2,048 zero-literal native-default calls, 100 authentic fallback policies and six compiled defect controls. Complete Shadow147/Particle73 generation is byte-identical; all four raw/prepared whole-unit syntax checks pass. Public geometry reuse passes 1,906 comparisons / 364 exact errors / 42 saturation witnesses per compiler. Exact catalog ownership is recorded; R19 contains these default bytes; its own geometry gate passes, while the cohort stops at two unrelated fixture integration failures. All 13 recorded owners are removed, with no large artifacts retained. Closure: native-geometry-visibility-closure-20261109/report.json. |
| `136E10`, Shadow and MapWorld | Two native defaults and shared public admission-allocation DATA blocks installed | GCC sanitizer gate passes 982 physical paths / all 40 sites / 7,734 comparisons and five compiled mutants. Fully compared native packets: 62,448; additional retained flags-only observations: 13,056. Independent Clang also passes. Both public APIs pass 1,332 complete predecessor comparisons / 364 exact errors / 42 saturation witnesses per compiler. Installed official 5/5 plus independent Clang and full generation pass; the component scope is closed, with all scratch removed. Closure: native-visibility-association-closure-20261109/report.json. |
| `30AA70`, both MOPP parents | Unbound; complete private split/recursive returned-query proof passes | The authenticated private raw-site union is now 895/896. Genuine logger/getter/buffered-writer diagnostic returns add nine retired sites, and a separately declared original epilogue entry adds six sites. Only the intentional NULL store30AE42 remains uncredited; stopped NULL boundaries and separate epilogue returns do not establish a whole successful diagnostic return. Genuine authored filter/list/sphere compositions and both sanitizer compiler proofs close the returned-filter/direct-hit sites privately; production/default admission remains open. The genuine 30B01D continuation adds six normal returns + 900 interruptions and 1,824 comparisons per sanitizer compiler. The complete private controller uses the native inverse, real child queries and returned hit/cache results. Both sanitizer compilers pass 1,757 original paths (1,064 whole queries + 693 prefixes), 5,642 comparisons and 2,017,424 fully compared private packets each, including hostile providers. A four-header host-FP I/O repair preserves callbacks while leaving child/software-FP ownership intact. Eight existing BSP baseline gates pass; the ninth passes separately after replacing a stale synthetic generation fixture with genuine complete generated source. The host-state utility passes 2,016 cases/compiler and two real restore mutants; the captured-stack-address witness and retargeted-store mutant pass both compilers. The corrected BSP2D original proof passes. The four exact qualified headers are installed, and the private overlay helper is retired. Maintained installed host-state checks pass both sanitizer compilers with all three defect controls; the registered sanitizer/Release pair passes 2/2. Installed whole-query proof passes both compilers with the same 1,757 paths / 5,642 comparisons / 2,017,424 fully compared packets each. Closure: native-bsp-host-fp-io-closure-20261109/report.json. Complete parent, MapPack and runtime closure remain open. |
| `1E11B0` / legacy `1DC8F0`, marker lookup | Six unit defaults and real Effect API installed; component scope closed | Both sanitizer compilers pass 1,824 original paths / all 28 sites per image, 18,440 comparisons / 105,832 complete packets and 12,312 zero-literal actual source/API calls each. Positive references execute 3,456 calls / 83,592 statements; all five defects and 120 untouched fallback policies pass. Registered sanitizer, Release and six-generator checks pass; the corrected separate Sandbox gate passes after a metadata keyset fix, with the original 3/4 receipt unchanged. All 133 fresh Sandbox target bodies and dispatcher/fallback mapping preserve canonical behavior after exact generator repairs; canonical runtime CPP is unchanged. All 37 owned trees are removed. Closure: native-model-marker-closure-20261109/report.json. R20 runtime qualification pending. |
| Actual `312620` / canonical `30EB30`, closest segments | Native defaults in World, Contact and Scene; installed scope closed | Official 5/5 core/routes/generation/Triangle/specialization gates pass, plus independent installed Clang. Both compilers cover 256 unchanged-i386 calls / all 190 sites / 17,139 complete packets, 814 prefixes, 15 hostile cases and three defects; eight raw/prepared routes and genuine 30EACC deferral controls pass. World477/Contact82/Scene generation is byte-identical with six complete syntax checks. The 54 known old-source C1 differences remain explicit. All 19 owners are removed. Closure: native-closest-segments-frame-closure-20261109/report.json. R20 includes these defaults; complete simplex parent remains unbound. |
| `30B890`, actual MOPP ray setup caller | Private typed setup kernel and raw caller adapter; unbound | GCC/Clang sanitizers pass all 66 caller sites, 96 full returns + 384 numerical read/write/observer prefixes, 1,152 comparisons / 48,144 complete state packets per compiler and three real defect controls. Genuine native empty-geometry children return through the actual caller epilogue. Aliased ray/cache/code/collector inputs, all precision modes and hostile callbacks pass. The registered sanitizer/Release gates pass 2/2 with scratch removed. Nonempty caller-to-split/recursive-MOPP-to-scene-query smoke also passes: 24 original calls / 96 comparisons / 38,344 complete packets, including 48 real queries and 16 real hits. The full frozen proof passes both compilers: 1,064 real caller/query returns + 1,068 interruptions, 6,392 comparisons / 2,319,846 complete packets each, 3,192 real queries and 912 hits. Both source/build owners are removed. Public facade and production routes are unchanged. |
| `2E9920`, `212330`, `306220`, `306230`, ray filter/collection chain | Private native policy and integer ABI views; unbound | Both sanitizer compilers pass 2,596 original paths (1,092 whole returns + 1,504 interruptions), 7,376 comparisons / 2,048,120 complete packets each and four real compiled defects. All 31 filter and 62 callback sites execute, including 1,501 mask accepts / 257 mask rejects / 208 same-group rejects. All 28 preserved unfiltered callback controls remain genuine original inputs. Real collection methods acquire nonzero keys and filter-info words; no callee response is supplied. Source hashes are stable and the owner is removed. Authenticated MOPP private union is 880/896; source/default and wider opaque FP/MMX domains remain open. |
| `136EA0`, BSP admission parent | Shadow/Particle native defaults, common generator hook and shared public DATA policy installed after R20; component scope closed | Both compilers pass 320 normal cases / all 376 parent sites and 507,099 complete native packets. Expanded interruption proof passes 4,644 physical paths / 11,968 transfers / 1,989,991 packets / 5,304 genuine child entries. Copied-source default/reference/admission and seven compiled defects pass, with 1,312 zero-parent-literal native calls. Public reuse passes 2,418 comparisons / 492 exact errors / 42 saturations per compiler. Installed whole-unit generation is byte-identical and all four raw/prepared syntax checks pass; seven older binder regressions pass. The final registered nine-test cohort and independent installed Clang proof both pass. All 29 owned trees are removed. Closure: native-bsp-admission-closure-20261109/report.json. This default is outside frozen runtime R20. |
| `FC510` / legacy `FB5F0`, object parent mode | Primary/Effect native defaults and shared public DATA policy installed after R21; installed scope closed | Both sanitizer compilers pass 1,344 original paths / all 15 sites per image, opaque FP/MMX cases and 320 read prefixes. A later audit found that stack aliases overwrote 19 requested flag-byte values, so this first corpus does not establish all 256 loaded flags. A separate full-byte sweep with explicit original-DL coverage is under qualification. The corrected source/guard/six-defect smoke passes 40 original paths, 60 actual private-Effect/raw/prepared Primary native calls with zero retained events, and 60 positive reference calls / 708 statements. Thirty untouched source fallbacks and 32 raw/API refusals pass. The expanded corrected both-compiler sweep passes 1,376 original paths / all 15 sites per image, 5,504 comparisons / 24,960 complete packets, 2,064 actual source/API calls with zero retained events, six compiled defects and explicit empty-service source defaults. All 256 flag bytes are actually loaded per image, with 16 separate RET aliases. The narrow bindings preserve all unrelated Primary/Effect/public/common bytes, including the exact sphere body and context. Final registered 3/3, installed Clang, full Primary/Effect/public syntax and catalog22/22 pass. Closure: native-object-parent-mode-closure-20261110/report.json; all 19 owned trees are removed. Motion remains an explicit external route. |
| `30D830`, paired simplex reducer | Native defaults in World/Contact; installed component scope closed | Both sanitizer compilers pass 256 original paths / all 322 sites / 457 real child entries / 26,375 complete packets each. Protocol proof covers 2,463 observed and 1,655 observer-free provider prefixes, 550 Before stops, 15 hostile FP cases and three compiled defects. Old source SHL flag differences remain explicit. Registered private official gate passes 1/1. Six-copy routes pass both sanitizer compilers; installed independent Clang core/routes, complete generation/syntax and catalog21/21 also pass. Final combined registered five-test gate passes, together with installed Clang, byte-identical World477/Contact82/Scene generation, six complete syntax units and catalog21/21. All 24 owned trees are removed. Closure: native-simplex-paired-closure-20261110/report.json. Source fallbacks preserve their known compiler-dependent FP differences explicitly. |
| `2E8DD0`, sphere-ray cast | One Primary native default and source-generator/catalog hooks installed after R21; installed component scope closed | Initial original-i386/GCC sanitizer smoke passes all 147 sites / 12 calls / 48 comparisons / 1,600 full state packets, with the owner removed. Expanded both-compiler proof passes 833 paths (320 returns + 513 interruptions), 2,306 comparisons / 65,024 complete packets each and all four compiled defects. All completed owners are removed. The earlier test-bank saved-EBP overlap remains a failed receipt. Genuine authored MOPP/list/filter/sphere smoke also passes 12 returns / 3,932 packets / 44 real sphere entries; the complete two-compiler proof now passes 1,673 paths (320 returns + 1,353 interruptions), 3,986 comparisons / 220,502 complete packets and 2,260 real sphere entries per compiler. Both exact registered modules pass four sanitizer/Release gates from a frozen source tree. Source census finds one literal Primary sphere owner; private raw/prepared source/default/reference smoke passes both sanitizer compilers: 24 native calls per control with zero retained events, plus 24 positive reference calls / 2,110 statements each. Full frozen source/admission proof passes all 833 paths in both compilers: 1,666 native calls per control with zero retained events, plus 1,666 positive reference calls / 116,954 statements and 22 untouched refusals. Older source C1/NaN ABI differences remain explicit (GCC 24 / Clang 12). The expanded proof passes both compilers: 2,306 native calls per control including 640 empty-service calls, zero retained events, 2,306 positive reference calls / 145,835 statements and three compiled binding defects. All owners are removed. Generation drift is fully restricted to two exact body hashes and the exact fresh C1/spill helper, with a byte-identical original projection and no retained-body rewrite. All four actual current/fresh raw/prepared contexts pass the full both-compiler proof: 4,612 native calls per control including 1,280 empty-service calls, zero retained events, 4,612 positive reference calls / 291,670 statements and three real binding defects. Seventeen source/helper mutations are rejected. The installed prefix preserves all 2,025 other complete routines and entire resolver/dispatcher. Four complete Primary syntax units and six fresh context mutations pass. The genuine composed proof adds 14 MOPP direct-hit sites, reaching 880/896; Final installed registered 7/7, independent Clang and catalog23/23 pass; all 67 recorded owned paths are removed. Closure: native-sphere-ray-cast-closure-20261110/report.json. The selected runtime is unchanged. |

| `30DC10`, simplex boundary reducer | Primary/Scene native defaults installed after R21; numerical and exact-provider scopes closed | Both sanitizer compilers pass 256 original paths / all 191 sites / 41,236 complete packets / 503 genuine child entries. Phased protocol proof covers 3,593 observed and 2,261 observer-free provider prefixes, 738 Before stops, 16 hostile cases and four compiled defects. The missing ADD flag update was a new-adapter error, now corrected; the canonical ADD was already correct. The separate old-source SHL flag counterexample remains explicit. Private official gate passes 1/1 and both compiler six-copy source routes pass with provider-preserving dispatch. Narrow defaults preserve every other body/resolver/dispatcher; installed Clang, complete generation and syntax pass. Final registered 5/5, independent installed Clang, eight complete source syntax contexts and catalog24/24 pass in the declared read-only-provider domain. The later exact-provider repair passes registered 3/3 plus both compiler route suites and omitted-guard defects; Boundary executes genuine policy-mutating external children, while Paired separately proves whole-entry fallback with local children. See [provider policy](native_replacement/REQUIRED_OWNER_POLICY.md). Closure: native-simplex-boundary-closure-20261110/report.json; all 25 owned trees are removed. The parent remains unbound at 661/1,020 sites. |
| `2E16D0`, diagnostic logger stream getter | Exact World required-owner hook installed; component scope closed | Both sanitizer compilers pass 146 original paths, 584 native plus 584 positive reference transfers per process, live/empty/hostile providers and 21 untouched refusals. Five API and four routing defects reject. Actual World prefix, both whole CPP syntax checks, seven strict authority controls and registered 4/4 pass. Closure native-diagnostic-logger-owner-closure-20261110/report.json records 11 owned trees removed. No required owner or observer is called by this childless getter; broader logger initialization/format/writer/platform closure remains open. |
| `2E3080` / `2E30E0` / `2E2D10` / `2E2E00`, diagnostic print/flush/tail/strlen | Four exact MapWorld defaults and owning generator/catalog hooks installed after R21; installed controller scope closed | Both sanitizer compilers pass 147 paths / 5,669 complete packets, seven compiled defects and 104 untouched fallbacks. Real buffered writer/formatter children execute; the 39-site replacement owns zero literal events while its formatter, writer, copy and platform children remain explicit retained dependencies. Current/fresh raw/prepared full syntax and 16 authentication mutations pass. Narrow binding preserves every unrelated MapWorld byte. Final registered 4/4, installed Clang and catalog24/24 pass. Closure: native-diagnostic-stream-closure-20261110/report.json; all 30 owned trees are removed. The logger getter/initializer and formatter/writer/copy/platform dependencies remain open. |
| `178070` plus four accessor dependencies, effect-reference element resolution | Ten exact native source defaults plus three generator/catalog hooks installed; component scope closed | Genuine TU1.5 owns 95 total sites across recursive resolution, singleton binding and the two element getters. Three resolver source copies and both authored singleton/vtable interfaces are authenticated. GCC sanitizer smoke passes 30 genuine whole paths / 120 comparisons / 3,264 full packets and 296 native child entries. The expanded both-compiler proof passes 575 paths / all 95 sites / 1,654 comparisons / 49,096 complete packets and 4,872 genuine native child entries each; five kernel and four compiled source/provider defects are rejected. All six current/fresh complete units pass syntax. Twelve actual source variants pass GCC smoke: 300 native transfers per live/empty control with zero retained statements, 300 positive references / 15,632 statements, 144 untouched refusals and 48 authentication defects. Actual Particle22ACA0 public ownership coexists with an intentionally external internal-dispatch route; the prefix preserves that route. Exact-owned source routes now pass 6,324 live transfers / 212,220 packets plus 5,456 empty-service transfers per compiler with zero retained statements, 2,544 positive references / 128,036 statements, 240 untouched refusals and 50 genuinely mutating-provider/reference routes. Ten source defaults preserve all other bytes and 833 other literal functions. Twelve whole CPP generation checks and catalog27/27 pass. The main registered gate passes 3/3 (499.07 seconds), independent installed Clang passes, and catalog27/27 remains green. Closure native-effect-reference-element-closure-20261110/report.json verifies 29 recorded owned paths removed, with fourteen failed diagnostics preserved and no large artifacts. Opaque/MMX/MapPack/runtime closure remains open. See [entry proof](native_replacement/178070_effect_reference_element.md). |
| `313290`, solver hull vertex append | One exact Primary native default plus shared scalar DATA installed; component scope closed | Both compilers pass 192 original calls / all 32 sites / 4,224 complete packets, source/fault/feedback controls and four defects. Seven source modes each pass 768 calls and 24 refusals. All six distinct registered checks have green receipts; the earlier 5/6 fixture failure is preserved and its affected retry passes 2/2. Full generation, four whole syntax contexts and catalog26/26 pass. Closure native-solver-hull-append-closure-20261110/report.json records 15 owners removed. World's different actual316E10 body is unchanged. |
| `314710`, solver hull query wrapper | Private typed context and narrow public value reuse; general child/default unbound | Both sanitizer compilers pass 128 explicitly separated original segments / all 53 sites / 2,430 complete packets and 85 genuine RDTSC input replays, plus 256 canonical prefixes, 12 hostile cases, six observer-feedback aliases and three defects. The registered private gate passes 1/1 and the two registered value checks pass 2/2. Component closure native-solver-hull-context-closure-20261110/report.json records all 14 owned trees removed. Existing strictly admitted public facade passes 623 declared cases / eight compiler checks and the genuine 1,479-frame retained-data regression under eight profiles; the full 742-site child313BB0 and whole-wrapper return remain open. |
| `BACD0`, inherited marker-owner parent | Four defaults installed after R21; dense and exact-provider component scopes closed | Four source defaults plus real Effect/public integration are installed. The frozen dense/read-only-provider component scope passes 841 original paths / 9,251 comparisons / 184,382 complete packets per compiler, nine compiled defects, 12,500 public comparisons, ten whole syntax contexts, registered 5/5, Clang, catalog25/25 and the composed affine regression. Closure native-marker-owner-closure-20261110/report.json records 38 owners removed. A later audit found provider-policy stability was a proof assumption rather than an admission capability; the exact-owner repair now passes registered 3/3, Clang, eleven compiled defects and 180 mutation/reference routes. See [provider policy](native_replacement/REQUIRED_OWNER_POLICY.md). Opaque MMX and MapPack remain open. |

The childless `2E8D20` zero-shape support default is now installed in the
exact Primary owner, with its common generator/specializer/catalog hooks and
shared public DATA reuse. Its component scope passes registered 4/4, installed
Clang, full generation/four syntax contexts, 27 prior catalog cases and the new
exact-owner case. All 18 recorded owned trees are removed; closure:
`native-zero-shape-support-20261110/closure.json`. The raw 8+8-byte and existing
public 16-byte store protocols remain separate. This change postdates R24;
its coherent runtime, wider FP/MMX and physical atomicity gates remain open.

The later `306790` box-shape support default and public DATA reuse are also
installed in Primary, with exact binding/generation/catalog hooks. Their local
PUSH publication now preserves the retained provider ABI separately from the
physical CPU oracle; the same follow-up repair is accepted for Zero. Combined
registered checks pass 8/8, plus current Clang physical/source checks and
catalog regressions. Box closure:
`native-box-shape-support-20261110/closure.json`. The original Zero closure is
unchanged; its later correction is
`native-zero-shape-support-20261110/source-publication-correction.json`.
All listed completed owners are removed. Both defaults postdate R24, so their
coherent runtime qualification is pending.

The private `313390` solver support-pair kernel also passes both sanitizer
compilers: 160 complete original calls, all 75 sites, 5,280 parent packets,
320 genuine polygon-child calls and six compiled defects per compiler. Its
private closure records all seven owned scratch trees removed
(`native-solver-hull-support-pair-private-closure-20261110/report.json`). Its
first registered gate is included in R22. Other virtual support owners,
the public facade and production default remain open.

## Completion gates

- [x] Create the active migration goal and this checklist.
- [x] Read and follow `AGENTS.md` and `docs/TEST_STORAGE.md`; preserve existing
  assets, original references, selected runtimes, source snapshots and unrelated work.
- [x] Generate the initial [source inventory](native_replacement/INVENTORY.json):
  187 generated units and 8,797 source-qualified function instances. This is
  now a lower bound: compiled generated code in three files without the
  `_generated.cpp` suffix and other instruction-shaped native-named owners
  need additional inventory/accounting, described below. The
  conservative static production candidate closure contains 177 units / 8,729
  instances; duplicates, uncertain registrations and existing native hooks are
  explicitly identified. The 8,794 address-named definitions agree with an
  independent scan; three descriptive owners (`producer`, `run_status`, and
  `source_run_tu15_power_dpc`) also contain translated work and are included. This
  corrects 924 omitted `[[gnu::noinline]]` MapPack11 functions in nine linked
  units; the earlier 7,870 count was incomplete. Counts are not runtime execution.
- [x] Collect the configured Linux x86_64 Release production closure through
  CMake's File API: 180 generated units / 8,749 function instances, 224
  configured source aliases and 149 generator receipts, with no unresolved
  aliases/dependency IDs in the recorded cohort. This corrected three sound
  units missed by static CMake parsing. Immutable evidence is under
  `docs/native_replacement/evidence/linux-release-production-closure-20261108*.json`.
  Later CMake/source changes require fresh graph/binding qualification; these
  recorded cohorts do not automatically establish current runtime execution.
- [x] Build optional disposable execution-accounting aliases after native
  binding and operand specialization. The all-configured-target pilot covers
  184 units / 8,759 source-qualified functions in 248 alias variants, with zero
  source drift. It preserves service callbacks and native admission; complete
  native-only production execution coverage remains a separate unchecked gate.
  The accounting-enabled r6 File API cohort separately binds all 180 production
  units through 224 aliases and 329 receipts in 171 configured targets, including
  both partitioned units, with no unresolved source/dependency identities.
- [x] Record bounded whole-engine route accounting: eight 90-tick Coagulation/
  Zanzibar static/moving 1p/4p captures, with zero active scopes or omitted rows.
  The initial frozen cohort records 879,151,865 literal observations in 2,784
  fallback functions. The [source-qualified hot queue](../build/test-results/native-execution-hot-queue-20261109/hot-queue.md)
  preserves canonical/actual identities and source drift. No-body returns,
  unentered legacy variants and nongenerated Effect owners do not establish
  complete native dependency closure or performance gains. R24 now records
  701,794,917 observations / 2,736 fallback functions; the latest
  [queue](../build/test-results/native-execution-hot-queue-r24-20261110/hot-queue.json)
  retains the matching frozen source and later Primary drift separately.
- [ ] Inventory every production translated function by owning unit, source
  hash, actual image-qualified identity, native route, residual callees and validation state.
- [ ] Close or explicitly isolate every conditional legacy production route;
  `12F5E0` has real MapPack11 preload/render resource callers, while `2E8F00`
  remains an exported dynamic-dispatch owner with actual execution unproved.
- [ ] Classify platform implementations separately from literal instruction
  execution. Compiling generated instruction-by-instruction C++ does not
  qualify it as a native replacement.
- [ ] Replace every remaining translated production function, including
  startup, rare/error branches, campaign-only paths and per-map dependencies.
- [ ] Bind replacements in production and their generators/build recipes;
  authenticate canonical bodies so source drift cannot silently reuse a stale kernel.
- [ ] Prove the complete observable contract against independent original
  references: memory and ordered stores, callbacks, return/ABI state, rounding,
  exception behavior, aliases, ownership and synchronization where applicable.
- [ ] Prove each native path is actually exercised and no production execution
  falls back to translated instructions. Record refusals and residual identities.
- [ ] Qualify original gameplay and presentation, campaign transitions, online
  transitions and all shipped multiplayer maps at 1p/4p where applicable.
- [ ] Run deterministic full-frame parity, including motion/interpolation and
  failure cases; retain bounded hashes/diagnostics rather than raw captures.
- [ ] Measure representative CPU/GPU frame time after each coherent integration;
  rank further work by measured cost, not static shared-call-tree attribution.
- [ ] Build a coherent source snapshot, qualify its complete runtime and
  launcher integration, then select that qualified runtime.
- [ ] Retire obsolete translated production routes and temporary probes;
  retain reference inputs/provenance, bounded reports and required regression tests.
- [ ] Verify all owned scratch/build artifacts removed and document any
  explicitly retained large reference artifacts before completion.

## Work queues

Each row remains open until implementation, dependency closure, production
routing, independent parity and actual runtime coverage are all established.

| Queue | Concrete next owners / dependencies | Complete |
| --- | --- | --- |
| Inventory and measurement | Exact callback-PC census, actual image remaps, direct/dispatch/indirect edges, per-unit/function migration ledger | [ ] |
| Conditional legacy variants | Nine linked MapPack11 units / 924 translated functions; explicit image/source-world path, `12F5E0`, dynamic `2E8F00` and remaining owners | [ ] |
| BSP and spatial registration | `14CDB0` / `14CE30` leaves; `14CEA0`, `14D0E0`, `BA630`, spatial lists and allocation | [ ] |
| Object lifetime and relocation | `B95D0`, `B9460`, `BF050`, node rebuilds, `1D30F0`, native physics delivery and cleanup | [ ] |
| Havok world and contact | Actual `2EC4B0` / `2EC9B0`, world/solver/contact residuals, GJK/producers, listeners and deferred ownership | [ ] |
| Players, weapons and vehicles | Tick/scheduler closure, combat actions, vehicle environment/director/controller, inventory, damage, effects and transitions | [ ] |
| Models and rendering | `23670`, `3DAF0`, `22830`, PRT/projection helpers, animation, renderer command/cull/shadow/effect dependencies | [ ] |
| Campaign and scripting | AI actors/frame, scene construction, scripting, streaming/BSP transitions, audio and save/load dependencies | [ ] |
| Audio and presentation | Runtime sound allocation/update/playback, effects, UI, frontend/loading/movie dispatch and platform services | [ ] |
| Full integration and delivery | All maps/campaign scenarios, runtime census, full-frame parity, performance, qualified launcher runtime | [ ] |

## Current implementation evidence

These are component results, not completed queues or proof of zero remaining
emulation. Shared source-state bank/ABI bridges remain where surrounding
callers still use that published state; native algorithm bodies omit literal
instruction dispatch and intermediate emulated integer-flag updates.

| Actual TU1.5 entries | Native work | Current evidence / remaining gate |
| --- | --- | --- |
| `15CB60`, `15CC70`, `15CDF0`, `15CD30` | Typed authored-reference selection and genuine LCG/retry DATA are now default; the unchanged old helper remains an explicit instruction-shaped reference path | [Bound GCC sanitizer/Release and independent Clang proof](native_replacement/15CB60_vehicle_choices.md): 164 original cases, 328 native normal executions, 934 physical prefixes, all 266 sites, 2,812 full pre-I/O packets per normal native route, three positive retry families, exact traced/refused observations and body/semantic mutation rejection. Fresh raw/prepared whole-Primary syntax passes. Page-fault atomicity, MCC/live caller integration and runtime coverage remain open. |
| `14CDB0`, `14CE30` | Structured packed BSP traversal and oriented plane extraction, installed in authenticated build-local source | 8,006 cases each in native/reference/verification modes; 8,000 native cases plus six intentional diagnostic/image refusals. Another 1,062 adapter-thrown read/write fault prefixes pass with exact partial GP/XMM/flags, stores, MXCSR and PC. Independent review and distinct-NaN cohort pass. Full-frame/runtime coverage pending. |
| `2E44D0`, `2E46E0` | Native collision transform kernels with explicit SSE destination semantics | 1,536 cases in each native/reference/verification mode; 384 edge cases match unchanged original i386. Original MOVAPS alignment is now enforced: 90 actual hardware alignment-fault cases plus two normal controls match all GP/XMM/flags, FP state, memory, ordered stores and exact fault PC. Four matrix/orientation leaves also pass 3,873 adapter fault prefixes across 138 normal/alignment cases with zero translated callbacks. Full-frame/runtime coverage pending. |
| `23520`, `23580` | Native PRT coefficient offset/count and transform packing kernels; default production/generator hooks | 105 original-XBE cases, complete banks/stores/GP/XMM/flags. ASan/UBSan pass; leak detection excluded because this environment uses ptrace. Full-body generation authentication and semantic mutation rejection pass. Full-frame/runtime coverage pending. |
| `2E9DF0`, `2E9FD0` | Packed broadphase edge-index decrement and ordered two-edge compaction | 2,048 cases each in native/reference/verification modes; 256 unchanged-i386-XBE cases pass, including direction flag and MMX/x87 ownership. Normal-return acceptance; fault-prefix and runtime coverage pending. |
| `23C80`, `1456F0` | PRT projection and matrix inverse/cofactor kernels under `23670` | Physical original and ASan/UBSan combined 210-case cohort passes, including aliases, FP special values and direction-sensitive in-place copies. Normal-return acceptance; fault-prefix and runtime coverage pending. |
| `14D0E0` (three generated copies) | Structured recursive cluster-portal flood with explicit `14CEA0` dependency | 120 full-driver cases and 595 injected read/write fault prefixes pass against canonical bodies with real predicate callees, both default and forced-reference routes. Another 120 cases run the fully specialized four-function closure with zero translated instruction callbacks. Source/generator authentication covers all three copies. Independent whole-driver hardware reference and full-frame/runtime coverage pending. |
| `14CEA0`, `123210`, `243450` | Sphere/portal predicate, dominant axis, circle/polygon dependency closure | 2,304 cases in each native/reference/verify mode across all three generated copies (20,736 passes); 384 unchanged-i386-XBE cases pass, including distinct plane owners, PC24/53/64, all rounding modes, 128 vertices, NaNs and x87 C1/exception state. Normal-return acceptance; exceptional partial ABI and full-frame/runtime coverage pending. |
| `2EA050`, `2EB0C0` | Quantized broadphase bounds decoding and handle adapter | 4,096 cases per native/reference/verify mode and 256 unchanged-i386 cases pass, including x87 PC/RC, aliases, stack alignment and float-spilled Z reciprocal. MOVAPS output alignment is enforced. Exceptional FP/partial ABI and runtime coverage remain open. |
| `2EBA20`, `2EB850` | Shared typed temporary DATA construction/destruction plus narrow retained ABI adapter | 1,536 native and 1,536 reference cases, including 430 exact residual owner boundary cases per mode, plus 185 unchanged-i386 fast-path cases pass. Genuine slow allocation/release/owned-array owners remain explicitly counted dependencies. New small `halo2_native_partition_temporary` library shares DATA code with world and object callers. |
| `145D50`, `145E60`, `148B20`, `22C10`, `22730`, `146100` | PRT matrix/vector multiply, SH basis, scaled coefficients, interpolation and native rotation polynomial | Combined physical original and ASan/UBSan 558-case cohort passes; complete banks, stores, GP/XMM/flags, MXCSR, x87 status/control, semantic drift and numerical mutation controls are covered. The rotation numerical body uses typed float/extended locals and native child calls. Exceptional partial ABI and full-frame/runtime coverage remain open. |
| `22CD0` | Complete structured nearest/opposite PRT sample controller | 287 physical original and ASan/UBSan cases pass, including 24 genuine opposite-copy alias cases. All named branch families have positive recorded coverage; three children execute native kernels. Exceptional partial ABI and full-frame/runtime coverage remain open. |
| `235E0`, `23670` | PRT cache lookup/build controller | 53 and 134 physical original / ASan/UBSan cases pass respectively. The latter also compares 135 genuine `130980` entry ABI snapshots, including all XMM lanes. `130980` and its reached lifecycle children remain explicit closure gates; fault-prefix and runtime coverage remain open. |
| `22830` | Native probe rotation and clock/cache update controller | 68 physical original / ASan/UBSan cases pass, with every named branch family reached. Actual full generation replay and eight drift controls authenticate the original slot reset before its earlier narrow retirement. Forward-string ABI; fault-prefix and runtime coverage remain open. |
| `2E31E0`, `2E3250`, `2E2E30` | Shared typed array reserve/growth/copy DATA owners with retained ABI adapters in three production copies | 9,216 native/reference cases and 320 unchanged-i386 cases pass, including actual allocator entry boundaries. Real production Havok allocation/release outcomes and exceptional memory-fault ABI remain open. |
| `2EC9B0` | Native broadphase removal, pair/cell enumeration and dense relocation | 2,304 cases per native/reference mode, including 256 exact actual-owner boundaries, plus 158 unchanged-i386 cases pass. Native parent/edge/temporary/array composition emits zero translated callbacks. Real allocator closure, arbitrary exceptional ABI and live coverage remain open. |
| `2E9CF0`, `2EAFB0`, `2EC4B0` | Packed endpoint increment, ordered insertion and whole broadphase addition | Child cohort: 3,072 cases per mode and 256 unchanged-i386 cases. Parent cohort: 2,304 cases per mode and 158 unchanged-i386 cases, including exact owner boundaries, pass with zero translated composition fallback. Real allocation/release and exceptional ABI remain open. |
| `2C390`, `E7BC0`, `BCDF0`, `1346C0`, `1349E0`, `11A360`, `3E4D0` | Native lighting defaults, object flag/lookup, RGB conversion, direction normalization and color-step parent | 885 unchanged-i386 and ASan/UBSan cases pass, including caller live 80-bit x87 values, all TOP positions/status flags, rounding/precision modes, ties, NaNs and writable aliases. The default helper is now authenticated in all five compatible production copies; 48 body-drift controls and all five fresh generator/syntax replays pass. Its maximum admitted caller depth of six is covered. Older incompatible shapes, exceptional ABI and runtime coverage remain open. |
| `130980` (primary and shadow copies) | Structured native resource-request controller with genuine acquisition, promotion, yield, completion and publication boundaries | 3,072 normal cases, now composing genuine/native `22A680`, 2,816 exact service-boundary prefixes and 256 unchanged-i386 normal/first-boundary cases pass under ASan/UBSan. Complete banks, ordered accesses/stores, GP/flags/XMM/FP and cursor compare. Four remaining real service outcomes, arbitrary memory faults, reuse with the existing host DATA controller and live coverage remain open. |
| `22A680` | Native resource publication ABI sharing the existing typed descriptor-fixup DATA owner | 384 unchanged-i386 cases pass under ASan/UBSan, including signed counts, all descriptor kinds, indirect buffers and live stack/index/offset/allocation aliases; complete GP/XMM/flags/FP, banks, ordered stores and canonical ordered accesses compare. Four shared resource/binding/physical CTests pass. A small `halo2_geometry_resource` library supplies both cache and world consumers. Arbitrary memory/division-fault partial ABI and live coverage remain open. |
| `233250`, `233420`, `149DA0`, `149E00` | Shared native pool allocation/release and sized-router ABI adapters | 93 genuine initialized-bank cases per native/reference mode pass unchanged-i386 comparison: 87 normal calls and six real required-owner entry prefixes, 139 callee ABI packets, 1,569 ordered reads and 1,031 stores, all caller alignments and zero native fallback. Official CTest and existing GCC/Clang DATA regressions pass. Fixed/secondary `232D00`/`232D20`, lazy `149930`, imported CRT release and exceptional partial ABI remain open. |
| `2E10A0`, `2E1110` | Shared typed slow stack-arena allocation/release with retained ABI adapters | Combined genuine arena/sized/pool cohort passes 114 cases per mode (107 normal calls and seven required-owner entries), 202 callee ABI packets, 2,255 reads and 1,547 stores. Arena entries cover every original source site; release uses genuine unchanged-original allocation preparation. New shared library and official CTest pass; GCC/Clang DATA fault/alias/mutation regressions pass. Secondary/fixed and exceptional ABI remain open. |
| `BC200`, `1D8C80`, `1D8D80`, `BCD80` | Native lighting-source and raw RGB-row selection across seven production copies | 278 unchanged-i386 / ASan/UBSan cases pass with full normal ABI, aliases and all pinned generation shapes. All four relevant generators replay, including two exact archived AI reference banks recovered only into owned scratch. Fresh normalizer and difficulty shapes retain separate whole-body pins and independent original proofs. Exceptional ABI and runtime coverage remain open. |
| `24570`, `3EA20` | Native vector length / point distance with exact returned x87 ST0 | 608 unchanged-i386 / ASan/UBSan cases pass, including exact new 80-bit ST0, all caller x87 values/TOP/status/control, GP/flags/XMM/MXCSR and banks. All four compatible TU1.5 copies and three generators are bound. Two older State-only death-startup copies, invalid temporary-stack depths, and exceptional ABI remain open. |
| `3DD00` (three WorldState copies) | Native model light-color parent using typed child kernels | 363 unchanged-i386 cases, 399 exact child-entry ABI packets and 40 drift controls pass. Primary, map-world and combat copies are authenticated. An older unit-object State copy, exceptional partial ABI and runtime coverage remain open. |
| `232AD0`, `232D00`, `232D30`, `232C80`, `232D20` | Shared typed fixed/secondary heap allocation, alignment-gap search and release with retained ABI adapters | The combined allocator cohort passes 239 cases per native/reference mode: 234 normal returns and five genuine required-owner entry boundaries, 519 complete callee-entry ABI packets, 24,576 ordered reads and 10,528 stores, with zero native translated fallback. All source sites in these five functions are covered, including real initialized fixed/secondary banks, all stack alignments, direction flags and live frame/header/saved-register aliases. The shared library and official CMake gate pass; 436 allocation DATA transactions pass ASan/UBSan/LSan. Lazy `149930`, tagged raw routes, imported CRT release, exceptional partial ABI and physical page-fault atomicity remain open. |
| `149BF0`, `149C40`, `233160`, `2331A0`, `232AA0`, `232AC0`, `2E1030` | Native raw allocation/release routing, tagged payloads, fixed wrappers and genuine CRT import forwarding | The combined genuine-bank cohort passes 349 cases per native/reference mode: 340 normal calls and nine explicit real-owner entry boundaries, 836 complete callee-entry ABI packets, 39,172 ordered reads and 17,012 stores, with zero native fallback. Ten non-`run_` transport entries are explicitly counted; fixed/tagged/tail helpers cover all original sites. Both shared raw/main-heap libraries and official binding/ABI CTests pass; existing typed raw DATA regression passes GCC/Clang with negative controls. Lazy `149930` and actual `1CB560` CRT ownership, post-default returns, exceptional partial ABI and physical atomicity remain open. |
| `1AB330` (Arena canonical `1A5080`) | Structured native async task ordering with live read-history publication | 512 unchanged-i386 / ASan/UBSan cases cover all 56 original sites, complete return GP/flags/XMM/FP, banks and ordered stores. Canonical read/write/cursor streams compare in both actual and older published observation namespaces, eight diagnostic/image refusals preserve state, and full-body/resolver drift controls pass. Fresh complete Arena generation and syntax replay pass. Physical implicit-read stream coverage, arbitrary memory-fault ABI, the older MapPack image and the queue insertion/promotion parents remain open. |
| `1232C0` (Arena canonical `122020`, plus Shadow actual copy) | Native priority/read-locality queue insertion composing native `1AB330` | 512 unchanged-i386 / ASan/UBSan cases exercise all 70 parent sites and compare 480 full comparator-entry ABI packets. Both authenticated source copies, whole banks, ordered stores, canonical read/write/cursor streams, caller alignments and live frame/queue-link aliases compare. Four official binding/physical CTests pass; fresh complete Arena (17 bodies / 730 instructions) and Shadow (147 bodies / 18,469 instructions) outputs are byte-identical and syntax checks pass. Exceptional partial ABI, physical implicit-read coverage, the older MapPack image and promotion/platform ownership remain open. |
| `1236A0` | Shared typed owned-generation/unlink/reprioritize/reinsert policy with real mutex and queue children | The instruction-shaped helper is preserved only as a reference; the default ABI and public `source_async_reprioritize` share a true DATA core. Registered GCC sanitizer/Release 5/5 and independent Clang pass 512 real mutex transactions, 1,536 unchanged-i386 segments, full caller80/TOP, 267 retained interrupted-read pairs, 14 refusals and two compiled policy mutants. Public policy passes 7,168 cases plus retail ownership/read fixtures. Exact installed prefix/default/reference control and genuine pending-worker regression pass. Promotion fresh body is identical and raw/prepared full Primary syntax passes; 289 unrelated pre-existing FP-lowering body changes prevent claiming whole-unit byte equality. Whole Xbox mutex/scheduling equivalence, live World registry/epoch admission, observer preimages and physical/write-fault atomicity remain open. Closure: `native-async-promotion-data-closure-20261109/report.json`. |
| `1E5810` (three copies) | Shared typed signed record search with lazy key/base/stride/result cells and retained ABI adapter | 360 native comparisons against 120 unchanged-i386 cases pass with full GP/flags/XMM/FP, live caller 80-bit values, banks and ordered stores. Eight source-reference read/store/observer alias regressions, six admission refusals, 14 body/resolver drift controls and official ASan/UBSan CTest pass. Primary, AI actor and AI frame generation/syntax replay pass. Exceptional partial ABI and whole-engine runtime coverage remain open. |
| `1E3270` | Native descriptor-slot/datum-to-object lookup with retained normal ABI | 168 unchanged-i386 cases pass in the registered sanitizer gate and optimized Release, covering all 17 original sites and 6,226,752 exact ABI/bank/store bytes. Native CMP/AND/SHL captures the original CPU's undefined AF behavior; no flags are masked, and the canonical shift helper is explicitly not the AF oracle. Eight read/store/GP alias supplements, six refusals, four body-drift controls and complete fresh primary generation/syntax pass. The shared typed DATA extraction is separately requalified in sanitizer and Release over the same 168 cases / seventeen sites, with its native undefined-AF transport unchanged. Exception ABI, older image variants and runtime coverage remain open. |
| `12F040`, `12F0C0`, `13FD10` | Shared typed physical object/page epoch reset, advance and rebase with complete retained ABI and actual-owner dispatch | 244 unchanged-i386 cases cover all 120 sites and 384 full actual child-entry ABI packets, with zero native instruction callbacks or fallback. Both observed and observer-free retained-memory protocols pass 2,477 full fault prefixes, including saved-frame aliases and partial GP/flags/XMM/FP/cursor/bank/access histories. Real dispatcher activity and independent Raw/Tick reference controls pass; Epoch reference mode refuses native execution. The registered sanitizer test and shared raw/epoch library build pass. Physical page-fault atomicity, older images and runtime coverage remain open. |
| `1707A0` (primary and AI frame) | Native model-default quaternion/translation gather into 32-byte pose rows | 384 comparisons against 96 unchanged-i386 cases pass in GCC ASan/UBSan, GCC Release and Clang ASan/UBSan, covering all 46 original sites, up to 255 nodes, source/output/descriptor/saved-stack aliases, exact GP/flags/XMM/FP, live 80-bit callers, banks and ordered stores. Half the comparisons use real empty observers. Ten canonical read/store mutation cases, eight admission refusals and measured forced-reference execution pass. Authenticated prefixes, the registered CMake gate, and both complete fresh generator/syntax replays pass; the closure receipt is `native-model-default-pose-closure-20261109/report.json` under `build/test-results`. The later typed-phase adapter also passes 418 retained-memory prefixes and 66 observer exceptions in GCC sanitizer/Release and Clang sanitizer gates, with exact partial GP/flags/FP/cursor/access histories. Physical fault atomicity, implicit stack-read coverage, older incompatible images and runtime coverage remain open. |
| `22A5C0`, `32AE70`, `32ACD0` | Native tick conversion and signed division / low-64-bit multiplication, bound through the authenticated primary owner dispatcher | 640 integer and 768 full conversion unchanged-i386 cases pass under GCC 16 and Clang 23 ASan/UBSan, including all 89 integer-helper sites, all 32 conversion sites, 1,536 exact callee-entry ABI packets, 16,710 explicit operand reads, complete banks/stores, x87 precision/rounding/sticky status and exact returned 80-bit ST0. Restored FP/load/store ordering additionally passes 3,072 intermediate full-GP/FP/active-80-bit phase snapshots. Caller 80-bit NaNs, infinities, denormals, signed zeros and full-precision values remain exact; integer helpers also cover eight live callers. Official CMake, production dispatcher activity, independent raw-reference control, 12 diagnostic refusals, three forced-reference refusals and two dispatcher drift rejections pass. Full original-byte pins cover all three entries. Other image/caller variants, unmasked/division/memory-fault partial ABI, physical implicit reads and complete clock/lazy-heap ownership remain open. |
| `BCEE0` (three copies) | Shared typed object scan with retained prefix capture and normal ABI publication | 672 native comparisons / 224 unchanged-i386 cases pass under ASan/UBSan with 19,464,864 exact bytes, 14 whole-body/resolver drift rejections, exact canonical read/store streams and final PC, and 12 mutation aliases including source ABI events over a suppressing retained domain. All three complete generators and inline-core syntax replays pass. Superseding forced-reference evidence measures refusal, 22 literal callbacks, final PC `BCF65` and returned EAX 0; the earlier environment-name assertion is invalidated. Fault-prefix ABI, per-access exceptional state, other image variants and full runtime coverage remain open. |
| `3DDC0` (five WorldState copies) | Structured model light-cache parent using native defaults/color kernels and real effect-pool owner APIs | 122 unchanged-i386 / ASan/UBSan cases, 654 complete callee-entry ABI packets and 34 whole-body/guard/presented-validation/resolver drift controls pass across Model, Primary, Map-world, Combat and Shadow. All five generator/syntax replays pass. The later datum-allocation cohort composes 112 native `16E6A0` and 338 native `16EA60` calls with zero residual instruction callbacks in this qualified normal subtree. Older death-startup State copies, exceptional ABI and runtime coverage remain open. |
| `126190`, `126480` | Structured resource-record search and inactive count, preserving live bounds, occupancy and descriptor read order | Search: 400 comparisons across two copies / 200 physical cases, all 47 sites, 12 canonical aliases and ten authentication rejections. Count: 190 physical cases, all 42 sites, 12 live read/store aliases and four body rejections. Official ASan/UBSan and Release gates and complete fresh generator/syntax replays pass. Arbitrary exceptional ABI and runtime coverage remain open. |
| `1E5AF0` | Structured node-resource eligibility with genuine `126200` tail handoff | 1,032 native and 1,032 forced-reference transfers across three copies; per copy 168 normal returns, 112 genuine child-entry packets and 64 pre-read prefixes. All 19 sites, 16 authentication controls and seven admission refusals pass. `126200` was residual in this cohort and is separately ported below; implicit RET reads, page-fault atomicity and runtime coverage remain open. |
| `16E6A0` | Shared typed datum allocation in Effect and five generated owners | 11,304 comparisons over 1,210 physical cases (207 normal, 1,003 memory/observer prefixes), all 78 original sites and 5,448 live GP/full-flag I/O packets pass. Official ASan/UBSan, Release and Clang proofs, 29 authentication controls, five complete generators and scalar mutation tests pass. Logical 80-bit x87 topology is checked at stopped prefixes; partial instruction writes and arbitrary observer mutation remain separate limits. |
| `16E8A0` | Shared typed datum deletion, three compatible copies and authenticated actual-owner dispatch | Thirteen comparison modes cover 138 physical / 52 scalar cases, all 62 sites, 629 memory and 109 observer prefixes with complete retained ABI. The official ASan/UBSan CMake gate and specializer regressions pass. Older MapPack11-only copies remain residual; physical undefined shift/multiply flags and page-fault atomicity remain separately unqualified. |
| `2A0230` | Shared typed 2D BSP traversal with complete normal ABI in AI/death copies and actual-owner dispatch | Official ASan/UBSan and Release pass 896 comparisons / 128 physical cases across seven routes, all 30 sites, 4,544 complete pre-I/O GP/flags/XMM/FP/logical-80 packets and 29,736 explicit reads. Full source/resolver pins, ten body/resolver rejections, two dispatcher mutations, nine admission refusals and measured reference fallback pass. AI/death complete generation and syntax pass. Physical implicit reads and complete arbitrary memory-exception ABI remain unqualified. |
| `1E6E80` | Shared typed BSP polygon projection, map-world body and authenticated actual-owner dispatch | Official GCC ASan/UBSan, GCC Release and Clang pass 784 transfers / 196 physical cases per mode, all 97 sites and 13,549 complete pre-I/O GP/flags/XMM/FP/logical-80 packets. Seven admission refusals, 12 drift controls, shared DATA tests and fresh primary/map generation plus syntax pass. Arbitrary memory/observer exceptions, active MMX and full parent/runtime closure remain open. |
| `13FE00` | Shared typed page-window age comparison with full retained ABI | Official ASan/UBSan CMake and nine specializer regressions pass. Four modes cover 92 physical cases, all 27 sites, 672 full pre-I/O packets, 580 reads, 92 stores and 328 memory/observer prefixes per mode. The legacy scratch-flag wrapper retains its old interface. The native `13FE50` parent is qualified below; its real retirement/device/synchronization backends remain open. |
| `145560` (Effect owner) | Shared native matrix composition with lazy SSE activation and explicit two-address NaN operand order | GCC ASan/UBSan, GCC Release and Clang each pass 1,632 comparisons: 192 physical normal cases through four native and one retained route, 336 physical prefixes through two native routes, all 69 sites and 43,776 complete I/O packets across both route kinds. Zero native callbacks; retained routes preserve all 69 callbacks. Six authentication changes, nine admission refusals, matrix fault/alignment, specializer and real emission caller regressions pass. Arbitrary observer mutation, partial physical writes and whole-runtime qualification remain open. |
| `33B590` | Shared native clock-cell sampling through the real platform refresh and input journal | Official clock/lazy-DATA gate passes 2/2; 162 physical comparisons over all three copies/sites and 4,011,120 exact bytes pass, plus 12 live record/replay comparisons, four real existing-backend reads and eight genuine executor refusals. Full primary/input/combat generation and syntax pass. All three service observations and the actual `595` refresh remain present; raw historical counters are unchanged. The private `149930` parent remains unbound. |
| `1E5C80` | Typed node-resource lifecycle with real lookup/eligibility/resource handoffs in all three production copies | GCC ASan/UBSan, Release and Clang each pass 1,580 native and 1,580 forced-reference transfers across three copies plus the fresh literal variant: 110 physical returns, 50 actual `126200` entry stops and 235 stopped parent reads, all 76 parent sites, full retained GP/flags/FP/live80/banks and stack/global/descriptor aliases. Seven admission refusals and 26 authentication changes pass. Full primary/AI-actor and corrected 49-reference, 691-owner AI-frame generation/syntax pass. Real resource-owner returns, arbitrary exceptions, child read cursor PCs and whole-runtime qualification remain separate. |
| `1E6CB0` | Shared typed leaf-surface BSP query composing the real native 2D and polygon owners | Final GCC ASan/UBSan, Release and Clang pass 1,856 comparisons / 232 physical cases each, all 252 parent/child sites and 9,410 complete pre-I/O, callee/return and temporary logical-80 packets. All three production copies, their retained originals and the separately proved fresh C1/spill form pass; 31 drift controls and seven admission refusals pass. Full primary/49-reference AI/death raw and specialized generation/syntax and public DATA regressions pass. Arbitrary exceptional ABI and recursive `1E6980` caller closure remain open. |
| `126200` | Typed resource touch with genuine search/allocation/clock and maintenance handoffs in all three copies | Official sanitizer and Release gates each pass 987 native and 987 reference transfers: 136 physical returns, 36 actual child-entry cases and 157 stopped parent reads; all 60 sites and 1,296 complete owner-entry ABI/FP/live80 packets per mode. Thirty authentication mutations and seven admission refusals pass. Full primary, 49-reference AI-frame and AI-actor generation/syntax pass. Real `1264E0` maintenance/page/job closure and whole caller/runtime composition remain open. |
| `1264E0` | Native two-pass resource maintenance with real count/cursor, page outcomes and job-entry handoffs | Official sanitizer and Release gates each pass 391 native transfers: 96 full returns, 32 genuine owner-entry stops and 263 stopped parent reads; 1,589 complete owner GP/flags/SIMD/FP/live80 packets, all 96 parent sites, nine authentication controls and seven admission refusals. Another 128 raw-reference normal/entry transfers pass per config. Sole primary and common generator default binding is installed. Actual job-return/backend composition, `126060`/`1260C0` and specific allocation closure remain open; entry stops are not supplied completions. |
| `126060` | Native animation resource-page selection with genuine page/datum allocation handoffs | Official sanitizer and Release gates each pass 156 native and 156 reference transfers: 96 full returns, including 64 caller aliases, and 60 stopped parent reads. All 31 sites, 236 complete real-owner entry packets, seven authentication mutations and seven admission refusals pass. Sole primary/common generator binding and fresh complete primary generation/syntax pass. Separate `13FE50` and datum parents are qualified below; complete returned-backend composition and whole-engine coverage remain open. Closure: `native-resource-page-closure-20261109/report.json`. |
| `1262B0` | Shared typed animation-resource wait; native default in Primary and AI-frame with real host worker/file/yield/synchronization services | Official paired sanitizer/Release plus AnimationRead/ResourcePage integration pass 4/4 with zero skips or drift. Per config: 72 default and 72 forced-reference calls, sixty unchanged-original segments / all 24 sites, sixteen authentication mutations and seven refusals. Actual worker-owned file payloads/counts and released synchronization ownership are checked; no completion values are supplied. World pending-worker integration and genuine promotion mutex-owner/platform scheduling remain open. Closure: `native-animation-resource-wait-closure-20261109/report.json`. |
| `1260C0` | Native animation resource-read CPU controller using the existing synchronous World I/O policy | Official bound sanitizer and Release gates each pass 208 native and 208 reference transfers: 24 backed full returns, 24 genuine I/O entry stops and 160 stopped reads. All 64 sites, 188 complete I/O/wait entry packets per route, ten authentication mutations, seven refusals and fresh primary generation/syntax pass. The shared I/O provider also passes 3,680 old/new policy checks per config. Real pending-job promotion/yield, MCC I/O/async acceptance and whole-runtime coverage remain open. Closure: `native-animation-resource-read-closure-20261109/report.json`. |
| `12FCB0`, `4057F0` | Native resource-associated busy wrapper and actual D3D resource/fence status query | Official sanitizer and optimized gates pass the bound direct, DeathCycle, Combat and real actual-owner shim routes, with complete original entry/final ABI, banks and I/O. The sanitizer integration gate also passes page-allocation DATA and specialization (3/3). Native routes emit zero translated callbacks/fallback; independent reference-group isolation passes. Device counters and fences retain their real backing; no GPU completion is invented. Whole-runtime/device submission and page-parent ABI closure remain open. |
| `16E860`, `16E770` | Shared typed datum initialization and allocation at a specified slot, native by default in five WorldState copies | Current GCC sanitizer/Release (4/4) and Clang sanitizer (2/2) gates pass: initializer 1,328 comparisons / 166 original cases / all 20 sites; parent 5,628 comparisons against 594 returns and 516 stopped original read/write/observer prefixes / all 74 sites / 28,253 complete pre-I/O packets. Twenty-four authentication mutations and ten admission refusals per component, measured retained controls, complete primary/UI/shadow generation and the 104-case PhysicalAllocation composition pass. The legacy audio scratch-flags ABI, physical page-fault atomicity and whole-runtime closure remain open. Closure: `native-datum-specific-closure-20261109/report.json`. |
| `2DBF74` | Native yield-status wrapper with a real shared host-yield service and sole primary default binding | Official sanitizer/Release gates pass 2/2: 256 default native/retained and 256 forced-reference calls per config, actual host yields, 256 unchanged-original service segments and all six wrapper sites. Eight authentication mutations, seven refusals, four frame/provider controls, complete GP/flags/XMM/FP/live80/bank/I/O comparison and fresh primary generation/syntax pass. World and DeathStartup share the existing real platform policy. Xbox scheduler equivalence, PUSH physical-fault atomicity, pending-wait composition and live asset/runtime acceptance remain open. Closure: `native-kernel-yield-closure-20261109/report.json`. |
| `1E6980` | Shared recursive BSP segment controller composing actual surface, 2D and polygon kernels | GCC sanitizer/Release and Clang gates each pass 4,986 comparisons against 554 physical cases, all 514 parent/child sites and 47,133 complete pre-I/O/callee/return packets. All three production copies, 26 authentication controls, seven admission refusals and complete primary/49-reference AI/death raw/specialized generation/syntax pass. Shared public DATA gates also pass. Exceptional memory/observer ABI, unsupported FP/MMX configurations and whole-runtime coverage remain open. Closure: `native-bsp-segment-closure-20261109/report.json`. |
| `1E68E0` | Shared typed BSP-segment setup; native default in Primary, AI-frame and Death | Official sanitizer/Release and Clang gates each check 4,095 comparisons over 273 unchanged-original fixtures / all 42 wrapper sites, with 32,618 full pre-I/O/callee/return packets. Fifteen routes include the three actual prepared copies; 1,911 native calls execute zero callbacks and zero literal evaluations, while reference controls execute 32,040 literal evaluations. Twenty-nine authentication mutations, eight refusals and all three fresh raw/specialized generators pass. Child/backend, wider exceptional domains and whole-runtime closure remain separate. Closure: `native-bsp-segment-setup-closure-20261109/report.json`. |
| `309940` (canonical `305E40`) | Shared typed authored-MOPP traversal; native default in both World observation APIs and canonical-State owner for TU1.5 and MapPack11 | Official paired GCC sanitizer/Release gate passes 6/6. Each image/configuration checks 21,285 native and 15,192 reference comparisons over 2,365 physical fixtures / 454 of 464 sites, including 907 stopped reads, 265 provider-store failures and 412 completed-write observer exceptions. Direct-native packets: 180,582; reference: 429,516. Twenty-six authentication mutations and eighteen refusals pass; before/after proof inputs match. Both complete generators reproduce their sources; all scratch is removed. Remaining diagnostic/allocator continuations, wider exceptional domains and whole-query/runtime closure stay open. Closure: `native-mopp-aabb-all-images-closure-20261109/report.json`. |
| `30AA70` | Shared native ray DATA/numerical controller, projection and typed integer/scale DATA cores | Two 899-line production parents remain translated (Death and AI-frame). GCC/Clang DATA gate passes 24/24 over 2,201 unchanged-i386 fixtures / 788 of 896 sites and 4,402 native comparisons per compiler, including hostile FP providers and eleven compiled mutations. Actual-input replay passes four profiles and all 89,795,481 before bytes. Private raw integer frame passes 1,364 physical cases / 1,619 native comparisons per compiler / 149 sites, including 45 actual alignment faults and retained read/store/observer prefixes; official sanitizer/release 2/2 passes. Strengthened private scale/integer frame passes 1,828 physical cases / 4,462 comparisons per compiler / 204 sites, including 410 pure-store failures, bounds/private-frame aliases, explicit FP edge inputs, actual live80 prefixes and hostile callbacks. Both compiled ownership defects are rejected. The shared raw primitive-key view adds 906 physical paths / 2,964 comparisons per compiler; the raw frame union reaches 231 sites, stopping before leaf fields. Registered shared scale/key suite passes 4/4. New plane/branch stages share native math and decisions: 1,859 plane paths / 4,706 comparisons per compiler and 2,001 branch paths / 4,990 comparisons per compiler, with exact live80/ABI/banks/events and 260 branch-stage sites. Registered plane/branch sanitizer/release suite passes 4/4; completed owners are removed. Shared crossing preparation passes 5,722 physical paths / 12,918 comparisons per compiler / 318 stage sites, including 4,924 retained prefixes and 61 alignment faults. Genuine native recursion passes 6,008 paths / 12,624 comparisons per compiler; shared post-child continuation passes 7,231 paths / 15,070 comparisons per compiler with real parent early returns. Leaf DATA/call arguments pass 1,118 paths / 3,388 comparisons per compiler before the first unprovided external child. The raw-stage union reaches 696/896 sites. Public integration and actual-input replay also pass. The genuinely returned collector composition now passes 408 whole calls + 521 interruption paths, 1,337 comparisons and 256,443 complete private packets per GCC/Clang sanitizer compiler; all 62 callback sites execute through the real query/BSP/publication subtree, with the retained inverse explicit. That historical qualified raw parent-site union was 861/896. Later genuine native filter/list/sphere and numerical continuation proofs now authenticate 880/896, leaving 16 diagnostic continuation sites. Both production parents remain unbound. Whole-function/MapPack/default admission and runtime closure remain open. See [entry proof](native_replacement/30AA70_mopp_ray_traversal.md). |
| `140310` | Shared typed page-list retirement with real callback resume and native datum deletion | Official five-test sanitizer cohort passes, including PageRetire, Window, ten specializer regressions and existing resource/path-arena consumers. The 12-mode bound proof covers 120 physical cases (112 native full returns, eight declared diagnostic boundaries), all 43 parent sites and 1,860 complete physical packets. Direct proof covers 1,916 memory/observer prefixes per control; each source copy adds 628 focused prefixes. Entry diagnostics deliberately use retained tracing. The genuine unassociated `12FD10` path covers 21/79 callback sites; associated fence/synchronization ownership remains open. |
| `32A660` | Shared typed stack probing with a retained ABI adapter in all four copies and actual-owner dispatch | Official sanitizer gate passes Stack, dependent PhysicalAllocation and specializer (3/3). Sixteen modes cover 168 unchanged-hardware cases, all 27 sites, 976 full pre-I/O packets per mode, 259 memory and 29 observer faults, and ten admission refusals. Admitted actual-owner modes record 684 native probe calls with zero translated callbacks/fallback. Full-unit Clang syntax and independent review pass. PhysicalAllocation now genuinely composes 176 native stack calls per mode. Physical page-fault atomicity, the parent allocation route and runtime coverage remain open. |
| `13FE50` (earlier DATA checkpoint) | Shared typed page-window/ring allocation algorithm; superseded by the retained/default checkpoint below | Official sanitizer DATA gate passes 1/1: 61 physical fixtures cover all 388 parent sites, 3,743 ordered heap reads / 1,036 stores, complete heap banks and result. Shared allocation, retirement and preference children execute; a genuine busy-provider test service is explicitly counted as translated, and an associated case stops at actual device-owner entry. No GP/flags/FP/caller-bank, full callee-entry or fault ABI/default binding is claimed. The retained ABI/default checkpoint below supersedes the earlier parent gap; real dependency/backend closure remains separate. |
| `13FE50` (retained ABI/default) | Shared typed allocator; native default in Primary and Shadow, with real Stack/Window/Retire/Effect/Busy children | Official bound sanitizer gate and independent Clang check 132 original fixtures / all 388 sites. Direct proof includes 23,242 full pre-I/O/callee packets, 449 independent canonical child packets, 41 saved-frame/row/selection feedback events, 5,667 provider and 680 completed-observer prefixes. Eighteen copied-entry modes qualify raw/specialized Primary/Shadow routing with 22,889 production-copy packets, twelve refusals and seven authentication mutations; explicit traced entry stops retain their declared fallback. Shadow fresh generation is byte-identical; Primary parent generation and whole-unit raw/specialized syntax pass, with unrelated pre-existing whole-file generator drift recorded. Real retirement/device/synchronization backends, legacy scratch-flags siblings and runtime closure remain open. See [entry proof](native_replacement/13FE50_page_allocation.md). |
| `FA5D0` | Typed halfword bit query with native GP/flags publication, sole primary default prefix and common generator binding | Final GCC sanitizer/Release and Clang each pass 882 physical cases (786 returns, 96 stopped reads), all seven original sites, 2,646 comparisons / 7,650 full pre-I/O packets per native/reference mode across direct, raw-bound and specialized routes. Six authentication mutations and six protocol/image refusals pass. Native admissions have zero retained continuations. Fresh whole primary generation/syntax preserves 22 native entry groups; independent review and five-test integration pass. Retained shift AF context is corrected through an exact authenticated primitive. Full runtime, physical page-fault and legacy-image qualification remain open. |

Normal-return acceptance does **not** close exception ABI publication. The
model typed bridges and FP/MMX broadphase/predicate bridges still need explicit
fault-prefix qualification and, where necessary, partial GP/flags/FP publication
on errors. The shared Machine bridge now publishes completed partial state;
BSP and four matrix/orientation leaf adapter fault cohorts pass. These checks
do not qualify untested FP/MMX lifetime failures. `14D0E0` lazily publishes the
last integer flags on exceptions; its independent capacity-read regression
and full 595-access fault sweep pass. Predicate exceptional lifetime remains separate.

The first frozen whole-engine cohort passed its full build, 11 component
checks and eight selected Coagulation/Zanzibar 4K frame comparisons at 1p/2p/4p,
including deterministic repeat controls. Its PRT physical CTest was skipped
because the original-image CMake option was absent; separate component
physical receipts remain valid. Timing reports were collected at 1p/4p, and
the private source/build/captures were removed. Evidence is under
`build/test-results/native-replacement-engine-20261109/`. These static-camera
checks do not establish motion, all-map coverage or native-only execution.

The first cohort measured native CPU/GPU means of 32.537/2.355 ms (Coagulation
1p), 31.509/9.246 ms (Coagulation 4p), 52.038/3.288 ms (Zanzibar 1p) and
52.602/11.876 ms (Zanzibar 4p). This shared-machine, single-order sample is
diagnostic; it does not establish a causal speedup or the 60-FPS target.

A second frozen cohort completed validation through
`tools/validate_native_replacement_snapshot.py` and the official CMake worker.
It includes the later parent/array/resource/model ports, explicitly configures
the authenticated physical original, rejects skipped required oracles, and
compares all current reference switches. Exact source/test/dependency hashes
and live state are recorded in
`build/test-results/native-replacement-engine-r2-20261109/`. Its owner removes
the private source/build/captures after completion or failure. Ongoing ports
belong to later declared cohorts and do not silently change this frozen build.
Its whole-engine build, all 26 required component tests without skips, all
eight selected 4K frame comparisons and eight 1p/4p timing runs passed. The
private source/build/captures were removed. Later publication, pool/router,
arena and lighting-source additions are outside this cohort.

A separate frozen execution-accounting cohort completed at
`build/test-results/native-execution-engine-20261109/`. It includes the later
publication, allocator/arena and lighting-source work, instruments aliases
after authenticated binding, preserves native admission/callbacks and
collected all eight bounded static/moving 1p/4p Coagulation/Zanzibar counts. It verified
copied vendored inputs, clears and records inherited reference controls,
authenticates runtime unit hashes against alias receipts, rejects incomplete
exit snapshots and bounds retained metadata. This diagnostic cohort omits
performance measurements and cannot establish native-only completion by
itself. Its build and required component tests passed, all completed runtime
snapshots have zero active scopes, and the owned source/build/captures were
removed. The frozen runtime SHA-256 is
`62b82f416c85f46c3477926f95d42e03f999df6aeb9ed23caef71f25a8bc40a4`.
Coagulation 1p static alone records 2,380 source-qualified literal-fallback
rows and 64,505,890 literal statements; the migration remains substantially
incomplete. Later source ports remain outside its frozen hashes.

Two effect helpers with native-named wrappers originally retained
instruction-shaped bodies: actual `16EA60` and `16E6A0`.
Their earlier owner/file hashes and callback counts are retained in
`build/test-results/native-model-light-cache-residual-owners-20261109/report.json`.
The `16EA60` bitmap slot scan now uses the shared typed native scan kernel.
Its final official birth-observer cohort passes 1,190 complete comparisons
over 170 unchanged-i386 cases and all 30 sites, 27 binding/admission drift
controls, 170 actual birth-color collector executions and 90 old/new collector
behavior comparisons. Unknown, copied, expired or foreign-thread observers
remain ineligible. The modified live-world producer passes syntax validation
with its real CMake flags. The light-cache parent passes 122 physical cases
with 338 native slot calls and zero slot instruction callbacks; `16E6A0`
contributed 3,992 allocator callbacks in that earlier cohort. The later
`native-effect-datum-closure-20261109/report.json` supersedes this residual for
the qualified normal subtree: 112 native allocations and 338 native slot calls,
with zero instruction callbacks. Evidence for the earlier slot cohort is in
`build/test-results/native-effect-slot-birth-official-20261109/evidence/`.
Non-generated owners need this separate audit even when their enclosing
generated caller reports no literal body execution.
The later live-outer observer cohort in
`build/test-results/native-effect-slot-live-outer-official-20261109/evidence/`
supersedes the birth collector's cached eligibility witness: admission now
walks and revalidates the current active outer-observer chain. Direct and
nested rebinding regressions revoke native admission and confirm real fallback
callbacks and backing mutation; the official two-test cohort and live-world
syntax check pass. This correction is outside the frozen r3 engine source.

The broader source audit at
`build/test-results/native-nongenerated-instruction-shapes-20261109/report.json`
records 353 function owners with literal callbacks in 24 files outside the
generated-filename subset. Of these, 348 also contain GP/flag bookkeeping and
require instruction-shape review; this is a source candidate classifier, not
proof of runtime reachability or native acceptance. All literal calls in the
scan have recognized source owners. In particular, the linked generated files
`src/gameplay/animation/unit_animation_selection_runtime.cpp`,
`src/gameplay/weapons/unit_pickup_runtime.cpp` and
`src/gameplay/weapons/unit_weapon_routing.cpp` contain 219, 26 and 57 owners
respectively and were missing from the earlier inventory/accounting universe.
The inventory now records 212 candidate units / 9,151 bodies. Immutable r7
configured accounting covers 204 production source/header units / 9,102 bodies;
the all-target alias pilot covers 208 units / 9,112 functions in 272 aliases.
Five actual broad aliases passed syntax checks and the focused tooling tests
pass. The three legacy modules' 302 owners remain canonical-only until their
owning remappers are authenticated. `State.image` is ABI-image metadata and
does not prove callback-PC identity. Native observation/service boundaries
remain classified separately from confirmed instruction-shaped bodies.
The completed earlier runtime counts retain their recorded generated-only scope.

A second execution-accounting engine cohort finished with a failed gate at
`build/test-results/native-execution-engine-r2-20261109/`, from immutable
source inventory SHA-256
`11561b045945191283ce5275fe72846d901e926751a8690f51e250fd97a32c47`.
It includes expanded CPP/header accounting and the later heap/raw, async,
record-search, object-scan, model and tick-conversion ports. Later private
allocation work is outside its production bindings. Its owned tree is
`.local/test-scratch/native-execution-engine/halo2-test-1t_trdo8` and was
removed after failure. Its whole-engine/alias build passed, and 40 of 41
required component tests passed. Non-sanitized `32ACD0` exposed undefined MUL
flags inheriting an incorrect host flag context (for 1 × 1, flags `602` versus
original `646`). The narrow native MUL now seeds the exact original OR-zero
input flags; its independent Release rerun passes. Both Release and sanitizer
gates are now registered for sanitizer cohorts. The corrected official paired
gate passes both tests, and Clang independently passes the unchanged-hardware
integer, conversion and intermediate-FP comparisons. Receipts are under
`build/test-results/native-tick-conversion-fixed-flags-official-20261109/` and
`build/test-results/native-tick-conversion-fixed-flags-clang-20261109/`;
their private outputs were removed. No runtime captures were run
from this failed cohort; a fresh coherent build is still required.
A subsequently found object-scan
test-launch environment typo means this frozen test's reference-refusal
assertion must not be used as proof; the kernel and native/hardware/access
comparisons are unchanged. The corrected separate official gate measures an
actual refusal, 22 literal callbacks, final PC `BCF65` and returned EAX 0.
This accounting cohort records neither frame A/B parity nor performance.
The later tick-conversion FP/I/O phase-publication correction is also outside
that frozen runtime; its separate original-hardware phase receipts are under
`build/test-results/native-tick-conversion-fp-phases-official-20261109/` and
`build/test-results/native-tick-conversion-fp-phases-clang-20261109/`.

A third execution-accounting source cohort failed its component gate under
`build/test-results/native-execution-engine-r3-20261109/`, with source-inventory
SHA-256 `c59b32c1a8c1368893df7e0bd5068f10992aea0de62a3c7d3ce05df3c7854678`.
It includes the corrected tick-conversion implementation and expanded
CPP/header accounting. Later record lookup, model-default pose, physical-epoch
bindings and the live-outer observer revalidation are outside that source.
The engine and all accounting aliases built successfully; 44 of 45 component
tests passed, including tick conversion. The pool ABI test failed at
`actual_sized_router_boundary_secondary_allocation`: the corrected physical
observer now honors declared required-entry stops even when a child body is
available, while the native fixture continued into that known child. The
fixture's boundary transport is being corrected and checked in both modes;
this failure does not identify an allocator arithmetic mismatch. Earlier
declared-boundary assertions using the old stop behavior are superseded only
where that behavior was ignored; independent whole-return comparisons remain
separate evidence. No runtime captures ran. The owned source/build tree at
`.local/test-scratch/native-execution-engine/halo2-test-l5wmgseo` was removed.
The selected launcher runtime remains unchanged.

The pool ABI validator also previously compiled its standalone fixture without
sanitizer flags even when the surrounding CMake configuration enabled them.
Those earlier CMake labels do not establish standalone ASan/UBSan coverage;
separate typed DATA sanitizer proofs are unaffected. The validator and CMake
registration now explicitly propagate that compiler option and register a
separate Release gate in sanitizer configurations. Future frozen cohorts run
the component/oracle gates before compiling the engine, through the same
official worker and enclosing disposable owner.
The superseding official paired pool gate passes actual ASan/UBSan and Release
at `build/test-results/native-pool-allocator-abi-20261109/entry-stop-cmake/`.
Both modes compare 349 cases: 337 full returns and 12 explicit entry stops
(`232D00` ×3, `149930` ×4, `1CB560` ×3 and zero-owner ×2), 829 complete
callee-entry ABI packets, 38,747 reads and 16,816 stores. Native fallback is
zero. Both fixtures now stop at every declared target before dispatching a
known child; original code and production allocator behavior are unchanged.
The three older known-owner boundary assertions are superseded by these
measured stops. The paired build and nested test scratch were removed.

The fourth frozen execution-accounting cohort completed under
`build/test-results/native-execution-engine-r4-20261109/`, source-inventory
SHA-256 `05cb630d0b545c6a136ec1ad3115684cef24d65113c9ed9dce4987aa7ad1d949`.
All 48 component tests, the full engine build and eight bounded 90-tick
static/moving Coagulation/Zanzibar 1p/4p runs passed. It includes
the corrected pool-entry stop protocol, live-outer observer revalidation,
record lookup, model-default pose with retained fault phases, and physical
epoch owner bindings. Its effect datum allocator was still a private unbound
candidate; later datum/resource/BSP/page ports are outside these hashes.
The runtime SHA-256 is
`47fddfc6c9d57db20876fcbb1f1a9cb5ed7400f62c9e996c5a0b864d9e7c5885`.
Accounting records 891,261,650 literal observations in 2,801 body owners,
2,915 entered source-qualified functions and zero active scopes at exit.
All 1,796 unwind activations map to the two arena worker-stop owners and the
deliberate lens pass boundary; exception type/throw-PC was not captured.
The owner `.local/test-scratch/native-execution-engine/halo2-test-3k_3eewr`
and its source/build/captures were removed; only bounded metadata remains.
This is diagnostic accounting: native-only closure, frame A/B parity,
performance, all-map/campaign qualification and launcher delivery remain open.
The refreshed measured queue is
`build/test-results/native-execution-hot-queue-r4-20261109/`.

The fifth execution-accounting cohort failed its component gate at
`build/test-results/native-execution-engine-r5-20261109/`, immutable source
inventory SHA-256
`532ca6ca2e6272017c7a4103fa24aa9f60f42a60a5a8d3f470a45d89e79de645`.
It includes the later resource/datum/BSP/page/Effect-transform bindings.
All accounting aliases built; 61 of 62 required tests passed. The physical
allocation fixture extracted the newly bound `13FE00`, `140310` and `16E8A0` bodies
without their kernel header declarations. Its compilation failed before any
comparison; this does not identify a production kernel mismatch. The genuine
child fixture's include integration is now corrected; no new CPP link was
needed. The superseding official sanitizer gate at
`build/test-results/native-physical-allocation-abi-20261109/qualified-child-integration/`
passes both 104-case native/reference modes and 216 complete callee packets
per mode. Explicit qualified-child counters are zero: these cases still execute
canonical child continuations and do not qualify unentered native child paths.
Its private build and nested scratch were removed.
No engine build or runtime captures ran. The owner
`.local/test-scratch/native-execution-engine/halo2-test-beuooqj2` was removed
and absence verified. Its component-start temporary size was 1,094,769,718 bytes;
the bounded checkpoint remains beside the report. No large artifacts remain.
Later recursive-BSP, MOPP, resource-maintenance and page-parent work is outside
this snapshot. This failed cohort is not engine acceptance, parity or performance
evidence. A new coherent snapshot is required after the fixture correction;
no launcher runtime is promoted by this work.

The sixth frozen cohort at
`build/test-results/native-execution-engine-r6-20261109/`, source inventory
SHA-256 `49810466ea04dea35002415750c2f11ad521356718e454b67a30b7f1fe43585e`,
passed all 62 required component checks. Its 209 canonical units / 9,113
functions / 275 accounting aliases have zero canonical-source drift. The engine
build then stopped at the partitioner's namespace-state guard: accounting had
embedded the inline clock header, whose function-local counter was incorrectly
classified as namespace state. No runtime captures ran. The temporary owner
`.local/test-scratch/native-execution-engine/halo2-test-r02la4rd` was removed and
absence verified; no large artifacts remain. Its component checkpoint held
1,208,606,268 temporary bytes. The small failure and source reports remain.

This cohort includes the qualified physical-allocation fixture correction and
page allocator CPP hash
`6a5b593db0f7a82cd4f7d74655bcefd82b04d52191f0a1338601ec1359840f8d`.
The partitioner correction, later stack probe, recursive BSP, MOPP,
maintenance and page-parent work require a new coherent qualification. These
component passes do not establish full engine acceptance or parity.

The seventh frozen cohort at
`build/test-results/native-execution-engine-r7-20261109/`, source inventory
SHA-256 `0af6a316f04bf0e3a156640f521b70301a7351b3d1e2e5916e66fb7ab29a38fb`,
passed all 65 required component checks, the full engine build and eight
90-tick Coagulation/Zanzibar static/moving 1p/4p accounting runs. It includes
qualified stack probing and the reviewed partitioner correction. The diagnostic
runtime is 284,873,272 bytes, SHA-256
`a96c9141c7bd97d18874f0fccc5ee8e997b6c21f92e96827062b8a0796accb52`.
Its 209 canonical units / 9,113 functions / 275 aliases have zero frozen
canonical drift. The runs enter 2,914 source-qualified functions: 2,788 literal
fallback bodies, 125 no-body functions, one separately classified native service
observer and five mixed functions. Raw totals are 21,254,399 entries and
839,980,777 literal observations. All active scopes and omitted rows are zero;
the 1,796 unwind activations retain their bounded worker/lens ownership audit
limitation and are not evidence of uncaught crashes.

The [updated remaining queue](../build/test-results/native-execution-hot-queue-r7-20261109/hot-queue.md)
keeps original source hashes and distinguishes later current-source identity
audits. This cohort is diagnostic accounting, with no full-frame A/B, timing,
all-map/campaign or native-only acceptance. A separate hash-only regression
comparison finds all eight frames byte-identical to the earlier native r4
cohort; it does not establish original-executable frame parity. It records
6,257,945 bytes of bounded
retained accounting metadata; no runtime binary or frames were retained. The
owned source/build/captures at
`.local/test-scratch/native-execution-engine/halo2-test-h4ps5sa0` were removed and
absence verified. Its component checkpoint held 1,047,760,327 temporary bytes.

Later BSP-segment, resource-maintenance/page, busy/device, shared MOPP traversal
and halfword-bit-query changes are outside this freeze. The selected launcher
runtime was preserved. A later coherent cohort must qualify those source ports.

The immutable r11 configured catalog at
`docs/native_replacement/evidence/linux-release-production-closure-20261109-accounting-r11.json`
records 173 evaluated targets, 180 generated and 24 nongenerated configured
units. Collection completed with zero CMake/preparation-tool drift; the full
source inventory covers 212 candidate units / 9,151 bodies. Conditional
dispatcher identities remain distinct from callback tags. Later polygon,
page-window and clock registration is outside that frozen graph. Catalog
coverage does not establish production execution or native admission.

The private `149930` controller is still unbound. Its independently backed
canonical seam passes 152 ASan/UBSan/LSan transactions over 76 fixtures, all
122 source sites, 91,186 complete child-entry ABI packets, 147,077 ordered reads
and 102,718 stores. This verifies the native controller/retained-frame contract
against declared test owners; actual child ownership, whole-original physical
return and production/live qualification remain open. Physical `12FE00` and
callback-list `12EF10` candidates are likewise unbound while their actual-child
and exceptional/observer contracts are being completed.

- [x] Qualify the CPU-owned parked branch of `149A14 → 404D10 → 149A19`
  against the pinned TU1.5 D3D section using declared device inputs. GCC and
  Clang pass 24 parked returns, two live-flush entry boundaries at `404D27`,
  and 17 declared read/write fault prefixes in optimized and ASan/UBSan
  modes. Each run matches 323 ordered reads, 234 ordered stores, three
  write-time alias changes, GP registers, defined flags, XMM, FP controls and
  status, and complete fixture banks. Both scratch owners were removed.
  [Optimized proof](../build/test-results/native-404d10-d3d-submission-wait/physical-i386.json) ·
  [Sanitizer proof](../build/test-results/native-404d10-d3d-submission-wait/physical-i386-sanitizers.json)
- [x] Qualify the unparked CPU prefix through `404EC0` and its physical
  `SFENCE`. Sixteen original/native cases agree at `404ECE`, the first PFB
  access to `FD100410`, with 80 ordered CPU reads, 48 stack writes and matching
  ABI and banks. Eight use authenticated original boot device bytes, and eight
  set the alternate cursor flag as a declared input. The native continuation
  requires the owning device for each register access.
  [Optimized proof](../build/test-results/native-404d10-d3d-submission-wait/live-physical-i386.json) ·
  [Sanitizer proof](../build/test-results/native-404d10-d3d-submission-wait/live-physical-i386-sanitizers.json)
- [ ] Qualify the live D3D device through the PFB read, write and poll, push
  submission, DMA PUT/GET and PGRAPH status. Include the cold heap's status
  reads after `149A19` and the prepared-runtime gate.

Bounded results: `build/test-results/native-remaining-kernels-20261108/bsp/`,
`build/test-results/native-collision-matrix-leaves-20261108/`, and
`build/test-results/native-prt-helpers-authenticated-20261108/`.
Later component receipts include `native-broadphase-leaves-20261108`,
`native-prt-projection-physical-20261108`,
`native-prt-matrix-inverse-physical-20261108`, and
`native-remaining-kernels-20261108/bsp-cluster` under `build/test-results/`.
All completed owned scratch/build trees have been removed. No large generated
artifacts from these completed component checks are retained.

The earlier measured multiplayer backlog and relocation research remain in
[the goal](NATIVE_REPLACEMENT_GOAL.md) and [the relocation plan](native_replacement/RELOCATION_NATIVE_PLAN.md).
The old shared static-tree costs do not establish dynamic caller ownership.

The ninth frozen checkpoint at
`build/test-results/native-execution-engine-r9-20261109/` passes all 79 required
component checks, the full engine build and eight 90-tick Coagulation/Zanzibar
static/moving 1p/4p accounting runs. Frozen inventory SHA-256:
`6a67b5ee5489d8928c1169d113b5eb1385884990608c873cb649e8d50d41afb4`.
The diagnostic runtime SHA-256 is
`50bcd4676a28344c5ce8f5a9c83c340e6eebf26ac0c8ec469698bcdc3fc6da12`
(285,054,104 bytes). The owned source/build/captures were removed; no runtime
binary or frames were retained.

Raw accounting records 21,209,682 entries and 791,791,840 statement observations,
including 1,122 entries / 3,366 observations from the separately qualified
native clock service. It identifies 2,911 source-qualified functions: 2,779
literal candidates, 131 without literal body work and one native service.
All active scopes are zero. The 1,796 unwound activations remain attributed to
the same three owners with exception-class qualification still open.
Sixty-six source-qualified identities additionally need image/forwarded-owner
closure; none has a missing canonical identity or orphan literal event.
The [r9 queue and comparison](../build/test-results/native-execution-hot-queue-r9-20261109/hot-queue.md)
retain exact counts and overlapping uncertainty reasons.

Relative to r7, r9 records 48,188,937 fewer observations and 193,301 more
completed returns without literal body work. All eight frame hashes match the
prior native checkpoint under identical inputs and capture controls. This is a
bounded regression comparison; original-executable frame parity, performance,
campaign/all-map native closure and launcher delivery remain open. Later
MapPack MOPP admission and page/BSP-setup/wait default bindings are outside r9.
The r10 freeze includes those later changes and the shared ray DATA controller:
`d7cdb332b6ecb2c339aafecf1bfb83a0dc3c072f3ad57e31ef8f1eb18f122cef`.
Its component gate finished with 76/83 passes: seven deliberate dispatcher
mutations now trigger the stronger exact PageAllocate authentication rejection
before their former soft-receipt check. The test expectations need integration
updates; the strict production pins are retained. No engine build or accounting
runs followed this failed component gate. The entire owned scratch tree was
removed; no large artifacts were retained. This freeze is not acceptance.
