# Energy sword presentation on Lockout

The original Xbox Lockout map supplies the reference data. The live multiplayer
test uses the prepared MCC Lockout map and the native TU1.5 game logic in
Original graphics mode. The tests cover the first-person Spartan and Elite
models. This check has no synchronized Xbox framebuffer of the pickup.

## What moves with the hand

The original ready effect starts at `blade_activate` on node 0. Its three
first-person systems supply the activation burst, wisps and electric arcs.
The sound follows 15 effect updates, counting the creation update for a
scheduled native event. The first visible particle depends on emission.
The blade switches on after the 21-tick ready countdown. The transition uses
the [existing weapon state](SOURCE_WEAPON_SHADER_INPUT_PARITY.md).

The persistent `blade_on` attachment follows node 1. Its attachment record
names `glow_1`. TU1.5 instructions `17B2EC..17B2FF` substitute that name
only for the reserved location `replace`. The previous local presenter
substituted it for every group, placing three groups of eight along one edge.
The corrected presenter uses eight `glow_1` positions, eight `glow_2`
positions and one `flare`. The attachment and blade material resolve the
same `turned_on` input in each map's StringID namespace. Native particles
take precedence when the live world owns their presentation.

During interpolation, the first-person model moved ahead of or behind the
completed marker transforms used to draw the effect. The renderer now
transforms a copy of each attached emitter from the completed node to the
displayed node in the same camera space. The match includes the weapon's
generation and effect definition. Detached and world-space particles keep
their original trajectories. Emission, simulation time and RNG are unchanged.

## Checks

* A native pickup sampled halfway between completed poses produced 344
  activation draws and 4,478 persistent draws in the pose diagnostic. The
  largest measured position error relative to the displayed pose dropped
  from 0.0989279 to 0.0000040461 game units. These are geometric errors.
* The two-cache test uses seed `0x12345678` and 120 steps. It compares all
  16 four-component sprite attributes to within `1e-6`, along with the
  shader programs, sampler settings and texture mip chains. The upper and
  lower blade materials are sampled at nine times each, including depletion.
  A separate check found byte-identical data for all four bitmap chains on
  each blade. The depleted hilt shares the first-person model and has
  neither a ready effect nor an attachment in either map.
* The SDL test observes actual pickup ownership, countdown, blade combiner,
  sound and native particles. To inspect a particular phase, the final
  arguments to `native_covenant_weapon_runtime_tests` are
  `native-mcc sword <scratch-path.ppm> ready`, `ignite` or `lit`.
  The frame callback selects offsets 10, 19 and 24 from the ready event.
  The input observer can see the pickup on a different tick.
* Transient 640×480 software Vulkan frames showed the Elite hilt at +10,
  arcs at +16, activation through +19 and +20, and visible blades at +21
  and +24. These captures linked the changed runtime and renderer files
  against existing development libraries with their matching model header.
  They were removed after inspection. The [Zanzibar world draw](ORIGINAL_ENERGY_BLADE_DRAW_PARITY.md)
  covers a different camera, object state and map.
* The world test now selects a clear sightline to the authored pickup row
  using the map collision geometry. The previous test could pass its shader
  checks while its camera faced a wall. The Lockout capture showed both
  blade tips and the hilt. It does not establish matching Xbox pixels.

The full temporary SDL runs also checked that the submitted particles carried
native system and location identities. Both runs observed one ready cue after
15 updates and 52 distinct poses. Draw totals are observations of these
presentations. The first emitted sprite can vary with the particle seed.

| Model | Hidden blade draws | Lit blade draws | Ignition draws | Glow draws |
| --- | ---: | ---: | ---: | ---: |
| Spartan | 42 | 180 | 252 | 5,270 |
| Elite | 42 | 180 | 306 | 5,269 |

The clean component build passed seven tests including the paired cache and
animation checks. A clean link of the full renderer was blocked during
compilation of the separate Havok sweep adapter. The temporary linked runs
above and the standalone compilation of the six current sword-related
translation units cover different builds.

## Reproduction

Set `maps` to the absolute prepared MCC map directory. For the three rendered
tests use a Vulkan-capable display. The empty screenshot argument in CTest
lets the full ready sequence run without keeping any frames. The world
test writes one frame under its temporary test directory.

```sh
python3 tools/run_tests.py \
  --cmake-arg="-DHALO2_ENERGY_BLADE_MCC_MAP=$maps/lockout.map" \
  --target energy_blade_visual_tests --target muzzle_effects_tests \
  --target native_covenant_weapon_runtime_tests --test-jobs 1 \
  --filter '^(original_energy_blade_visuals|mcc_energy_blade_visuals|live_smg_muzzle_lifetimes|native_mcc_energy_blade_world|native_mcc_energy_blade_ready_[23])$'
```
