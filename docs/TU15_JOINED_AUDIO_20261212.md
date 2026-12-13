# Joined multiplayer audio and Classic references, December 12

The [initial host investigation](TU15_WORLD_SOUND_WIRING_20261212.md)
identified original sound requests that the multiplayer presentation path
dropped. Protocol 124 also omitted the actual sound selection from
snapshots. Even with a working local mixer, a joined player could miss the
material-specific bounce entirely.

## Network delivery

The native match now observes the TU1.5 `18CEFC` call independently of the
host's listener count, SDL device, diagnostic observer and volume. It
records spatial one-shots and unit-attached class 12 animations.
Zoom, first-person hand clocks, ordinary loop controllers, player gait and
damage voice owners keep their individual routing rules. Remastered-only
requests do not take space in the Classic journal.

The first UDP test with a dedicated host recorded a successful grenade throw,
projectile and detonation with **zero original sound calls**. The host had
15 visible clusters in the set for all players and zero in the set for
local players. Two original checks were closing before sound selection.

- The [match step](../src/gameplay/multiplayer/multiplayer.cpp) now binds
  [remote listener positions](../include/halo2/multiplayer_sound_listeners_tu15.hpp)
  to the authority's bank for one tick. Connected nonlocal players require
  a current unit with its full generation. The estimate uses that unit's
  standing or crouched eye at the start of the tick. No controller is added.
- After a local miss, [impact selection](../src/physics/vehicles/native_tu15_impact_presentation_selection.hpp)
  checks the same squared radius from `1755B0` against remote ears.
  The first rerun recovered both material bounces. The throw and blast
  were still absent.
- At `17C637`, [effect activation](../src/gameplay/units/native_tu15_effect_activity.hpp)
  now also consults the all-player cluster bits produced by `13B6F0`.
  This restored the remaining cues. The initial update runs through the
  death-cycle copy of this routine. The live-support copy also uses the
  same adapter. [Effect creation](../src/gameplay/weapons/native_tu15_effect_spawn_proximity.hpp)
  covers tags with nonzero distance limits at `1790A0`. A remote middle-band
  result uses the all-player set. The Lockout trace only establishes the need
  for the first two checks.

Both visibility masks and the four Xbox user slots remain unchanged.
The additional tests are active for a multiplayer authority with remote
units in the default native build. They can admit other parts of the same
authored effect. The all-player visibility set and ordinary eye do not
reproduce each peer's rendered view, camera corrections or spectator camera.

The original object request computes the marker and velocity before
`1902E0` chooses a perspective. For ordinary class 12 animations attached
to a current player unit the journal keeps that marker, including when the
host heard a centered throw. The [recipient](../include/halo2/multiplayer_sound_route_tu15.hpp)
centers its own unit's cue and keeps other players' throws in the world.
The host hears the original caller's placement.

Each entry holds a serial, source tick, full sound handle and the used
operands from the 160-byte request. [Payload validation](../include/halo2/multiplayer_sound_journal_tu15.hpp)
discards unused caller stack bytes. The original callback identifier is
an opaque value for owner comparisons. The recipient cannot invoke it.
The [snapshot codec](../src/network/multiplayer_network.cpp) writes
nonzero words with a five-byte mask and anchors each row by serial for
delta reuse. Only requests cross the wire. Peers use their resident maps,
listeners and local mixer to produce PCM.

The first accepted receipt establishes the join boundary. Later receipts
consume unseen serials in order, including same-tick additions. After
loss, the next accepted snapshot can recover up to 64 retained events.
The cursor counts a missing prefix when loss exceeds that window. It
never generates a guessed replacement. Muted recipients still advance
their cursor. A source event pairs once with an equivalent reconstructed
event. Deferred presentation drains can pair with earlier ticks of the
same display frame. Immediate effects stay within the current tick.
An intentional priority rejection consumes its paired copy. An actual
playback failure leaves the presentation fallback available.

Live peers require **protocol 125 and the same wire schema**. The offline
codec preserves snapshot bodies 110 through 124. The match authority
checkpoint is now version 5 and includes the event history and serial.
Version 4 checkpoints cannot resume this stream. The existing receipt
continuity mechanism carries the cursor with each recipient.

## Playback checks

The [UDP test](../tests/multiplayer_world_sound_network_tu15_tests.cpp)
joins a muted host, drives the last recipient's controls and skips one
publication containing a bounce. It compares successive accepted snapshots
and every selected Classic grenade request with the original caller, then
checks the view, marker, owner, voice, PCM packet and energy of the mixed
output. One case reverses the roles and has the host throw.

| Lockout scenarios | Runs | Throws | Bounces | Explosions |
|---|---:|---:|---:|---:|
| Dedicated Slayer, listen Slayer with two or four joined views and host throw | 4 | 4 | 9 | 4 |
| Team Slayer, Oddball, King, Multi Flag CTF, Multi Bomb, 3 Plots and 2 on 1 | 7 | 7 | 15 | 7 |

All 46 requests reached the mixer once. The joined thrower's centered view
was 0, 1 or 3 as appropriate. The host throw remained spatial. The reports
are `udp-cmake.json` and `udp-variants.json`. The variant names and write
order come from the repository's original multiplayer engine fixture.

The [destruction recipient](../tests/helpers/joined_destruction_sound_tu15.hpp)
uses the existing gameplay scenarios in Coagulation, Foundation, Colossus
and Lockout. With a real UDP join, the Warthog, Ghost, fusion coil, gas
container and power module produced 12 matching destruction requests.
Eleven became spatial PCM voices. At tick 158 the second Ghost
`cov_damage_small` request arrived with the same tag, owner and callback
in the same scheduler instant. The original repeat rule suppressed it.
The presentation copy was consumed in both the admitted and rejected
cases. Each scenario mixed nonzero audio at the recipient's spawn.
See `udp-destruction-final-*.json`.

The tests run UDP on localhost, use the map's Classic banks and render
through manual SDL. They drive the shared receipt and mixer components
directly. They do not exercise public matchmaking, speaker hardware or
the timing of every effect in the graphical foreground.

The authority checkpoint test retained three real sound requests with
no replay on adoption. Both worlds then agreed on history for 36 ticks.
The codec test checks canonical bytes, a skipped and reordered delta
stream, retention overflow, malformed requests and the legacy range.

A separate rendered host check ran Lockout for 54 ticks with one, two
and four local players. In each case the mixer accepted exactly one
Classic throw, metal bounce, stone bounce and explosion. See
`engine-host-{1,2,4}.json`. These runs used Xvfb and SDL's dummy driver.
They verify admission during gameplay. They cannot verify physical output.

The CMake runs in `sound-default`, `protocol` and `audio-independent`
passed 14, 3 and 23 tests respectively. The network run passed three
tests before socket creation failed in the sandbox. The same executable
passed on localhost with socket access. A later full build stopped at
the unrelated Havok record-reset generator check. The rendered test
linked the frontend to the previously successful Release systems build
as recorded in `host-probe-link.json`. The variant and destruction checks
also ran as focused executables. A fresh full build remains unverified.

## Repeating the network checks

Set `MAPS` to the absolute prepared MCC `h2_maps_win64_dx11` directory
and `TU15_XBE` to the owned English TU1.5 executable. Allow UDP on
localhost. The two network tests use the same executable with different
arguments.

```sh
python3 tools/run_tests.py --output build/test-results/joined-sound-check \
  --cmake-arg="-DHALO2_MCC_WORLD_AUDIO_MAPS=$MAPS" \
  --cmake-arg="-DHALO2_TU15_GAMEPLAY_XBE=$TU15_XBE" \
  --cmake-arg=-DHALO2_SPECIALIZE_NATIVE_OPERANDS=ON \
  --target multiplayer_sound_route_tu15_tests \
  --target multiplayer_sound_journal_transport_tests \
  --target mcc_classic_sound_references_tu15_tests \
  --target multiplayer_world_sound_network_tu15_tests \
  --target multiplayer_destruction_sound_tu15_tests \
  --filter '^(multiplayer_sound_route_tu15|native_multiplayer_sound_journal_transport|mcc_classic_sound_references_tu15|multiplayer_world_sound_(network|modes)_tu15|multiplayer_destruction_sound_.*)$'
```

## Retail search and map conversion

The [MCC search](TU15_MCC_RETAIL_SOUND_SEARCH.md) checked the installed
Steam Halo 2 files and the launcher-selected prepared maps. Of the 61
map/path differences left by the earlier inventory, 21 already used
valid Classic alternatives. The remaining 36 local matches were 32
Phantom flybys, two Sentinel flybys and two Sentinel impact tables.
Two further MCC maps without a corresponding Xbox map share the same
Phantom owner. This explains the 34 Phantom records in the runtime test.

The [cache converter](../src/assets/mcc/mcc_classic_sound_references.hpp)
requires a known SHA-256 over the original owner and both local sound
roots, full handles, class and mode. The 14 distinct fingerprints are
recorded in `alias-tuples.json`. It only changes the in-memory copy.
The Sentinel's actions 16 and 18 reuse one default material row.
The old null row remains shared by its other users. The test checks each
variant, calls the real material selector and reads back the relocated
references used by native gameplay.

Four map references remain open. The original quadwing calls and wind
samples occur elsewhere in the installation. Their missing detail or
scenery owners require separate restoration. No exact Classic replacement
was established for the Delta Approach wind loop or the Delta Control
Scarab `big_explosions` sound. There is no global fallback to Remastered
audio or a different map.

## Voice priority and limits

The [Xbox comparison](TU15_MULTIPLAYER_VOICE_PRIORITY_20261212.md)
checks the static chooser and its distance calculations against the
owned TU1.5 executable. Raw one-shots and multiplayer positional
presentation fallbacks now share those slots. The SDL clock, assignment
of split-screen listeners, promotion state, device-channel competition,
and independently scheduled loops, announcer and script playback still
need wider qualification. Cross-tick predicted contacts with a different
position or no authoritative object identity cannot always be paired.

Evidence for this work is in
[`build/test-results/tu15-joined-audio-20261212`](../build/test-results/tu15-joined-audio-20261212/),
[`tu15-mcc-search-20261212`](../build/test-results/tu15-mcc-search-20261212/)
and [`tu15-sound-wiring-20261212`](../build/test-results/tu15-sound-wiring-20261212/).
The launcher selection and installed data are unchanged.
