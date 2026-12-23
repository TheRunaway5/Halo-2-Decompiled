# Path Tracing renderer

The ordinary and pause Video Settings **Graphics Mode** row opens a submenu
listing **Original**, **pStencil**, and **Path Tracing**. It focuses the active
mode and shows its name; choosing a mode applies and saves it, then returns to
Video Settings. Back cancels without applying a change. Original remains the
default. This is a native presentation extension over current source-admitted
geometry and assets; Xbox TU1.5 remains the reference for Original rendering.

The setting applies to game-world surfaces. The source main-menu backdrop and
its model widgets retain their authored renderer, independently of the saved
game-world graphics choice.

## Frame pipeline (current)

Per view and camera phase (world, then first-person foreground):

1. **Acceleration structures** (`Render::record_acceleration`, frame start). With
   `VK_KHR_acceleration_structure` + `VK_KHR_ray_query` (enabled by the renderer when
   present; `HALO2_PATH_TRACING_SOFTWARE_RAYS=1` keeps the portable shader BVH), the
   triangle bank is the BLAS vertex source and a ray index list maps hits back to
   triangles. Six bottom levels: static/dynamic x opaque/alpha-tested/light-only. The
   static (BSP) structures are rebuilt only when a static triangle moves or changes
   opacity; dynamic objects are rebuilt every frame. Instance masks: static occluders
   0x01, light-only emitters 0x02, dynamic occluders 0x04. No CPU BVH is built.
2. **Visibility prepass** (`depth.frag`): source-W depth into a private D32 target.
3. **Lighting requests** (`lighting.frag`): the visible surface at each grid cell's
   representative pixel publishes position, normals, colour guide and material.
   The grid is about 1.3M cells at most: 2x2 pixels up to 1440p, 3x3 at 4K.
4. **Trace** (`trace.comp`, one thread per cell): the shared transport loop with ray
   queries, firefly clamps, temporal accumulation (validity-weighted bilinear reuse of
   four previous cells; diffuse/direct history up to 31 frames, reflections 12), the
   denoiser's packed copy and calibration samples.
5. **Denoise** (`denoise.comp`): three edge-aware a-trous passes (5x5 B3 kernel, steps
   1/2/4) with spatial-variance luminance stopping; reflections additionally require
   matching roughness and reflected direction. Every pass marks empty cells empty in
   its destination bank (a stale bank cell once read as a surface).
6. **Calibration** (`calibrate.comp`): least-squares sums for
   `baked = ks*sun + ki*grid + c*emitters` over lightmapped cells, where `emitters` is the
   unscaled light of the surfaces that lit the bake (two shadowed samples per calibration
   cell) and `grid` excludes it. The host solves after the fence, smooths and uploads
   `TraceScene.calibration` (x `ks`, y `ki`, w the lightmap-emitter scale `c/ki`;
   `HALO2_PATH_TRACING_CALIBRATION=0` disables).
7. **Resolve** (`world.frag`, full resolution): bilinear 2x2 upsample of the denoised
   grid (wider same-geometry and any-surface passes for thin geometry; only an isolated
   sliver traces its own path), the sun evaluated per pixel with its own shadow ray,
   authored surface detail (`source_detail.glsl`: forward texture-pass combiner, detail
   map relative to its mean, bump-mapped sun normal, baked-direction indirect relief),
   then `albedo * (baseline + ki*grid*relief + ks*sun) + specular`.

Lighting comes from the traced sun, sky, local lights and emissive surfaces.
Most scenes use a blurred sky cube for diffuse misses and the baked lightmap
for secondary diffuse energy. With a static/dynamic split, sunlight that a
dynamic object blocks at that hit is removed. Windowed scenes with an
authored sun use live diffuse paths as described below.
Maps without a distant light use the baked field as the primary diffuse baseline.
In campaign, the camera's BSP cluster selects the directional lighting sky.
The visible sky can supply the backdrop and environment colors independently.
For example, the Council Chamber sees High Charity through portals and keeps
its baked diffuse lighting because that sky is marked as backdrop only there.

### Window lighting

Cairo's transparent `glass_basic`, `glass_basic_bridge` and `glass_interior`
passes draw their original reflections in raster. Their clear panes transmit
straight through in the ray scene. A ray crossing a window must still
clear the metal frame, the outer hull and any moving objects. This models
clear glazing with unit transmission and omits absorption and refraction.
The powered holoscreen remains an emitter.

When the resident BSP contains exterior glazing and the light bank has a
positive distant light, `TraceScene.transport.w` enables live window lighting.
The sky's outdoor ambient RGB supplies the diffuse environment on escape.
If that color is absent the renderer samples the blurred sky cube. The
background and glossy rays keep the captured sky. Sky visibility follows
the current ray geometry, including offscreen surfaces.

In this mode the path tracer skips the model ambient, scripted actor-only
key and fill, and cached diffuse field. At each secondary surface it samples
direct lighting with current visibility and continues diffuse or glossy
transport up to the selected bounce limit. Diffuse rays pass through
light-only cards. The light sampler handles their emission along with other
mesh emitters, including at the primary vertex. This keeps a display in front
of the windows from swallowing the diffuse sky or contributing twice.
Lightmaps still supply calibration targets. The actual incident direction,
surface albedo and source color determine the bounced light. Sharp mirror
accents use shadow-tested direct sun and emission at the hit.
The resolve applies the sRGB transfer curve to the combined live diffuse
irradiance before multiplying by the original UNORM texture. Sampling,
accumulation and denoising work on the linear irradiance. The visible sky,
texture colors and independent reflection layers keep their original encoding.

The opening-material fixture checks the bridge's seven exterior glass slots
and 816 pane triangles. Three rays distinguish open sky, a mullion and
metal behind a pane. The source-indirect GPU fixture varies window coverage,
wall reflectance, sun power and bounce count with the camera facing away
from the sun. It also checks the clear path behind a light-only card.

### Authored emitters

Light sources are derived from the map's own data; none are placed by hand:

- **Glow layers.** Additive and premultiplied self-illuminated transparents
  (`glow_material`: light bands, floor arrows, teleporter fields, grav lifts, plasma)
  join the ray scene as light-only emitters that never occlude. Each emits, uniformly and
  at four times its display value, the average colour it is drawn with: `glow.cpp`
  evaluates the layer's own NV2A combiner program on a grid of its texels when its images
  load (environment cube stages count as black, so window glass does not become a lamp).
- **Self-illumination layers.** An additive `stencil_emissive` layer drawn over an opaque
  surface (door strips, console and device lamps) makes that surface an emitter: exactly
  (`emission.hpp` records) for the program families it describes, otherwise uniformly
  at four times the layer's average drawn colour (`uniform_emission_flag`).
- **Lightmap emitters.** A shader whose runtime properties give it a lightmap emissive
  power lit the map's radiosity bake (`lightmap_emission.cpp`: colour, power and the mean
  of its emissive map, read for every shader of the cache). Its surfaces emit
  `3 * power * colour * map` (the Deserted pipeline's own Blender-to-bake scale) times
  the calibrated scale above, so the traced fixtures reproduce the bake's brightness.
  A receiver that reads its baked field already holds that light: light sampling skips
  these emitters there (`baked_emission_flag`, bit 31 of the emitter table entry).

Light sampling picks an emitter triangle in proportion to its power. The emitter table
in `Scene::pixels` holds the triangle indices followed by their running power sum, which
`traceSampleEmitter` searches. A surface that keeps its baked field samples the prefix
of that distribution containing emitters outside the bake. This leaves more samples for
lights that add to the baked field.

A self-illumination layer over a path-traced surface is drawn by Path Tracing itself
(`glow_layer.frag`, `Render::bind_glow_layer`): the retail layer tests depth EQUAL against
its base, and its own retail vertex program computes that depth with different
arithmetic than the path tracer's raster, so on objects it never drew. The PT pass shares
`world.vert` and `world.frag`'s depth expression and evaluates the layer's combiner with
its live colour constants and the control words of the path tracer's copy of its program
(`Scene::material_layer_programs`): a layer's per-draw material bank holds only colours.

Surface relief at the resolve (`source_detail.glsl`):

- **Normal maps.** Static lightmap shaders bind their own bump map. Qualified
  model draws sample stage 2 from the completed lighting pass using its ordered
  c18/c20 UV transforms. The same pixel drives both the traced relief and the
  live object's signed-Z ambient term. Fixed default lighting uses the same
  bump coordinates for relief and keeps its own ambient RGB. This applies to
  both world models and first-person weapon draws. Full-surface views skip
  duplicate normal-map mip chains for those draws, keeping the ray copy
  for ambient and coverage in the bounded atlas. Other model draws can use
  `find_normal_maps`'s same-shader atlas fallback. Its mip chain has a maximum
  side of 256 texels and uses the base UV and pixel footprint.
- **Light direction.** Lightmapped world geometry shades its bump against the bake's
  dominant incident direction, as Halo 2 does. Elsewhere it uses the direction the traced
  diffuse light came from: `traceLighting` returns the luminance-weighted sum of its sample
  directions, the history accumulates it (each frame's pull bounded by the cell's light),
  the record stores it over the cell's own luminance (length = how directional the light
  is, faded in over the first eight frames), and `traceFilteredIncident` averages it over
  the 5x5 cells of the same surface.
- **Authored reflections.** The selected reflection pass's texture bindings and
  NV2A texture modes identify its environment cube. The material atlas stores
  up to 64 texels per face. Both resolve paths sample it along the per-pixel
  bump-mapped reflection direction. Independent passes retain their supported
  alpha masks. Combined model passes retain the authored facing and glancing
  reflection response, including the Ghost shell, SMG metal and Battle Rifle lens.
- **Mirror reflections.** With hardware rays, polished surfaces without an authored
  cube reflect along their per-pixel bump-mapped direction
  (`traceMirrorReflection`). The hit uses its emission and baked field or owner
  ambient. A miss sees the sky. Roughness blends the result with the grid.
- **Water reflections.** Path Tracing adds geometry hits to the existing
  512×256 water reflection target after the native sky draw. Each ray starts
  at the authored water plane along the reflected view. Misses preserve the
  sky and horizon. The native water material still applies its wave distortion,
  color, blend, and refraction. Both ray traversal paths use the same target
  shader and reflected-hit lighting.

Lighting records are 20 words and histories 24: every size is a multiple of four words,
because the denoiser and the resolve read them as 16-byte lanes.

By default reflections are additive, as in Halo 2. The retail environment pass adds its (alpha-masked)
reflection on top of the whole lit surface and never darkens the surface to make room. The
resolve therefore keeps the full diffuse term, and the transport loop gives each lobe its
full strength over the probability of choosing it, capping that probability at one half on
diffuse surfaces so the diffuse lobe stays reachable. Splitting energy between the lobes
turned shiny painted metal (the Armory's door panels, at authored strength 1) into a black
mirror of space. A pure mirror is a surface without a diffuse response.

Every raster pass (visibility, lighting requests, resolve) culls each draw by its
material's retail cull state, as the Original forward pass does, through Vulkan 1.3
dynamic cull mode (`Render::set_draw_cull_mode`). Drawing both sides showed the back of
one-sided exterior hulls through windows that should look out at the sky.

Diagnostics: `HALO2_PATH_TRACING_TIMINGS=FILE` (per-pass GPU ms per frame),
`HALO2_PATH_TRACING_DENOISE_PASSES=0..5`, `HALO2_PATH_TRACING_CALIBRATION_LOG=1`,
`HALO2_PATH_TRACING_CPU_LOG=1` (host scene preparation ms).

Sections below that describe fragment-shader tracing, the 5x5 resolve filter, the
16-frame history or the CPU BVH predate this pipeline; the material, emission, colour
guide and history-invalidation policies they describe still apply.

## Code map

- `include/halo2/path_tracing/scene.hpp`: CPU/GPU layouts, material adaptation,
  BVH construction, image refresh and the small CPU intersection reference.
- `scene.cpp`: binned surface-area BVH, source RGBA8/BC image atlas, authored reflection
  strengths, per-frame geometry/light refresh and finite input bounds.
- `include/halo2/path_tracing/material_residency.hpp`: lazy image admission from
  the complete ray geometry while retaining the source bank's root slot IDs. When
  the atlas runs low on space, its active textures are compacted and inactive
  materials can reload on demand. A qualified surface shares its base image with
  the ordinary ray record when both select the same mip. Materials that use the
  same authored reflection cube share its atlas allocation.
- `include/halo2/path_tracing/emission.hpp`, `material_emission.hpp` and
  `shaders/path_tracing/emission.glsl`: exact admitted self-illumination
  expressions, independent authored mask images, UV transforms and samplers.
- `emitter_sampling.cpp`, `include/halo2/path_tracing/emitter_sampling.hpp` and
  `shaders/path_tracing/emitter_sampling.glsl`: bounded source-group sphere
  proposals and the primary diffuse BSDF/cone mixture. The small proposal
  table follows the emissive triangle index list; it never changes radiance.
- `color_guide.cpp` and `shaders/path_tracing/color_guide.glsl`: cached authored
  lighting hue from source lightmap UVs or qualified static vertex radiance;
  exact source-program admission also tags the supported secondary diffuse
  irradiance decode in the existing material record.
- `shaders/path_tracing/source_indirect.glsl`: the source-qualified secondary
  static irradiance boundary, reached through the existing closest-hit ray.
- `include/halo2/path_tracing/surface_ray.hpp` and
  `shaders/path_tracing/surface_ray.glsl`: starting-surface exclusion for
  smooth diffuse receivers, with a matching CPU intersection check.
- `include/halo2/path_tracing/surface.hpp`, `material_surface.hpp`,
  `unlit_uv.hpp` and `shaders/path_tracing/surface.glsl`: source-qualified
  opaque detail, three/four-stage terrain texture blends, foliage coverage, native chained UV transforms and
  shared primary/secondary material evaluation.
- `geometry.cpp`: exact existing model skin arithmetic for current WORLD poses.
- `source_lights.cpp`: actual native light-pool/effect inputs and projected-light
  frustum planes; no camera-position light or invented directional sun.
- `include/halo2/path_tracing/sky_lighting.hpp`: selected authored sky metadata,
  loaded independently of the retail object-lighting availability bit and
  released when Path Tracing is disabled.
- `render.cpp`: Vulkan resource ownership, descriptors, uploads, quality bounds,
  graphics pipelines, the private visibility depth image/buffer and the native
  sky environment cubemap. It also snapshots previous lighting history on the
  GPU into immutable storage binding9. Resources live only while the optional
  mode is active.
- `shaders/path_tracing/world.vert`, `world.frag`, `scene.glsl`: primary surface
  rasterization, ray-query or software BVH traversal, shadow any-hit, diffuse
  transport and reflection. `world.rt.frag`/`trace.rt.comp` are the ray-query builds.
- `shaders/path_tracing/trace.comp`, `denoise.comp`, `calibrate.comp`: grid tracing
  and temporal store, a-trous denoiser, lightmap calibration sums.
- `shaders/path_tracing/source_detail.glsl`: authored detail/bump at the resolve.
- `src/rendering/path_tracing/glow.cpp`: average drawn colour of glow and
  self-illumination layers; mean colour of an image.
- `src/rendering/path_tracing/lightmap_emission.cpp`: lightmap emissive power of every
  shader (the light sources of the radiosity bake).
- `shaders/path_tracing/glow_layer.frag`: self-illumination layers over traced surfaces.
- `shaders/path_tracing/depth.frag`: source-W visibility prepass with the same
  primary alpha/stipple rejection, without ray traversal.
- `shaders/path_tracing/lighting_filter.glsl`: HDR lighting records and guided
  resolve, world-space history reprojection and camera-attached foreground
  guides. `world.frag` also compiles as the colorless `lighting.frag.spv` write
  variant; both roles are included in production shader qualification.
- `cmake/PathTracing.cmake` and `tests/path_tracing/`: build and CPU/GPU checks.
- `src/rendering/renderer/renderer.cpp`: the existing renderer's narrow handoff
  for resident BSP triangles, current posed objects, source lights and camera;
  compact sky aliases replay the ordered native sky draws into the RT cubemap.

## Geometry and light presentation

Secondary model geometry uses the primary draw's sampled WORLD node bank with
the native collector's selected sections and LOD. Attached light positions and
projector planes follow that same presented owner/node. A successful native
first-person marker uses its actual completed light frame and the foreground
skin's sampled marker frame. These presentation operations borrow completed
state; they do not advance source clocks or resample native animation. Full-body
material roots used only by secondary rays also enter the ordinary per-frame
color, emblem and shader-animation selection. The native builder regression
checks fractions0,.25,.5,.75,1; attached-light and projector checks cover
translation, rotation, uniform scale and unchanged source state.

`tools/validate_path_tracing_campaign.py` compares independent Original/PT runs
at declared source intervals and render fractions. It checks exact camera/tick
receipts and sampled actor or cinematic scene-object banks plus complete posed
vertex hashes. `--require-interpolated-geometry FRAME` additionally requires
nonempty geometry with an observed interpolated pose in that final screenshot;
an empty bank or an earlier moving object cannot satisfy that check.

## Lighting and material policy

### Character PBR test

Master Chief's armor, undersuit and gold visor and the Arbiter's plate,
cloth and flesh use a specular/glossiness response in Path Tracing. The lookup in
`character_material.hpp` uses nine exact campaign character shader names,
including the first-person arms, and the original shader paths for the
Battle Rifle, Plasma Rifle and Brute Plasma Rifle. The dark alloy uses
a traced GGX reflection. The glass and iridescent
surfaces retain the original environment maps and angular tints. The luminous
accents keep their source emission. The Arbiter's eyes and teeth have separate
checks for their original shader names and passes. Unrelated cutouts, forward
layers and unsupported distant passes keep their existing paths.
Set `HALO2_PATH_TRACING_CHARACTER_PBR=0` before startup to compare with the
previous response. The Original renderer and map assets are unchanged.

The Brute Plasma Rifle keeps its red base texture, relief and crimson
reflection tints. The shell's GGX roughness ranges from 0.49 to 0.215.
The close model uses the alpha left by the base and detail textures.
The combined dynamic shader reads base alpha directly. The distant card
pairs a dimmer mask with a stronger reflection cube, so both source gains
are preserved. The shell, dull metal and amber surfaces can also reflect
nearby geometry. The luminous inlays keep a separate finish. The gauge
and additive current stay in their original transparent passes. Fixed
lighting passes without a qualified gloss program retain their prior
response. The character tests exercise all seven shader tags in Delta Halo
with the feature both enabled and disabled.

Chief's plates and flexible suit share a draw. The red and green channels of
the existing change-color texture select the two painted regions. Their
combined coverage blends the painted-metal response with matte rubber at
the seams. Unpainted dark trim shares the rubber response. The separate
texture pass alpha controls the interpolation between matte and polished
GGX roughness in `surface_material.hpp`. Intact paint keeps a broad highlight.
High gloss selects a tighter one. Paint uses the source cube gain to set a
weaker head-on reflection and a stronger grazing reflection, with partial
absorption through the original pigment.

In the primary lighting and resolve passes, four samples of the undyed base
texture provide a local height gradient on the paint. Dark marks read as
recesses. The shader adds these slopes to the original bump normals in the
surface's UV frame. The extra relief fades between one and three source
texels per screen pixel. It changes shading only. Silhouettes, ray origins,
secondary hit normals and the undersuit keep their previous geometry or
normal data. The source bitmaps are unchanged.

The visor's paired angular lines come from its original gloss and normal
maps. The low-gloss grooves reflect less light, while their steep edges
deflect reflections more than the smooth lens. A narrow clear highlight
sits over a broader gold reflection. Both respond to the same visible light.
The sun uses full-resolution GGX with a visibility ray. Armor and the visor
also trace nearby geometry within the reflection mask. The local term
supplements the original cube. Its visor blend is capped at one quarter
and fades out at the helmet rim and on unlit hits.

The Arbiter's plate, helmet and first-person armor use the original combined
base and detail gloss to vary GGX roughness from 0.60 on worn areas to 0.29
on polished ridges. The metal still reflects nearby geometry. The flesh pass
has much lower gloss and black legacy cube tints. When both tints are black,
the skin uses a weak neutral highlight, masked by the low end of the gloss
map. The eyes keep the transparent iris and optics cube pass. Its template
name contains `illum`, so the light collector explicitly excludes this pass
from area emitters.

The teeth use the original `default_texture_zwrite_alphatest` program.
The product of the bump and auxiliary alpha channels selects between the
scaled base/detail alpha and the discard value. The source LESS 255 test
then cuts the triangular teeth out of each mandible strip. Color, depth and
traced visibility evaluate the same mask, including both live alpha constants.
Both shader LODs are checked against the source combiner and the full 64×32
mask. `path_tracing_vanilla_surface_gpu` checks the gaps in the primary
image and in a cast shadow.

`path_tracing_character_pbr` checks source programs and live material aliases
from The Arbiter, Cairo Station and Delta Halo. For a repeatable portrait, run
`path_tracing_gpu_tests SHADER_DIR --character-preview MAP OUTPUT SIZE` through
`tools/run_test.py` with `04a_gasgiant.map` and an output directory under
`HALO2_TEST_SCRATCH`. This renders the opaque bind poses under three fixed
lights for 20 frames at two samples and two bounces. Append `--raking-light`
after `SIZE` for a low view of Chief under warm side lighting and cool fill.
These light choices are confined to the portrait fixture. Use the game
renderer to check animation, the transparent eye layer and level lighting.

### Material aliases and ray transport

Qualified native model surfaces use per-view, full-generation owner material
aliases. The primary material index and its matching BVH triangles share the
same completed C24 reflection mask, change colors and ordered UV transforms.
Each alias stores68 metadata words ahead of shared source texels; selected
bitmap frames and qualified ambient bump images are resident once per image.
The dynamic lighting child's exact packed ambient RGB and current bump UVs
also reach secondary hits. Owner order changes preserve live material IDs,
and canonical root IDs remain available for full-body provenance receipts.
Camera/fog constants do not enter surface image fingerprints. Unsupported
completed program-control or alpha-coverage changes are rejected rather than
silently evaluating the previous source graph. CPU checks use actual opening
cruiser and Master Chief materials; the GPU fixture checks two shared-root
primary and reflected owners, reordering and independent next-frame changes.

Primary visibility uses rasterization. Secondary and shadow rays intersect
actual WORLD triangles through a software BVH in Vulkan shaders, including
geometry outside the primary viewport. The default is one sample and one bounce.
Video Settings exposes **Path Tracing Quality** while this renderer is selected;
its Ray Samples Per Pixel and Bounce Depth choices are each capped at one or two
and saved independently. Each sample follows one stochastic diffuse or GGX
reflection continuation per bounce. A primary direct-light shadow query and at
most one closest-hit plus one direct-light shadow query per bounce bound the
work to `samples * (1 + 2 * bounces)` BVH queries per shaded fragment: at most three
at the default 1/1, or ten at the maximum 2/2. Misses and zero throughput can
terminate earlier. The primary surface samples the authored light bank directly;
its existing continuation samples sky misses and emissive hits. This avoids
alternating bright sunlight, blue sky and dark emitter samples at one sample
per pixel. The primary diffuse continuation mixes its cosine hemisphere with
a cone enclosing a nearby authored emitter group. Both analytic PDFs determine
the transport weight, so all sources remain reachable without adding a ray.
The source-cone probability caps at two thirds. Existing group power and
qualified static/sky irradiance provide sampling hints: weak emitters do not
add cone variance to a bright background. The same probability enters both
sampling and its complete mixture PDF; no hint multiplies lighting energy.
At most eight groups are considered, and views inside the chosen source sphere
retain cosine sampling. Secondary surfaces share one next-event query between source lights,
emissive triangles and sky. Cosine-sampled sky illumination at the last hit lets
a canyon wall reflect its authored color at one bounce. Later diffuse
continuation misses omit the environment contribution already covered by
next-event sampling; specular misses retain it. World and foreground phases, or equal-depth draws, can shade
the same framebuffer coordinate more than once. This does not require Vulkan
hardware ray tracing extensions.
Frame-varying ray seeds converge through bounded temporal lighting histories.
When the scene has one authored light, its deterministic primary direct lighting
uses current-frame visibility outside that history. Moving casters therefore
update their direct shadow immediately while indirect lighting retains its
noise reduction. Multiple sampled lights use separate direct diffuse/specular
histories. Conservative bounds of actual previous/current occluder positions
invalidate only receivers whose light segments cross those bounds; a moving
light invalidates receivers within its old/new influence. These checks add no
BVH rays. Unrelated animation retains stationary direct and indirect samples.
For live area lights, the same check tests conservative bounds enclosing
the sampled emitter triangles. The light bank fingerprint includes geometry,
UVs and emission, independent of triangle order in the BVH. When a cached
diffuse field already supplies that lobe, the remaining sampled segment can
evaluate GGX directly at its physical weight.
Alpha comparison/cutoff, alpha-kill images, source transforms and alpha-caster
vertex UV changes also invalidate affected direct visibility. Banks above64
lights conservatively restart direct visibility when geometry changes.
Primary and secondary shading normals follow the geometric face toward the
incoming ray. An authored smooth normal may cross the view horizon on a
front-facing surface; it must not independently flip underneath the terrain.
This preserves grazing-angle sunlight and bounce lighting without changing
light energy, ray budgets, or occluder visibility.
A separate HDR lighting pass
stores diffuse irradiance and specular radiance on a bounded grid, normally
one sample location per 2x2 pixels. A 5x5 spatial filter rejects incompatible
materials, normals, surface positions and roughness before applying the
full-resolution authored albedo and primary emission. The display clamp runs
after filtering. Thin surfaces without a compatible grid sample retain their
own bounded trace. World and foreground retain separate histories. Diffuse
sample counts cap at 31, while specular counts cap at 12 for both direct
and indirect light. The 24-word history keeps all four
linear HDR channels separately. Current records and
histories are written through storage binding6. Before those camera phases
overwrite history, a GPU copy snapshots the previous world/foreground records
into a separate read-only buffer at `set=1, binding=9`. Its header retains the
previous view-projection matrices and actual Vulkan viewports, including
temporal-upscaler jitter. World positions reproject through that previous
matrix and viewport; the shader checks at most four previous grid candidates
and selects one compatible record. This adds no ray queries and prevents
current fragment execution order from changing the history being read.

Foreground positions and shading/geometric normals use camera-attached guides
instead of fixed WORLD positions. Reflected directions remain in WORLD space,
so a rigid camera turn rejects obsolete foreground highlights while retaining
valid camera-attached diffuse history. Foreground history
uses the current projection with the previous viewport, rejecting projection
scale changes. Material, roughness, consecutive-frame, shading/geometric-normal,
position-distance and surface-plane checks reject incompatible or disoccluded
history. Reflected ray directions must agree within the material's GGX lobe
width, so a subtle animated normal cannot smear a narrow highlight through the
old view. Spatial reflection filtering uses the same roughness-aware direction
guide. Rejected reflection history restarts its own sample count; valid diffuse
history remains accumulated. A stationary receiver also checks its reflected
lobe against the old/new bounds of changed secondary geometry. A single slab
test expands those bounds by the pixel footprint and GGX core width, rejecting
stale reflected objects without adding BVH queries or resetting unrelated
reflections and diffuse/direct histories. Consumed per-owner material state
(mask, colors, UVs, selected images and ambient) and stationary secondary normal
changes feed those same bounds. Atlas addresses and native ambient quantization
do not reset every history. A diffuse receiver rejects changed-material history
when the bounds intersect its outgoing hemisphere; bounds entirely behind it
retain convergence. This conservative union can restart extra receivers whose
actual sampled rays missed the changed owner, without adding BVH queries.
Opaque color changes leave direct-shadow history intact; either the previous or
current alpha policy admits local shadow invalidation. Unused shared roots do
not invalidate independently bound owner aliases. Source, resolution and ray-budget changes reset
all histories. Direct-light animation leaves unrelated indirect history intact.
An authored reflection-response fingerprint shares the diffuse-count word's
unused27 bits, so changed facing/glancing tints or strengths reject old specular
RGB without growing the record or discarding independent diffuse irradiance.
The deterministic single-light direct shadow remains current-frame lighting
outside the accumulated stochastic history. Native
emissive program animation updates every frame; its indirect contribution uses
the bounded temporal mean. Program identity, emitter membership and constant
fallback emission changes reset history. Authored texture and primary emission
are applied after temporal and spatial filtering.
This denoising runs with upscaling disabled as well. Temporal upscalers receive
the same exact posed WORLD geometry as the raster/RT handoff, retained source
object/vertex identities, rotational sky motion and the applied viewport jitter.
Unknown moving geometry rejects correspondence instead of inheriting another
object's motion merely because it shares a material and section.

The storage planner bounds both current and previous buffers against the actual
device `maxStorageBufferRange`, including the full-resolution depth prefix and
224-byte previous-camera/change-bounds header. It chooses the smallest integer
lighting scale that fits: normally 2x2, or 5x5 for 3840x2160 on a 128MiB-range
device. Odd scales and partial edge cells use the same representative and
four-candidate reprojection rules. Unsupported depth extents fail before allocation.

`color_guide.cpp` and `color_guide.glsl` retain authored lighting RGB
chromaticity from actual cluster/instance lightmap palettes and UVs, or proven
static per-vertex radiance. Primary static sky/sun diffuse events take that hue
at their traced brightness (`.299 R + .587 G + .114 B`), with current RT
visibility. When an authored distant-light bank is present, primary baked
magnitude does not replace traced sunlight or its shadows. Its qualified magnitude can guide sampling, whose PDF
compensates that probability. Zero or missing samples leave its color unchanged. An actual gray
sample deliberately gives a gray hue.

Interiors also need static lighting energy that exists in the original bake
and is absent from the retained dynamic light pool. When there is no authored
distant light, an authenticated primary diffuse field contributes its exact
`2 * lightmap RGB` baseline at full resolution, outside lighting history and
the traced reflection energy split. Its static diffuse continuation stops to
avoid adding the cached field again. During scripted lighting, a lightmapped
receiver can use its first diffuse segment for the part missing from that
field. A cosine-weighted ray gathers the nearest model's scripted key and
fill through its albedo and specular response. A miss or a closer surface
without those lights returns zero. The segment ends there even at two
bounces, excluding the static sky, emitters and native ambient already
accounted for. This uses the existing ray budget and indirect denoiser.
Current local-light diffuse visibility,
highlights and GGX reflections remain traced. This deliberately preserves the
source interior bake; it does not claim fully dynamic reconstruction of baked
interior shadows. Unqualified or missing fields keep the traced route.

At the first compatible secondary diffuse
hit, the existing closest-hit segment reads that surface's original lightmap
RGB, decodes its source-authored `2 * RGB` diffuse transfer, and applies its
current albedo. Admission checks the exact static diffuse pass, vertex program
identity and complete combiner controls independently of animated constants;
an ordinary hue guide alone cannot enable this energy path. The proven
`lightmap_tex_detail` family does not use lightmap alpha as HDR diffuse energy.
This preserves the precomputed secondary field's magnitude and static lighting
distribution; it is not a fully dynamic recomputation of every baked bounce.
A current opaque object between an uncached receiver and that secondary
surface blocks the transport.

The authenticated lightmap field is independent of sky availability: indoor
maps with no sky or outdoor ambient retain their static secondary irradiance.
Missing/zero or unqualified guides retain physical sky/light transport.
Emission-only component views explicitly clear the secondary energy tag to
isolate their physical source contribution. The cached diffuse lobe terminates at its first compatible
hit at either bounce budget, avoiding another albedo absorption or repeated
static energy. Static distant/sky next-event estimates at that hit are
suppressed; current local lights, emissive sources and directly hit emission
remain active. A selected GGX lobe still continues through the normal bounce
budget, preserving reflections, including the visor. Material albedo, authored
reflection strengths and reflection tint are unchanged.

The existing source guide atlas is bounded to64MiB and exists only with the
active optional Scene/Render. Qualification occupies the previously reserved
material word; this policy adds no buffers, descriptors or ray queries and can
terminate diffuse paths earlier.
The selected source sky's D1A30 incident direction and radiosity supply its
directional emitter. The source query casts toward that incident vector;
Path Tracing uses the same orientation with BVH shadow rays and retains outdoor
ambient independently. An ambient-only sky supplies no directional light.
The sky's Original primary render layers remain authored draws. A private
64-texel-per-face cubemap replays those same native shader programs, textures,
animated constants, transforms and ordered blending from the current camera
position. Compact sky-only uniform aliases replace camera globals for its six
faces. Secondary misses sample this world-oriented radiance, including the
clouds, ring and mountains that are actual selected sky geometry. A missing sky
model supplies the authored outdoor ambient as a clear-only cube; no additional
ambient floor or gain is invented. This low-resolution directional environment
does not reproduce parallax from each secondary hit point or establish a
physical calibration of the legacy sky art's radiance.
BSP provenance (`lightmap` or `bsp_cluster`) distinguishes radiance from actual
object vertex tint. Transparent/effect/water passes keep their existing renderer
owners and do not become opaque BVH blockers. Authored alpha comparison and
texture alpha-kill are applied to shadow and reflection intersections.
For visible water that samples the native planar reflection target, Path Tracing
adds geometry to the sky already drawn into that target. Each ray starts at the
authored reflection plane, follows the reflected view, and shades its hit from
source lightmaps, owner ambient, and emission. Misses keep the drawn sky. The
original water pass samples the result with its own animated wave distortion,
reflection and refraction mix, and alpha.
Fully faded source primitives (stipple level0) leave the ray scene. Partial
levels1..15 retain the original primary screen pattern; secondary rays treat
their surviving triangle as solid. Fractional secondary-ray coverage is a
remaining transport approximation, rather than reconstructed screen-pattern
geometry.

Materials keep their authored texture/color data. A material without an authored
reflective response receives no new clear coat. Current Original facing/glancing
strengths and both reflection tints remain separate. Path Tracing does not use
pStencil's May2003 material-reference overrides. Qualified combined visor
programs retain their packed current reflection constants. Point and directional
lights use the GGX angular response with the selected light's shared shadow
query. The direct adapter caps generic lobe gain at one and uses a soft
rolloff for selected finishes. It then applies authored reflection strength
and tint, source light color, incidence and the destination-alpha mask.
This keeps sharp reflections of artistic light intensities from turning
the opening ship's hull white.
For banks of at most64 lights, the receiver chooses a source using its unoccluded
power, influence/frustum, falloff and diffuse/GGX response. The inverse selection
probability preserves energy, and only the chosen source issues a shadow ray.
Larger banks retain bounded uniform selection.

Path Tracing assigns roughness and diffuse reflectance from the authored shader
material type. Sand and soil retain less diffuse light, grass has a soft grazing
response, and concrete, stone and rubber have broad highlights. Known matte and
satin finishes also bound the strength of specular reflections by scaling both
authored endpoints together. The reflection balance, tints and masks survive
this scale, and weaker values pass through. Unclassified materials keep their
authored reflection strengths and have a broad minimum roughness. The selected
roughness controls both the GGX lobe and the hardware per-pixel mirror blend.

Known model shader tags refine the shared global material category. The SMG's
painted metal, bare gunmetal, and rubber grip use separate finishes. The Battle
Rifle's receiver, polymer, scope housing, and lens do too. Covenant armor and
skin, Marine uniforms and helmets, and vehicle paint, metal, rubber and vinyl
follow their own finish values. Original texture stages, change colors, and
reflection strengths supply the inputs to the finish profiles. When a classified
surface has an authored environment cube with a coarser mip, its roughness
blends between the two resident mips.

The Heretic, Armory and Cairo Station openings use separate finishes for
Prophet skin, robes, eyes and regalia, Honor Guard and Arbiter armor, the
Chief's visor, Tartarus's fur and metal, dress uniforms, medals, throne
panels, ship hulls, painted panels, exposed metal and rubber flooring. These
profiles follow the shader when reused elsewhere in Path Tracing. Opaque
surfaces can use the original gloss mask to vary roughness at each texel.
Most cutouts keep their alpha for coverage and use a fixed finish. Transparent
eye overlays retain the original optics pass without lighting the room. The
Elite head shader binds the same carapace environment cube as the armor. The
skin finish gives it a broad dielectric highlight while preserving the original
color, bump and reflection mask. The finish applies to live owner aliases as
well as the shared material. The Elite's two change-color regions share a
polished coat and shallow texture relief. The uncolored part of that mask
gets a rougher, less reflective flexible suit. The Honor Guard and pike glow
passes use their own stencil vertex program's UVs. The fine detail repeats
independently of the illumination mask.

Human faces and hands use normalized RGB diffuse wrap for the cinematic
key, fill, local lights and sun. Hands retain softened bump normals.
The opaque dynamic-detail head shaders on Hood, Miranda and the Marines
use the full authored normal. Their original T0 alpha grades roughness
on both camera and secondary hits, even when C24.a zeroes the native
output alpha. Coverage still follows the original combiner. A bounded
luminance adjustment on magnified base texels preserves the separate
tiled detail texture and fades out at one texel per pixel.

Direct light shares one Fresnel budget between broad and narrow GGX lobes.
Indirect reflections use the broader roughness. Both respect zero source
gain. Skin shadow rays start along the light direction to avoid cutting
off the smooth lighting on grazing triangles.

Dress uniform shadow rays start two ray epsilons along the shading
normal. On the Cairo jacket a ray can cross the outward side of a
neighboring panel despite facing the sun. Both traversal paths continue
past a hit only if it shares the receiver's material alias and its
interpolated normal faces the sun and lies in the receiver's hemisphere.
Opposing folds, other actors and window frames still cast shadows.
Hardware queries inspect opaque candidates for these rays only.

Filtered uniforms reuse words 18 and 19 for current shadowed sunlight.
The cloth filter uses the same spatial width for all three channels.
With one sun the resolve applies the diffuse cosine at full resolution.
The fabric texture, seams and specular response stay outside that filter.

For filtered skin, the grid traces current sunlight once per cell and
stores shadowed RGB irradiance in words 18 and 19. The resolve approximates
shallow subsurface scattering with a short, world-space diffusion profile.
It only gathers nearby cells with the same material alias and compatible
normals. Red spreads farther than blue. The specular response, face texture
and other materials stay outside that filter. Isolated pixels use the
ordinary direct trace. When the scene has one distant light, the face
shader applies its diffuse cosine after diffusion at full pixel resolution.
This softens the shadow edge while keeping the normal map's fine relief.
With multiple distant lights each direction keeps its own cosine on the grid.

The diffuse denoiser treats a patch of missed window samples on moving
skin as uncertain. It uses the same material alias, plane and normal to
gather nearby irradiance, gradually restoring luminance edge rejection
as history builds. The low five bits of record word 13 hold confidence.
For skin the remaining bits hold the material index plus one. When sampling
area lights, confidence also accounts for direct shadow history. Changes
in face gloss still reject reflected history independently. The moving
face fixture checks the light received through a narrow opening, counts
dark patches and verifies single-pixel texture contrast.

Eye surfaces keep the iris texture visible under a low facing reflectance
with a sharper corneal highlight.
Skin and white dress fabric have separate highlight rolloffs. The medals
and pins on Hood, Miranda and the Marines use the original bump alpha
to select holes in both the depth pass and the ray atlas. Only surviving
texels use the combiner's gloss output to grade ribbon and polished metal.
The separate service ribbons stay opaque.

The Council Chamber's qualified static and per-vertex lightmap
programs retain their reflection cube, different facing and grazing strengths,
and the texture-pass alpha mask. The resolve weights the reflection with the
baked RGB guide as an approximation of the original light-angle attenuation.
The Council beam volumes draw through their original additive pass.
Where a white ceiling strip caps a contiguous vertical shaft, the path
tracer adds a shadowed downlight at the strip's center. The strip texture
supplies its color. With no baked emissive power, the lighting profile
uses a smooth cone and sets half the range to the shaft's visible length.
The beam cards themselves emit no light. Within that footprint, the
upward cinematic key fades to a fill. The world lights and scripted
lighting elsewhere retain their original directions.

Selected armor, regalia, throne and visor surfaces can reflect nearby scene
geometry when their authored environment pass qualifies. The filtered resolve
uses one bounded ray along the bump-mapped direction. A nearby hit replaces
part of the cube radiance according to roughness and distance. Broad finishes
keep the filtered cube dominant, and the nearby accent bounds the peak of the
hit radiance while preserving its hue. The source tint and mask apply to the
result. The Chief's visor uses the smooth lens
direction for its local ray and keeps the softened gold cube dominant. Close
helmet intersections and hits without resolved lighting fade to the cube.
Misses use the authored cube. Thin
surfaces without a compatible filtered sample use the ordinary fallback trace.

Qualified three- and four-stage terrains select the diffuse response alongside
the authored detail textures. The same T0 alpha blends T1 and T2 for color and
diffuse reflectance. The primary resolve applies the response after filtering
lighting. Secondary and reflected hits evaluate it against their own ray angle
and sampled material. The additional response fits in the existing material
record and leaves the albedo, alpha coverage, and emitter power intact.

The exact `stencil_texture` vertex body and complete `default_texture`,
`default_texture_two_change_color` and `default_texture_four_change_color`
combiner controls retain their source `clamp(2 * T0 * T1)` detail expression,
native change-color masks/constants and `T0.a * T1.a` output alpha. Both ordinary
and `_zwrite` pass names are supported. The two/four-color families require their
source red/green mask selectors; other selectors remain unqualified. The
primary view reads completed per-draw constants at resident resolution, while
secondary hits retain the same fixed expressions in the bounded material atlas.
All four color constants participate in animated atlas invalidation. A qualified
texture pass paired with an independent `DST_ALPHA` environment pass also
retains its authored alpha reflection mask, applied after reconstruction at
full resolution so denoising does not fill its holes. Primary diffuse irradiance is demodulated before
filtering, then its `(1 - reflection * mask)` fraction is applied alongside the
masked specular term; a mask hole therefore restores diffuse energy too. This covers common armor
and character texture passes, not every character shader or bump response.

The opening capital ship's complete `lightmap_dynamic_tex_detail` vertex body
and dynamic `lightmap_tex_detail` combiner retain the same unlit two-texture
detail color and their exact `clamp(2 * C24.a * T0.a * T1.a)` destination alpha.
The independent environment pass consumes this mask in primary and secondary
shading. The current completed owner supplies C24 alpha to both paths; an initial
shared root's zero value must not replace the visible owner's animated mask in
a reflection. This admission changes neither authored reflection strengths nor
the legacy-to-roughness policy.

Qualified terrain programs retain their three-stage or four-stage texture blend.
Lockout's `main_cell_exterior` uses the exact three-stage
`detail_blend_texture_zwrite` graph: T0 alpha blends T1/T2, then the source
two-times modulation, display clamp, gain and bias run in their original order.
Its c18/c19/c20 vertex transforms, source alpha and each used texture's raw
alpha kill remain independent of the removed lighting overlay.
The exact opaque per-pixel `lightmap_tex_detail` family retains its authored
`clamp(2 * T0 * T1)` RGB, ordered c18/c19 UV transforms and samplers for primary
and secondary surfaces. Both complete alpha-control variants are qualified;
this includes the visible `frozen_panels` source program. The shared qualifier
also admits their proven secondary diffuse irradiance transfer. Its separate baked specular term is excluded from
albedo. Qualification requires no output alpha test or blend, retains the
existing T0 representative alpha and raw T0/T1 texture kills, and rejects
unsupported raw T2/T3 kills. This adds no ray queries or surface-record schema.
Foliage uses the native output-alpha expression before the original raster
comparison; shadow rays and the depth prepass use the same coverage. Bump
foliage is admitted only when its exact program, constants and LESS255 state
prove that normal-map alpha determines coverage independently of removed
lighting. Qualified model vertex radiance is excluded from albedo, while
procedural vertex tint and per-draw native color constants remain separate.

Qualified dynamic detail, including the opaque vertex-alpha and shiny variants,
and `old_lightmap_tangentspace` model lighting retain their exact ambient term.
It uses twice the current quantized source extern24 RGB,
multiplied by signed bump-map Z and current unlit albedo. The ordered native
c18/c20 bump UVs, source texture and sampler remain intact. Dedicated PT-only
descriptor copies carry each completed object's/view's ambient and bump
binding; native sky, environment, child and other pass descriptors are unchanged.
This baseline is evaluated at full resolution outside temporal history.
Native directional/specular terms are not added through this conduit.
Separately, `object_uses_cinematic_lighting` marks the exact model owner
whose dynamic lighting pass receives the script's key and fill. Its material
alias holds the two source RGB values and directions toward the lights.
Primary shading evaluates them once at full resolution. Secondary hits use
the hit owner's values, including for reflections and indirect diffuse light.
These directions have no authored position or radius and stay out of the
world light list. A change in the lighting bank updates the alias history.
The final display write rolls off scripted highlights above 0.8, keeping
channel ratios intact on bright uniforms. Traced radiance, reflections,
bloom inputs from separate effect passes and other owners keep their values.
The qualified default object-lighting pass has its own fixed ambient term.
It multiplies the same authored albedo by twice the pass's packed word14 RGB,
without the live pass's bump-Z factor. This transfer applies to both primary
and secondary hits on opaque surfaces whose later passes do not read their alpha.
Qualified secondary model hits read the same completed owner's quantized
ambient and ordered bump UVs from a compact shared-texture record. The native
baseline remains additive to the authored environment response on both paths.
Opaque one-change-color materials use their authored RGB mask and the current
owner's paint color. The live and default lighting programs supply those
colors and their ambient values from their own native constant slots.
Per-view material aliases also retain the current owner's source color
constants, reflection mask, texture transforms and selected animated images;
their stable identities are shared by primary draws and secondary geometry.
Only the qualified unlit surface families use this alias path.

Source primary textures stay at resident resolution. Secondary-ray albedo uses
an existing authored mip at most 128 texels per side where available. The atlas
is bounded and source frames refresh on image/animation changes, reusing storage
for equal-size frames. Current reflection/emission constants refresh separately
from image decoding. Scene geometry, images and GPU buffers are released when
the mode is disabled.

Authored self-illumination is independent of base albedo and vertex tint. The
admitted default, multichannel and detail source families retain their exact
vertex/control identities and packed animated constants. Their separate mask
images, c18..22 transforms, address modes and point/linear sampling travel in
bounded scene records; native GLSL evaluates fixed expressions rather than an
instruction interpreter. Existing child self-illumination draws remain in the
primary view, while those records supply reflected emission and indirect light.
Pure emissive roots use the native expression directly. Unsupported source
emissive programs retain their original primary draw and do not acquire an
invented emissive response.

The source material bank also contains UI textures and font atlases. Only root
slots referenced by the complete ray geometry receive decoded image storage;
unused slots share one white placeholder. Admission includes offscreen static
triangles and activates later dynamic material slots before BVH refresh. A
referenced malformed image remains an error rather than using the placeholder.

Primary W depth reads the completed source camera's selected c3 row from the
existing material uniform at its fixed ABI offsets. World, reflected and
first-person cameras retain their separate rows and actual distance scales.
The fragment shader distinguishes raw 24-bit source W from normalized fallback
depth, keeping the existing fog and effect passes in the same depth space.

Before traced world/foreground draws, a cheap private D32 prepass writes that
same source-W depth with matching camera, jitter, alpha comparison and stipple.
Its depth values are copied into a storage buffer so the main fragment shader
can reject occluded fragments before tracing. The main draw still writes the
source depth used by fog and effects. This avoids comparing source W against
unrelated projected hardware Z, and each camera phase has its own visibility
preparation. The private image and buffer belong to the optional renderer.

Scene buffers prefer compatible host-visible, coherent device-local memory so
BVH reads stay on the GPU when the device exposes that combination. Host-cached
allocations can skip identical uploads using a comparison; uncached mapped
device memory is written directly without reading it back through the CPU.
Other compatible memory remains a fallback for devices without that memory
type.

## Inactive resource lifecycle

Original and pStencil retain no RT pipelines, descriptors, GPU scene buffers,
private visibility image/framebuffer/pass, visibility storage buffer, CPU BVHs,
immutable previous-history buffer,
decoded RT texture atlas, RT light banks, environment cubemap/depth target, or
sky alias uniform/descriptor banks. There is no RT worker,
scene construction, image refresh or ray dispatch in those modes. The renderer
borrows the existing scene's Mesh through `Renderer::path_tracing_source`; this
does not copy or own assets. Scene owners rebind after renderer replacement.

Leaving Path Tracing waits for the last frame that uses its resources, then
destroys every RT resource and releases vector storage. Loading submissions and
swapchain replacement also retire it; disappearing split-screen views release
their own allocations. Selecting it again constructs fresh RT state on demand.
`Renderer::path_tracing_resources()` reports owned view count and CPU/GPU bytes
for the real selector's lifecycle regression checks, including environment
images and compact sky alias allocations.

## Evidence and remaining boundaries

`path_tracing_multiple_light_shadow_disocclusion` follows a moved caster through
its actual interpolated half-frame and endpoint with a two-light bank.
`path_tracing_animated_light_denoise` verifies convergence while an unrelated
offscreen object and point light animate; `path_tracing_reflection_history`
checks a four-degree smooth-normal change against independent sharp cubemap
highlight endpoints. `path_tracing_foreground_reflection_turn` turns a reflective
camera-attached surface across distinct WORLD sky endpoints and checks its
first changed frame without discarding diffuse history.
`path_tracing_reflected_object_history` moves a reflected
object away from a stationary mirror and checks the new radiance immediately;
`path_tracing_unrelated_reflection_motion` preserves stochastic reflection
convergence while geometry outside that lobe animates.
`path_tracing_denoiser_negative_controls` compiles private
shader mutations restoring each former failure and requires the corresponding
GPU regression to reject it. Compiler modules and mutated copies live only in
the enclosing test scratch. `path_tracing_lighting_storage` covers 4K/8K device
range limits, odd lighting scales, and clamped edge representatives.

Focused CPU checks exercise BVH partitioning, finite ray lengths, all source
alpha comparisons, current poses, animated material refresh, removal of primary
baked radiance, and distinct matte/visor responses. Offscreen Vulkan checks render
actual shadows, emissive lighting and visor reflections, and compare BSP
radiance variants. These component results do not establish launcher delivery,
all-map visual acceptance, original Xbox framebuffer equivalence, or a frame-rate
budget.

The GPU depth regression overlaps red and blue emissive triangles whose supplied
source c3 row reverses their geometric depth order. It checks world, reflection
and first-person row selection and rejects the former fixed-1024 depth path.
Guard-enabled and guard-disabled renders must match exactly for those rows,
material overrides, alpha holes, partial stipple and a ray-lit receiver. A
low-energy mixed point/emissive-light check also compares their combined mean
against the separate contributions. These checks establish component behavior;
native gameplay timing and launcher-selected runtime qualification remain
separate checks.

`path_tracing_grazing_normal` and `path_tracing_grazing_secondary` isolate that
normal-orientation boundary for a primary receiver and a deterministic mirror
continuation. Both compare the authored sun cosine with a geometric-normal
control and retain a real opaque blocker.

`path_tracing_source_primary` checks the primary-black regression, exact
interior baseline, outdoor distant-light exclusion, current local shadows,
reflection energy independence, no repeated cached diffuse field, and two
same-material owners with different/changing ambient uniforms in one frame.
`path_tracing_source_ambient` compares the complete prepared native pixel and
vertex programs, including source brightness quantization and bump-map Z/UVs.
`path_tracing_material_alias` checks actual cruiser and armor source constants,
stable owner identities and shared image storage. Its GPU companion checks two
same-material owners in primary draws and actual mirror intersections, with
independent current colors and ambient terms.

`path_tracing_source_indirect` isolates the secondary static boundary with an
enabled black native sky bank. It checks the authored RGB decode, primary guide
brightness independence, actual secondary intersections and opaque blockers,
current hit albedo, equal energy at one/two bounces, equal irradiance without a
sky, explicitly cache-disabled physical emission,
current local lights, distant-source double counting and GGX continuation.
An occluded weak emitter behind a constant cached wall also checks that the
proposal hint reduces background noise while preserving its mean. Clearing
only the primary hint tag leaves the physical secondary field unchanged.
The CPU color-guide test separately qualifies actual prepared Lockout source
programs and rejects modified or unsupported programs. These are component
controls; native Original/PT interior captures remain a separate acceptance
gate.

`path_tracing_source_opaque_surface` compares actual original/prepared Lockout
source programs against the retained unlit RGB; it does not establish complete
baked output-alpha or native-frame parity. `path_tracing_opaque_detail` checks
the ordered primary detail transform, source samplers/raw texture kills,
prepass/filtered agreement and secondary albedo on the GPU.
`path_tracing_source_panel_surface` additionally isolates the exact visible
Lockout `frozen_panels` and `main_cell_exterior` programs against their original
and prepared images. `path_tracing_panel_detail` uploads their actual decoded
authored mips and source samplers, including the three-stage blend, and compares
raw, source-depth and 16-frame filtered pixels against the scalar-qualified
surface atlas. It requires measurable detail and verifies that reconstruction
preserves it at full screen resolution. These albedo controls do not reconstruct
the source bump or separate specular response.

`path_tracing_vanilla_surface` compares 12,288 varied texture/detail/change-color
cases against literal complete native programs. `path_tracing_vanilla_opening_materials`
checks the admitted families against the current opening map's prepared character
materials. `path_tracing_vanilla_surface_gpu` covers their primary/depth/filtered
and secondary atlas colors, animated color residency, colored point-light
highlights, their actual opaque shadow blocker and the full-resolution reflection
mask. These are bounded material and lighting checks, independent of native
cutscene image acceptance.

`path_tracing_capital_ship` loads both actual introduction hull materials and
checks raw, source-depth and filtered detail color, zero/half/full animated
reflection masks, diffuse energy restoration and an actual reflected secondary
ship hit with a positive unmasked-highlight control. Unit white/colored lights
must retain a nonzero direct highlight within the authored envelope in all three
roles, and an actual blocker must shadow it. A separate no-light sky reflection
control retains the unchanged indirect GGX response.

For native-resolution denoising checks, configure
`HALO2_PATH_TRACING_NATIVE_DENOISE_TESTS=ON` and run
`path_tracing_native_denoise` and `path_tracing_native_fence_denoise`.
These checks use 2560x1388 output with upscaling off and the default ray budget.
The WORLD-scale fence case runs sixteen stationary frames without intermediate
color readbacks or history diagnostics, then checks noise, lighting energy,
history accumulation and Vulkan synchronization validation. The lighting
render pass synchronizes its depth attachment store even though its pipeline
does not write depth during fragment shading.

The source shader's complete detail/bump, gel/gobo and multi-pass combiner
responses are not reconstructed as a physically based BSDF by this adapter.
Per-owner recoloring outside the qualified texture families still needs an
explicit unlit material mapping before complete character-material parity.
Projected-light frustum clipping is exact geometry; its smooth radial radiometric
falloff is optional presentation policy. A source environment color must be
supplied explicitly; the default is black. Reflections cannot include dynamic
objects that the existing camera/admission owner did not submit. Water and
transparent reflections retain their original passes. These boundaries must be
validated and extended before claiming full material or all-scene parity.
