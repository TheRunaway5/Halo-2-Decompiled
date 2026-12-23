# Multiplayer announcer and respawn sounds, December 14

## Reproduction and fix

On prepared MCC Lockout, a two-player Slayer death produced the same
respawn timing with and without the menu's audio callback. The direct
launch selected all four sounds. With the callback present, the runtime
skipped the event consumer and delivered zero. The menu had its own
limited start and end announcements. Its volume update callback was
also being used to decide whether to skip the entire engine event list
for modes other than CTF and Assault.

The [menu](../src/ui/vista/native_vista_flow.cpp) and
[gameplay runtime](../src/gameplay/multiplayer/multiplayer_runtime.cpp)
now agree on which queue owns the match. Stock MCC matches use the
original engine events for activation, score changes, respawn and the
ending. The older queue is still available for legacy Slayer and King.
Each delivery checks the player's full identity at dispatch against the
connected player occupying that slot at receipt. Joined players can
receive their own activation without replaying old broadcasts.

The restored event path also exposed two submissions for one Beaver Creek
teleporter activation. When general event 22 successfully submits the
matching sound for the same player, the runtime consumes the matching
traversal notification. If the event is missing or submission fails,
the existing traversal playback remains available.

## Original timing and assets

The [Xbox timer trace](../build/test-results/tu15-respawn-network-20261214/timing-x86.json)
tested all 150 positive timer values through the admitted branch at
`1607DC`–`160845` of TU1.5. At 30 Hz, the checks use the remaining
ticks before decrement. The scoreboard does not generate these sounds.

| Ticks left | General event | Classic sound under `sound\game_sfx\multiplayer` |
|---|---|---|
| 90, 60, 30 | 20 | `countdown_for_respawn` |
| 1 | 21 | `player_respawn` |

Both cues are immediate and target the respawning player. The spoken
lines use the announcer queue. In the controlled activation case the
first line starts on update 63, consistent with the
[Xbox delay trace](../build/test-results/tu15-announcer-playback-20261214/activation-delay.json).

The [Lockout response audit](../build/test-results/tu15-announcer-playback-20261214/summary.json)
matched all 167 Xbox response rows against the 168 MCC rows. Controlled
English recipients exercised 60 spoken lines and seven distinct immediate
sounds through decoded PCM and retirement. Two notices share one more
sound, `secondary_message`. Its authored gain of −64 dB falls at the
[Xbox rejection boundary](../build/test-results/tu15-announcer-playback-20261214/gain-threshold.json).
The respawn sounds clear that boundary. No replacement sample, gain
override or installed map edit was needed.

## Regression checks

- [Menu match](../build/test-results/tu15-announcer-scoreboard-20261214/verify-menu-latest.json)
  followed two controllers through the lobby, a declared credited death,
  a new unit and the match ending. SDL received Slayer, Lost the Lead,
  Gained the Lead, three countdown cues, one respawn and Game Over.
- [Dedicated UDP test](../tests/multiplayer_respawn_sound_network_tu15_tests.cpp)
  uses a muted host, a two-view client and a second client. It sets the
  respawn option to five seconds and invokes the death handler with
  declared participants. Ordinary engine ticks produce the events. One
  update is withheld at 90 ticks. The next snapshot recovers the first
  beep. The test checks the target, rejects other listeners, mixes at
  48 kHz and checks completion. It exercises the native response consumer
  directly after UDP receipt. Slayer, Team Slayer, Oddball, King, Multi
  Flag CTF, Multi Bomb, 3 Plots and 2 on 1 each played their own mode
  line once and all four respawn cues. Every case received the event
  from tick 66 at tick 68, then the events from 96, 126 and 155 on the
  following updates.
- [Rendered teleporter test](../build/test-results/tu15-announcer-scoreboard-20261214/verify-tele-latest.json)
  moved a stock player to the authored entrance. One original request
  yielded one event selection and one SDL submission.
- The [local](../build/test-results/tu15-announcer-scoreboard-20261214/verify-host.json)
  and [joined](../build/test-results/tu15-announcer-scoreboard-20261214/verify-lan-latest.json)
  rendered Lockout tests each submitted one Slayer line. The final joined
  run delivered all 13 firing cues, a reload and ambient sound and ended
  with an authenticated leave. An [earlier run](../build/test-results/tu15-announcer-scoreboard-20261214/verify-lan-final.json)
  recorded an idle timeout during initial presentation setup. It delivered
  the line but the host received no firing input. The final passing run had
  a longest loading interval of 3.15 seconds between progress calls.
  The intermittent timeout remains open. No timeout or assertion changed.
- [Announcer continuation tests](../tests/native_mcc_announcer_continuation_tests.cpp)
  include concurrent world audio, an announcer line and a countdown beep
  on SDL dummy callbacks. The reference comparison covers 375 recipient
  cases, 72 choice, language and delay cases and 36 queue and recent-event
  cases.
- The [world sound checks](TU15_JOINED_AUDIO_20261212.md) were repeated
  with the local libraries. Across eleven UDP scenarios all 46 grenade
  requests arrived, including 24 bounces. Warthog, Ghost, fusion coil,
  gas container and power module produced 12 original requests. The
  recipient played 11 and the [Ghost trace](../build/test-results/tu15-announcer-scoreboard-20261214/verify-ghost.json)
  recorded a same-time rejection for one repeated `cov_damage_small`.
  The priority, radio companion and routing tests passed. The
  [Classic lookup test](../build/test-results/tu15-announcer-scoreboard-20261214/verify-classic.json)
  checked 41 map files, excluding the two shared caches. It found the
  expected 34 Phantom flyby, two Sentinel flyby and two impact references.

To repeat the focused CTest checks, set `maps` to an absolute prepared
MCC map directory containing Lockout, Beaver Creek and the main menu.
The rendered tests require a working Vulkan driver and display or Xvfb.

```sh
python3 tools/run_tests.py \
  --cmake-arg="-DHALO2_MCC_WORLD_AUDIO_MAPS=$maps" \
  --cmake-arg="-DHALO2_MCC_CORE_AUDIO_TEST_MAP=$maps/lockout.map" \
  --cmake-arg="-DHALO2_MCC_ONLINE_PRESENTATION_MAP=$maps/lockout.map" \
  --cmake-arg="-DHALO2_MCC_TELEPORTER_MAP=$maps/beavercreek.map" \
  --cmake-arg="-DHALO2_MCC_MULTIPLAYER_ENGINE_MAP=$maps/lockout.map" \
  --target objective_audio_tu15_tests --target native_mcc_announcer_continuation_tests \
  --target native_vista_flow_tests --target multiplayer_respawn_sound_network_tu15_tests \
  --target multiplayer_audio_runtime_tests --target teleporter_runtime_tu15_tests \
  --filter '^(original_objective_audio_tu15|native_mcc_announcer_(continuation|local|joined)|multiplayer_session_announcer_tu15|multiplayer_respawn_sound_network_tu15_.*|native_mcc_teleporter_session_audio)$'
```

## Scope

The [local test reports](../build/test-results/tu15-announcer-scoreboard-20261214/)
record the scratch commands, binary hashes and results. The full
multiplayer test build was interrupted. Focused runs compiled the changed
runtime and menu sources against local libraries in disposable storage.
The launcher selection and installed assets were preserved. These tests
cover software mixing and SDL delivery. Physical speaker output, WAN
delivery, all locales and whole-game Xbox mixer parity remain open.
