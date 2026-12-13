# Retail Halo 2 sound search, 2026-12-12

Steam MCC build `2025.08.16.178512.1-Release` has usable Classic candidates
in the affected map directories for **57 of 61** previously unmatched Xbox
map/path pairs. There are 16 distinct paths. A candidate in a directory does
not establish that an event requests it, or that playback, timing or mix
matches TU1.5.

| Xbox reference | Pairs | Retail evidence |
|---|---:|---|
| Phantom turret flyby | 32 | All six Xbox variants match the ordinary Phantom flyby in the ten original maps containing both names. The same six source hashes occur in all 32 maps. The Classic MCC alias has six corresponding Opus variants with peak correlations of 0.981–0.996. The current remastered target scores 0.041–0.090. |
| Sentinel flyby and impact | 4 | Both Xbox maps share all 16 flyby and four impact recordings with the ordinary Needler. The corresponding Classic Opus aliases score at least 0.918 and 0.941 respectively. |
| Wraith charge | 7 | Hunter charge uses the same MCC neutral Opus bytes as the Wraith charge in other maps. The minimum channel correlation against Xbox is 0.965. |
| Chain gun, sparks and zoom | 10 | Warthog and Scorpion gun variants, Blue Ice sparks and battle rifle zoom have byte-identical Xbox ADPCM for 3/3, 16/16 and 2/2 permutations. |
| Hunter loop and three component sounds | 4 | The Gravity Throne loop retains the other track's links and has identical ADPCM for start, loop and end. |
| Quadwing calls | 1 | All six original calls occur in `05a_deltaapproach` and `05b_deltatowers`. The associated ambience in `derelict.map` lacks the Xbox second detail entry. |
| Wind loop and detail | 2 | The five original recordings occur under the exact detail path in `03b_newmombasa`, `08a_deltacliffs` and `08b_deltacontrol`. The Xbox `05a_deltaapproach` loop and scenery placement are absent from the corresponding MCC directory and scenario. |
| Big explosions | 1 | No exact Classic tag, full encoded permutation match or matching five-duration Classic candidate was found for `08b_deltacontrol`. A different remastered effect has a different slot and name. |

All seven installed sound banks have the same SHA-256 as their selected
prepared copies. Across 67 distinct Xbox permutations, 35 occur intact in
the neutral bank and 21 in the remastered bank. Five wind recordings occur
in both. The remastered bank includes 16 byte-identical Needler flybys.
Those copies do not authorize routing a Classic reference to a remaster-only
tag. Correlation uses full-channel, mean-centered waveforms at 48 kHz,
maximized over lag and divided by full-signal energy. A high score can still
reflect codec delay, changed levels or lossy compression.

## Reference ownership

In the selected input, all 34 affected projectile references have an
`snd!` at `+0x138` with a remastered datum at `+0x13c`. Their other sound
reference at `+0x120` is null. Each has one Classic alias. The two Sentinel
material-effects tags have a null sound row for effect 16 shared with
effect 15, and five remastered primary sounds with null secondaries for
effect 18. Xbox effects 16 and 18 share one default-material sound row.
Any conversion must preserve the other owners of the null row.

## Reproduction

Run with Python, NumPy, SciPy and libopus. The context input is the retained
reference audit with map, group, path, Xbox datum and MCC slot identities.
Use a fresh report filename on each run.

```sh
python3 tools/run_test.py -- python3 -B tools/audit_tu15_mcc_retail_sounds.py \
  --contexts build/test-results/tu15-sound-wiring-20261212/missing-reference-audit.json \
  --report build/test-results/tu15-mcc-search-20261212/retail.json
```

The report covers 43 retail map files, physical owners, merged Classic
directories, seven raw bank searches and 17 preload manifests. In the same
report directory, `alias-references.json`, `xbox-foot.json`,
`selected-foot-pointers.json` and `remaster-tags.json` record additional
selected-cache and original checks. `auxiliary.json` records a literal full
path search of 55 ancillary files including preload packages, the MCC UI
package and Groundhog audio. This search cannot exclude compressed or
unlabelled recordings. No cache contents, binaries or audio were retained.
