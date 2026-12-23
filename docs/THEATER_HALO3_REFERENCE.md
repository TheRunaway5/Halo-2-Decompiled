# Halo 3 MCC Theater reference

On December 12, 2026 we examined the film path in the local Windows x64
Halo 3 engine and ran a broader decompiler pass over the DLL. The film
findings below describe behavior to adapt to Halo 2 Forever. The analysis
does not establish a buildable Halo 3 source tree, MCC file compatibility
or live playback parity.

| Input | Value |
| --- | --- |
| Steam file | `Halo The Master Chief Collection/halo3/halo3.dll` |
| Bytes | 11,127,768 |
| SHA-256 before and after | `b209d8454b12dc77e54ccd2c9924ec8d44b8619d21cf98e36ffaf601e67efb63` |
| Preferred image base | `0x180000000` |
| Tools | Ghidra 12.0.3 PUBLIC headless, Capstone 5.0.6, GNU binutils |

Function addresses in the film findings use that image base. Subtract
the base to get a relative virtual address (RVA). Names for unlabeled
functions describe observed operations. No Halo 3 code, UI art or cache
data is required at runtime.

## Recording and opening a film

* **Recording** — `0x180035498` checks the recording flag, constructs a name
  through `0x18003767c`, then opens a temporary recording through
  `0x1800f1e58` and `0x180107590`. The writer initializes the header with
  metadata, timestamp and game options. The simulation path at
  `0x180035f7c` passes an update from `0x1800361a8` to `0x180036890`.
  A failed write closes the recording and clears its active flag.
* **Update stream** — `0x180107acc` writes a four-byte length and the
  bit-packed simulation update from `0x18004fb68`, then advances the
  count after both succeed. The encoder includes slot masks and
  variable-length entries. `0x1800f1db0` separates the two high type bits
  from the 30-bit length. The normal update path `0x18010740c` accepts
  lengths 1–65,536 and decodes into a 0x1690-byte update with
  `0x18004fe70`. `0x180036c7c` checks the sequence and queues updates.
  The second record type has a 12-byte descriptor plus separately sized,
  checksummed data (`0x180107d54`, `0x1801074ec`). This distinction matters
  for clips that include a starting state.
* **Finalization** — `0x180107f54` writes an end marker and alignment padding,
  derives duration and the final update count, validates, then rewrites
  the header at offset zero. `0x180107e04` closes and renames a successful
  recording with a time suffix and `.film` extension.
* **Selection** — `0x1800f2034` enumerates `*.film` and uses
  `CompareFileTime` to choose the newest candidate. This is evidence for
  recent-film selection only. Lobby strings include map, game, length,
  recent films and empty-library states. The Theater lobby vtable is
  `0x18080ebb0`. Those strings alone do not specify screen geometry,
  retention count, or which options MCC exposes.
* **Validation** — The reader at `0x180107314` loads a 0xfe14-byte header
  and calls `0x18010824c`. Checks include bounded declared size, game
  options and positive update count. Clips require a starting state and
  nonnegative start offset. `0x18000a4c4` distinguishes missing files,
  open failure, header read failure and rejected settings. Halo 2 needs
  its own versioned simulation and map contract for these operations.

## Transport and timeline

The control pad's vtable at `0x1808118e8` leads to its update at
`0x18032779c`, action dispatch at `0x180327d0c` and confirmation handler
at `0x180328100`. The 16-byte string ID records beginning at
`0x18078a500` associate IDs with names. The switch distinguishes these
actions even when an action is unavailable in the current state.

| Control | Observed behavior |
| --- | --- |
| Play / pause (`0x80603`, `0x80604`) | Selects 1× or 0× via `0x1800f1f54`. The shared speed setter clamps to [0, 30]. Menu speed choices may use a smaller range. |
| Skip back / forward (`0x805fd`, `0x805fe`) | `0x1800f2250` queues direction 1 or 2 only when `0x1801ce830` finds a valid checkpoint. |
| Replay (`0x80609`) | Queues **slot zero** and resets to 1×. At the end of the update stream and after queued updates drain, `0x1800f1850` sets speed to zero. |
| Eject (`0x80606`) | Opens a confirmation. The accepted path reaches `0x1800f22d4`. |
| Screenshot (`0x805ff`, `0x80600`) | Checks availability before opening screenshot UI `0x8060f`. |
| Record / stop / end preview (`0x80602`, `0x80605`, `0x8060a`) | Separate states govern recording, preview and returning to the clip options. |

`0x1801cfb78` handles input independently of the visible pad. Analog
action `0x33` allows slow motion and a nonlinear speed ramp. Releasing
that action after use requests pause. Actions `0x34` and `0x35` skip,
`0x36` toggles pause, and `0x37` controls the pad. These are engine
action indices. Physical button mappings depend on the input profile.

`0x1800f24d0` derives elapsed and total seconds from ticks and the tick
period. It supplies normalized progress, marked checkpoint positions,
the oldest available rolling position and a conditional clip start marker.
`0x1802cc530` consumes that timeline data.

### In-game pad and HUD placement

The December 15 pass used the same DLL and the installed Halo 3
`maps/lockout.map` (header December 21, 2023 22:31:37, SHA-256
`05a0187987a508d8a2e765adf05ff765d84c1e5f84728440280fffce03935eb5`).
The following cache offsets are file offsets in that map. The two
components use different coordinate systems.

* **Control pad.** Screen `scn3 0x192a` at `0x962add4` has one group
  at `0x962ad68`. Its origin is (783, 400) on the 1152 × 640 wide
  canvas and (384, 310) on the 640 × 480 standard canvas. The list at
  `0x962aa34` uses six horizontal slots at x = 0, 47, 94, 141, 188 and
  235. The highlight is 47 × 36. The label and directional prompt sit
  below the icons, with a separator at y = 61. The data source at
  `0x962ae94` supplies more entries than visible slots.
* **State changes.** During initialization and update, `0x180327b34`
  filters data source `0x805fb` by field `0x80010`. It removes two of
  Play, Pause and Replay and chooses between Record, Stop Recording
  and End Preview. Update `0x18032779c` iterates the children of list
  `0x805fc`, keeps the highlight and shows the bitmap named by the
  row. It also checks skip availability through `0x1800f2bb0` and
  applies action-specific restrictions. In particular the installed
  update hides the Record entry `0x80602`. Forever keeps its own
  recording action. The six-action order also appears in the
  [Halo 3 manual](https://halo.wiki.gallery/images/d/da/H3_Manual.pdf#page=14).
* **Timeline.** `chdt 0x19b7` defines `playback_bar` at `0x963bc10`
  and `playback_pie` at `0x963be00`. The anchor switch at
  `0x1802ee234` takes case 36 to the projected top center calculated
  at `0x1802eda71`–`0x1802edb5a`. With the default 1280 × 720 HUD
  and no projection adjustment, the meter spans x = 440–840 and
  y = 120–140. Total time starts at (845, 132). The arrow and
  elapsed time move below it at y = 148 and 167. Both use
  `film_pie_slide` (`chad 0x19ba`), with 400 units of travel.
  `0x1802ed53f` insets the HUD vertically on narrower displays.

Forever uses the two horizontal origins, scales the slots to its 480-line
foreground, and fits the default HUD into the viewport. Its 4:3 Lockout
readback showed the bottom edge covering the match clock at y = 310,
so both layouts use the wide vertical origin at y = 300. Interpolation
between aspect ratios, ultrawide safe bounds, a second page for extra
controls and the viewer layout are local choices. The final MCC safe
area and 4:3 scaling have not been measured from a Halo 3 framebuffer.

### How seeking works

1. `0x1801cdf40` considers a checkpoint on a simulation tick divisible
   by `300 * (tick_rate / 30)`, or ten seconds at 30 and 60 Hz. Additional
   gates include the session mode, duplicate ticks and restore state.
   It marks the first checkpoint. With the marked-only flag set,
   `0x1801cea88` selects the closest earlier or equal marked tick.
   `0x1801ce0cc` subtracts that tick, and the signed greater-or-equal
   selection at `0x1801ce0d6` accepts a gap of at least the integer
   quotient of total film ticks divided by nine.
2. `0x1801ce994` manages 16 entries of 24 bytes each at `0x182285ef8`.
   Six unmarked entries trigger rotation of the oldest unmarked one.
   The table holds stream offsets, tick numbers and state references.
   `0x1800361a8` completes pending entries with the film position and
   simulation tick. This cache is separate from the persistent film.
3. Back selects the closest valid tick at or before the cursor. If
   already on that tick or immediately following a restore, it tries
   the previous checkpoint. The repeated-skip test in `0x1801ce830`
   divides elapsed milliseconds by 1,000 **as an integer** before
   comparing to 0.5. It therefore covers the first second after restore.
   Forward selects the closest valid strictly later tick.
4. `0x1800f2e14` services queued requests. `0x1801ce468` restores the
   stream position and simulation state and checks lengths and a sampled
   checksum. For a target beyond a restored position, `0x1800f2cf8`
   advances at 2× or 3× depending on playback mode, then restores pause
   or normal speed at the target. Rewind is a state restore followed by
   forward simulation. See [Halo 2 Forever's implementation](THEATER_MODE.md#seeking)
   for local film behavior when a checkpoint is unavailable.

## Cameras and clips

The film director at `0x1801cfb78` calls the shared observer update
`0x180212750`. Mode names at `0x1807fb9c0` line up with the constructors
selected by `0x180131b40`. Follow, orbit, fly and first person are modes
0–3. The camera switch at `0x180212e20` uses separate input actions.

* `0x3c` toggles follow and fly through the pair at `0x1807fb6e0`.
  Detaching carries over position and look direction. Returning attempts
  to select the viewed subject, then falls back to an eligible player.
  Flying update `0x180215648` handles look, travel, lift and boost.
* `0x3d` toggles follow and orbit with a 0.5 transition parameter. Moving
  the view while following can also enter orbit. `0x3e` switches an
  eligible tracked player into first person or returns to follow.
  `0x1801320bc` selects the next or previous player. A changed target
  returns the observer to follow.
* `0x1801ceae4` starts a clip at the current film tick, snapshots camera
  state with `0x1800f2684` and queues reconstruction from an earlier
  state. `0x1800f2364` writes a starting state. `0x1801cf3bc` records
  updates with an extra camera track. `0x1801cf6f4` distinguishes a
  first-person subject from a position and view vector.
* `0x1801ceb8c` closes the clip and records the end tick. The snippet
  screen's handler at `0x1803292e4` has paths for discard, preview and
  saving. Preview at `0x1801cebf4` seeks to the start and selects
  authored camera mode 7. A clip containing only gameplay commands
  cannot reproduce this authored camera track.

## Rechecking the analysis

For the same supplied file, verify its hash with `sha256sum` and inspect
the PE sections with `objdump -h`. Use `strings -tx` and `strings -el -tx`
for narrow and wide strings. The file offsets differ from virtual
addresses. Locate the control pad, snippet screen and lobby through
MSVC RTTI. Follow the virtual functions and relative calls, checking
the starts against the PE `.pdata` entries. Cross-check floating-point
arguments and switch cases against x86-64 instructions.

The focused run used `tools/run_test.py --scratch-root .local/test-scratch`
with an owned project, Java home, caches, temporary postscript and output
directory under `HALO2_TEST_SCRATCH`. Ghidra used the Windows x86-64 PE
loader with `-noanalysis`, `-deleteProject` and `-max-cpu 2`. The temporary
postscript disassembled specified entry points, created missing functions
and invoked `DecompInterface.decompileFunction` with a ten-second per-function
limit. There were 130 distinct pseudocode outputs across the investigation,
including shared helpers and candidate functions. The loader did not load
external Windows DLLs and reported a string definition warning in `.rsrc`.
This was static analysis without executing MCC. The owner removed the
project, temporary helpers and all pseudocode. Cleanup and the unchanged
input hash were verified.

## Reproducing the engine-wide pass

From the checkout on Linux with JDK 21, the local Ghidra distribution
and Capstone installed in `.tools/python`, run the following. The recorded
run used logical CPUs 12 and 13. Choose two available CPUs on other hosts.

```sh
python3 tools/run_test.py --scratch-root .local/test-scratch -- \
  taskset -c 12,13 .tools/python/bin/python tools/theater/halo3_batch.py \
  --output build/test-results/theater-20261212/halo3/summary.json
```

[`halo3_batch.py`](../tools/theater/halo3_batch.py) finds the DLL under
the default Linux Steam library. Supply `--dll /path/to/halo3.dll` for a
different library. It verifies the exact input hash before using any file
offsets. The pass covers the following disjoint groups, in priority order.

1. The 21,768 x64 runtime function records at file offset `0xa37c00`
   contain start and exclusive end RVAs. The table occupies `0x3fc60`
   bytes. These entries can represent pieces of larger functions.
2. Capstone scans each range linearly for direct calls to otherwise
   uncovered addresses in `.text`.
3. The PE base relocation records at file offset `0xa81e00` identify
   64-bit pointers in `.rdata` and `.data`. Following those pointers
   also finds virtual methods and callbacks that lack direct callers.
4. The remaining candidates are destinations of direct near jumps to
   four-byte-aligned gaps preceded by a return or breakpoint byte.
   For all three extra groups the next known entry point is an upper
   bound. Padding, embedded data and indirect calls make these groups
   approximate.

[`Halo3Batch.java`](../tools/theater/Halo3Batch.java) registers the ranges
and uses two native decompiler workers with an eight-second timeout per
entry. Both read the same imported program. Each result is classified
and hashed in memory. The JSON receipt retains summary counts, selected
Theater RVAs and a digest of sorted per-entry results. Only the digest
and metadata survive scratch cleanup. The separate focused pass overlaps
this population. Its 130 results should not be added to these counts.

### Results for the supplied DLL

The December 12 pass took 171.26 seconds. All 26,099 candidate entries
registered and yielded nonempty pseudocode. None timed out. The categories
below describe inline warnings in the output, with bad instructions taking
priority over other warnings.

| Entry source | Entries | No warning | Overlapping globals only | Other warning | Bad instruction |
| --- | ---: | ---: | ---: | ---: | ---: |
| Unwind table | 21,768 | 13,430 | 7,620 | 712 | 6 |
| Direct calls | 2,037 | 1,440 | 504 | 93 | 0 |
| Relocated pointers | 2,280 | 1,519 | 537 | 224 | 0 |
| Aligned jumps | 14 | 14 | 0 | 0 | 0 |
| **Total** | **26,099** | **16,403** | **8,661** | **1,029** | **6** |

The six unreliable decodes began at RVAs `0x437854`, `0x62603c`,
`0x643a58`, `0x650fc8`, `0x66d884` and `0x6a1078`. At `0x437854`
all 27 consecutive 32-bit words pointed within 16 KiB of the start
when interpreted as RVAs. The two nine-word ranges at `0x650fc8`
and `0x66d884` had the same pattern. This is consistent with embedded
jump tables. The ranges may include data, thunks and split functions.
Warning-free pseudocode alone does not verify function boundaries, types,
control flow or the behavior of the original program.

Four of the 14 film entries sampled in the receipt had no inline warning.
The remaining ten had only overlapping global names. These included the
control pad, timeline and observer switch. The separate focused pass
used the dispatch tables and x86-64 instructions to check those paths.

The local results directory `build/test-results/theater-20261212/halo3/`
contains `summary.json` (2,118 bytes) and the superseded `first-pass.json`
(1,188 bytes). The earlier pass covered only unwind records and direct
calls. Its one missing registration, `0x60c380`, succeeded after the
additional candidate starts tightened the range bounds. The input hash
was unchanged and the private scratch directories were removed. The
56,213,360 bytes of batch pseudocode were hashed in memory and discarded.
