"""Bind the TU1.5 object-shape phase in the standalone AI Frame owner."""

import re

import native_collision_ray_object_shape_replacements as object_shape


ENTRY = object_shape.ENTRY
OWNER = object_shape.OWNER
CANONICAL = '0bc8ff514c3b0f762772e606886ea6353cddbf89c538f1dc398ce3f7141aab1c'
ORIGINAL = '8ed4b5ab79c139293bba7309ed66e4d0d52d81d8bcbabf1a104cad7331bd272b'
PREPARED = 'b8afd052362754bb01e04cd7e04833da4cc2ab7bebc8e02782d06451a4b938d1'
CHILD = '2ebf817b968330d41cbd2d954551dd8f9e310cec7599d8b4380f2c99880d9140'
DISPATCH = '1cf61f52187c986d02510a40d28a466d95589b66af5521ade12ae9640085e28b'
IMAGE_GUARD = 's.image == SourcePhysicsContactImage::TitleUpdate15'
FORWARDED = '{const auto target=0x16c370u;s.push(0x16cbdcu,0x16cbe1u);dispatch(s,target,0x16cbdcu,false);}'
DIRECT = 's.push(0x16cbdcu,0x16cbe1u);run_16c370(s);'
FORWARD = 'dispatch(s,0x16c370u,0x16cbdcu,false);'
PUBLIC_IMAGE = re.compile(r'^void source_run_ai_frame_tu15\(M &m,std::uint32_t entry,\n[\s\S]*?'
                          r'^    constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;\n'
                          r'    FpScope scope\(fp\);LiveState s\{m,observe,services,image\};s.load\(abi\);', re.M)
SPAN = re.compile(r'^(?:L_native_observed_object_shape:|s\.instruction_literal\(0x16cbb7u\);)'
                  r'[\s\S]*?(?=^L16cc20:)', re.M)
PUSH_WORD = re.compile(r'halo2::native_two_bone_solve::push_word\(s,([^;\n]+)\);')
SELECTION = re.compile(r'\bselected\((0x[0-9a-f]+u),s\.image\)')
MAP_CASE = re.compile(r'case (0x[0-9a-f]+u):return (0x[0-9a-f]+u);')


def bound_stage(prepared):
    if object_shape.digest(prepared) != PREPARED or prepared.count(FORWARDED) != 1:
        raise ValueError('Prepared AI Frame object-shape dispatch changed')
    stage = object_shape.bound_stage(prepared.replace(FORWARDED, DIRECT, 1))
    stage = stage.replace(f'if ({object_shape.DETAIL}::enabled())',
                          f'if ({IMAGE_GUARD} && {object_shape.DETAIL}::enabled())')
    stage = stage.replace('run_16c370(v);', FORWARD.replace('dispatch(s,', 'dispatch(v,'), 1)
    stage = stage.replace('run_16c370(s);', FORWARD, 1)
    # Keep the translated alternate-image push, and match hardware fault order in TU1.5 rollback.
    stage, pushes = PUSH_WORD.subn(lambda m: f'if ({IMAGE_GUARD}) {m[0]} else s.push({m[1]});', stage)
    if pushes != 12 or tuple(object_shape.CALLBACK.findall(stage)) != object_shape.SITES:
        raise ValueError('Prepared AI Frame object-shape rollback changed')
    return stage


def authenticate(canonical):
    raw = object_shape.function(canonical, 'run_' + OWNER)
    original = object_shape.SPAN.search(raw)
    dispatcher, = (line for line in canonical.splitlines() if line.startswith('static void dispatch(WorldState &s,'))
    selector, = (line for line in canonical.splitlines() if line.startswith('std::uint32_t selected('))
    operands = dict(MAP_CASE.findall(selector))
    if (object_shape.digest(raw) != CANONICAL or not original or object_shape.digest(original[0]) != ORIGINAL or
            object_shape.digest(dispatcher) != DISPATCH or 'if(target==selected(0x16c370u' in dispatcher or
            not dispatcher.endswith('s.required(site,target,tail);}') or not PUBLIC_IMAGE.search(canonical) or
            object_shape.digest(object_shape.function(canonical, 'run_ba9e0')) != CHILD or
            any(operands.get(word) != word for word in SELECTION.findall(original[0]))):
        raise ValueError('Canonical AI Frame object-shape owner or forwarded child changed')
    return original[0]


def install(canonical, output):
    original = authenticate(canonical)
    reference = SELECTION.sub(r'\1', original)
    reference = object_shape.ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', reference)
    bound = bound_stage(reference)
    owner = object_shape.function(output, 'run_' + OWNER)
    current = SPAN.search(owner)
    if (not current or output.count(owner) != 1 or any(owner.count(f'\n{label}:') != 1
            for label in ('L16cb3d', 'L16cc20', 'L16cbef', 'L16cbf2', 'L16cc07'))):
        raise ValueError('Prepared AI Frame object-shape boundary changed')
    if current[0] == bound and output.count(object_shape.INCLUDE) == 1:
        return output, [ENTRY]
    if current[0] != reference or object_shape.INCLUDE in output:
        raise ValueError('Prepared AI Frame object-shape owner changed')
    new_owner = owner[:current.start()] + bound + owner[current.end():]
    return object_shape.INCLUDE + output.replace(owner, new_owner, 1), [ENTRY]
