# Theater Mode

Start a stock campaign mission or a local multiplayer game from the Halo 2 Forever menu. When you finish or quit the session, open **Theater Mode** between **Mods** and **Exit Game**. Pick a film and press Enter or A. The browser uses the Halo 2 map chooser, map previews and button prompts. It lists the newest recording first and keeps your selection when you return.

During playback, the panel shows your position, the film length, speed, selected player and camera. Short, faint ticks mark ten-second boundaries. Taller ticks show saved checkpoints. A blue line below the timeline starts at the oldest recent checkpoint. Controls still work when the panel is hidden. Playback pauses at the end.

| Action | Keyboard and mouse | Controller |
| --- | --- | --- |
| Pause or resume at normal speed, replay at the end | Space | A |
| Previous or next checkpoint, or advance ten seconds into unwatched footage | Left or Right | D-pad left or right |
| Change speed from ¼× to 4× | Down or Up | D-pad down or up |
| Variable speed in player or follow view, pause on release | | Right trigger |
| Advance one simulation tick and pause | Period | |
| Replay from the beginning | Home | |
| Cycle player, follow and orbit views | V | Press right stick |
| Fly from the current camera or return to follow | C | Y |
| Follow previous or next local player | [ or ] | LB or RB |
| Aim the orbit or flying camera | Mouse, click the window to capture | Right stick |
| Change camera distance | Mouse wheel | Triggers in orbit view |
| Fly and change altitude | WASD and Q/E, hold left Shift for boost | Left stick and triggers |
| Show or hide player HUD in player view | H | Back |
| Show or hide Theater controls | Tab | Start |
| Begin a clip, press again to save | R | X |
| Discard the active clip | Backspace | |
| Save a permanent copy of the current film | F5 | |
| Take a screenshot with HUD and controls hidden | F12 | Press left stick |
| Return to the browser | Escape | B |

## Seeking

Theater saves the world at the start of a film or clip and every ten seconds of playback when the simulation can be safely paused between frames. The position counts recorded commands, so an in-game campaign revert does not confuse the film clock or overwrite the mission's own save.

* **Left** jumps to the closest checkpoint at or before your position. Press it on a checkpoint or within one second of restoring one to move back another checkpoint.
* **Right** jumps to the next saved checkpoint. Beyond the last checkpoint, it simulates to the next ten-second boundary or the end of the film. Skips preserve pause. **Home** replays from the start at normal speed.
* Opening a clip for the first time plays through its setup commands. Replaying it during the same viewing can restore the clip's first frame directly.

Theater keeps up to 16 checkpoints per open world. Six recent slots rotate as you watch. The others cover the length of the film at intervals of roughly one ninth of its duration. Older skips can cover more than ten seconds. Halo 2 Forever also limits estimated retained checkpoint data to 2 GiB. Large maps may retain fewer points. Native snapshots can use private temporary storage.

If a frame still needs a cinematic capture, Theater can skip that checkpoint. If no usable earlier checkpoint exists or a restore fails, it reloads the map and replays the necessary commands. Closing the film releases the checkpoints. Your existing films and clips need no conversion.

## Films and clips

Automatic recordings rotate after 25 films and stop at two hours per film. Each campaign map and level restart starts a new film. Use **F5** before a recent recording rotates out. Saved films and clips stay in the library until you remove their files. A clip records camera changes as you watch. Reopening the clip plays that camera track. Change camera or subject to take control yourself. Split-screen films keep their original viewport layout.

Films are stored under the SDL preference directory for `Halo2Native/Halo2`, in `theater/`. On Linux this is normally `~/.local/share/Halo2Native/Halo2/theater/`, or under `$XDG_DATA_HOME` when set. The test runner redirects all film output to its private scratch directory.

| Location under `theater/` | Contents |
| --- | --- |
| `recent/auto-*.h2film` | Rotating recordings |
| `saved-*.h2film` | Saved films and clips |
| `screenshots/*.ppm` | Full-resolution stills |

Files include map and match settings, local player profiles when supplied, initial seeds and one command per local player per simulation tick. A clip includes the earlier commands needed to reconstruct its starting state. **Treat clips as containing the earlier gameplay and local profile data** if you copy a file. The film writer uses a hard link to publish each completed file without overwriting an existing recording. The destination must support hard links.

## Scope and playback accuracy

- This version records menu-started stock MCC campaign and local multiplayer. Network play, Workshop scenarios, headless runs and finite capture jobs are excluded. The library is local to this installation's user account.
- Use matching Halo 2 Forever builds, maps and settings. The film depends on the installed map and engine. The reader validates the film header and compressed stream, but changes in simulation behavior, timing or content can cause drift. Audio choices and effects can vary. A crash before the session closes can lose that recording.
- The [Halo 3 Theater analysis](THEATER_HALO3_REFERENCE.md) guided the controls, camera, clip and skip behavior. Halo 2 Forever records its own `.h2film` format. Halo 3 and MCC `.film` files cannot be opened here.
- The first trip through unwatched footage still depends on how quickly the map can simulate and render. A restore resets active audio output. A sound already in progress may not resume at the same sample.

## Tests

Run the storage and transport tests from the source root.

```sh
python3 tools/run_tests.py --target theater_film_tests --target theater_playback_tests \
  --filter '^theater_(film_storage|playback_controls)$'
```

For the local gameplay test use the full path to an imported MCC Lockout map. The renderer requires Vulkan and a working display. CTest uses Xvfb when available.

```sh
python3 tools/run_tests.py --target theater_runtime_tests --filter '^theater_local_multiplayer$' \
  --cmake-arg=-DHALO2_THEATER_TEST_MAP=/absolute/path/to/h2_maps_win64_dx11/lockout.map
```
