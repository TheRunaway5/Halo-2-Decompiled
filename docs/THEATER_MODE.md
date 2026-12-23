# Theater Mode

Choose **Theater Mode** between **Mods** and **Exit Game**. Open **Recent Films** for automatic recordings or browse by mode, saved films, clips and screenshots. Select a film to open its lobby, then choose **Start Film**. Use **Save Film** or Y on a recent recording to keep a permanent copy. The lobby and gallery offer rename, description and delete actions. A delete confirmation starts on Cancel.

The top-center timeline shows the elapsed time below the moving pointer and the film length at the right. Click the meter to seek. Short ticks mark ten-second boundaries. Taller ticks show saved checkpoints. A blue line along the bottom starts at the oldest recent checkpoint. The orange line marks a clip.

The lower-right pad shows **Screenshot, Record, Skip Backward, Play/Pause, Skip Forward and Eject**. Recording changes Record to Stop. Preview puts End Preview in that slot. Playback pauses at the end and Play becomes Replay. The pad shows your camera, the selected player and their recorded name when available.

Press **Enter** or **Start** to focus the pad. Move left or right to choose a button. While focused, press up or down to switch between **Film** and **More**, or click the page name. More has Change Camera, Advance One Frame, Speed, Restart Film, Save Film and Settings. Watch Party viewers have a separate row for screenshots, camera, HUD, settings, help and leaving. The direct shortcuts below work when the pad is unfocused or hidden.

| Action | Keyboard and mouse | Controller |
| --- | --- | --- |
| Pause or resume at normal speed, replay at the end | Space | A |
| Previous or next checkpoint, or advance ten seconds into unwatched footage | Left or Right | D-pad left or right |
| Change speed from ¼× to 4× | Down or Up | D-pad down or up |
| Variable speed in player or follow view, pause on release | | Right trigger |
| Advance one simulation tick and pause | Period | |
| Replay from the beginning | Home | |
| Cycle player, follow and orbit views | V | Press right stick |
| Fly or reattach to an eligible player in view | C | Y |
| Follow previous or next player | [ or ] | LB or RB |
| Aim the orbit or flying camera | Mouse, click the window to capture | Right stick |
| Change camera distance | Mouse wheel | Triggers in orbit view |
| Fly and change altitude | WASD and Q/E, hold left Shift for boost | Left stick and triggers |
| Show or hide player HUD in player view | H | Back |
| Show or hide Theater controls | Tab | Start |
| Focus the control pad and select a button | Enter, arrows and Enter or click | Start, D-pad and A |
| Open camera settings and help | F1 | Start, then More → Settings |
| Change flight speed | + or − | Settings |
| Boost or pan at fixed height | Hold Shift or Ctrl, P toggles pan | Hold LB or RB |
| Begin a clip, press again to review | R | X |
| Discard the active clip | Backspace | |
| Save a permanent copy of the current film | F5 | |
| Take a screenshot with HUD and controls hidden | F12 | Press left stick |
| Eject and confirm | Escape, Enter | B, A |

## Seeking

Theater saves the world at the start of a film or clip and every ten seconds of playback when the simulation can be safely paused between frames. The position counts recorded commands, so an in-game campaign revert does not confuse the film clock or overwrite the mission's own save.

* **Left** jumps to the closest checkpoint at or before your position. Press it on a checkpoint or within one second of restoring one to move back another checkpoint.
* **Right** jumps to the next saved checkpoint. Beyond the last checkpoint, it simulates to the next ten-second boundary or the end of the film. Skips preserve pause. **Home** replays from the start at normal speed.
* Network clips begin with a complete snapshot. Local multiplayer clips can open from an embedded native checkpoint on the installation that saved them. If authentication or restoration fails, playback runs the setup commands. Campaign checkpoints belong to one live simulation, so reopening a campaign clip runs its setup commands too.

Theater keeps up to 16 checkpoints per open world. Six recent slots rotate as you watch. The others cover the length of the film at intervals of roughly one ninth of its duration. Older skips can cover more than ten seconds. Halo 2 Forever also limits estimated retained checkpoint data to 2 GiB. Large maps may retain fewer points. Native snapshots can use private temporary storage.

If a frame still needs a cinematic capture, Theater can skip that checkpoint. If no usable earlier checkpoint exists or a restore fails, it reloads the map and replays the necessary commands. Closing the film releases the checkpoints. Your existing films and clips need no conversion.

## Films and clips

Recent Films holds up to 25 recordings. Each campaign map and level restart starts a new film. A local film stops at two hours. Network recordings start another file at the time or 512 MiB timeline limit. The full-screen viewer follows one selected player even for split-screen games. During a network gap it holds the last accepted state until another update arrives.

Stop a take to **Save**, **Preview** or **Discard**. Theater keeps the take's starting checkpoint available for Preview, even when the recent checkpoints rotate. If a cinematic prevents that capture, Preview uses the closest earlier checkpoint and replays the remaining commands. Preview plays the camera moves you recorded. A saved clip replays them until you change cameras or subjects. In follow view, moving the look control enters orbit. Settings include camera transitions, distance, look sensitivity, flight speed and boost.

Take a still to freeze the view and choose **Save** or **Discard**. On supported Vulkan surfaces up to 1920 × 1080, Theater requests a frame twice the width and height and reads it before downsampling. Other surfaces use display resolution. The gallery also reads older PPM stills.

Films are stored under the SDL preference directory for `Halo2Native/Halo2`, in `theater/`. On Linux this is normally `~/.local/share/Halo2Native/Halo2/theater/`, or under `$XDG_DATA_HOME` when set. The test runner redirects all film output to its private scratch directory.

| Location under `theater/` | Contents |
| --- | --- |
| `recent/auto-*.h2film` | Rotating recordings |
| `saved-*.h2film` | Saved films and clips |
| `screenshots/shot-*.png` | Lossless stills |
| `*.info` next to a file | Custom name and description |

Local films include map and match settings, local player profiles when supplied, initial seeds and one command per player per simulation tick. Local clips retain setup commands. Network films contain completed host updates or snapshots accepted by that client. They can include other players' names and match information. **Treat clips as containing the earlier gameplay and local profile data** if you copy a file. The film writer uses a hard link to publish each completed file without overwriting an existing recording. The destination must support hard links.

## File Share and watch parties

Sign in through Multiplayer → ONLINE. These features require a server running the matching Theater service. Use **Upload to File Share** to publish a film, clip or screenshot to other signed-in players. **File Share** offers download, friend recommendations and removal of your own uploads. A star marks a recommendation. Each transfer is limited to 64 MiB. The server allows up to 12 files and 256 MiB per account, including active screenings. Downloads require the same game content as local films.

To watch together, sign in to ONLINE and return to Theater Mode.

1. The party leader chooses **Host Watch Party** in a film lobby, confirms the private upload, then selects **Invite Friend**. Hosting creates an ONLINE party if needed.
2. Each viewer accepts the ONLINE invitation (**F9** on keyboard) and selects **Theater Mode → Watch Party → Join Screening**. You can accept the invitation while on that screen.
3. Once the viewers appear in the lobby, the host chooses **Start Film**. The host controls playback. Viewers can change cameras, take screenshots or leave. A pause or rewind from the host replaces any earlier catch-up target. Clients may briefly differ while loading or seeking.

Hosting doesn't publish the film to File Share. The game strips the optional private native checkpoint from both kinds of upload.

Viewers download a temporary copy for playback. Leaving removes that copy. Ending a screening removes its private file from the service. If the host loses the connection, private access expires after 90 seconds. The [matchmaking service guide](../rust/matchmaking_service/README.md) covers server setup and storage limits.

## Scope and playback accuracy

- The recorder handles menu-started stock MCC solo campaign, local multiplayer, System Link and ONLINE sessions. Workshop scenarios, headless servers and finite capture jobs are excluded. The campaign launcher currently starts one player. A split-screen multiplayer film keeps commands for every recorded local player.
- Network films play offline. A joining player's recording begins when that client receives the match state. First-person hands and animations are available only for subjects whose pose data was recorded.
- Use matching Halo 2 Forever builds, maps and settings. The film depends on the installed map and engine. The reader validates the film header and compressed stream, but changes in simulation behavior, timing or content can cause drift. Audio choices and effects can vary. A crash before the session closes can lose that recording.
- The [Halo 3 Theater analysis](THEATER_HALO3_REFERENCE.md) guided the controls, camera, clip and skip behavior. Halo 2 Forever records its own `.h2film` format. Halo 3 and MCC `.film` files cannot be opened here.
- The first trip through unwatched footage still depends on how quickly the map can simulate and render. A restore resets active audio output. A sound already in progress may not resume at the same sample.

## Tests

Run the storage and transport tests from the source root.

```sh
python3 tools/run_tests.py --target theater_film_tests --target theater_playback_tests \
  --filter '^theater_(film_storage|playback_controls)$'
```

For the gameplay tests use the full path to an imported MCC Lockout map. The renderer requires Vulkan and a working display. CTest uses Xvfb when available. On Linux the System Link test uses two processes over loopback, compares matching ticks in their recordings, then opens the client's film offline.

```sh
python3 tools/run_tests.py --target theater_runtime_tests --filter '^theater_(local_multiplayer|system_link)$' \
  --cmake-arg=-DHALO2_THEATER_TEST_MAP=/absolute/path/to/h2_maps_win64_dx11/lockout.map
```

The local test checks the submitted picture after the map fade at 640 × 480.
It samples the record icon, active playback icon and timeline during pause and
again while recording. It also opens More after an in-place checkpoint restore.
For the widescreen pass, run the same test executable with `--wide` in an
active `tools/run_test.py` scratch directory after building with
`tools/run_tests.py --build-worker`. This switches the pad check to
1280 × 720 and sends a controller Start event to exercise the button prompts.
All frame captures stay in scratch.

The account test uses a local sign-in callback and a simulated HTTP service. It exercises File Share and two independent playback clients without contacting a public server.

```sh
python3 tools/run_tests.py --target online_account_tests --filter '^online_account_client$'
```

### Two graphical clients on Linux

The pair tests launch two full game processes. Each has a private Xvfb display, session bus, keyring and film library. The drivers populate a throwaway SQLite database with test accounts and point both games at a local instance of the Rust matchmaking service. The tests use direct UDP, X11 with XTest, Mesa lavapipe, `xauth`, D-Bus, `gnome-keyring-daemon` and `secret-tool`. They require the imported maps and the normal build dependencies, including cached Rust crates. Use a short checkout path so the private keyring sockets fit the Linux pathname limit.

From the project root, set `MAPS` to the directory containing `lockout.map` and `01a_tutorial.map`. This runs a two-player ONLINE match, checks the two recordings against each other and screens the host recording with a new pair of clients.

```sh
export MAPS=/absolute/path/to/halo2/h2_maps_win64_dx11
python3 tools/run_test.py --scratch-root "$PWD/.local/test-scratch" -- bash -ec '
  s="$HALO2_TEST_SCRATCH"
  (cd rust/matchmaking_service && cargo build --locked --offline --target-dir "$s/server")
  python3 tools/run_tests.py --build-worker --build-only --jobs 8 \
    --output "$s/reports" --target halo2_native --target theater_runtime_tests \
    --target theater_film_tests --cmake-arg=-DHALO2_STAGE_BUILD_OUTPUT=OFF
  python3 tools/theater/watch_pair.py --game "$s/build/halo2_native" --maps "$MAPS" \
    --server "$s/server/debug/halo2-matchmaking-service" --reader "$s/build/theater_runtime_tests"
'
```

Add `--screen-client` to the Watch Party command to record a longer ONLINE match and screen the joining player's recording. This variant switches the guest to the other player, then checks an initial skip and a cached restore at ten seconds.

For a solo campaign screening, replace `--reader "$s/build/theater_runtime_tests"` with `--fixture "$s/build/theater_film_tests"`. Use that same fixture with `tools/theater/share_pair.py` for File Share. To check ONLINE recording alone, use `tools/theater/online_pair.py` with the original `--reader` argument.
