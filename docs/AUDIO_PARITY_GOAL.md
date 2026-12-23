# Original Xbox sound playback goal

**Active goal.** Make Halo 2 Classic audio match the original Xbox TU1.5
from the game's sound requests through the final digital mix. Qualify the
launcher-selected native build in campaign, cinematics, local multiplayer,
split-screen and LAN. Use the owned TU1.5 executable and matching Xbox
assets as the reference, and the prepared MCC maps as runtime inputs.

The [December 12 world sound investigation](TU15_WORLD_SOUND_WIRING_20261212.md)
traces dropped multiplayer requests, tests the host routing fix and lists
outstanding authored differences in the prepared maps. The [joined audio
follow-up](TU15_JOINED_AUDIO_20261212.md) covers the protocol update,
Classic reference repairs, Xbox static voice priority and remaining limits.
The [December 14 announcer and respawn investigation](TU15_ANNOUNCER_RESPAWN_20261214.md)
covers the menu callback that skipped match events, the original countdown
timing, split-screen recipients and duplicate teleporter playback.

## Completion gates

| Gate | Pass criteria | Current evidence |
|---|---|---|
| Authored events and scheduling | Paired original and native runs agree on event identity and order, source tick, admission and priority, selected pitch range and permutation, RNG progression, gain, pitch, loop transitions, interruption and retirement. Compare campaign dialogue, score, effects, ambience, menus and multiplayer events. For audible cues also compare first and last sample positions relative to the run's audio epoch. | [Campaign parity work](CAMPAIGN_AUDIO_PARITY_20261123.md) covers the Armory-to-Cairo route and multiple map starts on earlier builds. A frozen private application rendered the Cairo opening through the handoff to gameplay. A separate run of the same executable admitted five original 44.1 kHz Johnson banks and observed full, gap-free PipeWire consumption and one retirement for each. The first four requests preserve the original relative script delays. [Rendered Cairo qualification](../build/test-results/xbox-audio-parity-goal/cairo-stingers-rendered/qualification.json) |
| Playback controllers | Compare the original controller's phase 0, 1 and 2 requests and callback reasons. The native parent must carry the admitted location, distance bounds and identity into its companions. Cover natural completion, authored stop, interruption, rejected parents and checkpoint restore. | The production request builder matches six original Lockout calls, including all 68 location bytes. The native mixer binds authored radio loops after parent admission and preserves each parent's current position, distance bounds and identity. Lockout tests cover rejection, simultaneous parents, movement, natural and explicit exit, reset, and bit-identical checkpoint replay. A scheduled Delta parent and both opening companion clips share a presentation frame. Lockout glass promotion expires in a directed native World with the live host tick source. Original descriptor failure and promotion expiry through a rendered gameplay event and SDK admission remain open. [Request comparison](../build/test-results/xbox-audio-parity-goal/lockout-radio-native-controller-request.json) · [Retirement reasons](../build/test-results/xbox-audio-parity-goal/controller-retirement-reasons-tu15.json) · [Host tests](../build/test-results/xbox-audio-parity-goal/radio-host-core-final/report.json) · [Live World expiry](../build/test-results/xbox-audio-parity-goal/lockout-glass-native-device/lockout-glass-live.json) |
| Original samples and voice processing | Match the original ADPCM sample values and native chunk extents. Feed those samples to the 48 kHz voice processor at the authored pitch. Verify fractional resampling, phase continuity across chunks, looping, consumption and exactly-once retirement. Record the provenance of every selected variation. | The Coagulation `cov_damage_med10` fixture matches 117,568 independently decoded samples at 44.1 kHz across two original resource chunks. `MultiplayerAudio` preserves native sample rate for impulses, fixed loops and same-rate phased loops. The prepared Coagulation catalog verifies 54 multi-chunk permutations. A private prepared campaign catalog verifies 34 multi-chunk permutations and all five selected dialogue cues. Playback position uses the 48 kHz presentation clock. The retained voice rejects in-place phase changes across source rates. [Decoder and mixer](../build/test-results/xbox-audio-parity-goal/native-rate-authenticated-components/report.json) · [Prepared Coagulation catalog](../build/test-results/xbox-audio-parity-goal/production-coagulation-catalog/qualification.json) · [Prepared campaign catalog](../build/test-results/xbox-audio-parity-goal/campaign-original-radio-banks-pcm-and-geometry-final/qualification.json) |
| Spatial routing and digital output | Compare listener choice, coordinates, Doppler, obstruction, wet/dry levels, filter and feedback state, mixbin order, stereo fold-down and surround output with original references. Require exact words at deterministic digital boundaries. Declare bounds and comparison methods ahead of time for measurements from captured hardware output. Qualify Dolby Digital separately where the reference output mode uses it. | Native HRTF, obstruction, I3DL2, crosstalk and four-speaker routing have bounded checks. The prepared EP0 ring now reaches the default analog descriptor and delivers 2,048 contiguous frames through the native PipeWire callback. Whole mixed-stream comparisons, fractional hardware resampler measurements and physical output still need reference coverage. [Prepared EP0 descriptor replay](../build/test-results/xbox-audio-parity-goal/native-ep-ac97-playback/original-to-native.json) |
| Live integration and release | Replay the campaign, including cinematics, mission/BSP transitions, pause and checkpoints. Replay multiplayer on local and LAN hosts/clients with one and four listeners, including slow-client controls. Match the reference traces on one pinned launcher candidate, verify campaign sound and speech ownership, and census reached audio routines for lifted or emulated fallback. | [Campaign native completion](CAMPAIGN_NATIVE_AUDIO_COMPLETION.md) and the [native sound engine checklist](NATIVE_SOUND_ENGINE.md#done-when) retain incomplete ownership gates. Earlier smoke runs and isolated component tests qualify their recorded cases. |

## Work order

1. **Radio controller lifecycle.** Use the original Lockout
   `radio_default_in` companion reference to compare the `224040` and
   `224590` inputs and the resulting `220C60` requests. Bind the native
   parent and its retirement reasons first. Then route the companion into
   the existing phased-loop owner and qualify start, update, stop, cleanup
   and restore. The [reference replay](../build/test-results/xbox-audio-parity-goal/controller-reference.json)
   reaches the original `220C60` call in all three phases with the same
   companion, parent, priority and gain. Phase 2 sets loop flag `0x2`.
   This fixture observes the call boundary with a declared admitted parent.
   A separate original retirement trace follows `129E30` through the stock
   radio callback. Reasons 1, 3, 4 and 15 set the controller's interruption
   bit before phase 2. Natural completion clears it, and reset skips phase 2.
   [Original retirement phase trace](../build/test-results/xbox-audio-parity-goal/controller-retirement-phase-tu15.json)
   The native request builder now applies the same interruption rule to
   all controller callbacks. The six original retirement controls agree
   with the native exit classifier, including the alternate exit for a
   component with flag `0x10`. Device loss discards the companion group.
   Original stop dispatch and the native builder also agree on twenty
   complete 68-byte loop requests across four component flag controls.
   Four reset controls dispatch no request.
   [Native phase-2 comparison](../build/test-results/xbox-audio-parity-goal/controller-interrupted-exit/native-to-original-phase-2.json)
   · [Original and native stop dispatch comparison](../build/test-results/xbox-audio-parity-goal/controller-interrupted-exit/native-to-original-stop-dispatch.json)
   Original authored stop dispatches phase 2 with reason 1 before restoring
   the saved descriptor and clearing the effect context. The following
   per-voice update can call the restored object descriptor. The focused
   native enrollment, Lockout, Delta and restored campaign radio tests pass.
   [Original detach controls](../build/test-results/xbox-audio-parity-goal/radio-controller-detach-tu15.json)
   · [Focused native audio tests](../build/test-results/xbox-audio-parity-goal/radio-controller-location/report.json)
   A forced sound class now suppresses the first failed attached descriptor's
   phase-1 request in the SDL campaign mixer. The next pass skips the latched
   descriptor and uses the last admitted location. Original TU1.5 rejects then
   admits with the literal class-48 words from Old Mombasa `c03_1080_mrs` and
   Cairo `x02_0200_jon`. Both original Lockout phase-1 requests have the retain
   bit clear. The original `221B5D` loop-frame gate removes an untouched owner
   with those flags, even when it has a live voice. The latched pass can then
   start a new companion at the retained location.
   [Original class gate](../build/test-results/xbox-audio-parity-goal/sdl-forced-class-descriptor-xbox.json)
   · [Original loop cleanup](../build/test-results/xbox-audio-parity-goal/sdl-forced-class-descriptor-loop-retirement-xbox.json)
   · [Native controller and radio suite](../build/test-results/xbox-audio-parity-goal/sdl-forced-class-descriptor-final/report.json)
   A separate Lockout glass-particle fixture reaches promotion selector 2 using
   25 requests at the same source clock. The original and native component
   suppress the request 1 ms before expiry and admit at expiry and 1 ms after.
   Optimized and ASan/UBSan builds match all 78 calls and 1,046 ordered writes
   per build. The World now routes both `223B20` submit branches through the
   registered native `1299D0` selector. The registered routine matches 194
   original calls and 3,080 ordered writes per build, including the caller's
   registers and floating-point state. The replay checks the deadline's SSE
   status on host x86 for exception bits omitted by Unicorn. Six caller cases
   use the retained Lockout counters on both submit branches. They skip source
   creation before expiry and forward the original sound datum and numeric
   selector at and after expiry. The native `129500` clock now has its own
   World registration for the regular audio frame and resource-relief pump.
   Both callers retain the original tick import refresh at `33B595`. The
   clock and ducking replay matches 1,024 calls on physical x86, with 20,960
   ordered reads, 6,448 state writes, 3,664 stack writes, and exact returned
   registers and FP state. A registered-clock regression starts with a stale
   tick cell and drives the Lockout glass selector across the same expiry
   boundary. A frozen native World with the private prepared Lockout glass
   bank matches selector, suppression and relative deadline across a
   25-request burst from the original TU1.5 replay. The original map startup
   prefix publishes the host tick origin before stopping at the missing SDK
   driver. Subsequent directed native calls observe suppression at 51 ms and
   selector 0 admission at 2,002 ms against the authored 2,000 ms deadline.
   A separate scheduled SDL impulse delivers the same authored sound from
   original ADPCM at 44.1 kHz. Its callback begins at the requested
   presentation frame 4,096 and retires once after accounting for all
   74,880 source PCM frames. A scalar implementation of the FFmpeg Xbox
   IMA decode rules matches every selected sample before resampling.
   Physical MCPX sample rounding and the gameplay event through original
   `223B20` admission and SDK device output remain open.
   [Paired promotion cooldown](../build/test-results/xbox-audio-parity-goal/lockout-glass-promotion-expiry-paired.json)
   · [World promotion routine](../build/test-results/xbox-audio-parity-goal/promotion-world-abi.json)
   · [Paired submit branches](../build/test-results/xbox-audio-parity-goal/promotion-world-submit-routes.json)
   · [World object compile](../build/test-results/xbox-audio-parity-goal/promotion-world-objects.json)
   · [Clock and promotion regression suite](../build/test-results/xbox-audio-parity-goal/world-clock-refreshed-final/report.json)
   · [Physical clock comparison with sanitizers](../build/test-results/xbox-audio-parity-goal/world-clock-refreshed-sanitizers/report.json)
   · [Original clock callers](../build/test-results/xbox-audio-parity-goal/world-clock-call-edges.json)
   · [World clock object compile](../build/test-results/xbox-audio-parity-goal/world-clock-production-object.json)
   · [Lockout World and SDL callback](../build/test-results/xbox-audio-parity-goal/lockout-glass-native-device/lockout-glass-live.json)
   · [Lockout original promotion and PCM comparison](../build/test-results/xbox-audio-parity-goal/lockout-glass-native-device/lockout-glass-original-comparison.json)
   The World sound manager now owns the installed controller's retirement
   and explicit-stop callbacks, plus the attached descriptor's impulse-slot
   cleanup. An offline comparison matches the exact callback order, flags,
   source/context reloads, and the descriptor used by the next voice update.
   The comparison controls the phase-2 dispatcher, object notification and
   attached-object transform at their call boundaries. A separate comparison
   joins the existing portable source-stop owner to the registered callbacks.
   Twenty `129E30` cases match cache unpinning, static slot release without a
   driver stream, controller and source deletion, and 420 persistent writes.
   The World now routes `129E30` and its static/shared-voice release through
   the native sound manager, then uses the actual `129EA0` retirement owner.
   A second comparison matches 81 original invocations and 1,577 ordered
   writes, including the driver's status → Stop → StopEx → flush sequence,
   a changed buffer and stream identity, and a reloaded static-slot index.
   The device methods are controlled boundaries in that comparison. Eight
   unavailable-method controls match the original prefix and publish no
   driver-stopped bit, device bitmap clear, phase-2 callback, or source deletion.
   The native driver now reads the SDK's actual retained status word and
   executes both stock codec flush routes. The PCM codec releases its buffer,
   reloads the current stream, and drops the remaining queue pins. The ADPCM
   codec's authored flush slot returns directly. The World mounts the original
   codec tables and SDK GetStatus slot. An offline comparison matches 64
   original calls and 230 ordered writes, and six separate cases exercise
   the real native SDK lock, including nested acquisition and disabled-device
   returns. Native Stop and StopEx now run the original SDK control modes,
   choose immediate or timed dispatch, and fall back to immediate dispatch
   when the original timed operation declines the request. The 97-call
   offline comparison matches 210 ordered writes, return registers and
   device call frames, including the composed driver sequence. It also passes
   under AddressSanitizer and UndefinedBehaviorSanitizer. Forcing immediate
   dispatch after acceptance fails all three timed-acceptance controls.
   Twelve separate cases use the real native SDK mutex, including nested
   acquisition, disabled-device returns and elevated calls that skip SDK
   exclusion. The device exclusion imports, voice methods and timed callback
   use controlled boundaries in the comparisons. The original envelope worker
   at `38B202` polls the device FIFO at `38B235` before issuing the per-slot
   commands at `38B250`, `38B261` and `38B26A`.
   The original PCM codec obtains a callback media object through
   `391F11 → 391E90`. Its constructor at `391DEF` installs table `42125C`,
   with Release at `421260 → 391D94`. The native World mounts that slot and
   dispatches the reference decrement, submitted-packet drain and destructor
   before the codec reloads its stream row and retires its cache pins.
   Forty offline cases match 149 ordered stores, 13 final releases and
   18 drain waits, including a changed stream row after final release.
   The same cases pass under AddressSanitizer and UndefinedBehaviorSanitizer.
   Skipping the drain fails all twelve cases with submitted packets.
   The tests supply the wait, event, join, decoder, free and close owners
   at their call boundaries. For the original PCM callback factory,
   `391DEF` clears the asynchronous flag at `+C4` and leaves the file handle
   at `-1`. The `391B2B` process method then calls the synchronous decoder at
   `3915E3`. Native PCM attach at `2B7F50` now flushes the old object,
   accounts for the new request, and runs the original callback factory.
   The factory clears all 204 bytes in the slot reserved by `12EB50`,
   initializes its critical section through the World lock owner, opens the
   decoder, and publishes the object after success. Failed opens run the
   media Release path and clear the slot's occupancy. The decoder's native
   byte callback (`2B81A0 → 2B8120 → 21F360`) selects the current chunk,
   publishes its data address and available length, and drops the temporary
   cache reference. The offline comparison matches 113 cases and 3,630
   ordered stores, covering five occupied-slot replacements, seven original
   sample-rate choices, wave-format output and 48 cache reads. The native
   cases use the actual mounted source memory, World lock implementation
   and cache reference owner. All 113 pass under AddressSanitizer and
   UndefinedBehaviorSanitizer. Removing the slot clear fails all 30 allocation
   cases. Omitting the reference drop fails all 48 cache-read cases. The
   tests supply decoder and external file operations at their call boundaries.
   The native decoder now constructs its `0x160`-byte state and `0x1A0`-byte
   codec object through the existing CRT allocation routes. It publishes the
   original seven-rate format on successful open, handles parser and codec
   rejection, and destroys the codec workspace and parsed-stream allocations
   before clearing their owning pointers. Workspace teardown recovers the
   real heap base of an aligned allocation. The original comparison matches
   74 cases and 6,385 ordered stores through the factory, decoder and teardown.
   It exercises allocation failure, partial format output on an unsupported
   rate, and a table pointer that changes during teardown. All cases pass
   under AddressSanitizer and UndefinedBehaviorSanitizer. The private heap
   rejects a control that attempts to free the aligned interior pointer.
   The previous lifecycle probe uses real source backing at controlled heap
   boundaries and supplies bitstream parsing and codec initialization. The
   native parser now runs `39393A` through the actual PCM cache callback.
   It walks the 30-byte ASF header and 24-byte object headers, checks the
   original GUIDs and reserved bytes, and parses file properties, duration
   and content-description metadata. The comparison matches 177 original
   cases and 850 ordered stores. The same cases pass under AddressSanitizer
   and UndefinedBehaviorSanitizer. Removing the first reserved-byte check
   fails all four matching damaged-header controls. Both original
   `mainmenu.map` and `shared.map` header slices exercise nine cache reads
   per run with each parser policy.
   The native stream-properties handler at `392F6A` now reads the WMA v1 and
   v2 formats, stream number, and error-correction record through the cache
   callback. The extended comparison matches 227 cases and 1,803 ordered
   stores, including under AddressSanitizer and UndefinedBehaviorSanitizer.
   Truncating the WMA v2 format field to 16 bits fails 21 cases. Both original
   map headers now complete parsing with optional metadata enabled. The
   native handler at `393507` reads three extended content records from each
   map through the actual cache callback. Both headers reach `394F57` through
   native decoder open and match all twelve codec initialization arguments.
   Both streams are 44.1 kHz stereo WMA v2. The original `mainmenu.map` and
   `shared.map` block sizes are 5,945 and 4,459 bytes, respectively.
   The extended comparison matches 264 original cases and 4,001 ordered
   stores, including decoder destruction after both maps' metadata reads
   and synthetic successful and short reads. Thirteen native controls
   check allocation bounds, name trailers split across read windows, and
   decoder teardown with empty tables, reused heap backing, short reads and
   row allocation failure. All cases pass under AddressSanitizer and
   UndefinedBehaviorSanitizer. Native copies use the declared name
   allocation size and keep the record trailer in separate storage.
   Restoring the original empty-table teardown leaves an allocation live
   and fails the ownership check.
   The native `394F57` initializer now allocates the original workspace,
   selects the frame size, wires channel buffers and installs the packet
   reader and entropy tables. The comparison matches 175 original cases and
   6,431 ordered stores, including allocation failure, format rejection, all
   three entropy table modes and teardown after opening both original map
   assets. The same cases pass under AddressSanitizer and
   UndefinedBehaviorSanitizer. Excluding 22,050 Hz from the medium-rate frame
   size band fails three WMA v2 controls. The original run executes
   `396BD0` and its children. The native test supplies those recorded
   configuration effects at the call boundary.
   A separate original x86 replay under Unicorn opens the complete ASF
   chunks from both maps through `3914DA`. Each produces 24,576 stereo PCM
   frames at 44.1 kHz through `3915E3`, crossing ASF packet boundaries.
   An independent repeat matches the per-call status, frame counts, packet
   cursors and sample digests.
   The native `396BD0` configurator now computes the bitrate ratios,
   subframe geometry, entropy mode, packet widths and codec dispatch slots.
   `3966B1` and `396674` allocate the buffers and retain the original byte
   displacement required by the aligned-buffer destructor. `39BAFC`
   generates the two inverse fourth-root tables in their source storage.
   The composed comparison matches 229 original cases and 169,537 ordered
   stores, including all 32 base-address residues for the 32-byte alignment,
   seven allocation failure sites and full teardown for both map streams.
   AddressSanitizer and UndefinedBehaviorSanitizer pass the same cases.
   That replay supplied the recorded effects of band construction at
   `395635` and quantizer setup at `39A5E7`.
   A separate physical i386 comparison matches the full workspace, all
   coefficient words and the x87 status before and after the final
   configuration calls in 86 cases across twelve x87 control words.
   Unicorn omits the precision exception bit at this call boundary. The
   physical comparison verifies that bit directly. Omitting the second
   square root fails all 72 cases that generate the coefficient tables.
   Native `395635` now builds the WMA v1 and v2 frequency bands, including
   the original presets and the calculated bands for other window sizes.
   Native `39A5E7` selects the quantizer cutoff, allocates its backing and
   publishes the active band count for each window. The full initializer
   matches 297 cases and 639,696 ordered stores with both routines executing
   natively. AddressSanitizer and UndefinedBehaviorSanitizer pass the same
   cases. An independent 96-case physical i386 comparison matches the
   complete codec object, workspace allocations, coefficient bytes, x87
   status and MXCSR over twelve floating-point control settings. The
   allocator and platform locks use controlled services in these tests.
   Changing one 1,024-bin band edge fails 36 of the physical cases.
   Both original map headers also pass through the native media open at
   `3914DA` and teardown from its owning decoder slot. That comparison
   matches 23,370 ordered stores.
   Native `3915E3` now processes output packets in batches of at most 2,048
   frames. Its source cursor, decode-step and sample-read wrappers preserve
   refill and retry state, interleaved and planar output, reported byte
   counts, event notification and decoder error status. Both full ASF chunks
   pass through the native media open, output loop and teardown. This replay
   matches 23,820 ordered stores and forwards 83,968 frames byte for byte.
   The first twelve sample windows and packet cursors per stream also match
   the earlier original sample reference. `shared.map` ends with a
   2,048-frame result for a 4,096-frame request, then returns zero frames with
   success status on the next request. The native replay supplies the
   recorded original effects of the remaining ASF packet parsers and WMA
   decode and sample-rendering routines. Forty-one directed cases cover
   split stereo, partial and empty output, source-cursor transitions,
   decoder rejection, notification and scheduler yield. Both suites pass
   under AddressSanitizer and UndefinedBehaviorSanitizer.
   Native `393AA3` and `393EAB` now parse ASF packet headers and payloads
   through the original cache read path. With both parsers executing
   natively, the same output replay matches 23,940 ordered stores and
   83,968 forwarded frames from the `mainmenu.map` prefix and the
   `shared.map` stream through exhaustion. The native `392857` callback
   separately matches every refill observed in that schedule. It copies
   34,825 input bytes across 277 calls and matches the original return
   registers, byte counts, decoder state and 11,676 ordered stores.
   AddressSanitizer and UndefinedBehaviorSanitizer pass both comparisons.
   Seventeen directed refill cases cover packed-block transitions, a short
   cache read and missing arguments. Eight directed parser cases cover the
   packet field widths, parity skip, and packed and plain payload lengths.
   The packet parsers return status 3 when an intermediate cache read
   supplies fewer field bytes than requested.
   The native WMA reader now fills and rewinds the bit reservoir, checks
   packet sequence, peeks and consumes bits, and assembles values across a
   refill. The comparison matches 128,570 original reader calls and
   247,322 ordered stores in the same two schedules. All 277 input refills
   run through the actual native ASF and cache path. Thirty-one directed
   cases also cover sequence wrap and discontinuity, callback errors,
   zero-width and 32-bit reads, and strict and forgiving peeks.
   Changing the sequence wrap by one rejects the original last-to-first
   transition. The original-stream comparison and directed cases pass
   under AddressSanitizer and UndefinedBehaviorSanitizer.
   Native packet preparation at `3945C3` runs its reader, refill and
   sequence recovery directly in the composed playback replay. All eight
   calls agree with the original, including two calls to consume prefix
   bits during sequence recovery. The replay matches 30,643 ordered stores
   and forwards the same 83,968 PCM frames. Both sanitizers pass the replay.
   Native `39479D` now advances the frame state and calls the configured
   coefficient decoder. Native `396853` sets the output cursors, trims
   the frame bounds and applies the pending overlap. The composed replay
   matches 94 frame decodes, 93 output cursor updates and 37,271 ordered
   stores while forwarding the same 83,968 PCM frames. Twelve directed
   phase cases cover empty packets, stale channel history, decoder and
   refill failures, and frame advancement with and without sequence
   windows. The original `396853` and `396520` also match the native
   code in 120 physical i386 cases across twelve floating-point modes,
   including the output bytes, integer return registers and x87/MXCSR
   state. Reversing the third overlap coefficient's subtraction breaks
   48 of those cases. The composed replay passes AddressSanitizer and
   UndefinedBehaviorSanitizer.
   Native `3974A3` now converts the original channel history using
   its two rounding steps, interleaved sample stores and packed signs.
   The World mounts the entire 16,128-byte WMA window family at
   `3A12A8`. The replay verifies its original bytes and read-only
   backing. It matches all 188 channel-history calls and 172,032
   history sample words within 220,243 ordered stores, and forwards
   the same 83,968 PCM frames. The native code requires backward
   extents to be multiples of sixteen. The original remainder loop
   increments its positive counter before testing whether to repeat.
   Two native controls verify that rejection leaves the output banks
   untouched. The routine matches 132 physical i386 cases across twelve
   floating-point modes, including cursor and sign words, return
   registers, x87 status and MXCSR. Feeding the extended product to
   the integer conversion makes six cases diverge. The composed replay
   passes AddressSanitizer and UndefinedBehaviorSanitizer.
   Native `394C8C` stages the subframe, dispatches channel coefficient
   unpacking, combines coupled stereo and publishes transform inputs.
   Native `3961B5` uses the authenticated gain operands, and native
   `396637` checks the first-frame channel coefficients. The composed
   replay matches all 94 coefficient-dispatch calls, 93 gain calls,
   four first-frame status checks and 543,803 ordered stores. It
   forwards the same 83,968 PCM frames. Physical i386 comparisons
   match 1,824 gain cases and 168 coefficient-stage cases across
   twelve floating-point modes. The gain comparison includes all
   original table indices and compares the arguments and return state
   at the controlled high-exponent CRT power boundary in 60 cases.
   The stage comparison supplies controlled header, channel-unpack and
   transform responses while running the original and native stereo
   arithmetic and channel staging directly. Reversing the stereo
   difference fails 24 cases. The composed replay passes
   AddressSanitizer and UndefinedBehaviorSanitizer.
   Native `399C72` advances the subframe header phases, including window
   sizes, channel activity, gain width and noise-band decoding. The
   stock replay runs the window geometry and transform operands
   (`395EDE`, `33C2B5`) and the VLC lookup (`39C527`) directly.
   It checks the original twiddle and VLC bytes and their read-only
   mappings, and matches 94 header calls, 93 geometry updates,
   3,753 VLC lookups and 740,441 ordered stores. All 83,968 forwarded
   PCM frames match. The VLC comparison covers 147 original leaf paths
   for 121 distinct symbols, with and without the remaining-prefix
   output, plus extended symbols and failed peeks. All 300 cases pass.
   Window geometry matches 180 physical i386 cases across twelve
   floating-point modes. This comparison includes the original
   plain return at `39A282` and its effect on the caller's saved
   registers. Changing it to a callee-cleaned return fails 24 cases.
   The composed replay passes AddressSanitizer and
   UndefinedBehaviorSanitizer.
   Native `396260` now places coefficients into channel bins using
   `396226` for band gains and `39954B` for entropy runs, including
   escapes, end-of-channel markers and interrupted reads. The replay
   verifies all 18 immutable regions for the six original entropy table
   sets. It matches 183 channel unpacks, 40,049 run reads, 3,097 band
   gains and 1,194,601 ordered stores while forwarding the same 83,968
   PCM frames. The last two shared-map requests return 2,048 frames
   and then zero with successful status. The directed comparisons pass
   9,095 run-reader cases across the six trees and 144 bin-geometry
   cases, which include the final-bin gain branch absent in these two
   stock schedules. All 4,740 physical i386 band-gain cases match
   across twelve x87 modes, including returned extended values and
   preservation of a populated x87 stack. The composed replay passes
   AddressSanitizer and UndefinedBehaviorSanitizer.
   Native `39B4AD` runs both rotations around the aligned in-place
   `39B2B1` FFT. The paired streams match all 186 transform calls
   at FFT exponents 6 through 10, with 2,563,145 ordered stores and
   83,968 matching PCM frames. The standalone FFT matches 396 physical
   i386 cases. The composed transform matches another 504 physical
   cases, including computed and table-driven rotations, under twelve
   floating-point modes. These comparisons include the complete
   intermediate buffers, XMM registers, x87 status and MXCSR. The
   scalar callback receives the original call frame in all 75 tested
   misalignment cases. The composed replay passes AddressSanitizer
   and UndefinedBehaviorSanitizer.
   Native `398B65` renders both overlap passes and the reverse PCM
   tail. The paired schedules now run from ASF open through decoded
   stereo PCM with zero recorded decoder effects supplied. They match
   all 129 renderer calls, both streams' 83,968 PCM frames and
   2,606,290 ordered stores. The shared stream again reaches end of
   stream. Standalone physical i386 checks match 468 cases across
   twelve floating-point modes, including saturation, tail counts of
   one through three and 72 scalar callback frames with all eight
   active MMX register values. The composed replay passes
   AddressSanitizer and UndefinedBehaviorSanitizer.
   Native `396AEC → 395BD0` now renders scalar PCM and carries the
   original floating-point state through the stereo downgrade.
   Physical i386 comparisons match 288 cases across twelve modes,
   including mono and stereo channel rows, partial sign words,
   saturated samples, and 24 MMX downgrades. The latter preserve the
   four live x87 values and the original stack-fault and
   invalid-operation status. Selecting the scalar callback in both
   arms of the two map replays matches 129 renderer calls, 258
   channel calls, 83,968 PCM frames and 2,732,737 ordered stores.
   The installed 31-map scan found 485 complete ASF objects with WMA
   stream properties. Every match is 44.1 kHz stereo WMA v2.
   The mounted Process slot at `42126C` now dispatches `391B2B`
   through the native registry. Both stock map replays match all 36
   public packet calls through this slot, with zero recorded decoder
   effects. An additional 42 paired cases check both asynchronous
   queue states, list and packet copies, failure returns and file-tail
   clearing. They use the native World lock and control the file
   position and decoder callbacks at their boundaries. The directed
   cases and the scalar-selected media replay pass AddressSanitizer
   and UndefinedBehaviorSanitizer.
   Native `2B7FA0` now fills the PCM codec's two packet buffers through
   that Process slot. It publishes the original output descriptor,
   detaches the exhausted media object on a short read, and uses the
   signed queue counts to decide whether to open another chunk.
   Native `2B8100` and `2B80E0` cover the producer gate and submission
   acknowledgement. The 90-case comparison matches complete call
   frames, 1,908 ordered stack and persistent stores, both buffer
   slots, and the source return values. The directed comparison
   passes AddressSanitizer and UndefinedBehaviorSanitizer.
   In the paired map schedules the stock pump `2B8530` reaches the
   producer 35 times and hands 33 packets containing 83,968 matching
   PCM frames to the SDK call boundary, with 2,601,908 matching
   ordered persistent stores. The shared stream sends a
   2,048-frame final packet against a 4,096-frame request and releases
   the codec's media reference. The next pump admits no packet. Each
   fixture then releases its held reference through the original
   media table and verifies decoder and slot teardown. SDK readiness,
   packet acceptance and discontinuity use controlled owners.
   The composed replay passes AddressSanitizer and
   UndefinedBehaviorSanitizer.
   The next paired run executes SDK Process `384E05 → 38A086`
   and Discontinuity `384D1C → 389BEE` natively. The original
   GetStatus bit comes from the free-list sentinel. A successful
   Process resets the caller's packet status, removes a free node,
   copies the descriptor, requests the sample range pin and appends
   that node to the active list. Discontinuity marks a queued or
   in-flight stream for deferred completion and flushes an idle
   stream through its original owner. Native `38BB89` assigns the
   original notifiers and emits the voice activation command sequence.
   Native `389DCE → 389AE9` checks the current notifier first and
   advances staging from the outstanding-buffer tail.

   The directed comparison matches 68 original invocations, 4,147
   ordered stores including 324 APU command writes, and complete
   callback frames for 65 cases. It also passes AddressSanitizer and
   UndefinedBehaviorSanitizer. A negative control that changes the
   active-list tail write is rejected. The production SDK lock owner
   passes 32 cases covering passive, elevated and nested exclusion,
   including disabled streams and exhausted free lists. The two map
   streams again produce 83,968 byte-exact PCM frames. All 33 packets
   reach the original page-pin call and native active queue, with 33
   SDK discontinuities and 2,602,502 matching persistent stores.
   The full map replay also passes both sanitizers.
   The map replay controls the page-pin import and returns the
   completed node between pump ticks. The directed tests control the
   FIFO and calls below activation, staging and notification.

   The stream CPU now maps contiguous physical spans through
   `38E668`, builds scatter/gather segments at `3896F8` and
   publishes either hardware buffer at `38985B`. It retains the
   original PCM and Xbox ADPCM block conversion and the 16-segment
   limit. Completion `389C1B → 389B50 → 389930` moves each packet
   through the completion list and back to the free list. It requests
   unpin at `389951` before publishing the completed byte count and
   status through `389488`. A pre-existing packet error takes
   precedence over the supplied completion status.

   In 105 directed cases, 145 invocations match 10,573 ordered
   stores, including 426 APU command writes. The comparison covers
   page discontinuities, both hardware indices, block truncation,
   partial packet progress, and callback and event signaling. It
   passes AddressSanitizer and UndefinedBehaviorSanitizer and rejects
   a negative control that substitutes the pin flag for unpin.

   The paired map replay carries all 33 packets through hardware
   staging, notifier-driven retirement, unpin requests, and producer
   status publication with 2,603,723 matching persistent stores.
   Both hardware buffer indices are used. The same 83,968 PCM frames
   match byte for byte, including the short final packet in
   `shared.map`. The fixture supplies page services, FIFO availability
   and notifier timing. The source worker returns each node and
   clears its status without the fixture resetting the queue.
   The full map replay also passes both sanitizers.

   The native output binding now retains packet ranges from the
   game's physical arena. The source resource stage places WMA
   buffer allocation `2255D0 → 2B7EE0` before its two neighboring
   resource owners. It reserves both 64 KiB buffers from the
   selected arena and calls the original protection wrapper at
   `2B7F21`. Thirty original allocator cases match 233 ordered
   stores, including ignored modes and exhausted arenas. A queued
   packet retains its actual native backing.
   The DMA layer validates the exact pin and retirement frames,
   resolves both first and subsequent page queries from that
   backing, and rejects topology changes while the packet is live.
   In 35 directed controls, a different bank or stale backing
   cannot supply samples, overlapping pins retain independent
   lifetimes, and the matching unpin allows release again.

   Both map streams reach completion using the production packet
   page service and actual native physical backing. The replay
   verifies the decoded bytes at the physical addresses programmed
   for all 33 hardware submissions. It matches 83,968 PCM frames
   and 2,603,733 persistent stores and passes both sanitizers.
   The reference kernel imports
   and both arms' FIFO, hardware notifier timing and lower voice
   services use controlled inputs.

   The native SDK now uses the stock `4212C0` stream vtable to enqueue,
   cancel and dispatch notification records. `389EB2` handles a stop
   marker, a drained stream and an underrun using the original flags.
   `389CDE` handles explicit stop and abort, and `388CCB` consumes the
   immediate callback list and requeues repeating records. `38B2DA`
   commits voice state to the APU command interface and `38C3E3` selects
   the active list and starts the voice. World supplies the original
   100 ns system-time interface to the two bound SDK stop-clock sites.

   The directed comparison with the authenticated executable matches
   133 invocations across 127 cases, with 14,910 ordered stores and 292
   APU writes. It covers both hardware buffer indices, drain and underrun,
   explicit abort, elevated and passive stop waits, and immediate and
   timed notification dispatch boundaries. It passes AddressSanitizer
   and UndefinedBehaviorSanitizer. Changing the drain mask fails the
   comparison. The World object builds. Three focused CTests passed
   before the immediate callback worker was added. The directed and
   two-map comparisons exercise the final worker.

   The paired `mainmenu.map` and `shared.map` replays now run packet
   completion through the stock notifier and immediate callback worker.
   They match 83,968 PCM frames byte for byte, 2,605,805 ordered stores,
   33 drain stops and 31 device restarts. Both arms control FIFO
   availability, hardware notifier timing, the clock and acknowledgement
   at `38B19D`. This schedule resets the hardware buffer index after each
   drain. Both maps pass under AddressSanitizer and UndefinedBehaviorSanitizer.

   Native stop acknowledgement `38B19D` now fences the voice processor
   through `38EB16`, runs the active-list unlink at `38AFC1`, resumes the
   processor when needed, and invokes the source voice notifier. The
   unlink repairs the first, current and next hardware cursors and each
   channel's hardware link before clearing the stop bit. The original
   idle trap `388B72` shares the unlink and can post an idle notification.
   The directed comparison matches 218 invocations across 212 cases,
   with 20,879 ordered stores and 430 APU writes. It covers all three
   voice lists, first and interior channels, halted and running
   processors, fence completion and timeout, and rejected idle traps.
   Both sanitizers pass. A wrong next-cursor candidate is rejected at
   the original APU store.

   The two-map replay now runs the acknowledgement, fence, source
   unlink and hardware cursor repair in both arms. It matches 83,968
   PCM frames byte for byte and 2,606,333 ordered stores, with 33
   acknowledgements and cursor repairs, and 31 device restarts.
   The fixture supplies FIFO availability, initial hardware cursor
   state, notifier signals and the clock. The same replay passes under
   AddressSanitizer and UndefinedBehaviorSanitizer.

   SDK prefix and frontend DPC data now share the immutable WMA quantizer
   word at `42135C`, with the voice vtables remaining contiguous. The
   composition probe preserves the prior table and split import backing
   and rejects changed, writable or partial register tables. The sound
   manager and World memory objects compile. The full frontend CTests
   were interrupted during compilation of their game runtime dependencies.

   The retained frontend now dispatches `38918C → 3890F0 → 388978`
   natively. It gathers pending bits through the existing synchronized
   atomic callback, fences earlier frontend writes, traverses the three
   active voice lists and drains the idle list. A callback that unlinks
   its voice restarts the walk from the current active list head. The
   existing frontend component test ran against a fresh reference from
   the authenticated Xbox executable. In each of three initial memory
   fills it matched 598 executed instructions and 203 ordered stores,
   including an actual DMA fence transfer, two idle notifications and
   balanced dispatch state. The existing preflight and interrupted
   dispatch controls also passed. A deliberately wrong pending-mask bit
   fails at the first skipped voice dispatch.

   The two-map replay now enters the deferred thunk for each stream
   packet. Both arms execute the atomic pending-bit handoff, the
   frontend fence and the stock stream dispatch through the retained
   vtable. The replay matches 83,968 PCM frames byte for byte and
   2,606,828 ordered stores, with 33 frontend fences, stream callbacks
   and hardware stop acknowledgements, and 31 voice restarts. The map
   fixture supplies the pending interrupt bits, frontend DMA transfer
   and voice processor timing. The map replay passes AddressSanitizer and
   UndefinedBehaviorSanitizer. The native deferred fence now calls the
   original privilege helper at `38E574` directly and reuses the native
   list unlink at `383D40` for idle entries. The privilege helper reads
   `FE801510` once, replaces only bit 0 and preserves the existing worker
   exclusion and store order. Three complete frontend runs match the
   authenticated executable's 598 instructions and 203 ordered stores
   per run, including both privilege writes and the actual DMA transfer.
   Eighty elevated-caller cases match the original helper's instruction
   order, all returned registers, defined flags and 800 ordered stores.
   These cases also check exactly one register read and preservation of
   every supplied upper bit. Both checks pass with AddressSanitizer and
   UndefinedBehaviorSanitizer. The real frontend's typed register
   policy still rejects unsupported bits.

   The two-map stream replay with these native helpers matches 83,968 PCM
   frames and 2,606,828 ordered stores, including 33 frontend fences and
   stream notifications. The two-map replay also passes both sanitizers.
   The SDK Stop and StopEx replay still matches all
   97 original invocations and 210 ordered writes.
   [Complete frontend comparison](../build/test-results/xbox-audio-parity-goal/native-frontend-privilege/qualification.json)
   · [Directed original privilege comparison](../build/test-results/xbox-audio-parity-goal/native-frontend-privilege/privilege-directed.json)
   · [Two-map native stream replay](../build/test-results/xbox-audio-parity-goal/native-frontend-privilege/stream-pump/original-to-native.json)
   · [Two-map sanitizer replay](../build/test-results/xbox-audio-parity-goal/native-frontend-privilege/stream-pump-sanitizers/original-to-native.json)
   · [SDK Stop and StopEx regression](../build/test-results/xbox-audio-parity-goal/native-frontend-privilege/sdk-stop/original-to-native.json)
   · [Production frontend and sound-manager object build](../build/test-results/xbox-audio-parity-goal/native-frontend-privilege/cmake-objects/report.json)

   The retained frontend runs `38CAD7` and the base-buffer schedule and
   cancel slots natively. The slot-3 notifier is cleared before the
   original no-wait stop. The callback then reloads the buffer metadata
   and queues slot 1 when the original flag is set. The normal and
   sanitized original comparisons match 96 requests, 13,864 executed
   instructions and 3,864 ordered stores in each build. They cover
   pending, idle, stopping and active voices, queue insertion and
   cancellation, pause-state changes, and replacement metadata at the
   clock boundary. Retaining the pre-stop metadata fails all 16
   replacement cases. The active comparison controls the original clock
   import and FIFO register input. Reentering all 96 cases returns
   without another stop or callback, including the 48 consumed
   completions.

   Three full deferred callbacks also reproduce the 598-instruction,
   203-store trace with real retained host resources. A separate case
   verifies the immediate notification record and its list links. An
   unavailable timed owner faults the deferred transaction and preserves
   the original packet receipt. Live timed delivery and startup still
   require the original `FECTL` register policy.
   [Original base notifier comparison](../build/test-results/xbox-audio-parity-goal/native-base-buffer/base-notifier-directed.json)
   · [Repeated notifier comparison](../build/test-results/xbox-audio-parity-goal/native-base-buffer/base-notifier-repeat.json)
   · [Stale metadata negative control](../build/test-results/xbox-audio-parity-goal/native-base-buffer/base-notifier-stale-metadata-negative.json)
   · [Retained frontend validation](../build/test-results/xbox-audio-parity-goal/native-base-buffer/qualification.json)
   · [Two-map stream regression](../build/test-results/xbox-audio-parity-goal/native-base-buffer/stream-pump/original-to-native.json)
   · [Two-map stream regression with sanitizers](../build/test-results/xbox-audio-parity-goal/native-base-buffer/stream-pump-sanitizers/original-to-native.json)
   · [Production frontend and sound-manager object build](../build/test-results/xbox-audio-parity-goal/native-base-buffer/cmake-objects/report.json)

   The retained timer owner now runs the TU1.5 timed queue insertion,
   cancellation and DPC drain in native code. It schedules absolute and
   relative deadlines on the same host timer as the event port. A DPC
   removes each due record before calling the retained inactive base
   voice and re-arms for the next future record. Two records with equal
   deadlines fire in insertion order on the same expiry. Replacement,
   queued cancellation and interruption preserve the original list,
   timer and completion behavior within this admitted scope.

   Three input fills exercised 66 timer operations, 12 actual kernel
   expirations and nine completed DPCs per build. The original XBE
   comparison matched 7,773 executed instructions at 301 original sites,
   2,505 ordered writes, returned registers and the complete retained
   source bank per build. The reference receives the clock, timer and
   cancellation results observed from the native run. The timer owner
   still requires an inactive base voice on this route. Active timed
   voice callbacks and live game delivery remain open.
   [Native timer qualification](../build/test-results/xbox-audio-parity-goal/native-timed-notifications/qualification.json)
   · [Original timed queue comparison](../build/test-results/xbox-audio-parity-goal/native-timed-notifications/normal/report.json)
   · [Sanitized timed queue comparison](../build/test-results/xbox-audio-parity-goal/native-timed-notifications/asan-ubsan/report.json)
   · [Production timer and frontend object build](../build/test-results/xbox-audio-parity-goal/native-timed-notifications/cmake-objects/report.json)

   The native SDK buffer callback now executes the playing-voice CPU
   paths for envelope release and immediate stop. It preserves the
   original slot order, FIFO wait, cursor latch and metadata reload.
   The cursor conversion preserves PCM sample alignment and the original
   Xbox ADPCM block rule. Position notifications follow the authored
   offsets through loop wrap. The stop notifications fire after the
   slot-2 cancellation in the original reverse order.

   The normal and sanitized comparisons match 192 original XBE cases
   each, with 29,852 executed instructions at 550 original sites,
   8,012 ordered writes, 414 FIFO command writes within that count,
   208 native eventfd receipts, returned registers and the retained
   source extents. Those fixtures supply FIFO availability, the DMA
   cursor, the clock and the restart result at `38CE02`.
   The two-map WMA regression still matches 83,968 rendered stereo frames
   and 2,606,828 ordered writes.
   [Playing buffer comparison](../build/test-results/xbox-audio-parity-goal/native-playing-buffer/original-to-native.json)
   · [Retained timer regression](../build/test-results/xbox-audio-parity-goal/native-playing-buffer/timer-regression/qualification.json)
   · [Two-map stream regression](../build/test-results/xbox-audio-parity-goal/native-playing-buffer/stream-regression/original-to-native.json)
   · [Production sound-manager and timer object build](../build/test-results/xbox-audio-parity-goal/native-playing-buffer/cmake-objects/report.json)

   `38CE02` now runs natively from the playing-buffer callback. It
   prepares the fixed or mapped sample storage, retains an existing
   DMA mapping by aligned address and page count, and programs the
   authored loop bounds. It selects the saved-cursor or origin start
   from the live source flags and reads metadata again before scheduling
   slot 2. Activation, mapping and pause-reservation failures retain
   their original result and callback order.

   Normal and sanitized runs each match 370 original XBE cases, with
   75,734 observed instructions, 23,906 ordered writes and 208 native
   eventfd receipts. The comparison runs the original and native
   activation and start routines and checks their stores and returns.
   Their internal instruction labels are outside the compared trace.
   That fixture supplies new-page allocation and publication, heap
   allocation and free, sample teardown, voice parameter and device
   inputs.
   [Buffer restart and storage comparison](../build/test-results/xbox-audio-parity-goal/native-buffer-restart/original-to-native.json)
   · [Retained timer regression](../build/test-results/xbox-audio-parity-goal/native-buffer-restart/timer-regression/qualification.json)
   · [Two-map stream regression](../build/test-results/xbox-audio-parity-goal/native-buffer-restart/stream-regression/original-to-native.json)
   · [Production sound-manager and timer object build](../build/test-results/xbox-audio-parity-goal/native-buffer-restart/cmake-objects/report.json)

   Buffer DMA attachment now selects and splits runs natively, pins the
   actual host physical range, and translates each page in the original
   ascending slot order. A second buffer shares the source run without
   publishing it again. Teardown decrements the source reference count.
   The final release coalesces the free runs and drops the host pin.

   Normal and sanitized comparisons each match ten original attachment
   and teardown calls across 437 sites, 2,092 executed instructions,
   645 ordered writes, and 16 page-table command writes within that count.
   Both runs reject 16 malformed import, thread, and ordering controls.
   The original CPU comparison receives the physical tokens observed
   from the host allocation. The fixture supplies FIFO availability and
   records the page-table command transport.
   [Buffer DMA comparison](../build/test-results/xbox-audio-parity-goal/native-buffer-dma/original-to-native.json)
   · [Retained packet-page regression](../build/test-results/xbox-audio-parity-goal/native-buffer-dma/packet-pages-regression/report.json)
   · [Two-map stream regression](../build/test-results/xbox-audio-parity-goal/native-buffer-dma/stream-regression/original-to-native.json)
   · [Production sound and DMA object build](../build/test-results/xbox-audio-parity-goal/native-buffer-dma/cmake-objects/report.json)

   The prepared native PIO owner now runs the `38A810 → 38A4F9` buffer
   map publisher on the existing input scatter-gather table. It admits
   the original slot and page-offset commands only for the translated
   page of the live host pin. The source allocator receives `0x7ff`
   slots at `389393`, and `38E159` selects slot `0x7ff` for the fixed
   input page. The mapped page writes preserve the record's second
   DWORD and the fixed slot. The published xemu handler corroborates
   the mapped offset store's low-DWORD width.
   [Input scatter-gather method implementation](https://github.com/xemu-project/xemu/blob/master/hw/xbox/mcpx/apu/vp/vp.c#L412-L425)

   Six real host-backed pages occupy slots 27 through 32. The source
   observes FIFO space of 32, 24, 16, 8, 32 and 24 bytes as the real
   eight-command queue fills and the worker drains it. Normal and
   sanitized runs each match 526 executed instructions at 272 original
   sites, 174 ordered writes, returned registers and the retained source
   memory. Twelve write-only PIO actions report no read preimage. An
   interruption after selection cancels the queued selection, preserves
   the input table, and keeps the host pin without returning a mapping
   to the caller. The reserved input-page and raw DMA regressions also
   pass. The comparison starts with the prepared input table. Cold
   initialization, tracking and live playing-voice delivery remain open.
   [Mapped PIO comparison](../build/test-results/xbox-audio-parity-goal/native-buffer-pio/original-to-native.json)
   · [Buffer DMA regression](../build/test-results/xbox-audio-parity-goal/native-buffer-pio/dma-regression/original-to-native.json)
   · [Two-map stream regression](../build/test-results/xbox-audio-parity-goal/native-buffer-pio/stream-regression/original-to-native.json)
   · [Production PIO, DMA and sound object build](../build/test-results/xbox-audio-parity-goal/native-buffer-pio/cmake-objects/report.json)

   The mapping-pool test now runs the SDK constructor and initializer over
   retained native backing. The stock `38A37C` request creates 2,048 records,
   with one free run covering 2,047 input slots and the rest available for
   splits. The installed arena declines the 40,960-byte request, so the
   original tagged fallback obtains a 45,056-byte native allocation. A
   three-slot request fits the installed arena. The paired teardown checks
   both ownership paths, including arena coalescing, the arena reference,
   the raw backing release and the returned allocation counters.

   The initialized pool supplies slots 0–5 to a six-page buffer through
   the native PIO worker. Detach restores the free count and releases the
   physical pin. Each normal and sanitized replay matches 34,959 executed
   instructions at 598 original TU1.5 sites and 21,884 ordered stores,
   with matching returned registers and retained memory. The constructor
   runs from its original factory call site. The initializer is qualified
   as a prepared component while the cold hardware prerequisite remains
   open. Native World dispatch uses the original initializer call site
   after that prerequisite returns.
   [Mapping-pool and PIO comparison](../build/test-results/xbox-audio-parity-goal/native-buffer-pool/original-to-native.json)
   · [SDK route generation check](../build/test-results/xbox-audio-parity-goal/native-buffer-pool/sdk-routing-generation.log)
   · [World and SDK object build](../build/test-results/xbox-audio-parity-goal/native-buffer-pool/cmake-objects-verified/report.json)

   The native PIO worker now handles the HRTF submix command after the
   fixed input page has been bound. The original route descriptor at
   `38F9CC` sends `0x09070806` to `FE8202C0`, selecting bins 6, 8, 7
   and 9 in byte order. The existing dry DSP graph takes its four chorus
   inputs from those four bins. xemu's method implementation independently
   corroborates the four five-bit selectors. [PIO method implementation](https://github.com/xemu-project/xemu/blob/master/hw/xbox/mcpx/apu/vp/vp.c#L516-L521)

   The prepared `38E16D–38E1A0` component matches 21 original instructions,
   two ordered writes and the return to `38ECB5` in each of three memory
   fills, in both normal and sanitized runs. The native worker commits its
   one queued command after the source return. A reset invalidates the old
   route. Observation failure, an early drain and a damaged return frame
   each cancel the pending command without changing the fixed-page record.
   The five preceding hardware methods and live DSP consumption remain open.
   [HRTF route and mapping-pool comparison](../build/test-results/xbox-audio-parity-goal/native-pio-hrtf-routing/original-to-native.json)
   · [PIO CPU regression and resource build](../build/test-results/xbox-audio-parity-goal/native-pio-hrtf-routing/cmake-verified/report.json)

   The retained route now feeds a native dry DSP frame. The handoff maps
   the four completed 24-bit blocks from selector order 6, 8, 7, 9
   into the corresponding graph bins. The chorus reads those bins in
   order 6, 7, 8, 9 before crosstalk produces the four speaker outputs.
   The handoff resolves the current PIO generation on each frame.
   Invalid words or selectors leave the graph unchanged, and a missing,
   pending, reset or retired route prevents the frame from starting.
   [Voice-to-DSP frame interface](https://github.com/xemu-project/xemu/blob/master/hw/xbox/mcpx/apu/apu.c#L228-L233)

   The prepared native worker supplies the route for five reference cases
   and 32 total DSP frames per run, with history retained within each case.
   It matches 4,096 speaker words,
   the four chorus outputs, 51,232 shared chorus history words and 1,536
   crosstalk history and filtered words in normal and sanitized builds.
   Swapping selectors 8 and 7 changes speaker sample 11. Fresh original
   CPU execution verifies the decoded title bytes, and the 1,484-byte
   GP bootstrap matches the frozen original DSP fixture's hash. The
   fixture supplies the completed voice-processor blocks. Live generation
   of those blocks and device output still need qualification.
   [PIO-to-dry-DSP replay](../build/test-results/xbox-audio-parity-goal/native-hrtf-dry-handoff/original-to-native.json)
   · [Dry, wet and storage regression tests](../build/test-results/xbox-audio-parity-goal/native-hrtf-dry-handoff/cmake/report.json)

   The prepared stereo EP path now takes its next half from retained state,
   processes the first five GP rings, and commits a complete 1,024-byte
   interleaved S16 block to the native EP0 FIFO before advancing the half
   from 0 to 256 or from 256 to 0. It owns the EP0 writer while a separate
   lease can read the queue. A full FIFO leaves the half, cursors, and bytes
   available for an exact retry. A reset invalidates the old encoder.

   Fresh execution of `38E75B` provides the two pending cursor requests.
   Each normal and sanitized run replays 66 original EP frames over the
   retained GP output fixtures. It matches 34,716 DSP and diagnostic words
   and all 67,584 serialized bytes through the native FIFO and readback.
   The replay covers eight split writes at the circular boundary and
   58 full-queue retries. It supplies the source invocations and numeric
   controls.
   [Prepared GP-to-EP0 FIFO replay](../build/test-results/xbox-audio-parity-goal/native-ep-stereo-fifo/original-to-native.json)
   · [GP copy, EP input and stereo regression tests](../build/test-results/xbox-audio-parity-goal/native-ep-stereo-fifo/cmake-verified/report.json)

   The default analog AC97 descriptor now pins an 8,192-byte ring built
   from eight of those EP frames. The `38E75B` cursor starts the encoder at
   `0x600`. The descriptor starts at physical offset zero, so the callback
   receives PCM in physical order. Admission rejects a partially filled
   ring, and the queue stays pinned through the native completion receipt.
   Each replay observes 2,048 contiguous stereo frames in PipeWire. The
   actual codec event runs `38F378`, advances the source counter by
   `0x1000` sample words, and accounts for the EP0 ring once. Executing
   `38F05C` before dispatch preserves the queued PCM and the completed SDL
   receipt. Normal and ASan/UBSan runs match original `38F0AA`, `38F378`
   and `38F05C` on instruction order, ordered stores, returned registers,
   defined flags and retained memory for the exercised cases. The live GP
   scheduler, repeated descriptor cycles and physical Xbox output still
   need qualification.
   [Original and native descriptor replay](../build/test-results/xbox-audio-parity-goal/native-ep-ac97-playback/original-to-native.json)
   · [Cold-start and codec regression cases](../build/test-results/xbox-audio-parity-goal/native-ep-ac97-playback/legacy-regressions.json)

   Registered shutdown now disconnects and releases the descriptor pin
   before retiring either AC97 page. With a completed PipeWire receipt
   waiting for the source interrupt, whole `38F443` releases both pages and
   preserves the receipt and all 8,192 queued EP0 bytes. Three live transport
   controls leave the source bank, ABI and pending shutdown notification
   available for retry. The original shutdown replay matches 47 instructions,
   22 ordered CPU stores, two retained registry links and the caller state
   at the first `38F395` retirement. The native replay also verifies both
   page releases and final route teardown.
   [Shutdown replay and original prefix](../build/test-results/xbox-audio-parity-goal/native-ep-ac97-shutdown/original-to-native.json)
   · [Cold-start and codec regression cases](../build/test-results/xbox-audio-parity-goal/native-ep-ac97-shutdown/legacy-regressions.json)

   Twelve original `38F378` invocations with declared completion and absent
   cause inputs show the one-descriptor counter advancing by `0x1000` per
   completion, including 32-bit wrap. The original CPU leaves the count and
   index bytes at `01 00` and makes no hardware descriptor-index access.
   Continuous playback still requires the MCPX DMA repeat timing and the
   EP refill phase relative to the codec read cursor. The hardware design
   specification assigns DMA to the audio interface controller and points
   to the NVIDIA MCPX data sheet for its detailed behavior.
   [Repeated interrupt CPU replay](../build/test-results/xbox-audio-parity-goal/native-ep-ac97-shutdown/original-repeat-cpu.json)
   · [Xbox hardware design specification](https://consolemods.org/wiki/images/a/ae/Xbox_Hardware_Design_Specification_1.02.pdf)

   World's native output path now creates the frontend, event port and
   disabled interrupt policy when the actual SDK reset and storage caller
   reaches `38ECA3 → 38E8C9`. It authenticates the calling frame and
   constructs the graph over the retained output, reset and DMA owners.
   The first original write sets `IEN=D8` on the native dispatcher with
   delivery disabled. The path reaches the next original request,
   `38E8D3 / FE801100 = 0x88`, and retires the graph before the enclosing
   SDK call unwinds. FECTL bit 3 remains unverified. The original mode
   helper preserves that bit across its four command paths.

   A CPU-only replay of 12 original startup cases changed only the
   declared readback of FECTL bit 3. Both inputs produced the same CPU
   control flow, returned registers, flags, exclusion and non-FECTL
   stores. When the readback clears bit 3, the two later mode writes
   also clear it. That comparison gives the original driver's behavior
   for those inputs. The physical effects of the startup write remain
   open.
   [Original startup readback comparison](../build/test-results/xbox-audio-parity-goal/native-timed-notifications/fectl-readback.json)

   The cold SDK probe with real SDL PipeWire output reaches this stop
   after one reset and 16 actual DMA allocations totaling 339,968 bytes.
   Its instruction and store sequence agrees with the first action in
   all 12 freshly generated Xbox configuration cases. The caller
   registers and source bank match at the boundary. Invalid frame,
   bank and thread controls are rejected. Both the expected unavailable
   register request and an injected exception retire the native
   dispatcher without enabling interrupt delivery. This probe invokes
   the same configuration owner through the SDK caller and passes
   AddressSanitizer and UndefinedBehaviorSanitizer. The World and
   configuration objects compile, and the configuration owner is in
   the `halo2_native` target graph. The audio core owner preflight passes.

   A frozen World build ran the original `224EC0` driver entry on prepared
   Coagulation and Cairo with real stereo SDL PipeWire output and the
   bound user settings resource. Both observed `IEN=D8` at
   `38E8C9 / FE801004` and reached the deliberate stop before the
   `38E8D3 / FE801100 = 0x88` write. Both driver-ready and
   device-initialized fields remained clear. Absent, foreign-thread and
   duplicate output bindings were refused without changing source memory.
   A fresh linked native build reproduces the same startup stop in Lockout
   with the same authenticated settings region and real PipeWire output.
   The tests exercised the World startup entry before gameplay. Full
   original driver startup remains open.
   [Lockout cold SDK startup](../build/test-results/xbox-audio-parity-goal/lockout-glass-native-device/lockout-cold.json)

   The linked application also reaches the requested tick-80 frame of a
   one-player local Lockout replay at 480 × 270 and registers its SDL
   output stream in PipeWire. Stock prepared assets and ordinary input
   drive this rendered run. The report covers the current SDL path.
   Gameplay-sourced glass admission and the Xbox digital mix require
   separate comparisons.
   [Rendered Lockout replay](../build/test-results/xbox-audio-parity-goal/lockout-glass-native-device/lockout-stock-rendered-pipewire.json)

   The frontend component's DPC admission authenticates buffer voices
   through `42132C`. Live playback still needs retained stream voices at
   `4212C0`, the rest of the startup configuration and end-to-end APU
   FIFO, interrupt and notifier qualification. Timed callbacks for active
   voices, linked sends, alternate sample renderers, the scalar FFT at
   `39AFD1` and two ASF object handlers remain open.
   [Cold frontend PipeWire probe](../build/test-results/xbox-audio-parity-goal/native-cold-frontend/pipewire-final/report.json)
   · [Cold frontend sanitizer probe](../build/test-results/xbox-audio-parity-goal/native-cold-frontend/sanitizers/report.json)
   · [Original FECTL source accesses](../build/test-results/xbox-audio-parity-goal/native-cold-frontend/fectl/source-access.json)
   · [World and configuration object build](../build/test-results/xbox-audio-parity-goal/native-cold-frontend/cmake-objects-final/report.json)
   · [Engine source wiring](../build/test-results/xbox-audio-parity-goal/native-cold-frontend/target-graph.json)
   · [Audio core owner preflight](../build/test-results/xbox-audio-parity-goal/native-cold-frontend/cmake-preflight/report.json)
   · [Coagulation and Cairo World startup receipt](../build/test-results/xbox-audio-parity-goal/native-world-cold-audio/cmake/evidence/world-result.json)
   · [Frozen World build and source hashes](../build/test-results/xbox-audio-parity-goal/native-world-cold-audio/run.json)
   [Frontend DMA and buffer notification comparison](../build/test-results/xbox-audio-parity-goal/native-sdk-deferred-interrupt/frontend-component/report.json)
   · [Wrong pending-bit negative control](../build/test-results/xbox-audio-parity-goal/native-sdk-deferred-interrupt/negative-voice-pending/difference.json)
   · [Two-map deferred stream replay](../build/test-results/xbox-audio-parity-goal/native-sdk-deferred-interrupt/pump/original-to-native.json)
   · [Two-map deferred stream sanitizer replay](../build/test-results/xbox-audio-parity-goal/native-sdk-deferred-interrupt/pump-sanitizers/original-to-native.json)
   · [Frontend and manager object compilation](../build/test-results/xbox-audio-parity-goal/native-sdk-deferred-interrupt/cmake-objects/report.json)
   [Voice acknowledgement and unlink comparison](../build/test-results/xbox-audio-parity-goal/native-sdk-voice-ack/directed-final/original-to-native.json)
   · [Voice acknowledgement sanitizer comparison](../build/test-results/xbox-audio-parity-goal/native-sdk-voice-ack/sanitizers/original-to-native.json)
   · [Wrong next-cursor negative control](../build/test-results/xbox-audio-parity-goal/native-sdk-voice-ack/negative-cursor-final/original-to-native.json)
   · [Two-map acknowledgement replay](../build/test-results/xbox-audio-parity-goal/native-sdk-voice-ack/pump-final/original-to-native.json)
   · [Two-map acknowledgement sanitizer replay](../build/test-results/xbox-audio-parity-goal/native-sdk-voice-ack/pump-sanitizers-final/original-to-native.json)
   · [SDK and frontend data composition](../build/test-results/xbox-audio-parity-goal/native-sdk-voice-ack/data-composition/report.json)
   · [Sound manager and World memory compilation](../build/test-results/xbox-audio-parity-goal/native-sdk-voice-ack/cmake-objects/report.json)
   [Stream lifecycle comparison](../build/test-results/xbox-audio-parity-goal/native-sdk-stream-notifier/directed/original-to-native.json)
   · [Stream lifecycle sanitizer comparison](../build/test-results/xbox-audio-parity-goal/native-sdk-stream-notifier/sanitizers/original-to-native.json)
   · [Drain-mask negative control](../build/test-results/xbox-audio-parity-goal/native-sdk-stream-notifier/negative-discontinuity/original-to-native.json)
   · [Two-map stock notifier replay](../build/test-results/xbox-audio-parity-goal/native-sdk-stream-notifier/pump-final/original-to-native.json)
   · [Two-map stock notifier sanitizer replay](../build/test-results/xbox-audio-parity-goal/native-sdk-stream-notifier/pump-sanitizers/original-to-native.json)
   · [World object compilation](../build/test-results/xbox-audio-parity-goal/native-sdk-stream-notifier/world-object/report.json)
   · [Retirement and sound class CTests](../build/test-results/xbox-audio-parity-goal/native-sdk-stream-notifier/cmake/report.json)
   [Retained-page controls](../build/test-results/xbox-audio-parity-goal/native-sdk-retained-packet-pages/controls/report.json)
   · [Retained-page sanitizer controls](../build/test-results/xbox-audio-parity-goal/native-sdk-retained-packet-pages/controls-sanitizers/report.json)
   · [Original arena callback comparison](../build/test-results/xbox-audio-parity-goal/native-sdk-retained-packet-pages/arena-directed/report.json)
   · [Arena-backed map replay](../build/test-results/xbox-audio-parity-goal/native-sdk-retained-packet-pages/pump/original-to-native.json)
   · [Arena-backed map sanitizer replay](../build/test-results/xbox-audio-parity-goal/native-sdk-retained-packet-pages/pump-sanitizers/original-to-native.json)
   · [World and arena object compilation](../build/test-results/xbox-audio-parity-goal/native-sdk-retained-packet-pages/world-objects/report.json)
   · [Physical backing, GP pool and stop regressions](../build/test-results/xbox-audio-parity-goal/native-sdk-retained-packet-pages/cmake-focused/report.json)
   [Packet DMA and completion comparison](../build/test-results/xbox-audio-parity-goal/native-sdk-packet-dma/directed/original-to-native.json)
   · [Packet DMA sanitizer comparison](../build/test-results/xbox-audio-parity-goal/native-sdk-packet-dma/sanitizers/original-to-native.json)
   · [Wrong-unpin-flag negative control](../build/test-results/xbox-audio-parity-goal/native-sdk-packet-dma/negative-unpin-flag/original-to-native.json)
   · [Two-map packet retirement replay](../build/test-results/xbox-audio-parity-goal/native-sdk-packet-dma/pump/original-to-native.json)
   · [Two-map retirement sanitizer replay](../build/test-results/xbox-audio-parity-goal/native-sdk-packet-dma/pump-sanitizers/original-to-native.json)
   · [DMA regression CTests](../build/test-results/xbox-audio-parity-goal/native-sdk-packet-dma/cmake/report.json)
   [SDK packet and voice scheduler comparison](../build/test-results/xbox-audio-parity-goal/native-sdk-packet-queue/directed/original-to-native.json)
   · [SDK packet sanitizers](../build/test-results/xbox-audio-parity-goal/native-sdk-packet-queue/sanitizers/original-to-native.json)
   · [Active queue negative control](../build/test-results/xbox-audio-parity-goal/native-sdk-packet-queue/negative-tail-link/original-to-native.json)
   · [Production SDK lock verification](../build/test-results/xbox-audio-parity-goal/native-sdk-packet-queue/sdk-lock/sdk-lock.json)
   · [Two-map native SDK queue comparison](../build/test-results/xbox-audio-parity-goal/native-sdk-packet-queue/pump/original-to-native.json)
   · [Two-map sanitizer comparison](../build/test-results/xbox-audio-parity-goal/native-sdk-packet-queue/pump-sanitizers/original-to-native.json)
   · [Focused audio regression CTests](../build/test-results/xbox-audio-parity-goal/native-sdk-packet-queue/cmake/report.json)
   [Native World stop comparison](../build/test-results/xbox-audio-parity-goal/native-world-controller-stop/original-to-native.json)
   · [Source retirement composition](../build/test-results/xbox-audio-parity-goal/native-world-controller-stop/source-retirement-composition/original-to-native.json)
   · [Stop and retirement CTests](../build/test-results/xbox-audio-parity-goal/native-world-controller-stop/cmake/report.json)
   · [Native source-stop comparison](../build/test-results/xbox-audio-parity-goal/native-world-source-stop/original-to-native.json)
   · [Unavailable driver-method controls](../build/test-results/xbox-audio-parity-goal/native-world-source-stop/missing-services/original-to-native.json)
   · [Source-stop regression CTests](../build/test-results/xbox-audio-parity-goal/native-world-source-stop/cmake-final/report.json)
   · [Driver status and codec-flush comparison](../build/test-results/xbox-audio-parity-goal/native-driver-codec-flush/original-to-native.json)
   · [Native SDK exclusion and original tables](../build/test-results/xbox-audio-parity-goal/native-driver-codec-flush/sdk-lock.json)
   · [Stock queue regression](../build/test-results/xbox-audio-parity-goal/native-driver-codec-flush/cmake-final/report.json)
   · [Native SDK Stop and StopEx comparison](../build/test-results/xbox-audio-parity-goal/native-driver-sdk-stop/original-to-native.json)
   · [Stop and StopEx sanitizer run](../build/test-results/xbox-audio-parity-goal/native-driver-sdk-stop/sanitizers/original-to-native.json)
   · [Timed acceptance negative control](../build/test-results/xbox-audio-parity-goal/native-driver-sdk-stop/timed-accept-negative.json)
   · [Native Stop and StopEx mutex checks](../build/test-results/xbox-audio-parity-goal/native-driver-sdk-stop/sdk-lock.json)
   · [Stop and StopEx regression CTests](../build/test-results/xbox-audio-parity-goal/native-driver-sdk-stop/cmake/report.json)
   · [Original PCM media release and cache-pin retirement](../build/test-results/xbox-audio-parity-goal/native-pcm-media-release/original-to-native.json)
   · [PCM media-release sanitizer run](../build/test-results/xbox-audio-parity-goal/native-pcm-media-release/sanitizers/original-to-native.json)
   · [Submitted-packet drain negative control](../build/test-results/xbox-audio-parity-goal/native-pcm-media-release/drain-negative.json)
   · [PCM media-release regression CTests](../build/test-results/xbox-audio-parity-goal/native-pcm-media-release/cmake/report.json)
   · [PCM callback factory and reserved-slot comparison](../build/test-results/xbox-audio-parity-goal/native-pcm-media-factory/original-to-native.json)
   · [PCM callback factory sanitizer run](../build/test-results/xbox-audio-parity-goal/native-pcm-media-factory/sanitizers/original-to-native.json)
   · [Whole-slot clear negative control](../build/test-results/xbox-audio-parity-goal/native-pcm-media-factory/slot-clear-negative.json)
   · [Cache reference negative control](../build/test-results/xbox-audio-parity-goal/native-pcm-media-factory/cache-reference-negative.json)
   · [World dispatcher compilation and stop-callback CTest](../build/test-results/xbox-audio-parity-goal/native-pcm-media-factory/cmake-focused/report.json)
   · [Native PCM decoder creation, format and teardown](../build/test-results/xbox-audio-parity-goal/native-pcm-decoder-lifecycle/original-to-native.json)
   · [PCM decoder sanitizer comparison](../build/test-results/xbox-audio-parity-goal/native-pcm-decoder-lifecycle/sanitizers/original-to-native.json)
   · [Aligned workspace heap negative control](../build/test-results/xbox-audio-parity-goal/native-pcm-decoder-lifecycle/aligned-workspace-negative.json)
   · [PCM decoder regression CTests](../build/test-results/xbox-audio-parity-goal/native-pcm-decoder-lifecycle/cmake-final/report.json)
   · [Original ASF header and PCM cache reads](../build/test-results/xbox-audio-parity-goal/native-pcm-bitstream-header/original-to-native.json)
   · [ASF parser sanitizer comparison](../build/test-results/xbox-audio-parity-goal/native-pcm-bitstream-header/sanitizers/original-to-native.json)
   · [ASF reserved-byte negative control](../build/test-results/xbox-audio-parity-goal/native-pcm-bitstream-header/reserved-byte-negative.json)
   · [ASF parser regression CTests](../build/test-results/xbox-audio-parity-goal/native-pcm-bitstream-header/cmake-final/report.json)
   · [Original ASF stream properties and codec initialization frames](../build/test-results/xbox-audio-parity-goal/native-pcm-asf-stream-properties/original-to-native.json)
   · [ASF stream-properties sanitizer run](../build/test-results/xbox-audio-parity-goal/native-pcm-asf-stream-properties/sanitizers/original-to-native.json)
   · [WMA v2 field-width negative control](../build/test-results/xbox-audio-parity-goal/native-pcm-asf-stream-properties/format-word-negative.json)
   · [ASF stream-properties regression CTests](../build/test-results/xbox-audio-parity-goal/native-pcm-asf-stream-properties/cmake-final/report.json)
   · [Original ASF metadata and decoder teardown comparison](../build/test-results/xbox-audio-parity-goal/native-pcm-asf-metadata/original-to-native.json)
   · [ASF metadata sanitizer comparison](../build/test-results/xbox-audio-parity-goal/native-pcm-asf-metadata/sanitizers/original-to-native.json)
   · [Empty metadata table teardown control](../build/test-results/xbox-audio-parity-goal/native-pcm-asf-metadata/empty-table-negative.json)
   · [Decoder lifecycle regression comparison](../build/test-results/xbox-audio-parity-goal/native-pcm-asf-metadata/decoder-lifecycle-regression/original-to-native.json)
   · [ASF metadata regression CTests](../build/test-results/xbox-audio-parity-goal/native-pcm-asf-metadata/cmake/report.json)
   · [Original WMA initialization and teardown comparison](../build/test-results/xbox-audio-parity-goal/native-pcm-codec-init/original-to-native.json)
   · [WMA initialization sanitizer comparison](../build/test-results/xbox-audio-parity-goal/native-pcm-codec-init/sanitizers/original-to-native.json)
   · [WMA frame-size boundary control](../build/test-results/xbox-audio-parity-goal/native-pcm-codec-init/frame-band-negative.json)
   · [Original synchronous PCM sample reference](../build/test-results/xbox-audio-parity-goal/native-pcm-codec-init/original-samples/original-sample-oracle.json)
   · [Independent sample-reference repeat](../build/test-results/xbox-audio-parity-goal/native-pcm-codec-init/original-samples/repeat.json)
   · [WMA initialization regression CTests](../build/test-results/xbox-audio-parity-goal/native-pcm-codec-init/cmake-final/report.json)
   · [WMA configuration and workspace comparison](../build/test-results/xbox-audio-parity-goal/native-pcm-codec-configuration/original-to-native.json)
   · [WMA configuration sanitizer comparison](../build/test-results/xbox-audio-parity-goal/native-pcm-codec-configuration/sanitizers/original-to-native.json)
   · [Physical x87 configuration and coefficient tables](../build/test-results/xbox-audio-parity-goal/native-pcm-codec-configuration/physical/physical-x87.json)
   · [Inverse fourth-root table control](../build/test-results/xbox-audio-parity-goal/native-pcm-codec-configuration/inverse-root-negative.json)
   · [WMA configuration regression CTests](../build/test-results/xbox-audio-parity-goal/native-pcm-codec-configuration/cmake-final/report.json)
   · [Complete WMA initialization comparison](../build/test-results/xbox-audio-parity-goal/native-pcm-band-quantizer/original-to-native.json)
   · [Complete WMA initialization sanitizer comparison](../build/test-results/xbox-audio-parity-goal/native-pcm-band-quantizer/sanitizers/original-to-native.json)
   · [Physical i386 comparison of the complete initializer](../build/test-results/xbox-audio-parity-goal/native-pcm-band-quantizer/physical/physical-x87.json)
   · [Authored band-edge negative control](../build/test-results/xbox-audio-parity-goal/native-pcm-band-quantizer/band-edge-negative.json)
   · [Native media open and teardown with both map headers](../build/test-results/xbox-audio-parity-goal/native-pcm-band-quantizer/media-open/original-to-native.json)
   · [WMA band and quantizer regression CTests](../build/test-results/xbox-audio-parity-goal/native-pcm-band-quantizer/cmake/report.json)
   · [Native synchronous PCM packet comparison](../build/test-results/xbox-audio-parity-goal/native-pcm-synchronous-process/original-to-native.json)
   · [Synchronous packet sanitizer comparison](../build/test-results/xbox-audio-parity-goal/native-pcm-synchronous-process/sanitizers/original-to-native.json)
   · [Directed decoder and packet controls](../build/test-results/xbox-audio-parity-goal/native-pcm-synchronous-process/controls/original-to-native.json)
   · [Rejected packet status control](../build/test-results/xbox-audio-parity-goal/native-pcm-synchronous-process/rejected-packet-negative.json)
   · [Synchronous packet regression CTests](../build/test-results/xbox-audio-parity-goal/native-pcm-synchronous-process/cmake/report.json)
   · [Native ASF packet and WMA input callback comparison](../build/test-results/xbox-audio-parity-goal/native-pcm-asf-packets/original-to-native.json)
   · [ASF packet and WMA input callback sanitizer run](../build/test-results/xbox-audio-parity-goal/native-pcm-asf-packets/sanitizers/original-to-native.json)
   · [Directed WMA input callback cases](../build/test-results/xbox-audio-parity-goal/native-pcm-asf-packets/directed/refills.json)
   · [Directed ASF packet layout cases](../build/test-results/xbox-audio-parity-goal/native-pcm-asf-packets/layouts/refills.json)
   · [ASF packet regression CTests](../build/test-results/xbox-audio-parity-goal/native-pcm-asf-packets/cmake-final/report.json)
   · [Original WMA bit reader comparison](../build/test-results/xbox-audio-parity-goal/native-wma-bit-reader/refills.json)
   · [WMA bit reader sanitizer run](../build/test-results/xbox-audio-parity-goal/native-wma-bit-reader/sanitizers/refills.json)
   · [Directed WMA bit reader cases](../build/test-results/xbox-audio-parity-goal/native-wma-bit-reader/directed/refills.json)
   · [WMA sequence-wrap negative control](../build/test-results/xbox-audio-parity-goal/native-wma-bit-reader/sequence-wrap-negative.json)
   · [Native WMA packet preparation and playback replay](../build/test-results/xbox-audio-parity-goal/native-wma-bit-reader/composed/original-to-native.json)
   · [WMA packet preparation sanitizer run](../build/test-results/xbox-audio-parity-goal/native-wma-bit-reader/composed-sanitizers/original-to-native.json)
   · [Native sound regression CTests](../build/test-results/xbox-audio-parity-goal/native-wma-bit-reader/cmake/report.json)
   · [Native WMA frame decode and output replay](../build/test-results/xbox-audio-parity-goal/native-wma-frame-decode/original-to-native.json)
   · [WMA frame decode and output sanitizer run](../build/test-results/xbox-audio-parity-goal/native-wma-frame-decode/sanitizers/original-to-native.json)
   · [Directed WMA frame phase cases](../build/test-results/xbox-audio-parity-goal/native-wma-frame-decode/directed/refills.json)
   · [Physical i386 WMA overlap comparison](../build/test-results/xbox-audio-parity-goal/native-wma-frame-decode/physical/physical-x87.json)
   · [WMA overlap subtraction negative control](../build/test-results/xbox-audio-parity-goal/native-wma-frame-decode/overlap-subtraction-negative.json)
   · [WMA frame decode regression CTests](../build/test-results/xbox-audio-parity-goal/native-wma-frame-decode/cmake/report.json)
   · [Native WMA channel-history replay](../build/test-results/xbox-audio-parity-goal/native-wma-channel-history/original-to-native.json)
   · [WMA channel-history sanitizer run](../build/test-results/xbox-audio-parity-goal/native-wma-channel-history/sanitizers/original-to-native.json)
   · [Original WMA history window selection](../build/test-results/xbox-audio-parity-goal/native-wma-channel-history/original-window-selection.json)
   · [Physical i386 channel-history comparison](../build/test-results/xbox-audio-parity-goal/native-wma-channel-history/physical/physical-x87.json)
   · [WMA intermediate rounding control](../build/test-results/xbox-audio-parity-goal/native-wma-channel-history/history-rounding-negative.json)
   · [Backward history extent controls](../build/test-results/xbox-audio-parity-goal/native-wma-channel-history/backward-extent-guard.json)
   · [WMA channel-history regression CTests](../build/test-results/xbox-audio-parity-goal/native-wma-channel-history/cmake-focused/report.json)
   · [Native WMA coefficient dispatch replay](../build/test-results/xbox-audio-parity-goal/native-wma-coefficients/original-to-native.json)
   · [WMA coefficient dispatch sanitizer run](../build/test-results/xbox-audio-parity-goal/native-wma-coefficients/sanitizers/original-to-native.json)
   · [Physical i386 WMA gain comparison](../build/test-results/xbox-audio-parity-goal/native-wma-coefficients/gain-physical/physical-x87.json)
   · [Physical i386 WMA coefficient stages](../build/test-results/xbox-audio-parity-goal/native-wma-coefficients/stages-physical/physical-x87.json)
   · [Stereo subtraction negative control](../build/test-results/xbox-audio-parity-goal/native-wma-coefficients/stereo-difference-negative.json)
   · [Original WMA coefficient call edges](../build/test-results/xbox-audio-parity-goal/native-wma-coefficients/original-coefficient-edges.json)
   · [WMA coefficient regression CTests](../build/test-results/xbox-audio-parity-goal/native-wma-coefficients/cmake/report.json)
   · [Native WMA subframe replay](../build/test-results/xbox-audio-parity-goal/native-wma-subframe/original-to-native.json)
   · [WMA subframe sanitizer run](../build/test-results/xbox-audio-parity-goal/native-wma-subframe/sanitizers/original-to-native.json)
   · [Physical i386 WMA window geometry](../build/test-results/xbox-audio-parity-goal/native-wma-subframe/geometry-physical/physical-x87.json)
   · [WMA band conversion stack control](../build/test-results/xbox-audio-parity-goal/native-wma-subframe/band-stack-negative.json)
   · [Original noise-band VLC tree comparison](../build/test-results/xbox-audio-parity-goal/native-wma-subframe/vlc/vlc-comparison.json)
   · [WMA subframe regression CTests](../build/test-results/xbox-audio-parity-goal/native-wma-subframe/cmake/report.json)
   · [Native WMA channel unpack replay](../build/test-results/xbox-audio-parity-goal/native-wma-channel-unpack/original-to-native.json)
   · [WMA channel unpack sanitizer run](../build/test-results/xbox-audio-parity-goal/native-wma-channel-unpack/sanitizers/original-to-native.json)
   · [WMA entropy run comparison](../build/test-results/xbox-audio-parity-goal/native-wma-channel-unpack/runs/channel-run-comparison.json)
   · [WMA bin geometry comparison](../build/test-results/xbox-audio-parity-goal/native-wma-channel-unpack/geometry/unpack-geometry-comparison.json)
   · [Physical i386 WMA band gain](../build/test-results/xbox-audio-parity-goal/native-wma-channel-unpack/band-gain/physical-x87.json)
   · [WMA channel unpack regression CTests](../build/test-results/xbox-audio-parity-goal/native-wma-channel-unpack/cmake/report.json)
   · [Original WMA transform call trace](../build/test-results/xbox-audio-parity-goal/native-wma-channel-unpack/next-transform/next-transform-edges.json)
   · [Native WMA transform replay](../build/test-results/xbox-audio-parity-goal/native-wma-transform/original-to-native.json)
   · [WMA transform sanitizer replay](../build/test-results/xbox-audio-parity-goal/native-wma-transform/sanitizers/original-to-native.json)
   · [Physical i386 aligned FFT comparison](../build/test-results/xbox-audio-parity-goal/native-wma-transform/aligned-fft/fft-physical.json)
   · [Physical i386 sample transform comparison](../build/test-results/xbox-audio-parity-goal/native-wma-transform/physical/transform-physical.json)
   · [Misaligned FFT scalar callback comparison](../build/test-results/xbox-audio-parity-goal/native-wma-transform/scalar-handoff/scalar-handoff.json)
   · [WMA transform regression CTests](../build/test-results/xbox-audio-parity-goal/native-wma-transform/cmake/report.json)
   · [Original WMA sample renderer trace](../build/test-results/xbox-audio-parity-goal/native-wma-transform/next-renderer/next-renderer-edges.json)
   · [Native stereo WMA decode replay](../build/test-results/xbox-audio-parity-goal/native-wma-stereo-renderer/original-to-native.json)
   · [Native stereo WMA sanitizer replay](../build/test-results/xbox-audio-parity-goal/native-wma-stereo-renderer/sanitizers/original-to-native.json)
   · [Physical i386 stereo renderer comparison](../build/test-results/xbox-audio-parity-goal/native-wma-stereo-renderer/physical/renderer-physical.json)
   · [Stereo renderer regression CTests](../build/test-results/xbox-audio-parity-goal/native-wma-stereo-renderer/cmake/report.json)
   · [Original scalar renderer handoff comparison](../build/test-results/xbox-audio-parity-goal/native-wma-stereo-renderer/scalar-reference/original-scalar-handoff.json)
   · [Physical i386 scalar renderer comparison](../build/test-results/xbox-audio-parity-goal/native-wma-scalar-renderer/physical-extended/scalar-physical.json)
   · [Paired media replay with scalar rendering selected, under sanitizers](../build/test-results/xbox-audio-parity-goal/native-wma-scalar-renderer/sanitizers/original-to-native.json)
   · [Installed Xbox ASF stream inventory](../build/test-results/xbox-audio-parity-goal/native-wma-scalar-renderer/authored-asf-inventory.json)
   · [Paired media vtable Process replay](../build/test-results/xbox-audio-parity-goal/native-wma-scalar-renderer/media-vtable/original-to-native.json)
   · [Directed media Process comparison](../build/test-results/xbox-audio-parity-goal/native-wma-scalar-renderer/media-directed/process-directed.json)
   · [Directed media Process sanitizer run](../build/test-results/xbox-audio-parity-goal/native-wma-scalar-renderer/media-directed-sanitizers/process-directed.json)
   · [Scalar renderer and media regression CTests](../build/test-results/xbox-audio-parity-goal/native-wma-scalar-renderer/cmake/report.json)
   · [Original PCM producer and codec table comparison](../build/test-results/xbox-audio-parity-goal/native-wma-pcm-producer/directed/producer-directed.json)
   · [PCM producer directed sanitizer run](../build/test-results/xbox-audio-parity-goal/native-wma-pcm-producer/directed-sanitizers/producer-directed.json)
   · [Stock pump and PCM producer replay](../build/test-results/xbox-audio-parity-goal/native-wma-pcm-producer/pump/original-to-native.json)
   · [Stock pump and PCM producer sanitizer replay](../build/test-results/xbox-audio-parity-goal/native-wma-pcm-producer/sanitizers/original-to-native.json)
   · [PCM producer regression CTests](../build/test-results/xbox-audio-parity-goal/native-wma-pcm-producer/cmake/report.json)
   The host uses its admitted playback receipt to run the attached loop
   phases. The World keeps its `223CD0` effect-only route and `224342`
   loop request observer. The Xbox device flags remain owned by the Xbox
   runtime. Delta Approach's
   authored `x05_0060_mir` script supplies a centered `radio_default_in`
   parent through the campaign script admission path. Natural mission startup
   submits Miranda at tick 554 and retires the voice after 77,760 frames.
   [Delta Approach parent trace](../build/test-results/xbox-audio-parity-goal/delta-radio-parent-natural-baseline.log)
   The private rendered follow-up verified phases 0, 1 and 2 on the RTX 5080,
   and the World-backed Lockout control verified one authored exit before
   parent retirement. The two SDL dummy runs exposed a 1,024-frame delay
   between Miranda and her companions. The PipeWire run began all three
   clips at the same frame. The staged start now makes the three voices
   visible inside one mixer lock. The Delta regression passed while forcing
   a render between submissions. A separate SDL callback probe held the
   staged parent for two callbacks and played all three voices at frame 2,048.
   The sealed RTX 5080 follow-up passed all three rendered cases. Miranda and
   both clips began at the same device and presentation frame in each case.
   The natural and forced SDL dummy runs began at frames 1,294,336 and
   979,968. The forced SDL PipeWire run began at frame 808,960.
   [World-backed stop](../build/test-results/xbox-audio-parity-goal/delta-radio-candidate-final/qualification.json)
   · [Rendered callback timing](../build/test-results/xbox-audio-parity-goal/delta-radio-atomic-final/miranda-callback-cue-association.json)
   · [Staged-start tests](../build/test-results/xbox-audio-parity-goal/radio-atomic-start/report.json)
   With the authenticated Xbox bank admitted, both natural Delta replays
   reached tick 1,100 on the RTX 5080. Miranda started at tick 554 with
   71,168 samples stored at 44.1 kHz. The parent and both opening companion
   voices shared callback frame 943,104 with SDL dummy and frame 903,168
   with SDL PipeWire. Both completed phases 0, 1 and 2, ending the parent
   with reason 2 after it consumed the entire original packet.
   [Rendered original ADPCM callback timing](../build/test-results/xbox-audio-parity-goal/delta-original-adpcm-rendered-natural-ticks/qualification.json)
   The prepared MCC maps omit the original instances for `radio_default`,
   `radio_covy`, and `radio_covy_3d`. Two of those rows still receive 52
   authored campaign calls. MCC also adds 12 dB to the `radio_3d` companion.
   The native path restores all twelve stock profiles and checks their
   resident companion identities. Cairo and Gas Giant component tests drive
   the recovered static profiles through scheduled playback and the spatial
   profiles through a raw impulse and a moving emitter. At admission, the
   attached campaign effect request now resolves the marker-local transform,
   node direction, emitter velocity and structure location from the World.
   Two controlled native requests matched all 68 bytes sent by TU1.5 for Old
   Mombasa's `c03_1080_mrs`, covering root-location reuse and a fresh query at
   the marker. A stale object generation rejected the request. Two private
   RTX 5080 replays both admitted the actual cue at tick 1,071 with 166,912
   source frames at 44.1 kHz and identical 68-byte requests from the live
   World. The parent and its two opening clips began at the same device and
   presentation frame in each run. That frame was 1,745,920 for SDL dummy
   and 1,734,656 for PipeWire. Both reached phases 0 and 1. The missing
   behavior 92 callback at `1B0128 -> 1C4E80` stopped both replays before the
   parent completed or reached phase 2. The native owner for that callback
   matched 17 original executable controls, with 953 instructions, 109
   ordered writes and 19 child boundaries. The follow-up private Release
   build compiled the new owner and was interrupted before linking the
   runtime. A fresh private Release build linked without source overrides
   and passed the prior behavior 92 boundary in both rendered replays.
   Both admitted the cue at tick 1,071 and observed callback playback at
   tick 1,072. The parent and both companions shared an onset, and the
   parent consumed all 166,912 source frames. Its inclusive device span
   was 1,662,528–1,844,210 with SDL dummy and 1,745,920–1,927,602 with
   PipeWire. Both replays exited on missing World dispatch
   `1B0195 -> 1C5000` in root `1D0670`. Natural phase-2 dispatch in a
   continuous rendered run remains open. Original per-voice updates
   through `12AAD0` use the stock
   `224400` descriptor and keep the attached parent's current location.
   The separate controller phase-1 pass calls the saved object descriptor
   through `223FB0` before the companion request. If that descriptor fails,
   the original controller sets flag `0x8` and skips the descriptor on its
   next pass. An already assigned source suppresses the current phase-1
   dispatch on that failure. The native campaign retains the ordinary
   attached sound's node-local marker and refreshes its position, packed
   direction, velocity and structure location before the companion's phase
   request. A controlled movement matched all 68 bytes at the original
   `224040` phase-1 handoff. A rejected refresh retains the last admitted
   location and disables further descriptor calls. In the native Lockout
   playback control, the companion follows the parent out of range and
   back, then the natural phase-2 exit uses the last accepted position and
   the parent completes exactly once. The World sound manager implements
   source-channel and sound-class eligibility, the signed per-voice
   deadline, the phase-1 failure latch and the installed controller's
   location callback. It resolves the saved attached-speech descriptor
   through the existing World attachment owner. The SDL-only campaign lane
   covers first-failure suppression when the authored class requires it.
   A first rejection in other classes still needs authoritative source-channel
   state. Continuous rendered natural retirement and paired mix parity remain
   open for this cue.
   [Effect corpus](../build/test-results/xbox-audio-parity-goal/companion-corpus-tu15.json)
   · [Original spatial request](../build/test-results/xbox-audio-parity-goal/old-mombasa-spatial-radio-request-tu15.json)
   · [Original and prepared scene-two script linkage](../build/test-results/xbox-audio-parity-goal/old-mombasa-intro-radio-script.json)
   · [Native attached request and radio tests](../build/test-results/xbox-audio-parity-goal/attached-script-location/report.json)
   · [Rendered Old Mombasa onset and AI interruption](../build/test-results/xbox-audio-parity-goal/old-mombasa-attached-radio-rendered-retry/onset-and-blocker.json)
   · [Original and native behavior 92 comparison](../build/test-results/xbox-audio-parity-goal/native-behavior-92-differential.json)
   · [Interrupted behavior 92 Release build](../build/test-results/xbox-audio-parity-goal/old-mombasa-native-behavior-92/qualification.json)
   · [Interrupted private Old Mombasa build](../build/test-results/xbox-audio-parity-goal/old-mombasa-radio-retirement/qualification.json)
   · [Rendered onset, complete sample consumption and new World blocker](../build/test-results/xbox-audio-parity-goal/old-mombasa-radio-service-replay/onset-consumption-and-world-blocker.json)
   · [Original owner and child call sites for the new blocker](../build/test-results/xbox-audio-parity-goal/old-mombasa-radio-service-replay/original-next-world-owner-tu15.json)
   · [Original playback descriptor updates](../build/test-results/xbox-audio-parity-goal/radio-playback-descriptor-update-tu15.json)
   · [Original descriptor deadline controls](../build/test-results/xbox-audio-parity-goal/radio-descriptor-deadline-tu15.json)
   · [Original phase-1 descriptor and failure controls](../build/test-results/xbox-audio-parity-goal/radio-controller-phase-1-descriptor-tu15.json)
   · [Original phase-1 spatial bytes after descriptor refresh](../build/test-results/xbox-audio-parity-goal/attached-radio-frame/original-phase-1-spatial-refresh.json)
   · [Campaign World adapter and caller syntax checks](../build/test-results/xbox-audio-parity-goal/attached-radio-frame/campaign-attachment-syntax.json)
   · [Native attached phase-1 and natural phase-2 qualification](../build/test-results/xbox-audio-parity-goal/attached-radio-frame-final/report.json)
   · [Native World eligibility and controller location comparison](../build/test-results/xbox-audio-parity-goal/native-world-source-eligibility/original-to-native.json)
   · [Focused World sound manager tests](../build/test-results/xbox-audio-parity-goal/native-world-source-eligibility/cmake-final/report.json)
   · [Campaign playback tests](../build/test-results/xbox-audio-parity-goal/classic-radio-host/report.json)
   The original radio playback filter uses SDK mode 3 and two coefficient
   pairs. Twelve original executions pin its selection, coefficient words,
   and device writes. The native SDL mixer reproduced 96 words from the
   retail Xbox impulse measurements for parametric EQ and the mono
   DLS2/parametric EQ cascade. The retail curve code supplies nine reference
   gains for the spatial mono-distortion profile. A cold DSP graph runs its
   silent startup block before voice publication, so initialization cannot
   overwrite the first authored gain. The same wet output is verified for a
   gain installed at creation and an update made before first playback,
   including a staged parent.
   [Radio filter receipt](../build/test-results/xbox-audio-parity-goal/radio-playback-filter-tu15.json)
   · [Native mixer comparison](../build/test-results/xbox-audio-parity-goal/platform-authored-radio-filter/report.json)
   · [Retail curve words](../build/test-results/xbox-audio-parity-goal/radio-curve-retail-tu15.json)
   · [DSP startup and gain update](../build/test-results/xbox-audio-parity-goal/radio-dsp-bus-startup/report.json)
2. **Native-rate ADPCM.** Both the Xbox Coagulation cache and the prepared
   MCC catalog now exercise the native packet and mix path. Expand the
   original catalog by map, language and sound family, and qualify native
   storage where an authored voice switches sounds. Retain the device's
   48 kHz presentation clock and compare PCM, cursor and ordered completions
   at different callback sizes. Track missing mappings as coverage gaps.
   In four campaign maps, all 76 named companion variants retain the exact
   retail ADPCM payload and decoded frame extent. MCC collapsed the original
   chunk boundaries in 32 variants. A private prepared catalog imported 24
   companion banks and verified all 32 original multi-chunk variants for
   queue backpressure, bit-identical PCM, checkpoint restore and one flush.
   The native phase controller retains
   44.1 kHz storage across compatible authored phases. The Banshee control
   switches sounds on the same stream and restores the consumed PCM suffix
   bit for bit. Cairo and Gas Giant submit both opening radio clips at
   44.1 kHz. Five inspected dialogue cues use 48 kHz Opus in MCC and 44.1 kHz
   ADPCM in the Xbox caches. Each of the five has a separate original
   `ugh!` extra-info resource with mouth and lip-sync data. A private
   prepared catalog admitted all five dialogue banks alongside the 24
   companions. All five dialogue permutations played through the native
   PCM path, with bit-identical checkpoint suffixes and exactly-once
   flushes. The same replay verified 34 multi-chunk permutations
   across the four maps. The native geometry publisher produced the
   original mouth and lip-sync curve bytes for every dialogue cue. An
   independent scalar IMA decoder matched all 497,344 native PCM samples
   and each original chunk boundary for the five dialogue cues. The
   original tag rows also match the independent stored-duration and
   selected-permutation references for all five cues. Miranda's two
   authored durations are 1,613 ms and 1,692 ms. Rendered speech and
   lip-sync still require comparison with the original run.
   In 29 original Xbox map caches, all 3,043 authored loop tracks use a consistent
   sample rate across their resident phases. A paired metadata scan of Cairo,
   Coagulation and Lockout resolved 547 original phase references and 215
   prepared Classic phase references. Each scanned track used a single rate
   across its resolved references. Among 208 matching phase paths, Cairo's
   `harp_hit1` and `swell_trill4` declare 44.1 kHz stereo ADPCM on Xbox
   and 48 kHz in MCC. The scan covers loop definitions resident in the level
   files and excludes 121 prepared phase references marked Remastered-only.
   The native decoder matches 1,406,080 signed samples from the two original
   stingers against a separate scalar IMA decode. The comparison preserves all
   23 original chunk boundaries and both channels. It passes with
   AddressSanitizer and UndefinedBehaviorSanitizer and rejects a split codec
   block in each case. The native catalog producer converted the prepared
   Cairo cache and bound both original banks to its exact runtime cache hash.
   [Phase rate inventory](../build/test-results/xbox-audio-parity-goal/native-rate-phase-inventory/report.json)
   · [Original Cairo stereo PCM comparison](../build/test-results/xbox-audio-parity-goal/native-rate-phase-inventory/cairo-stinger-native-pcm.json)
   · [Native Cairo stinger catalog admission](../build/test-results/xbox-audio-parity-goal/native-rate-phase-inventory/cairo-stinger-original-catalog.json)

   The Xbox and prepared Cairo script banks place `01b_04` under
   `bay2_athens` and `01b_07` under `elv_mission`. Each calls
   `sound_looping_start` with object `none` and scale `1.0`. The
   Classic tracks preserve the original one-shot and music-stop bits, body
   paths, and track gains of −3 dB and −6 dB. With declared centered music
   rows, the original TU1.5 scheduler calls `18D7FA → 220C60` with the
   start and maintain phases, flag `0x10`, and an unowned location. It sets
   the first 12 location bytes and preserves the incoming high nibble of
   byte 3. These controls establish the request boundary before voice
   creation and mission timing.
   [Authored Cairo script starts](../build/test-results/xbox-audio-parity-goal/cairo-stinger-world-playback/authored-script-reference.json)
   · [Original centered score requests](../build/test-results/xbox-audio-parity-goal/cairo-stinger-world-playback/original-center-loop-request.json)

   The native World ran both authored invocations through its loop pool and
   played their admitted banks through `MultiplayerAudio`. Eighty recorded
   start and maintain requests match the original TU1.5 controls after
   applying the map handles, allocated pool identities, and authored
   location fields that the original scheduler writes. Both voices selected
   the original variation at 44.1 kHz.
   The callbacks consumed the full 476,416 and 226,624 source frames without
   an internal gap. Each loop released its World pool row once after playback.
   Manual runs at 200 and 1,600 frames per render produced identical digital
   output for each cue.

   The native loop consumers now read velocity only for located voices using
   Doppler. A non-finite value placed in each of the three untouched
   velocity words reproduced the earlier native rejection. The checked change
   played both stingers with those same inputs and produced identical manual
   output to the clean controls. Both cues also completed on the corrected
   build through real SDL PipeWire. Progression to `bay2_athens` and
   `elv_mission` in a rendered run and comparison with the original Xbox
   digital mix remain open.
   [World music requests, voice delivery and retirement](../build/test-results/xbox-audio-parity-goal/cairo-stinger-world-playback/qualification.json)
   · [Unwritten velocity control](../build/test-results/xbox-audio-parity-goal/cairo-stinger-world-playback/velocity-control.json)
   · [Corrected PipeWire delivery](../build/test-results/xbox-audio-parity-goal/cairo-stinger-world-playback/velocity-pipewire.json)

   The original 32 kHz Old Mombasa
   combat dialogue and 22.05 kHz `highplains2` crane controls match 367,872
   independently decoded mono samples in total. The native mixer preserves
   their complete sample extents and emits identical PCM across different
   packet and render boundaries. The 32 kHz dialogue has four authored
   facial-curve records selected by permutation. The original `18F810`
   selected all four encoded spans. The prepared bank parser now checks
   the full table and its signed selectors. Across those 29 maps, 30,355
   resident speech roots meet the parser's resource, table and selector
   conditions. Of those, 27,706 select from tables with multiple rows. The
   sanitizer-enabled loader accepts the original one- and four-curve banks
   and rejects seven malformed descriptor, span and selector controls.
   A private prepared Old Mombasa map admitted both banks and published
   the original curve and payload bytes through the native resource fixup.
   All five permutations played at their authored rates with bit-identical
   checkpoint suffixes and exactly-once flushes. Both multi-chunk variants
   exercised the native queue's backpressure.
   [Dialogue format census](../build/test-results/xbox-audio-parity-goal/radio-sample-formats-tu15.json)
   · [Paired companion payloads](../build/test-results/xbox-audio-parity-goal/radio-companion-payloads-tu15.json)
   · [Prepared companion catalog](../build/test-results/xbox-audio-parity-goal/campaign-original-radio-companion-banks/qualification.json)
   · [Prepared dialogue playback and geometry](../build/test-results/xbox-audio-parity-goal/campaign-original-radio-banks-pcm-and-geometry-final/qualification.json)
   · [Dialogue PCM sample comparison](../build/test-results/xbox-audio-parity-goal/campaign-original-dialogue-scalar-pcm.json)
   · [Dialogue timing operands](../build/test-results/xbox-audio-parity-goal/campaign-original-dialogue-timing-operands.json)
   · [Native phase tests](../build/test-results/xbox-audio-parity-goal/classic-radio-native-phases/report.json)
   · [Current mixer, metadata and phase regression](../build/test-results/xbox-audio-parity-goal/native-radio-components-final/report.json)
   · [Original speech resources](../build/test-results/xbox-audio-parity-goal/campaign-original-speech-extra-info.json)
   · [Retail geometry sector hashes](../build/test-results/xbox-audio-parity-goal/campaign-original-speech-geometry-sectors.json)
   · [Native speech envelope and geometry publisher tests](../build/test-results/xbox-audio-parity-goal/native-speech-resource-contracts/report.json)
   · [Original disc loop sample-rate census](../build/test-results/xbox-audio-parity-goal/retail-loop-sample-rate-census.json)
   · [Original 32 kHz and 22.05 kHz native playback](../build/test-results/xbox-audio-parity-goal/retail-native-32000-22050-adpcm-pcm.json)
   · [Original four-curve selection](../build/test-results/xbox-audio-parity-goal/multipermutation-original-speech/original-curve-selection-tu15.json)
   · [Original speech geometry census](../build/test-results/xbox-audio-parity-goal/multipermutation-original-speech/retail-curve-shape-census.json)
   · [Native speech parser controls](../build/test-results/xbox-audio-parity-goal/multipermutation-original-speech/guard-controls.json)
   · [Prepared Old Mombasa speech playback and geometry](../build/test-results/xbox-audio-parity-goal/multipermutation-original-speech/qualification.json)
3. **Paired output and live coverage.** Capture original and native
   request, voice and mix evidence with the same scripted inputs and
   speaker configuration. The mixer now records inclusive first and last
   consumed samples on both the device and presentation clocks. Native
   tests cover render block sizes, SDL callback delivery, global pause,
   cancellation, packet underrun and historical sample positions after
   checkpoint restore.
   [Sample endpoint tests](../build/test-results/xbox-audio-parity-goal/last-consumed-sample/report.json)
   · [Packet underrun test](../build/test-results/xbox-audio-parity-goal/sample-endpoints-with-underrun/report.json)
   · [Opening dialogue deadline tests](../build/test-results/xbox-audio-parity-goal/original-opening-sample-endpoints/report.json)

   The launcher-selected executable ran neutral and SMG-fire controls on
   prepared Coagulation with one and four local players. All four cases
   rendered tick 185, registered a process-specific PipeWire output stream,
   and retired native voices after callback consumption. The one-player
   fire case retained eight successful receipts for the authored SMG fire
   tag. This executable reports the first sample position and total frames.
   [Launcher-selected local audio replay](../build/test-results/xbox-audio-parity-goal/selected-local-audio/qualification.json)

   The four original Coagulation SMG fire permutations resolve to four
   single-chunk stereo Xbox ADPCM resources in the authenticated shared map.
   The native decoder matches all 340,224 signed 44.1 kHz samples against a
   scalar implementation of the FFmpeg Xbox IMA rules. The four authored
   source extents are 42,112, 42,368, 42,752 and 42,880 stereo frames.
   [SMG signed PCM comparison](../build/test-results/xbox-audio-parity-goal/selected-local-audio/original-smg-pcm.json)

   A frozen native build repeated the rendered local Coagulation controls
   through tick 185. The one-player fire case has eight successful,
   contiguous SMG receipts. The four-player case has 32 across four weapon
   owners. Both neutral cases have zero SMG receipts. The private cache with
   the authenticated original SMG bank rendered the same one-player input
   and retired eight full 44.1 kHz packets spanning all four original
   variants. The verifier converts packet lengths into the 48 kHz units
   used by the presentation cursor and checks both callback endpoints.
   On one-player LAN, the authority published 12 SMG cues and the client
   submitted and retired all 12 with contiguous PipeWire output.
   [Frozen local and LAN receipts](../build/test-results/xbox-audio-parity-goal/selected-local-audio/current/qualification-checked.json)
   · [Exact build and source identities](../build/test-results/xbox-audio-parity-goal/selected-local-audio/current/provenance.json)

   Four-player LAN reached all four client bindings before the client
   reported `LAN host disconnected`. The slow-client case exceeded the
   original 160-second replay deadline. Both cases remain open. The LAN
   fixture now joins the authority worker and reports its error when the
   client throws, so the next frozen replay can distinguish an authority
   exception from a client timeout. The replay uses a private save directory
   per LAN case and the standard 300-second test deadline.
   [LAN failure receipts](../build/test-results/xbox-audio-parity-goal/selected-local-audio/current/qualification.json)

   The longer frozen replay reproduced the four-player disconnect before
   any SMG cue. The first client import took 9.29 seconds and issued a local
   acknowledgment. The authority recorded zero acknowledgments and abandoned
   three cuts. The slow-client baseline ran to tick 903 and matched all 18
   authority SMG cues with client submissions. Seventeen callback records
   include contiguous playback endpoints. The remaining line contains the
   full consumed frame count but omits three endpoint fields. The retirement
   diagnostic now writes the complete record in one call, and the LAN
   fixture records the authority's peer-removal reason and idle age.

   A private variant called the ordinary neutral loading pump at all eight
   available preparation boundaries. Four-player LAN obtained a presentation
   from tick 273 while its ordinary source state had reached tick 626. The
   first rendered frame stopped at the fade history guard after the host's
   512-tick journal wrapped. The slow-client variant disconnected. The
   raw-LAN loading loop now consumes accepted source fade observations as
   they arrive. The actual draw owns the viewport render counters.
   The additional preparation callbacks remain a private experiment.
   [Source fade history regression](../build/test-results/xbox-audio-parity-goal/lan-audio-requalification/fade-journal/report.json)

   The frozen build with the fade change and removal trace recorded an idle
   timeout in both interactive LAN cases. Four-player LAN bound all four
   views and the authority removed the peer at source tick 466 after
   5.05 seconds without an accepted input. In the slow-client case the
   authority removed the peer during first presentation preparation. The
   largest preparation phase took 9.22 seconds. Both runs exited before
   firing. A focused foreground timing replay exhausted its 300-second
   allowance while awaiting a native cut. [Fresh LAN candidate](../build/test-results/xbox-audio-parity-goal/lan-audio-requalification/loading-fade-candidate/qualification.json)
   · [Foreground timing replay](../build/test-results/xbox-audio-parity-goal/lan-audio-requalification/loading-fade-candidate/foreground-schedule.json)

   A separate replay of the launcher-selected executable ran 300 frames on
   Coagulation with all four LAN views bound. The live SDL PipeWire stream
   reported 180 natural SMG retirements, 45 for each weapon owner. All 180
   records include first device and presentation positions and a full
   consumed frame count. This executable omits the last sample positions
   required by the contiguous playback gate. It used the built-in replay
   input. The interactive LAN fixture exercises native presentation startup.
   [Frozen LAN comparison and selected runtime receipts](../build/test-results/xbox-audio-parity-goal/lan-audio-requalification/comparison.json)

   The campaign receipt checker uses each packet's authored sample rate
   when comparing total consumption and PCM duration. It checks the
   reported endpoints and accepts split packets after their full source
   extent is consumed. The earlier five rendered Cairo cues still pass
   the checker. [Campaign receipt validation](../build/test-results/xbox-audio-parity-goal/armory-audio-endpoint-report.json)

   A fresh private application build on the RTX 5080 completed 6,500
   rendered-replay input steps with Path Tracing and SDL PipeWire. It passed
   the earlier `D6FF4 → C5CF0` liquid-widget retirement failure, ran the
   cinematic BSP transitions, released the player at source tick 6,415,
   and restored the checkpoint clock before `mission_start` at tick 3.
   It stopped at playable mission tick 85 with eight actors and no script
   faults. The recorded movement window fell under the cinematic, so the
   first hallway and the later `bay2_athens` and `elv_mission` gates
   still require a route. The private `-O0` build submitted 46 completed
   GPU frames across the run and supplies sampled rendering evidence.
   [Cinematic-to-mission handoff](../build/test-results/xbox-audio-parity-goal/cairo-stingers-rendered/cinematic-mission-handoff.json)
   · [Authored Cairo trigger paths](../build/test-results/xbox-audio-parity-goal/cairo-stingers-rendered/authored-trigger-paths.json)
   · [Render cadence observations](../build/test-results/xbox-audio-parity-goal/cairo-stingers-rendered/render-cadence-observation.json)

   The launcher-selected Path Tracing run applied the first-hall controls
   at playable ticks 36 and 176, after the cinematic handoff and checkpoint
   restore. The player reached the first hall and `1st_mission` stopped
   when it called the unsupported `ai_set_orders` builtin. The run completed
   its 6,750 input steps at playable tick 335 and returned the script fault.
   The original TU1.5 evaluator at `2AF970` calls `27F9C0`, which reaches the
   actor reset at `20B150 → 1EC820`. Its unit-action and order-script owner
   chain is still incomplete. The later `bay2_athens` and `elv_mission`
   score triggers remain unqualified in a rendered route.
   [Rendered first-hall input and fault](../build/test-results/xbox-audio-parity-goal/cairo-stingers-rendered/selected-playable-fault.json)
   · [Original AI orders call graph](../build/test-results/xbox-audio-parity-goal/cairo-stingers-rendered/selected-route-ai-orders-frontier.json)
   · [Original unit-action dependencies](../build/test-results/xbox-audio-parity-goal/cairo-stingers-rendered/selected-route-unit-action-frontier.json)
   · [Native AI component tests](../build/test-results/xbox-audio-parity-goal/cairo-stingers-rendered/selected-route-native-ai-components/report.json)

   The native World now binds the actor reset's `1EC855 → 26C600`
   order-script association and `1EC8AC → 1EB590` camouflage calls to the
   existing native implementations. The adapters check the real return
   addresses, retire the original stack arguments, and carry camouflage
   SSE status across the call. Component tests replay the original memory
   and fault-prefix cases through these calling frames.

   Both Cairo caches encode the first-hall call with AI group datum
   `0x40000000` for `1st_hum` and order ordinal `0` for `1st_hum_halla`.
   Order 0 has no order-script ordinal. Offline execution of the original
   group path wrote five fields each for group 0, `1st_hum_floor`, and
   `1st_hum_balcony`. The active-squad control reached the original
   `20B150` entry with `1st_hum_johnson` and order 0. The group and squad
   paths and the remaining actor-reset children still gate the rendered
   mission route.
   [Original call sites and Cairo operands](../build/test-results/xbox-audio-parity-goal/cairo-native-order-reset/original-call-sites.json)
   · [Original group-order controls](../build/test-results/xbox-audio-parity-goal/cairo-native-order-reset/original-first-hall-group-reset.json)
   · [Native child comparisons](../build/test-results/xbox-audio-parity-goal/cairo-native-order-reset/children/report.json)
   · [ASan and UBSan comparisons](../build/test-results/xbox-audio-parity-goal/cairo-native-order-reset/children-instrumented/report.json)
   · [Production caller object build](../build/test-results/xbox-audio-parity-goal/cairo-native-order-reset/caller-production/report.json)

   In a separate 3,000-step run of that executable, an admitted original
   catalog supplied `x02_0020_jon`, `x02_0030_jon`, `x02_0040_jon`,
   `x02_0050_jon` and `x02_0200_jon`. Each callback began one simulation
   tick after submission, consumed the full original 44.1 kHz packet
   without a gap in its device frame span, and retired once. The first four
   requests retain the original relative delays of 101, 89 and 63 ticks
   between successive requests. The native decoder matched 825,856 signed
   output samples against a scalar decode with AddressSanitizer and
   UndefinedBehaviorSanitizer. The same five original stored-duration and
   permutation rows match their pinned profiles. Original whole-mix,
   launcher and full mission qualification remain open.
   [Johnson callback endpoints](../build/test-results/xbox-audio-parity-goal/cairo-stingers-rendered/johnson-retirement.json)
   · [Johnson decoded samples](../build/test-results/xbox-audio-parity-goal/cairo-stingers-rendered/johnson-native-pcm.json)
   · [Original opening script order](../build/test-results/xbox-audio-parity-goal/cairo-stingers-rendered/johnson-original-script-order.json)
   · [Original timing operands](../build/test-results/xbox-audio-parity-goal/cairo-stingers-rendered/johnson-original-timing.json)

   Start with
   [Armory to Cairo](../tools/test_campaign_armory_audio.py),
   [all campaign starts](../tools/test_campaign_loop_audio_levels.py)
   and the [multiplayer delivery matrix](../tools/verify_audio_playback_baseline.py).
   Add longer mission and multiplayer routes for uncovered owners. Use
   the measured digital output and a live production startup to qualify
   the launcher candidate.
   The Delta candidate also passed Coagulation one-view and four-view
   local shot, reload and BSP ambience submission. The LAN cases stopped
   before the client acquired an authoritative roster, so they supplied no
   audio delivery result. A prepared-MCC rerun passed both local controls
   with 24 matching SMG shots and submissions in each case. The joining TU1.5
   client requires native snapshot publication. The audio test host now
   enables that existing lane and starts input timing after roster admission.
   The first native snapshots exposed a fixture-only weapon-effect callback
   and an incomplete first-person definition bank on the host. The fixture
   uses the native effect journal and the production host constructor for
   the complete authored bindings, including the dedicated host's zero
   local views. The private replay delivered 83 of 83 SMG cues to the
   one-view client, 47 of 47 to the four-view client, and 74 of 74 to the
   delayed client. Every case delivered the reload packets and BSP
   ambience to SDL.
   [Coagulation matrix](../build/test-results/xbox-audio-parity-goal/delta-radio-atomic-final/multiplayer/report.json)
   · [Prepared-MCC rerun](../build/test-results/xbox-audio-parity-goal/native-mcc-lan-retry/report.json)
   · [Native snapshot service-role control](../build/test-results/xbox-audio-parity-goal/native-mcc-lan-shadow-host/report.json)
   · [Native snapshot configuration control](../build/test-results/xbox-audio-parity-goal/native-mcc-lan-native-effects/report.json)
   · [Passing native LAN replays](../build/test-results/xbox-audio-parity-goal/native-mcc-lan-complete-host-bindings/report.json)

Keep the executable, asset, build and test input hashes with each receipt.
Record skipped cases, startup faults and comparison mismatches against the
gate they prevent from passing. Use the [test storage workflow](TEST_STORAGE.md).

## Prior checkpoints

October30 campaign clarification: cutscene audio, sound effects and dialogue
must be 1:1 native semantic TU1.5 kernels as part of the active campaign-engine
goal. The [campaign completion contract](CAMPAIGN_NATIVE_AUDIO_COMPLETION.md)
and [current source/original ownership audit](../analysis/campaign-native-audio-20261030/current-scope.json)
retain the remaining native, composed playback and audible-output gates.

November23 campaign status: [campaign audio parity](CAMPAIGN_AUDIO_PARITY_20261123.md)
records the Classic-only cue routing, score fades and native dialogue waits;
BSP background sound and object loops through the original 18EE50 owner
(campaign and multiplayer host); and campaign delivery of the World's own
sound requests (footsteps, foley, devices, weapons, AI dialogue). Later passes
added synchronized and four-bin loop profiles, scripted loop ownership, HRTF
and reverb. Their bounded validation is recorded in the same document.

User request,2026-10-11: ensure all sounds play exactly where they belong.
The goal is active. It covers sound events, event time, emitter placement,
listener selection, authored variation/gain/pitch, looping/stop behavior and
delivery through local and LAN playback. Existing partial ports and passing
component tests do not establish completion.

The October22 [weapon/vehicle audit and Coagulation regression](WEAPON_VEHICLE_AUDIO_20261022.md)
tracks the current reported missing shot/reload delivery, all63 weapon and37
vehicle reference paths, and the remaining per-event/runtime acceptance gates.

Original executable instructions and owned sound/tag assets are the authority.
Unknown owners stay unresolved. Native stereo/device adaptation must be
identified separately from Xbox routing/DSP and physical speaker output.

## Current findings

| Area | Evidence and remaining work |
|---|---|
| Distance attenuation | Corrected a proven operand error in the native source admission/query owner.3,543 dense numeric controls now match both original updates exactly; independent original repeats match. See [distance correction](MP_SOUND_ADMISSION_NATIVE_INTEGRATION.md#distance-gain-correction2026-10-11). |
| Packet pitch and sample gain | Corrected ordinary caller/range pitch tuning and selected-permutation gain in the actual native adapter.97 actual packet pitch controls and42 mixed PCM gain controls fail before and pass after. Both original-image oracles repeat exactly. See [packet corrections](MP_AUDIO_PACKET_PARAMETER_CORRECTIONS.md). This is separate from spatial routing and the complete scheduler. |
| Actual initialized original admission | Six real requests from the original Xbox executable in xemu now match the native CPU owner: wind/canyon detail, SMG posing/fire, cement footsteps and a thrown grenade's metal bounce. Includes genuine rejection, active listener/local bindings, actual RNG,13 semantic stores and27 internal numeric returns. The old distance error fails on the captured grenade. [Capture scope and validation](MP_SOUND_ADMISSION_NATIVE_INTEGRATION.md#genuine-original-game-admission-captures2026-10-11). This does not install native spatial playback or the detail scheduler. |
| Original spatial CPU handoff | The complete game CPU spatial update now matches three genuine initialized Xbox calls, two exact36-byte driver requests,29 ordered retained stores and307,200 captured bytes.133 separate declared ABI cases, normal/ASan/UBSan builds and a deliberately removed-transform red control also pass. Actual driver SDK observations confirm the`x,z,y` handoff and retain environment/filter payloads. [Spatial scope and validation](MP_SOUND_SPATIAL_NATIVE_INTEGRATION.md). |
| Driver environment and filter CPU handoff | The complete driver/environment CPU owners and filter helpers now match one genuine initialized original call,186 declared original CPU boundaries and8,992 complete original helper calls. Normal/ASan/UBSan builds pass; wrong-axis and wrong-integer-conversion controls fail. The numerical oracle executes unchanged original32-bit instructions on the host CPU after isolating seven Unicorn invalid-log discrepancies. These are CPU/SDK payload checks; live SDK/HRTF/DSP integration remains open. [Driver scope and validation](MP_SOUND_SPATIAL_NATIVE_INTEGRATION.md#driver-environment-and-filter-cpu-checkpoint). |
| SDK numerical owners and immutable data | All four numerical owners are implemented and match five genuine original calls plus17,924 declared original CPU cases in normal and sanitizer builds. Four isolated wrong implementations fail, two on genuine captures.20 complete SDK bodies and all61 stereo HRTF filters are paired across the three supported images, with an exact native immutable-data importer and bounded identity resolver. Retained SDK state and live DSP remain unfinished. [Implementation scope](MP_SOUND_SPATIAL_NATIVE_INTEGRATION.md#sdk-numerical-implementation-and-immutable-data-checkpoint). |
| Original HRTF application | A separate genuine3812E0 call runs through both kernel lock owners, FIFO polling and all19 audio-device writes to its normal return. Actual backing, selected filter bytes and ordered command words are retained. This is Xbox-in-xemu device-command evidence; native HRTF application, physical DSP response and audible parity remain open. [Capture scope](MP_SOUND_SPATIAL_NATIVE_INTEGRATION.md#genuine-original-hrtf-application-capture). |
| HRTF CPU command application | The complete3812E0 CPU branch/store/packing order now matches that genuine19-word command capture plus1,135 declared original CPU cases. Independent original repeats, normal/sanitizer builds, three isolated red controls and six required-service stops pass. Actual device locking, current algorithm dispatch and FIFO/DSP application are mandatory backend services; live native spatial output remains unfinished. [CPU scope](MP_SOUND_SPATIAL_NATIVE_INTEGRATION.md#sdk-hrtf-cpu-application-checkpoint). |
| Retained SDK calculation | Complete37CA0A CPU update order and three additional numerical owners match two genuine original calls, including a changed source position, plus1,072 declared states and1,445 complete helper calls. All11,519 ordered stores and full retained buffers agree. Independent original repeats, normal/sanitizer builds, four isolated red controls and eight service/lock failure controls pass. Listener/source state, current algorithm dispatch and a real state lock remain mandatory integration owners. The next voice-parameter/environment owner and live device/DSP application remain open. [Calculation scope](MP_SOUND_SPATIAL_NATIVE_INTEGRATION.md#retained-sdk-calculation-checkpoint). |
| Retained voice-data CPU | Complete37AE57 update order and its numerical dependencies now match one genuine no-op capture,2,825 declared original states,3,555 complete helper calls and8,757 ordered voice stores. Includes dense curve, unsigned cone, Doppler and environmental-filter controls across five floating-point contexts. Independent original repeats, normal/sanitizer builds, six isolated red controls and ten service/lock failure controls pass. All28 immutable ranges import exactly from three images. The original tracer's missing x87-store metadata is corrected and prior driver/calculation fixtures remain byte unchanged. Live retained/device ownership and audible delivery remain open. [CPU scope](MP_SOUND_SPATIAL_NATIVE_INTEGRATION.md#retained-voice-data-cpu-checkpoint). |
| Gain, pitch and filter CPU commands | Complete381CE4/381D7C/381710 CPU owners and380B97/380DEB helpers match three genuine whole calls,2,526 declared controls,9,226 command words and1,483 ordered stores. Includes parent pitch, original recursive caller fragments and retained reloads between commands. All44 complete bodies pair across three images. Independent original repeats, normal/sanitizer checks, eight isolated red controls, twenty service/lock/count stops and ten integrated audio checks pass. Live SDK/device/DSP ownership and audible placement remain open. [CPU scope](MP_SOUND_SPATIAL_NATIVE_INTEGRATION.md#gain-pitch-and-filter-device-command-cpu-checkpoint). |
| Combined spatial commit CPU | Complete381E2A dispatcher and382032 update now compose the actual native calculation, voice-data and gain/pitch/HRTF/filter owners. Two genuine whole original commits match, including31 actual device writes in the changed case. The817 declared cases and two captures cover266 complete CPU pipelines;8,871 command words and7,196 ordered stores agree with independently repeated original execution. Normal/sanitizer checks, seven isolated wrong implementations,28 required-owner/lock stops and11 integrated checks pass. Real retained SDK construction and live device/output integration remain open. [Combined scope](MP_SOUND_SPATIAL_NATIVE_INTEGRATION.md#combined-spatial-commit-cpu-checkpoint). |
| SDK setters and driver operation bridge | Complete public/synchronized/retained position, environment and filter setters match three genuine whole Xbox calls and154 declared CPU cases. Position/environment updates remain deferred when apply bit0 is set; filter applies immediately. Both direct and driver operation entry paths match928 ordered stores and66 device words. Independent original repeats, normal/sanitizer runs, eight isolated wrong implementations,17 service/FP/publication stops and12 integrated checks pass.55 complete SDK bodies pair across three images. Real SDK construction and live output remain open. [Setter scope](MP_SOUND_SPATIAL_NATIVE_INTEGRATION.md#sdk-setters-and-driver-operation-bridge-checkpoint). |
| World emitter placement | `SoundEvent`, `WorldEffectSound`, effect callback positions and posed foot markers now retain their positions through actual SDL submission. The adapter applies original distance gain with authored class/playback bounds and the nearest current local listener; actual near/far, moving-listener, split-screen and absent-listener PCM regressions pass. Fixed stereo output still lacks Xbox HRTF/DSP, occlusion, PVS and complete admission. Device/weapon/FP effect attachment routes and death-camera listener selection still require audit. |
| Retained SDK construction | Five genuine cold-boot constructors/binding calls now match the native retained owners,143 declared original CPU cases and1,967 ordered stores. Preserves selected-image vtables, actual reference dispatch, device defaults, per-voice slot indices, spatial list insertion and source-pointer reloads. Independent repeat, normal/ASan/UBSan, nine isolated wrong implementations, ten required-owner stops and13 integrated audio checks pass.68 complete SDK bodies and30 immutable ranges pair across three images. Allocation, hardware initialization, Release and live output remain open. [Construction scope](MP_SOUND_SPATIAL_NATIVE_INTEGRATION.md#retained-sdk-construction-checkpoint). |
| Voice data initialization | Complete descriptor, source/default, format, mix-bin and buffer/cursor initialization now match two genuine whole cold-boot calls and260 declared original CPU cases:2,661 ordered stores and461 executed instructions. The two genuine cases also pass with real native storage, the source allocation owner and native recursive locks. Normal/ASan/UBSan,11 isolated wrong implementations, ten required-owner stops and14 integrated checks pass.81 complete SDK bodies and36 immutable ranges pair across three images. Real hardware creation, Release, live spatial output and audible/event parity remain open. [Initialization scope](MP_SOUND_SPATIAL_NATIVE_INTEGRATION.md#voice-data-initialization-checkpoint). |
| Hardware voice activation CPU | Complete381AA9 activation and reached slot allocation, mapping and bin packing now match two genuine whole cold-boot calls and445 declared cases:4,664 ordered stores and9,304 device words. Gain, pitch and HRTF compose their actual native CPU owners. Both genuine cases also pass with real OS storage and recursive locks. Independent original repeat, normal/ASan/UBSan,11 isolated wrong implementations, eight required-owner stops and15 integrated checks pass.88 complete SDK bodies pair across three images. Actual device/output ownership, remaining creation/Release and live event/placement/timing parity remain open. [Activation scope](MP_SOUND_SPATIAL_NATIVE_INTEGRATION.md#hardware-voice-activation-cpu-checkpoint). |
| Voice format and initialization dispatch CPU | Complete380900/38094B/382FE3/382CD4/382F58 now match two genuine whole original initializers and2,649 declared CPU cases:5,210 ordered stores and1,367 device words. Both genuine cases also use real native storage/recursive locks with actual native activation/gain/pitch/HRTF owners. Independent original repeats, normal/ASan/UBSan, ten isolated wrong implementations,16 required-owner stops and16 integrated checks pass.93 complete bodies pair across three images; original virtual format slots are imported exactly. Stop/drain/release/attachment remain required services when reached. Live output and event/placement/timing parity remain open. [Dispatch scope](MP_SOUND_SPATIAL_NATIVE_INTEGRATION.md#voice-format-and-initialization-dispatch-cpu-checkpoint). |
| Sample-page ownership CPU | Complete manager construction/initialization, mapping acquisition, best-fit split, cached references, physical-address device commands and final-release merge/unlock now match two genuine whole Xbox acquisitions and228 declared original CPU cases:7,823 ordered stores and356 device words. Independent original repeats, normal/ASan/UBSan, nine isolated wrong implementations,11 required-owner stops and17 integrated checks pass.105 complete SDK bodies pair across three images; manager bindings import from exact constructor operands. Real platform page-pin/physical-address and FIFO/device services remain explicit boundaries. This does not supply live PCM/spatial output or complete sound events/timing. [Page scope](MP_SOUND_SPATIAL_NATIVE_INTEGRATION.md#sample-page-ownership-cpu-checkpoint). |
| First-person sounds | Existing tests cover actual source reload clock events, owner/view binding and SDL packet lifetime. Audit all admitted weapon/hand actions, suppression gates and remote event delivery. |
| Footsteps/materials | Existing tests cover authored gait events, posed markers, support material and original material/sweetener selection. Complete listener/PVS, spatial mixing and snapshot-loss behavior remain required. |
| World impacts/grenades/props | Existing rendered tests check actual SDL voice delivery/identity. Extend reference comparisons to every admitted effect event, creation delay, world marker and lifetime. |
| Ambience | Normal tracks and BSP palette/portal selection have reference tests. Weather alternates, detail schedules, start/end transitions and seamless packet boundaries remain unfinished. |
| Menus, announcements, music and scripts | Preserve existing menu/source queue/class-fade tests; inventory and compare every reachable publication/start/stop path. Campaign and currently unported event owners remain explicit work. |
| Platform output | Existing provider covers retained packets, actual completion, flush/error, rate and scalar gain. Xbox spatial routing/DSP, complete source scheduling/global RNG and original waveform comparison remain open. |

## Validation record

Current work and commands are under `analysis/audio-parity-20261011`.
The spatial checkpoint and frozen cache-library build are under
`analysis/audio-spatial-20261011`. Its new CMake-integrated actual-game spatial
test passes; independent normal and sanitizer builds also pass the actual and
declared fixture sets. This source-only spatial owner is not installed as a
live native mixer route. See the spatial document for the selected original
driver capture and precise boundaries.
A fresh driver source snapshot also builds the full cache library and passes
all four selected CMake checks: live admission, live spatial update, driver
parameters and the new driver spatial/environment/filter test. Its independent
normal and sanitizer checks pass, with two isolated red controls caught. This
remains CPU/SDK handoff evidence and does not install a live spatial route.
The SDK numerical implementation also builds through the complete cache library
and passes its integrated test alongside those four selected checks. The expanded
five-capture fixture passes independent normal and ASan/UBSan checks, with all
four isolated red controls caught. The further integrated frozen build includes
the three-image immutable-data importer and passes all six selected checks,
including its complete-byte regression. The SDK checkpoint retains the exact
snapshot and logs. Concurrent object-construction imports changed afterward;
those unrelated changes are outside this selected build. Neither build installs
a live spatial route.
The HRTF application addition builds through the full cache library in its
own frozen source snapshot and passes all seven selected CMake checks. Its
independent normal and ASan/UBSan builds pass the captured command case and
1,135 declared original cases, with all three isolated red controls caught.
The numerical SDK suite and four red controls also pass again. Original CPU
HRTF boundary results repeat exactly for all1,136 cases. Actual kernel locking,
FIFO/DSP processing and sound delivery remain required backend integration.
The retained SDK calculation addition builds through the same complete cache
library in a coherent frozen snapshot. All eight selected integrated audio
checks pass, including the extended three-image cone operand importer. The
original capture comparison, declared state/store controls and complete helper
outputs pass normal and ASan/UBSan builds. All four isolated red controls fail
as intended; two fail on the genuine changed-source capture. These remain CPU
state checks, with no live sound placement or audible parity claim.
The retained voice-data owner and all reached numerical dependencies now pass
their expanded original-backed normal and ASan/UBSan checks. All six isolated
red controls fail. The new coherent snapshot builds the entire cache library
and all nine selected integrated checks pass, including the extended three-image
voice-constant importer. Independent original replay agrees for all expanded
state/helper outputs and8,757 ordered stores. Earlier voice-data write-order
counts missed x87 FSTP stores due to Capstone operand metadata; the corrected
original observer and selected fixtures supersede those counts. The driver and
retained calculation fixtures were re-executed and remain byte identical.
The gain/pitch/filter device-command CPU addition builds the complete cache
library and passes all ten integrated checks in its coherent frozen snapshot.
Three genuine original calls agree at normal returns; declared controls also
cover original routing/packing, parent and recursive pitch, filter stores and
retained reloads. An isolated wrong-routing implementation exposed missing
parameter identities in the first declared test set; the selected v3 original
generator corrects those declared inputs. Genuine inputs and original source
are unchanged. This remains CPU/device-command evidence, not live DSP output.
Independent original replay is byte identical; normal and ASan/UBSan runs pass
the expanded fixture. Eight isolated wrong implementations fail their specific
controls. Twenty service/lock/count failures stop as required. Selected source,
reference evidence, logs and coherent build pins are retained in
`device-checkpoint-final/manifest.json`.
The combined dispatcher/update addition builds the complete cache library and
passes all11 selected integrated checks in its coherent frozen snapshot.
Original CPU replay independently repeats byte for byte. Normal and ASan/UBSan
runs pass, all seven isolated incorrect copies fail on their intended cases,
and28 required-owner/lock failure controls stop. The two whole original
captures execute real kernel locks, FIFO polling and device writes to normal
returns in xemu; host replay and native tests explicitly stop or model those
backend boundaries. Selected evidence, source and build pins are retained in
`commit-checkpoint-final/manifest.json`. No live native spatial route or audible
parity is claimed.
The SDK setter and driver operation bridge addition builds the complete cache
library in a coherent snapshot and passes all12 selected integrated audio
checks. The direct API and driver operation paths both match the original
fixtures. Independent original replay agrees byte for byte; normal and
ASan/UBSan checks pass, eight isolated wrong implementations fail, and17
required-owner/FP/publication failure controls stop. These checks preserve
deferred position/environment behavior and actual immediate filter commands;
they do not install retained SDK objects or native spatial output. Evidence,
source and build pins are in `setters-checkpoint-final/manifest.json`.
The first current baseline passes seven focused tests: caller control, source
lifecycle, menu music, frontend slots, authored multiplayer audio, locomotion
footsteps and material sound selection. These are component/native-provider
checks, not complete audible-game parity.

`tools/verify_audio_playback_baseline.py` freezes the tested runtime binary and
runs actual rendered local1/local4/LAN1/LAN4/slow-LAN delivery scenarios. It
records failures as well as passes. An initial current rendered run fails during
model preparation with `model skin bone outside skeleton`, before audio delivery;
that failure is not counted as an audio pass.

The isolated source build now passes all14 selected audio checks, including the
two packet regressions, the original admission suite and the new actual-game
admission capture regression. The new capture test also passes an independent
ASan/UBSan build, and fails with the prior distance operand error reconstructed
only in an isolated diagnostic copy. The
isolated native game and rendered test build successfully. A retained local1
rendered run fails before gameplay audio with `allocate diffuse memory: Vulkan
result -2`; its binary/map/XBE pins and output are in
`rendered-stable-pitch-local`. A preceding120-second run timed out and is retained
as an unsuccessful attempt. The runner now keeps streaming output and records
timeouts explicitly. No current rendered local/split/LAN audio pass is claimed.
The preceding voice-dispatch checkpoint inspected both launchers selecting
`build-unit-object-covenant-20261011/halo2_native`
(SHA-256`96a6eaf2c57c5b0465c221fe03b20bb035944a95aa7d36d8410bdef1cddf630e`);
this goal has not replaced or validated that selected build. Earlier inspections
selected the social and performance builds, so the
installed runtime must be checked again when delivering the completed audio work.

The voice-data initialization addition builds the complete cache library in a
coherent frozen source snapshot and passes all14 selected integrated audio
checks. Its262-case original fixture repeats byte for byte independently.
Normal and ASan/UBSan checks pass; all11 isolated incorrect copies fail on
their intended cases, and ten required-owner controls stop. Both genuine
cases additionally use actual OS allocations, the source allocator and native
recursive mutexes. The allocator comparison uses explicit raw ABI inputs;
this is component composition, not natural DirectSound startup or device/DSP
execution. Selected source, original evidence and build pins are in
`voice-init-checkpoint-final/manifest.json`. The live adapter still discards
emitter positions and uses fixed stereo routing; audible parity is unfinished.

The hardware voice activation addition builds the complete cache library and
passes all15 selected integrated audio checks. Its447-case fixture and full
original executed listing repeat byte for byte. Normal and ASan/UBSan checks
pass,11 isolated incorrect copies fail and eight required-owner controls stop.
Both genuine cases compose real OS storage/recursive locks and the complete
native gain, pitch and HRTF CPU owners. Declared FIFO and command sinks remain
explicit boundaries; they are not live DSP or audible output. Selected source,
evidence and coherent build pins are in `hardware-voice-checkpoint-final/manifest.json`.
The live multiplayer adapter still discards emitter positions. Creation,
Release, real output, scheduling and all-sound trigger/timing validation remain
required before this goal can be marked complete.

The voice format/initialization dispatch addition builds the complete cache
library and passes all16 selected integrated audio checks. Its2,651-case fixture,
executed-original listing and report repeat byte for byte independently. Normal
and ASan/UBSan checks pass; ten isolated wrong implementations fail and16
required-owner controls stop. Both genuine whole initializers compose actual
native storage, recursive locks and activation/gain/pitch/HRTF CPU owners.
Synthetic lifecycle and attachment responses are explicit ABI inputs, while the
genuine initializers reach none of those modeled boundaries. Those inner owners
remain mandatory services in production. Complete source, evidence and coherent
build pins are in `voice-dispatch-checkpoint-final/manifest.json`. Live sound
placement, actual buffer/device/output ownership, all-sound events/timing and
launcher delivery remain unfinished; the goal remains active.

The sample-page ownership addition builds the complete cache library and
passes all17 selected integrated audio checks. The230-case fixture and full
executed-original listing repeat independently byte for byte. Normal and
ASan/UBSan checks pass, nine isolated wrong implementations fail and11
required-owner controls stop. Both genuine acquisitions additionally compose
real native storage and recursive locks. Actual page pin/translation, FIFO and
MMIO are captured or declared boundaries; these are not native kernel/DSP or
waveform comparisons. Source, evidence, binaries and coherent build pins are in
`sample-pages-checkpoint-final/manifest.json`. Current launcher inspection selects
`build-interaction-prompts-20261011/halo2_native`; this audio goal has not replaced
or audio-validated that concurrently maintained build. Whole voice attachment,
remaining creation/lifecycle, real output and complete event/placement/timing
validation remain unfinished. The goal remains active.

The whole voice attachment addition builds the complete cache library and
passes all18 selected integrated audio checks. Its281-case original fixture,
executed listing and report repeat independently byte for byte. Three genuine
cold-boot calls cover new/cached buffered pages and a stream; native comparison
also composes actual OS storage and recursive locks. Normal and ASan/UBSan
checks pass, ten isolated incorrect copies fail and14 required-owner controls
stop. Source, evidence and coherent build pins are retained in
`voice-attachment-checkpoint-final/manifest.json`. Real page ownership/device
output and declared allocator/free/stop/drain boundaries remain distinct from
original CPU proof. Creation, remaining lifecycle, live routing, scheduling,
all-sound placement/event/timing validation and final launcher delivery remain
unfinished. This audio component checkpoint has not replaced or audio-validated
the concurrently maintained installed runtime. The goal remains active.

Completion requires an original-backed trigger/position/timing inventory,
corrected live routes, focused regressions that fail before each correction,
local/split/LAN runtime validation, original capture comparisons where available,
and rebuilt launchers. All remaining unported or unverified sound paths must
remain visible rather than being treated as completed scope.

The notification queue and pending-voice CPU addition builds the complete
cache library and passes all19 selected integrated audio checks. Two
independent unchanged-original runs repeat the274-case fixture and executed
listing byte for byte. Normal and ASan/UBSan checks pass,12 isolated wrong
implementations fail and12 required-owner controls stop. Every case also
uses real OS storage and recursive locks. Time/timer/DPC and forced-stop
inputs are declared boundaries; no genuine emulator case or native timer,
DSP, PCM or audible timing comparison is selected. The failed capture/replay
attempts and their limitations are retained. Source, evidence and coherent
build pins are in `notifications-checkpoint-final/manifest.json`.

The all-sounds goal remains incomplete. Complete3810BD forced stop and other
creation/lifecycle/device/output owners, live positional routing, scheduling,
all-sound event/placement/timing validation and final launcher delivery remain
required. Current launcher inspection still selects the concurrently maintained
`build-interaction-prompts-20261011/halo2_native`; these CPU component changes
have not replaced or audio-validated that runtime.

Current progress,2026-10-12: actual live world impulses now preserve positions
and apply original authored distance attenuation to PCM. A separate native
LAN regression exposed and corrected duplicated local SMG firing and lost
intermediate accepted weapon effects. The isolated corrected runtime passes
local one/four-player, LAN one/four-player and a deliberately delayed client;
authority firing events match real SDL submissions exactly in those runs.
`MP_SOUND_SPATIAL_NATIVE_INTEGRATION.md` records the red/green evidence and
its limits. Complete retirement CPU owners additionally pass459 unchanged
original cases and their independent repeat, sanitizer, wrong-copy and
required-owner controls. This is real progress, not all-sounds completion.

The coherent `audio-delivery-source-v4` build passed and was installed in both
launchers. A concurrent prompt update then installed
`build-interaction-prompts-verified-20261012/halo2_native`. All 100 sound/module/
observer source files in that newer snapshot match the tested audio build.
The newer installed runtime is therefore retained and independently validated,
preserving its prompt/input and Vista pause fixes. Its actual gameplay and
title-screen routes pass through both installed launchers. Its 88-component
suite, all 14 TU1.5 runtime checks and seven TU1.1 runtime checks pass. Current
and prior selected source/asset pins, the initial failed test observation,
corrected independent sound observer and old-runtime negative controls are
retained in `audio-delivery-final/manifest.json`.
Directional/HRTF/DSP output, complete original admission/arbitration/PVS,
device/weapon attachment paths, sound detail scheduling, all authored loop
transitions and the full original event/timing inventory remain open. These
cannot be declared correct from CPU fixtures or SDL packet counts alone.

See [the installed delivery report](MP_AUDIO_DELIVERY_20261012.md) for current
runtime evidence and limits. Earlier checkpoint entries above describe their
historical launcher selections and CPU-only boundaries; they do not override
this installed delivery or establish completion of the all-sounds goal.
