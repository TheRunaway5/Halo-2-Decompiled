# TU1.5 multiplayer sound priority, December 12

Raw one-shots and multiplayer positional presentation events in
[MultiplayerAudio](../src/audio/multiplayer_audio.cpp) now compete for the
same static voice slots before submitting PCM. This is the slot selection
step of the Xbox scheduler.
The separate device-channel allocator and full scheduling timeline remain open.

## Original evidence

The owned English TU1.5 XBE has SHA-256
`21b207e7efdacaf6124a0822837f8be570766a42505057f7fd2d2ba8f409c4fd`.
The following addresses belong to that executable.

| Address | Observed rule |
| --- | --- |
| `128085`–`1280DD` | Read signed counts from the policy at `455B20`, offsets 6, 8 and 10. Create 36 encoding-0 slots, 36 encoding-1 slots and one encoding-2 slot in that order. The 51 shared voices are a separate allocation. |
| `1299D0`, `128DF1` | The source's signed byte at `+A0` records its promotion selector. An absent promotion yields −1. Request `+4` holds flags. |
| `12AE63`–`12AEB4` | Call the chooser, retire a displaced source, then store the new source handle, scheduler time in milliseconds and static slot index. |
| `12B010`, `12B210` | Count active instances of the same sound datum in its encoding. Matching non-null objects with equal callback identities also count toward the owner limit. Suppress same-time owner repeats. Test owner limits before tag limits. |
| `12B570` | At a limit, prefer the oldest eligible slot in that subset. Compute signed elapsed time after 32-bit subtraction. A higher promotion can replace even a younger source. |
| `12B430`, `12B6A0` | Prefer a free slot of this encoding. If full, compare signed class priority first, then promotion for matching tags, then distance. An exact tie keeps the incumbent. |
| `12A930` | A centered cue has distance zero. World cues compare squared distance, with a separate vertical-range branch. Head-relative cues compare vector length. |
| `12B27D`–`12B399` | Class flag `sncl+8 & 2` with a non-null owner takes a separate path. A same-owner exclusive source can be replaced across different tags. The same-encoding case inherits the original location type. |

The [C++ chooser](../include/halo2/source_sound_voice_priority_tu15.hpp)
uses the selected sound policy and the active bank's class fields. Class
offsets 0 and 2 are the tag and owner limits, 4 is minimum replacement age
in milliseconds, and 12 is the signed priority. An unattributed sound
participates in the tag limit without sharing an owner with other such cues.
Priority suppression is reported separately from playback failure. The
[multiplayer pairing logic](../include/halo2/multiplayer_sound_route_tu15.hpp)
consumes an opposite-producer copy after intentional rejection. A failed
submission still permits fallback.

## Comparisons

The [offline replay](../build/test-results/tu15-sound-wiring-20261212/voice-priority.json)
ran the unmodified x86 chooser in Unicorn against controlled source,
definition, class and static-slot tables. It matched the C++ slot, reason
and resulting location type for **1,043 of 1,043 cases**. Those include
19 named examples and 1,024 seeded cases. A separate pass matched all 42
distance results bit for bit. The receipt includes the replay program,
hashes and inputs for the named examples. These are controlled scheduler
inputs, without any Xbox device playback.

The [metadata inventory](../build/test-results/tu15-sound-wiring-20261212/voice-metadata.json)
compares Xbox Lockout with imported MCC shared data. The 1,270 common
Classic paths have the same class indices. All nine promotion-owning
paths match by name. Raw MCC stores its remastered index at sound offset
4, so the unconverted path resolves the sound's own gestalt and reads its
codec row. Converted metadata already carries the encoding at offset 4.
The 480 matched paths with different encoding are class 50 announcer
lines. Their separate announcer queue is outside this change.

## Which class differences reach live requests?

Seven rows differed between raw MCC shared data and Xbox Lockout in the
inspected fields. The [Xbox map census](../build/test-results/tu15-sound-wiring-20261212/voice-class-xbox.json)
covers 39 banks, including the revised Tombstone and Desolation. At
`47C7A8` the original executable has empty names for indices 15, 16, 17,
39, 40 and 41. None has a resident Xbox sound user. The [production
conversion probe](../build/test-results/tu15-sound-wiring-20261212/voice-class-publication.json)
also found zero Classic sound users of those six rows across all 40
converted MCC scenarios. The menu did not qualify for this gameplay
publication and is excluded. The six unused rows remain unchanged.

Class 29 is `device_stationary`. The original retail banks allow four
instances per sound with one per owner. All eleven DLC banks instead allow
two per owner. Both groups use a minimum age of 100 ms and priority 1.
The stock MCC class conversion starts at four/two and publishes four/one
for every scenario. This class has 189 Classic sound references counted
across the 40 converted scenarios, including repeated shared tags.

The chooser uses the DLC owner limit only for converted stock metadata
with the exact class index, limits, age, flags, priority and matching
scenario tag, header path and extent. Custom or preserved MCC authoring
and unconverted data keep their own class fields. No class bank is rewritten.
The [metadata check](../build/test-results/tu15-sound-wiring-20261212/voice-dlc-profile.json)
compared this condition on all eleven DLC maps, Ascension and Lockout.
All 13 matched the original owner cap. A [second x86 replay](../build/test-results/tu15-sound-wiring-20261212/voice-class-29-oracle.json)
used their actual 92-byte class rows with controlled source slots and
matched the expected slot and reason in 52 cases.

## Playback tests

The [direct compiler and link receipt](../build/test-results/tu15-sound-wiring-20261212/voice-link.json)
records five passing runs of the focused executable, using a private
build and read-only dependencies from a concurrent build. The modes were
`--owner-preflight`, `--mcc`, `--radio-lockout`, `--radio-delta` and
`--radio-campaign`. This first pass predates the positional presentation
and DLC changes. The executable, objects and scratch files were removed.

The [regression tests](../tests/multiplayer_audio_continuation_tests.cpp)
include asset-free slot checks in `native_audio_core_owner_preflight`.
`native_mcc_audio_core_enrollment` exercises the raw and converted MCC
paths on Lockout. It fills all 36 mono slots with five class 20 animation
tags, challenges them with a closer class 13 impact, then submits a class 1
Warthog explosion. It checks the displaced voice identity, the failure
path if a packet observer throws, shared pressure across both producers,
owner limits and same-time suppression. When the prepared directory also
contains Turf, the test uses its Scarab piston stop to check the second
owner slot against the one-slot retail control on Lockout.

The [updated focused run](../build/test-results/tu15-sound-wiring-20261212/voice-dlc-link.json)
passed `--owner-preflight`, `--mcc` and `--radio-lockout` with the new
presentation route and the DLC correction. A private negative control
removed only the chooser's class 29 override. The same `--mcc` run then
failed on Turf's second owner slot. Both executables and all link objects
were removed after the comparison.

Run target `multiplayer_audio_continuation_tests` through
`tools/run_tests.py` with `HALO2_MCC_CORE_AUDIO_TEST_MAP` set to an
absolute prepared MCC Lockout path. Include
`native_mcc_lockout_radio_companions` to cover existing companion ownership.

## Remaining scope

- Static admission covers ordinary `source_impulse` calls and the multiplayer
  `present_world_impulse` fallback. Script clocks, loop controllers, ambient
  beds, the announcer and other high-level playback calls retain their
  existing owners. They do not all compete for these slots.
- The mixer uses its 48 kHz presentation clock and nearest available listener.
  The original uses a scheduler millisecond value and an assigned listener.
  Multi-listener assignment, cache-ready delays, paused timing, the complete
  device allocator and physical speaker output need live comparisons.
- Live promotion counters and cooldowns are missing on this path. Sounds
  with a promotion table and MCC-only encoding 3 continue through the existing
  PCM route. The chooser tests supply explicit promotion levels.
- Equal non-null object handles and callback identities are supported. The
  original callback can also equate distinct objects. That owner comparison
  and the cross-encoding exclusive release side effects need independent
  runtime witnesses.
- Native replacement retires old PCM after successful packet publication.
  This preserves the incumbent if output preparation fails. The Xbox
  scheduler releases its source before assigning the replacement.
