"""Bind the original first ray call and both result routes of Combat Action."""

import re

import native_combat_action_e82a0_ray_setup_replacements as setup
from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRIES = ('e844b', 'e8450')
INGRESS = setup.JOIN
RESULT = 'L_native_e82a0_e8450'
EXIT = 'Le84ca'
INCLUDE = '#include "gameplay/units/native_tu15_e82a0_ray_result.hpp"\n'
DETAIL = 'halo2::native_e82a0_ray_result'
ORIGINAL = ('1451bcac95c8ae3aa48ea1ecd4dbb1c66e28a8400b46a4f77a6821abba408d55',
            '01ade9c7dec61d43ebb44d9f67d8ba324fd5bf692afa5791c398ed8adfb1e841')
PREPARED = ('b2b8a13a2152882b05c34001218bc3a17df4f6bf010a7abeea43f411a1240a4e',
            '35d91d36104437f70f183f08e8d30954b684823ed814a96ca87214977ad18f91')
SPAN = re.compile(
    rf'^(?:{INGRESS}:|{setup.ORIGINAL_SITE}\(0xe844bu\);)[\s\S]*?(?=^{EXIT}:)', re.M
)
CALL_SITES = ('e844b',)
RESULT_SITES = ('e8450', 'e8452', 'e8454', 'e845d', 'e8465', 'e846b', 'e846f', 'e8475', 'e847b',
                'e8481', 'e8485', 'e848b', 'e8491', 'e8497', 'e849b', 'e84a1', 'e84a7', 'e84a9',
                'e84b0', 'e84b7', 'e84be', 'e84c2', 'e84c6')
SITES = CALL_SITES + RESULT_SITES
RESUMES = ('e845d', 'e8465', 'e846b', 'e8475', 'e847b', 'e8481', 'e848b', 'e8491', 'e8497',
           'e84a1', 'e84a7', 'e84b0', 'e84b7', 'e84be', 'e84c2', 'e84c6')


def prepare(raw):
    call, result = raw.split('\n', 1)
    parts = (call + '\n', result)
    if tuple(map(digest, parts)) != ORIGINAL:
        raise ValueError('Canonical E844B first ray call or result changed')
    references = tuple(re.sub(r'selected\((0x[0-9a-f]+u),s\.image\)', r'\1',
                              ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', part))
                       for part in parts)
    if tuple(map(digest, references)) != PREPARED:
        raise ValueError('Prepared E844B first ray call or result changed')
    return references


def bound_stages(references):
    call, result = references
    if (call != setup.NEXT or tuple(CALLBACK.findall(result)) != RESULT_SITES or
            result.count('goto Le84a9;') != 1 or result.count(f'goto {EXIT};') != 1):
        raise ValueError('Prepared E844B child or first-ray result routes changed')
    call = (
        f'{INGRESS}:\n'
        f'    if ({DETAIL}::cast_first_ray(s, [&] {{ dispatch(s,0x16c620u,0xe844bu,false); }})) goto {RESULT};\n'
        + call.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    )
    for name in ('mul', 'add'):
        namespace = 'native_tu15_leaves' if name == 'mul' else 'native_world_leaves_detail'
        result = result.replace(f'_mm_{name}_ss(', f'halo2::{namespace}::ordered_{name}_ss(')
    resumes = []
    for pc in RESUMES:
        marker = f's.instruction_literal(0x{pc}u);'
        label = f'L_e82a0_ray_result_resume_{pc}'
        if result.count(marker) != 1:
            raise ValueError(f'Prepared E844B first-ray result resume changed at {pc}')
        result = result.replace(marker, f'{label}: {marker}', 1)
        resumes.append(f'    case 0x{pc}u: goto {label};\n')
    return (call,
            f'{RESULT}:\n'
            f'    switch ({DETAIL}::position(s)) {{\n'
            '    case 0: break;\n'
            f'    case 0xe84cau: goto {EXIT};\n'
            + ''.join(resumes)
            + '    default: throw std::logic_error("Unexpected E844B first-ray continuation");\n'
            '    }\n' + result)


def install(canonical, output):
    raw = function(canonical, 'run_e82a0')
    owner = function(output, 'run_e82a0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    if (not original or not current or output.count(owner) != 1 or owner.count(f'\n{INGRESS}:') != 1
            or owner.count('\nLe84a9:') != 1 or owner.count(f'\n{EXIT}:') != 1):
        raise ValueError('Canonical E844B first-ray result owner changed')
    references = prepare(original[0])
    bound = ''.join(bound_stages(references))
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, list(ENTRIES)
    if current[0] != f'{INGRESS}: ' + ''.join(references) or INCLUDE in output:
        raise ValueError('Prepared E844B first ray stage or legacy child changed')
    return INCLUDE + output.replace(owner, owner[:current.start()] + bound + owner[current.end():], 1), list(ENTRIES)
