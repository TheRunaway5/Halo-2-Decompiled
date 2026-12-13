# TU1.5 world sound delivery, December 12

The launcher still selects `916beb43cbee4e2cbfe74731268060f2`. The selected
build supplied the before trace. A disposable build ran the corrected
route in live multiplayer and component tests using Classic data from
`mcc-7fde0eefc11d4530beed3cb109781361`. Small local reports are in
`build/test-results/tu15-sound-wiring-20261212/`.

## Reproduction and fix

On Lockout, one local player pitched down to −1.2 and pressed the grenade
button on input tick 8. A debugger observed the original caller at
`18CEFC` and the native mixer. See `grenade.json` for the exact command,
input, hashes and request bytes.

| Step | Caller | Selected build | Corrected route in each live run |
|---|---|---|---|
| 10 | Local frag throw, centered on unit | Dropped | One voice |
| 33 | Metal bounce, free world point | Dropped | One voice |
| 41 | Stone bounce, free world point | Dropped | One voice |
| 50 | Frag explosion | One reconstructed effect | One voice |
| 50 | Remastered-only explosion | Silent | Silent |

The multiplayer observer required an attached object. Delivery then required
that object to be a local weapon or part of an occupied weapon's ancestry.
Both checks discarded otherwise valid world sounds. The new route keeps
the 160 caller bytes through the simulation step and delivers world sounds
once to the mixer after listener publication. The mixer uses the nearest
listener. It also receives requests made during the effect and object audio
frames. Centered grenade animation cues route to the throwing local unit
by its full handle. Zoom, loops, player gait and damage retain their existing
controllers. Only sounds in the biped's damage table qualify for the player
dialogue exclusion. The gait distance check now uses every local camera.

An effect can produce a second rendition of a native request. During a tick,
successful submissions from opposite producers pair one for one by sound,
exact world point and compatible owner. Full owner matches take precedence.
Device events without a point require the same full owner. Two requests
from the same producer remain distinct. This rule cannot identify delayed
copies in another tick or copies that use different points.

## Evidence

- `live-before.json` and `live-after-{1,2,4}.json` record the same input on
  the selected engine and disposable build. Each run reached tick 54 in
  rendered Lockout gameplay on a private display. The debugger observed
  source impulses, presentation submissions and SDL packet acceptance.
  Every local player count produced the four Classic grenade sounds once
  each. SDL used a dummy device. These checks do not measure speakers.
- `verification/tests.log` records 39 passing tests and five skips for
  missing comparison inputs. Those cover retail variation, driver startup,
  driver listener, admission and MCC sound effect definitions.
- `gameplay/tests.log` adds passing checks for footstep placement and
  damage audio continuity. It also records three failures investigated
  below. The final routing and captured PCM tests both passed again
  (`focused-final/tests.log`).
- `verification/evidence/multiplayer-impulses.json` covers the Lockout trace,
  Warthog, Ghost, power module, fusion coil and gas container. The fixture
  preserves caller bytes and records the source hashes. With one, two or
  four local listeners, each eligible request must deliver exactly one packet,
  retain its source position and owner, mix finite nonzero samples and finish.
  One layout places all listeners at the source. The other places only the
  last listener one world unit away, with the others 1,000 units away.
- `all-world-requests.json` replays all 225 type-1 requests in the earlier
  destruction caller plan across 29 cases. Each layout gave 131 Classic
  packets and 94 Remastered-only exclusions. Each request was mixed to
  completion separately. The test supplies a matching presentation event
  to exercise duplicate handling. Live timing, competing voices and the
  original Xbox scheduler's admission decision remain unverified.
- `current-gameplay.json` captures fresh requests with the current
  `destruction_runtime_tu15_tests.cpp` simulation and its fixed clock.
  Warthog, Ghost, fusion coil, gas container, power module, Flood clump and
  Sentinel emitter all completed. The last two used campaign maps with
  controlled scene inputs. Replaying the 60 world requests through the same
  multiplayer route gave 49 nonzero Classic packets and 11 Remastered-only
  exclusions for each listener layout. This is a two-step check. The live
  Lockout runs above exercised the actual presentation and SDL path together.
- `dialogue.json` records five Lockout biped definitions. The damage controller
  recognized three distinct Classic damage sounds per biped and left 48
  other dialogue records outside that exclusion.
- The `campaign/` traces used the selected build and SDL dummy output. Cairo,
  Delta Cliffs and Regret submitted all 84 observed Classic requests. Regret
  also requested one excluded Remastered shield sound and hit an unrelated
  cinematic script fault. These sessions did not produce the reported
  explosion or grenade requests.
- `compiler.json` records the two production translation units compiled
  directly with the disposable build's Release flags. After interrupting an
  earlier dependency build, the full build succeeded (`engine/report.json`).
  The test executable had SHA-256
  `41e00da7e37f4f1c9319dcfb481944260a7b665aa9a72f46416fada0f5e8d7df`.
  No launcher settings or installed binaries were changed.

## Playback and footstep regressions

The completion test assumed one packet per selection. The 67,456-frame
selection here ended with a 38,336-frame second packet. The test now
checks the native rate, total decoded extent, last nonempty packet's frame
count and ordinal, and exactly one completion with the correct owner,
status and voice. See `completion-before.json` and `completion-after.json`.

Two locomotion tests depended on a missing file under `analysis/`.
`tools/oracle_native_footstep_selection.py` ran the original selection
routine for the disc, 1.1 and TU1.5 executables with the disc Lockout
map. All returned the same 154 rows, now in
`tests/fixtures/footstep_selection_tu15.tsv`. Its SHA-256 is
`980021d51ba9f81b2165b7e9c64b9a926d3feecad5a76ec615186c46703f4090`.
`footsteps.json` records the image and map hashes. This oracle compares
selection using supplied material, contact kind and variant. It bypasses
the distance check.

`walking-spatial.json` covers the separate gameplay check. Each image gave
six contacts for player model 2 and five for model 3 for each of one, two
and four views. Only the last listener was close to the walking player.
Each run submitted every selected sound once, mixed finite, nonzero audio
and submitted no new footsteps during idle. The test uses the player's
position for distance and the simulation's actual support material.
The full animation checks remain enabled on their original targets. Both
still stop on model 3 with `Body aim has no authored screen` (inherited
clip 378, index −1). These results do not cover every in-game body pose.

After the engine run, two attempts to rebuild the full test dependencies
stopped in concurrent physics work. The map world generator reported
`Prepared contact trimming changed in source_run_map_world_support_tu15`
(`authored-final/build.log` and `walking-final/build.log`).
`direct-final.json` records a separate compile of the final test sources
with their configured flags, linked to the earlier private libraries.
The authored playback and TU1.5 walking audio tests passed there. The
two combined animation tests reported the same pose error.

## Catalog coverage

The inventory compares all 39 corresponding Xbox and MCC maps, including
the menu. Needle and Street Sweeper have no Xbox comparison here. Counts
include shared resources once per map where they are resident.

- `inventory.json` checks 348,023 Xbox and 303,512 MCC English or neutral
  chunk extents. The corresponding raw directories differ in 63 sound or
  loop paths counted by map, 15 permutation counts, two classes and two
  sets of loop targets. `runtime-inventory.json` confirms Cairo adds the two
  missing sniper zoom entries when loaded.
- `missing-reference-audit.json` resolves the other 61 path differences to
  Xbox references. MCC has 21 different Classic targets, 34 Remastered-only
  flybys (Phantom and Sentinel), two mixed null and Remastered Sentinel
  material entries, two missing slots (Quadwing detail and Scarab explosion)
  and two missing Delta Approach wind dependencies. Slot comparisons cannot
  establish audible equivalence. The [retail search](TU15_MCC_RETAIL_SOUND_SEARCH.md)
  and [cache conversion](TU15_JOINED_AUDIO_20261212.md) describe the
  subsequent Classic reference repairs.
- `pcm/result.json` and `pcm/parallel.json` agree on 78,981 loaded Classic
  sound records and 290,101 permutations. All 23,112 distinct encoded
  payload and format combinations decoded to finite, non-silent stereo PCM.
  Each run logged five WMA timestamp warnings.
- `loaded-metadata.json` covers the gameplay publication on all 40 gameplay
  maps. That publication rejects the menu's class namespace. The frontend
  uses Cache and MenuMusic directly, checked in `menu-metadata.json`.
  Together the two paths resolved 4,711 loops and 8,688 sound links.
  `empty-loops.json` records four loops also empty on Xbox and one additional
  empty MCC menu loop.
- The timing coherence test now reconstructs class and time corrections
  before staging facial geometry offsets. Lockout passes the strict test,
  including 11 negative controls. Cairo's added zoom bank still lacks a
  matching authenticated timing profile. The production checks remain intact.

## Repeating the focused checks

Run from the repository root with the prepared map directory present.

```sh
maps="$PWD/$(jq -r .cache gameplay-runtime-selection.json)/halo2/h2_maps_win64_dx11"
python3 tools/run_tests.py --output build/test-results/world-sound-check \
  --cmake-arg="-DHALO2_MCC_WORLD_AUDIO_MAPS=$maps" \
  --target multiplayer_sound_route_tu15_tests \
  --target vehicle_destruction_pcm_resources_tu15_tests \
  --filter '^(multiplayer_sound_route_tu15|multiplayer_world_impulse_pcm_tu15)$' \
  --retain-report multiplayer-impulses.json
python3 tools/run_test.py -- python3 -B tools/audit_tu15_sound_coverage.py \
  --report build/test-results/world-sound-check/inventory.json
```

The inventory writes a new file and refuses to overwrite evidence.
For walking and completion checks with the original Lockout assets, set
`TU15_XBE` to the owned English TU1.5 gameplay executable and run

```sh
python3 tools/run_tests.py --output build/test-results/walking-sound-check \
  --cmake-arg="-DHALO2_TU15_GAMEPLAY_XBE=$TU15_XBE" \
  --target native_locomotion_tests --target multiplayer_audio_tests \
  --filter '^(native_footstep_audio_tu15|multiplayer_authored_audio)$'
```

Protocol 124 carried detonation, prop and device events. A joined client
could not recover all of the host's authored world requests from those
records, including the selected material bounce. See the [protocol 125
follow-up](TU15_JOINED_AUDIO_20261212.md) for transport, voice priority and
the updated status of the 61 unmatched references above. Full TU1.5
event, waveform and output parity remains open.
