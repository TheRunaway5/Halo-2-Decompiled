# Halo Reach Forge reference

On December 14, 2026, two targeted Ghidra passes examined the installed
Windows x64 MCC engine at `haloreach/haloreach.dll`. The input was 13,229,016
bytes, SHA-256 `738dd2d24ea3aea12e1ee9aa4a61094bf116027d42004c35a19e5048608b0894`.
Each pass checked the original bytes again after decompilation. Addresses
below use image base `0x180000000`. Function names in this report describe
observed behavior. The code has no debug names for these routines.

## How the editor is organized

| Reach routine | Evidence | Halo 2 implementation |
| --- | --- | --- |
| `0x1802f3b8c` | Constructs the three linked lists for item, item variant and creation, then properties, advanced properties, tools and coordinates. The three top-level destinations are the palette, properties and tools. | The monitor has a grouped palette, contextual properties and tools. Coordinates live on the properties page. |
| `0x1802ccd4c`, `0x1802cc638`, `0x18006cf1c` | Enumerate scenario palette entries, filtering a flag and minimum level. Entry strides are 20, 28 and 24 bytes for category, item and choice. Flattening an item index adds the counts in preceding palettes. | Halo 2 has no such Forge scenario table. A stable local piece ID selects an original mesh, price, shape and behavior. |
| `0x1802cd5fc`, `0x1802cea18` | Property IDs include team, label, physics, spawn time, shape, dimensions, teleporter channel and filters, color, counts and symmetry. | The physics selector offers Normal, Fixed and Phased. Color and teleporter channel share the eight-color selector. Spawn and exit orientation come from the placed transform. |
| `0x1802cf50c`, `0x1802cf7e8`, `0x1802cd344` | Tools include coordinate editing, orientation reset, snap, duplication, deletion by type, palette or whole layout. Availability depends on the target. Six snap entries use IDs `0x80521`–`0x80526`. | Off, 90, 45, 30, 15 and 5 degrees, reset, duplication, deletion by type, category or whole layout. Added position grid and undo history. |
| `0x1802cfa2c`, `0x1802cfc90` | Six fields in X, Y, Z, pitch, yaw, roll order. The descriptors contain -1000 to +1000 with 0.1 increments and -180 to 179 with 1-degree increments. The update rounds signed values to tenths and converts angles with 57.29578. | Same editing order and step sizes. The stored rotation vector uses roll, pitch, yaw in radians. |
| `0x18006bff8`, `0x18006e0c8`, `0x18006e638` | Initialize and allocate 651 records, each 76 bytes starting at variant +0x14fc. Bit zero marks occupancy. The allocator takes the first free record or returns -1. A second bank at +0xd640 has 256 three-byte entries. | A dense vector permits at most 651 placements. This is an allocation limit, not a guarantee that 651 pieces fit a map's budget. |
| `0x18006e1b4`, `0x18006dee4` | An active object uses three triples at +8, +0x14 and +0x20. Removal walks dependent records whose +0x2c references the removed index and reconciles per-item counts. | Pose and triangle generation share one basis. There are no parented pieces. |
| `0x1800760b4`, `0x18006dd80` | Adjust counts, bound them by the palette limit, multiply each positive item cost at +0x14 by the larger of two counts, then clamp total +0x2e4 to budget +0x2e0. | Fixed placements have one active count. The port sets its own 10,000 budget and prices and rejects an over-budget placement or file. |
| `0x18006d468`, `0x18006c290` | The bit reader consumes a nine-bit item count bounded by 256, a map identifier, six bounds and two budget fields. Copying filters occupied, valid, unparented records and updates counts. | A separate versioned local variant file binds to a Halo 2 map leaf. The reader checks all identifiers, transforms, slot size and reconstructed cost before admission. |

The 16-byte string ID records near `0x1809c5e60` associate IDs with their
names. For example, `0x804b9` identifies the main Forge screen. The names
for snap choices were checked against the tool constructor. The controller
reference is the default section of the installed
`Data/BuiltInData/HaloReachController.json`, lines 145–158. It assigns
shoulders to vertical movement, D-pad Up to player mode, A to grab, X to
create, Y to delete, B to tools, Right to reset, Down to duplicate or change
axis, RT to manipulation and LT to boost. These describe the default bindings,
not every profile.

## Analysis scope

The one-off probes ran inside `tools/run_test.py` with Ghidra 12.0.3 PUBLIC
headless and its project, scripts, preferences and temporary output redirected
to scratch. They used the PE exception directory (file offset 0xc15c00, length
0x550e0), the strategy in `tools/theater/Halo3Batch.java`, and a scratch-only
postscript that made the resulting pseudocode available during inspection.
Both used `-noanalysis -deleteProject -max-cpu 2`. The first pass selected
immediate string-ID candidates, direct calls, callers and neighbors. The
second selected RVAs [0x65000, 0x7b000), [0x2cc000, 0x2d4000) and
[0x2f3000, 0x2f8000) plus selected leaf callees.

| Pass | Entries returning pseudocode | No warning | Overlapping globals only | Other warnings | Range list SHA-256 |
| --- | ---: | ---: | ---: | ---: | --- |
| Screen references | 1,111 | 724 | 356 | 31 | `67841a0af3192334ad830bfcc1945bafefd28fa4f7578835812ee7cb775bb917` |
| Variant and editor routines | 505 | 301 | 198 | 6 | `874cd840df7c1954980de5180f0a34465998d6df0c647002a96060d4dc9be8e3` |

The passes overlap. Some candidates are unrelated instruction immediates,
some unwind ranges are fragments, and inferred argument types can be wrong.
The counts measure decompiler output only. The two project directories were
removed. No Reach code, models, map data or runtime dependency ships with
[the Halo 2 implementation](FORGE.md).

## Native Halo 2 integration

The following decisions belong to the PC port. The Reach investigation
above identified the user-facing behavior and allocation constraints.

* Bungie designer Ferrex describes the three placement modes and the
  difference between large structures and loose objects in the
  [Forge World Q&A](https://halo.bungie.org/misc/ferrex_forgeworld_answers_round2_20100723.html).
  Normal and Fixed use placement bounds. Phased permits overlap. Fixed
  and Phased remain solid and anchored after release. The port uses an
  oriented box for building pieces and the available map bounds for
  vehicles and props. The exact Reach contact shapes are unknown.
* The port's building pieces have no Halo 2 rigid-body tags. Normal uses
  a new C++ solver with convex shapes, gravity, rotation and contacts
  against the map, other pieces and game bodies. Large structures lock
  when settled. Blocks and crates can move again on contact. Their live
  poses change independently of their saved starting poses. The solver's
  mass, damping and sleep thresholds are port choices.
* The posed mesh supplies structure triangles. The live TU1.5 world
  attaches a collision-only surface tree to the active structure, retaining
  its original geometry and restoring the original pointers on removal.
  Player contacts, vehicles and props use the native simulation. Separate
  fixed and combined collision views supply the same surfaces to client
  prediction, visibility checks and picking. Editor rays omit the committed
  layer and test the movable preview directly.
* Structure definitions for Forge contain collision data only. The native
  physics step and collision lookup bind the extended banks for the duration
  of the call. First-person graphics still see the map's authored bank.
  The client's private presentation workspace uses the surfaces tagged in
  each host snapshot, which may arrive before or after an editor revision.
* Map object markers refer to existing scenario placements. Type 1 vehicles
  and type 11 props keep their native creation, motion, damage and removal.
  The host associates a marker with the live generation of that row and
  applies its transform through TU1.5 `0xB95D0`. Changing an unrelated
  piece preserves a moving object's pose and velocity.
* New objects use a resident map definition, variant and scale. The host
  initializes a fresh placement with `0xB9960`, creates it with `0xB9B70`
  and tracks the root and model attachments by generation. Deleting a
  copy retires that hierarchy through `0xBA490`. A removed template marker
  instead restores the original spawn. Fixed and Phased correct pose drift
  on simulation ticks. Switching back to Normal wakes the body. The port
  gives a destroyed copy a 30-second replacement delay.
* A stock MCC multiplayer map can supply templates for another map.
  The catalog checks each encoded source against its final prepared
  digest. It reads the vehicle and prop placement and palette pairs at
  scenario offsets `0x70` and `0x328` and the equipment table at `0x120`.
  The destination must own the definition through the shared cache.
  Nonzero variant names must resolve identically. Appending inactive
  templates after the existing vehicle children preserves stock indices.
  Gameplay and attachment lookups run against the destination. The six
  physics constraint banks enumerated at TU1.5 `0x1EEB7F` through
  `0x1EEBBB` identify props with an external world endpoint. The loose
  prop picker excludes those fixtures.
  The picker admits shared vehicle definitions under `objects\vehicles`.
  Some stationary weapons use the same tag class with separate material
  requirements. They cannot be imported into the vehicle renderer.
  If a shared prop lacks compiled shader passes in the destination,
  the renderer can bind its materials from an admitted source map.
  Both caches must agree on the full prop, model and render model tags.
  Pose and lighting stay with the destination. The picker and host
  reject props that still lack a prepared model. Map-exclusive models
  still need a complete dependency importer.
* During an authoritative Forge tick, the area-damage entry at TU1.5
  `0xD91D0` supplies the point and scale of a live game effect. The
  damage-effect tag supplies the radius and acceleration. The port tests
  exposure of the closest convex part, including cover and openings.
  An exposed Normal piece receives an impulse with distance falloff.
  An exposed Breakable piece instead disappears from play and collision.
  All candidates see the same cover for one event. The next event sees
  any new opening. These response rules are specific to this port.
* The port allows eight extra vehicles, 32 extra props, 32 Normal building
  pieces and 64 breakable pieces. `H2FORGE3` records the shared tag and
  Breakable setting alongside the physics mode and object ID introduced
  in `H2FORGE2`. `H2FORGE1` opens with Fixed building pieces and Normal
  map objects. Saves omit live handles and destruction state. Slots with
  imports persist the catalog fingerprint to detect changed variants even
  when the definition tag at a given index still matches.
* The ONLINE service assigns a host in a dedicated unranked playlist. Forge
  separates editable and play-only sessions in the loading fingerprint.
  The existing authenticated transport carries layout messages using
  request kind 21 and publication kind 22. The host sends an initial
  revision before gameplay starts. Clients do not need a local copy.
* Editable sessions use version 5. Play-only sessions remain on version 4.
  Each editor sends their camera position, yaw and pitch to the host. The
  host relays the latest modes and poses by authenticated player slot.
  Moving cameras update at most 20 times per second, with immediate mode
  changes and periodic complete updates to recover from packet loss.
  No camera state is saved to the layout.
* The Monitor sight uses the Forge HUD from Halo 3 as a visual reference.
  In the installed MCC `sandbox.map`, `ui\chud\sandbox` references
  `ui\chud\bitmaps\hud_editor_reticles`. Its five sprites are an
  open-bottom ring, open palm, fist, barred circle and small dot. The
  editor draws an uninterrupted tapered arc and solid icons in code.
  The cool blue and fine dark outline draw on the original Xbox Halo 2
  `hud_reticles` pages 0, 16 and 17.
  The red symbol briefly marks a refused edit. No Halo 3 data ships in
  the reticle or is required to use it.
* The in-game Forge panel follows the installed Reach `forge_halo.map`
  interface. In this MCC build, field template 12136 places a 350 by 390
  menu at (725, 220) on a 1152 by 720 canvas. Standard aspect uses x 625
  and width 466.667. The palette at 12137 defines the centered title,
  eight 28-unit rows, price and quantity fields, and a fixed help region.
  The tools parent at 12143 uses the same frame. The port adapts these
  positions to the current view and uses the Halo 2 gameplay font and
  colors. The 1280 by 720 sandbox HUD at 12230 anchors the prompts above
  the budget near the lower right. Their margins are port choices.
* The camera drives a presentation model. Each peer loads Halo 2's own
  Monitor from an installed stock campaign map, with the shell, lens and
  illumination materials. The local eye omits its own model. Other views
  place the floating root at the editor camera and use the playing map's
  light queries. The regular character stays in the simulation for testing.
  The Monitor has no separate gameplay collision or damage model.
* Revisions are full layouts. Each fragment carries up to 31
  objects. Each object has a one-byte piece ID, a one-byte color, six
  little-endian floats, a little-endian 16-bit placement index, a one-byte
  physics mode with Breakable in its high bit, a little-endian 32-bit
  object ID and a little-endian 32-bit shared definition or zero.
  `0xffff` means that the piece has no reference to a stock placement.
  The receiver bounds reassembly at 651 objects, rejects the wrong role,
  and checks each complete layout against the same rules used for saves.
  Both peers check placement indices, types and definitions. The loading
  fingerprint also includes donor maps, definition IDs, variants and scales.
  Acknowledgments and retries handle packet loss. An editor may propose
  a replacement against the current revision only. The host commits at
  most one per update. Unfinished previews stay local.
* A separate host packet contains the revision, simulation tick, a full
  64-bit destruction mask in breakable placement order, current
  transforms of Normal building pieces and generations of new native
  objects in layout order. It fits in one datagram at the limits above.
  Clients reject old ticks and other revisions. Repeating the complete
  mask repairs lost updates even for a layout of fixed objects. The normal multiplayer
  state carries vehicle and prop motion and model poses.

## Work remaining for Reach parity

* Expand the palette beyond shared definitions. Add per-map quotas,
  cumulative damage, parented building pieces and their reset rules.
* Add team filters, labels, game-specific objectives, spawn timers, zone
  shapes and game-mode dependencies.
* Add independent object edit merging, live grab ownership, host migration
  and film playback of shared layouts. A remote commit currently invalidates
  local undo history and can cancel a concurrent grab.
* Reach map variants refer to Reach palette indices and levels. Reading a
  Reach file alone would not supply those assets or give it Halo 2 semantics.
