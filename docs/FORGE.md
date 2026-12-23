# Forge in Halo 2 Forever

Forge builds variants on top of stock Halo 2 multiplayer maps. You can
edit locally or join a Forge playlist on a compatible ONLINE service.
The editor runs inside the native game. It uses the port's own pieces,
Halo 2's UI font and the installed Halo 2 map. You don't need Reach to use it.

## The Monitor

In edit mode you look through the Monitor's eye. Other editors and players
see the floating Monitor wherever you fly, facing the direction you look.
Press **F1** or **D-pad Up** to play as your usual Spartan or Elite. Press
it again to return to the Monitor. This leaves your profile selection intact.

The crosshair stays centered while you fly or zoom. The ring tapers
toward the top and opens at the bottom. Its center icon tells you what
you can do, even if the colors are hard to distinguish.

| Crosshair | Action |
| --- | --- |
| Blue ring with a pale dot | Aim at a piece or open the palette. |
| Green open hand | Grab the target or open its properties. |
| Amber fist | Move the held piece, then place or cancel it. |
| Red barred circle | The requested action was unavailable. Check the message on screen. |

Each computer loads the Monitor's model and materials from its installed
Halo 2 campaign content. A multiplayer-only install without a compatible
campaign map can still edit, but won't show the other editors' Monitors.

## The Forge interface

The prompts above the budget change as you aim at or hold an object.
The slot, placement count, physics setting, grid and snap are on the left.
An asterisk marks a change you haven't saved.

* **Place Object** opens on the right with **X** over empty space. Select a
  category, then a piece. The price and the number you can still place
  appear beside each building piece and gameplay marker.
* **Object Options** opens the target's properties with **X**. Use the arrows
  on a setting to change it. Long menus scroll through eight visible rows.
  The description below the list follows the highlighted row.
* **Special Tools** opens with **Tab** or **Start**. Save a variant, choose
  where to playtest, adjust snapping, or change the default physics here.

## Build a first layout

1. Sign in locally and choose **Forge** from the home screen. Select a map,
   an empty slot and **Create Variant**.
2. Aim at an open area. Press **X** and select **Blocks and platforms**
   and **Large platform**. Use the wheel to move it closer or farther,
   then click to place it.
3. Aim away from the platform and open **X > Gameplay > Respawn point**.
   Line it up on the platform. Give it enough space for a standing player.
   **Insert** opens the palette directly even when aiming at a piece.
4. Press **F1** to test the map on foot. Press it again to resume editing.
   **Tab > Test here** starts near the monitor's position. If the position
   is blocked, the game tries your respawn points, then keeps the player
   where they were.
5. **F5** saves the current slot. Choose **Tab > Leave Forge** to return to
   the slot list. You can save before leaving or discard unsaved changes.
   Closing the application directly does not save.
6. Reopen the slot for **Edit Variant**, **Play Solo** or **Split Screen**.
   Local play uses Slayer. Split screen uses the regular local profile and
   controller sign-in screen for up to four players.

## Build or play together online

1. Each player signs in through **Multiplayer > ONLINE > Optimatch**.
   Use one local player per computer when editing. Both players need the
   same base map and compatible builds of the game.
2. Choose **Forge Headlong** or **Forge Lockout** to edit together. For
   Slayer on a layout, select **Play Headlong** or **Play Lockout**.
   These are the names in the example service catalog. Other services
   can offer different maps.
3. Each player chooses a local slot. The service selects the host. Only
   the host's slot supplies the starting layout. An empty host slot starts
   with the original map. Players joining the host can use different slot
   numbers and do not need a copy of the layout.
4. Check the slot in the lobby. The party leader can use **Game Setup**
   to choose the playlist again. Start the game through the regular ONLINE
   countdown. When matching from separate parties, each leader starts their
   own search for the same playlist.
5. In an editing session, press **F5** to save a copy in the slot you chose.
   Saving replaces that local slot. Use an empty slot to keep an existing
   variant. Joining an editor or playing a variant never writes a save.

The host publishes the starting layout before play begins. You can move
a held piece privately until you place it. **Sending edit** indicates a
change awaiting host acceptance. Wait for the same revision number on
both displays before saving identical copies. Saving during that wait
captures your current local layout.

If two editors change the same revision, the host accepts one layout.
The other editor sees the shared result and can repeat the edit. A remote
change also cancels an unfinished grab and clears local undo history so
Undo cannot remove another player's work. Switching to player mode affects
your own character. Other players keep playing or editing.

### Service setup

The [example Forge catalog](../multiplayer/master_server/examples/matchmaking-forge.json)
provides an editing playlist and a Slayer playlist for each of Headlong
and Lockout. All four use unranked, two-player matches over the direct
ONLINE transport. Pass the file to the Rust service using
`--matchmaking-catalog multiplayer/master_server/examples/matchmaking-forge.json`
or add its playlist entries to a private catalog. Existing services must
publish Forge playlists before players can select them in Optimatch.

For another map, use `forge-<map>` for editing and `forge-play-<map>` for
playing. Replace `<map>` with the stock cache filename without `.map`, such
as `ascension`. Use the same map for every game in that playlist. Keep
`ranked` and `quickmatch` false. The client checks the playlist ID,
revision and map at launch. Ordinary matchmaking does not select a Forge
slot through Quickmatch.

## Controls

| Action | Keyboard and mouse | Controller |
| --- | --- | --- |
| Look and fly | Mouse and WASD | Right and left sticks |
| Rise or descend | E or Q | RB or LB |
| Boost or move slowly | Hold Shift or Ctrl | Hold LT or click and hold left stick |
| Toggle zoom | F | Right stick click |
| Create or inspect a targeted piece | X | X |
| Open the palette while targeting a piece | Insert or Shift+X | Start > Create object |
| Choose a vehicle or prop template | Left/Right or click the arrows | D-pad Left/Right |
| Change the template map for new copies | Source map > Left/Right | Source map > D-pad Left/Right |
| Grab or place | Left click or Enter | A |
| Change held distance | Wheel | RT and left stick up/down |
| Rotate a held piece | Right drag or Left/Right arrows | RT and right stick left/right |
| Cycle yaw, pitch and roll while holding | Space | D-pad Down |
| Duplicate a targeted piece | C | D-pad Down when free |
| Reset orientation | R | D-pad Right |
| Change physics for the selected object | X > Physics, then Left/Right | X > Physics, then D-pad Left/Right |
| Allow a building piece to break | X > Breakable, then Enter | X > Breakable, then A |
| Choose physics for future objects | Tab > Default physics | Start > Default physics |
| Change color or teleporter channel | V | D-pad Left |
| Delete a piece or restore a map object's original spawn | Delete | Y |
| Toggle player and monitor modes | F1 | D-pad Up |
| Save to the current slot | F5 | Back |
| Open tools | Tab | Start |
| Cancel a grab, close a menu, or open tools | Esc | B |
| Select, adjust and confirm | Up/Down, Left/Right, Enter | D-pad and A |
| Undo and redo | Ctrl+Z and Ctrl+Y | Tools |
| Cycle rotation snap or position grid | T or G | Tools |

The asterisk by the slot signals an edit. A grab, all its movements and the
drop count as one undo step. Up to 64 edits can be undone in this session.
Saving or playtesting places the piece in hand.

**X** on a piece opens properties. Adjust X, Y and Z in tenths of a world
unit and pitch, yaw and roll in degrees. **Rotation snap** supports Off,
90, 45, 30, 15 and 5 degrees. **Position grid** supports Off, 1/16, 1/8,
1/4, 1/2 and one world unit.

## Physics

Press **X** on a building piece, vehicle or prop and adjust **Physics**.
Each object keeps its own setting when you save or share the layout.

| Mode | While you move the object | After placement |
| --- | --- | --- |
| Normal | Stops at solid surfaces | Can move under gravity and on contact |
| Fixed | Stops at solid surfaces | Stays anchored and solid |
| Phased | Can overlap other geometry | Stays anchored and solid |

Drop a Normal platform above a floor to let it settle. Once it rests,
it stays put while supported. A Normal block or cargo crate can still
be pushed. Removing the support lets a piece fall again. Vehicles and
props use Halo 2's object physics in Normal. Fixed and Phased keep
their placed pose by correcting drift on simulation ticks.

**Tools > Default physics** sets the mode for future objects. **Auto**
starts building pieces in Fixed and vehicles and props in Normal. The
setting also applies when placing a map object's first marker. Moving a
marker again or duplicating an object keeps its current mode. Gameplay
markers such as respawn points and lifts retain their trigger behavior.

The editor checks the path from the previous hand position to the new
one. It uses an oriented box around a carried building piece and a
bounding sphere for a vehicle or prop when the map provides one. Those
bounds can stop irregular shapes short of a surface. Switch to Phased
for an intentional overlap, then check the result in player mode.

Grab a moving building piece where you see it. Until you place it again,
saving preserves the starting position and rotation from the layout.
Vehicle and prop markers always indicate the starting pose. A layout
can contain up to 32 Normal building pieces.

### Breakable pieces

Press **X** on a building piece and switch **Breakable** to **On**.
You can also do this while holding the piece, before placing it.
This option is off by default and works with Normal, Fixed and Phased
physics. A layout can have up to 64 breakable pieces. Duplicating one
creates another breakable piece with its own identity.

One damaging explosion can break a directly exposed piece within its
range. The piece disappears from player view and stops blocking movement.
An unmarked Normal piece can slide or tumble. Fixed and Phased pieces stay
anchored unless they break. Solid cover can shield a piece.

In an online game the host resolves the explosion for everyone, including
when a guest caused it. Switch to the monitor to select a broken piece at
its saved position. Reposition it or switch off **Breakable** to restore
it. **Delete** removes it from the layout and refunds its credits. Loading
the saved layout starts with all pieces intact. Vehicles and props retain
their own Halo 2 damage behavior.

## Palette and gameplay

The palette has 18 original pieces and two ways to place vehicles and props.

* **Blocks and platforms** has a block, cargo crate, floor and large platform.
* **Walls and doors** has a wall, barricade, railing, pillar, doorway and window.
* **Ramps and bridges** has a ramp, long ramp, bridge and bunker.
* **Gameplay** has a respawn point, teleporter sender, teleporter exit and gravity lift.
* **Map objects** lets you move vehicle and loose prop spawns supplied by the map.
* **New vehicles and props** adds independent copies using templates from the current map or another available map.

The eight colors also serve as teleporter channels. Pair a sender with an
exit of the same color. The first clear matching exit wins. Rotate the
exit to set the direction the player faces. There is a one-second cooldown.
A lift launches along its local up axis. Tilt it to change the trajectory.
Player starts are tried in rotation and hidden in play mode.

A layout has a budget of 10,000 credits and a ceiling of 651 placements.
The menu shows each piece's price. Deletion returns the credits. The
budget and prices are specific to this port. See the
[Reach decompilation notes](FORGE_REACH_REFERENCE.md) for the reference behavior.

### Add a new vehicle or prop

On Headlong, open **Insert > New vehicles and props**. Choose **Vehicle**
or **Prop**, then press **Left** or **Right** to select a template. Press
**Enter** to pick up a new marker. Aim, adjust its distance with the wheel
and click to place it. Use **F1** to check the object in play.

To use another map's templates, highlight **Source map** below the two
object rows. Press **Left** or **Right** to switch maps. The panel shows
how many vehicle and prop templates the selected map supplies. Move back
to **Vehicle** or **Prop** and choose a template. If a row says **None on
map**, try another source. The picker remembers the last template you
chose for each map. **Map objects** always lists the current map's own
spawns.

The **Vehicle** and **Prop** rows show the selected template names.
The counter below the list shows your position among the available
templates for that type. When you aim at a placed copy, the label under
the reticle shows its template name and **New**. Imported copies also
show the source map in that label and in **Properties**. An existing map object
shows **Spawn** instead. Press **X** to inspect the selected marker.

For example, open **New vehicles and props** on Lockout. From **Vehicle**,
press **Up** to wrap to **Source map** and **Right** to select Headlong
if it's available. Press **Down** to return to **Vehicle**. The picker
can use a placement from another installed stock multiplayer map when
its model and definition are available in the game's shared content.
The picker skips map-exclusive models, props tied to the source world,
stationary weapons in the weapon library and props with missing materials.
Some maps have no compatible templates for a given type.

The original spawn remains in place. You can reuse a template or aim at
a new marker and press **C** to duplicate it. Deleting the copy leaves
the original and any other copies intact. You can add up to eight new
vehicles and 32 new props per layout. Each vehicle costs 100 credits
and each prop costs 30. Both types can be added in a shared ONLINE editor.
Use matching maps and shared content on each computer. A save with
imported copies checks the template catalog on reload. If it no longer
matches, restore the original set of source maps. Saves without imported
copies do not depend on the catalog.
If gameplay removes a copy, its marker requests a replacement after
30 seconds. Delete the marker in the editor to remove the spawn entirely.

### Move an existing vehicle or prop

1. Open **Insert > Map objects** on Headlong. Select **Vehicle** or
   **Prop**. Use **Left** and **Right** to pick a named spawn. The number
   after the name distinguishes spawns of the same type.
2. Press **Enter** or **A** to pick up the marker. A new marker faces
   the direction you're looking. Move and rotate it like a building piece.
   For precise placement, press **X** and adjust X, Y, Z, pitch, yaw and
   roll. Leave space for the full vehicle or prop around the marker.
3. Click or press **A** to place it. **F1** lets you check the result in
   player mode. The marker sets the object's starting position and
   orientation. In Normal mode it can then move during play. Changing
   the marker's color only changes its appearance in the editor.
4. To reposition the same spawn, grab its marker or pick it again in
   **Map objects**. The marker retains its rotation and color. **Esc** or
   **B** cancels a move. Delete the marker to restore the original spawn
   and get the credits back.

Each spawn can have one marker. A vehicle costs 100 credits and a prop
costs 30. Moving a marker again is free. To move a second object, choose
another spawn in the palette. The map determines how many are available.
The picker excludes disabled objects and attached parts. A multiplayer
spawn with several possible models has one entry under its default name.
The game still chooses its model and controls when it appears. The saved
position and rotation apply when it respawns.

## Storage and scope

Each base map has eight slots. The port stores a versioned JSON document
under the SDL preference directory, for example
`~/.local/share/Halo2Native/Halo2/forge/lockout.map.1.h2forge` on Linux.
A save stages the complete file before replacing that slot. The game checks
the map filename, format, object list, transform bounds, colors and total
cost when opening a file. Keep the same base map when moving a file
between machines. Existing `H2FORGE1` layouts open with Fixed structures
and Normal map objects. `H2FORGE2` retains per-object physics settings and
IDs. Both older formats start with Breakable off. Saving writes `H2FORGE3`
with the Breakable settings and the shared definitions for imported copies.
Use the updated game on both machines. Stock caches remain unchanged.

Local editing is solo. The simulation can keep running while you edit
moving objects. The engine installs Fixed and Phased building surfaces
in the map's physics world for contact with players, vehicles and loose
objects. Native collision queries and client prediction also see these
surfaces. Moving pieces have separate poses for the current simulation
and the saved layout.

Only compatible vehicle and prop templates appear in the picker.
The port does not import Reach maps or variants or support Reach's gametype scripting,
zones or objectives. Forge sessions do not support Theater recording or
host migration. Save a local copy before leaving a shared session.

## Direct launch and tests

With a newly built native executable, substitute the path to the imported
MCC multiplayer map. Slot numbers run from 1 to 8.

```sh
halo2_native --forge 1 --map "$MAP"
halo2_native --play-forge 1 --map "$MAP" --local-players 2
```

The first command creates an empty layout when the file is absent. The
second requires an existing file. For the live-world checks set
`MAP` to the full path of the imported MCC `lockout.map`. The graphics test
uses Vulkan and a display, with Xvfb when available.

```sh
python3 tools/run_tests.py --target forge_geometry_tests --target forge_editor_tests \
  --target forge_world_tests --target forge_session_tests --target forge_dynamics_tests \
  --filter '^forge_(geometry|editor|world|session|dynamics)$'
python3 tools/run_tests.py --target forge_world_runtime_tests --target forge_runtime_tests \
  --target forge_physics_tests --target forge_trace_tests --target forge_online_frontend_tests \
  --cmake-arg="-DHALO2_FORGE_TEST_MAP=$MAP" --filter '^forge_((world_)?runtime|physics|trace|online_frontend)$'
```

The test runner redirects Forge slots and render readbacks to its private scratch directory.
The vehicle and loose prop tests also need the sibling `headlong.map`.
To check the Monitor and HUD, run the following with the campaign maps installed.

```sh
python3 tools/run_tests.py --target forge_monitor_tests --target forge_reticle_tests \
  --cmake-arg="-DHALO2_FORGE_TEST_MAP=$MAP" --filter '^forge_(monitor|reticle)$'
```

On Linux the pair driver uses two private Xvfb displays, the local Rust
matchmaking service, a temporary database, and test sign-ins. Set `GAME`
and `SERVER` to the matching game and service executables. The first
invocation checks shared edits and saves. The second checks play-only
delivery with different local layouts and a falling Normal block.
The third moves one existing vehicle and prop on Headlong. The fourth
adds Normal copies and checks that both clients see the same live objects.
The fifth changes the new vehicle to Fixed and the new prop to Phased
while each is held. All three Headlong tests compare the two saves and
switch the guest into and out of player mode. The sixth test uses
Headlong templates on Lockout. The seventh has a guest trigger an in-game
explosion and checks that the same piece breaks on both machines, a nearby
Normal crate moves, and a distant breakable piece survives.
The eighth puts two editors face to face and checks that each can see
the other's Monitor move and switch to the regular player and back.

```sh
python3 tools/run_test.py --scratch-root .local/test-scratch -- python3 tools/forge/online_pair.py \
  --game "$GAME" --maps "$(dirname "$MAP")" --server "$SERVER"
python3 tools/run_test.py --scratch-root .local/test-scratch -- python3 tools/forge/online_pair.py \
  --game "$GAME" --maps "$(dirname "$MAP")" --server "$SERVER" --play
python3 tools/run_test.py --scratch-root .local/test-scratch -- python3 tools/forge/online_pair.py \
  --game "$GAME" --maps "$(dirname "$MAP")" --server "$SERVER" --objects
python3 tools/run_test.py --scratch-root .local/test-scratch -- python3 tools/forge/online_pair.py \
  --game "$GAME" --maps "$(dirname "$MAP")" --server "$SERVER" --copies
python3 tools/run_test.py --scratch-root .local/test-scratch -- python3 tools/forge/online_pair.py \
  --game "$GAME" --maps "$(dirname "$MAP")" --server "$SERVER" --anchored
python3 tools/run_test.py --scratch-root .local/test-scratch -- python3 tools/forge/online_pair.py \
  --game "$GAME" --maps "$(dirname "$MAP")" --server "$SERVER" --crossmap
python3 tools/run_test.py --scratch-root .local/test-scratch -- python3 tools/forge/online_pair.py \
  --game "$GAME" --maps "$(dirname "$MAP")" --server "$SERVER" --breakable
python3 tools/run_test.py --scratch-root .local/test-scratch -- python3 tools/forge/online_pair.py \
  --game "$GAME" --maps "$(dirname "$MAP")" --server "$SERVER" --monitors
```
