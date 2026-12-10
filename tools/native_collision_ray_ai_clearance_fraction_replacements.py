"""Bind the AI Frame ray clearance scope with its original required dispatch."""

import re

import native_collision_ray_clearance_fraction_replacements as clearance
from native_collision_ray_replacements import route
from native_model_marker_lookup_replacements import digest, function


ENTRY = clearance.ENTRY
INCLUDE = '#include "physics/runtime/native_tu15_ai_frame_collision_ray_clearance.hpp"\n'
DETAIL = 'halo2::native_tu15_ai_frame_collision_ray_clearance'
ORIGINAL_OWNER = '0bc8ff514c3b0f762772e606886ea6353cddbf89c538f1dc398ce3f7141aab1c'
ORIGINAL = '2d7e37beba26812288a949d9b136be8f1b134cd3563a3ab3ad64abce76cd8a99'
RETAINED = '8f18fe5dc2d70835b8d6861fc6ae96fb147cf47d887ec6b117bde5411d08005f'
GROUPED = '615c70fe1bfaf8911eb644d2ee788157f7e7dfedf7a6efa159150961464395c9'
DISPATCH = '1cf61f52187c986d02510a40d28a466d95589b66af5521ade12ae9640085e28b'
LOCAL_LEAF = '05f30a09868e72cfc4ce7a23ba34c915027d96c95c4f00cc13b5cd71a012836a'
SELECTED = re.compile(r'selected\((0x[0-9a-f]+u),s\.image\)')
RETAINED_CALL = '{const auto target=0x11e600u;s.push(0x16ce60u,0x16ce65u);dispatch(s,target,0x16ce60u,false);}'
COMMON_CALL = 's.push(0x16ce60u,0x16ce65u);run_11e600(s);'
FORWARDED = 'dispatch(s,0x11e600u,0x16ce60u,false);'
AI_SPILL = 'native_single_spill('
COMMON_SPILL = 'halo2::native_bsp_segment_detail::spill_reference('
C1 = 's.fp.status&=~0x200u;'


def references(canonical):
    original = function(canonical, 'run_16c620')
    span = clearance.SPAN.search(original)
    public = function(canonical, 'source_run_ai_frame_tu15')
    dispatcher = function(canonical, 'dispatch')
    if (route(canonical) != 'AI frame' or digest(original) != ORIGINAL_OWNER or
            not span or digest(span[0]) != ORIGINAL or digest(dispatcher) != DISPATCH or
            '0x11e600u' in dispatcher or not dispatcher.endswith('s.required(site,target,tail);}') or
            digest(function(canonical, 'run_14cdb0')) != LOCAL_LEAF or
            'constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;' not in public or
            'case 0x16c620u:run_16c620(s);break;' not in public):
        raise ValueError('Canonical AI Frame collision-ray clearance, image, or child routes changed')
    reference = SELECTED.sub(r'\1', clearance.ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', span[0]))
    lines = '\n'.join(clearance.POPS)
    grouped = reference.replace(lines, 'if(!s.try_pop_registers<7,6,5,3>(0x16ce8du)){\n    '
                                + '\n    '.join(clearance.POPS) + '\n}', 1)
    if digest(reference) != RETAINED or digest(grouped) != GROUPED:
        raise ValueError('Prepared AI Frame collision-ray grouped POP changed')
    return reference, grouped


def bound_stage(reference):
    if (digest(reference) not in (RETAINED, GROUPED) or reference.count(RETAINED_CALL) != 1 or
            reference.count(C1) != 2 or reference.count(AI_SPILL) != 1):
        raise ValueError('Prepared AI Frame collision-ray clearance changed')
    common = reference.replace(RETAINED_CALL, COMMON_CALL, 1)
    common = common.replace(C1, '').replace(AI_SPILL, COMMON_SPILL, 1)
    bound = clearance.bound_stage(common)
    if bound.count('run_11e600(s);') != 2 or bound.count(COMMON_SPILL) != 1:
        raise ValueError('Shared collision-ray clearance lost its child or legacy x87 continuation')
    bound = bound.replace('run_11e600(s);', FORWARDED)
    bound = bound.replace(COMMON_SPILL, AI_SPILL, 1)

    # Preserve the AI copy's historical operations if the exact scoped x87
    # sequence refuses this input. The active scoped reciprocal shares x87 I/O.
    for pc in ('16cdef', '16cdf3'):
        pattern = re.compile(r'(^[ \t]+observe_reciprocal\(0x' + pc + r'u\);[^\n]+)', re.M)
        bound, replacements = pattern.subn(r'\1' + C1, bound, count=1)
        if replacements != 1:
            raise ValueError(f'AI Frame legacy reciprocal C1 continuation changed at {pc}')

    marker = 's.instruction_literal(0x16cdb4u);'
    prefix, retained = bound.split(marker, 1)
    entry, native = prefix.split('\n', 1)
    bound = (entry + f'\n    if ({DETAIL}::enabled(s)) {{\n' +
             ''.join('    ' + line + '\n' for line in native.splitlines()) + '    }\n' + marker + retained)
    finish = f'if ({clearance.DETAIL}::try_finish(s)) return;'
    if bound.count(finish) != 1:
        raise ValueError('Shared collision-ray clearance return ingress changed')
    return bound.replace(finish, f'if ({DETAIL}::enabled(s) && {clearance.DETAIL}::try_finish(s)) return;', 1)


def install(canonical, output):
    references_by_group = references(canonical)
    owner = function(output, 'run_16c620')
    prepared = clearance.SPAN.search(owner)
    dispatcher = function(output, 'dispatch')
    if (not prepared or output.count(owner) != 1 or '0x11e600u' in dispatcher or
            dispatcher.count('s.required(site,target,tail);') != 1 or
            any(owner.count('\n' + label + ':') != 1 for label in ('L16cdb4', 'L16ce86'))):
        raise ValueError('Prepared AI Frame collision-ray clearance entry or required dispatch changed')
    phases = tuple(bound_stage(reference) for reference in references_by_group)
    if prepared[0] in phases and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if prepared[0] not in references_by_group or INCLUDE in output:
        raise ValueError('Prepared AI Frame collision-ray clearance continuation changed')
    phase = phases[references_by_group.index(prepared[0])]
    return INCLUDE + output.replace(owner, owner[:prepared.start()] + phase + owner[prepared.end():], 1), [ENTRY]
