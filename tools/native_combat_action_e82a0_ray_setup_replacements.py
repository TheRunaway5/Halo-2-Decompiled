"""Bind the original E83EA normalization gate and first ray-cast arguments."""

import re

import native_combat_action_e82a0_effect_delta_replacements as delta
from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRIES = ('e83ea', 'e83fb')
RAY = 'L_native_e82a0_e83fb'
JOIN = 'L_native_e82a0_e844b'
INCLUDE = '#include "gameplay/units/native_tu15_e82a0_ray_setup.hpp"\n'
DETAIL = 'halo2::native_e82a0_ray_setup'
ORIGINAL_SITE = r'if\(s\.services\.instruction\)\{s\.services\.instruction'
SPAN = re.compile(
    rf'^(?:{delta.INGRESS}:|{ORIGINAL_SITE}\(0xe83eau\);)[\s\S]*?'
    rf'(?=^(?:{JOIN}:|{ORIGINAL_SITE}\(0xe844bu\);|s\.instruction_literal\(0xe844bu\);))', re.M,
)
GATE_SITES = ('e83ea', 'e83ef', 'e83f2', 'e83f5')
RAY_SITES = ('e83fb', 'e8403', 'e8409', 'e840d', 'e840e', 'e8410', 'e8414', 'e841a', 'e8420', 'e8422',
             'e8426', 'e842a', 'e842b', 'e842f', 'e8435', 'e843b', 'e843c', 'e8440', 'e8445')
SITES = GATE_SITES + RAY_SITES
ORIGINAL = ('1d4d9013ca07d6c1194381cf72a63e606ab3c7768715bbf22fc51eab223c9ce8',
            '539c7f6e7ecfd4c2552170e22cf2af125d8e8ce1535d21f6ebc9548051a96b56')
PREPARED = ('9659cf073eb259f1329db7ad25f63df12dd0667d9c0097c3676ca6836333dc7d',
            'aafad7e8640a138ff019f63e9ee99d98eb0444c8867df7b0e7f648eb7ab9a4c0')
RESUMES = ('e8403', 'e8409', 'e840e', 'e8410', 'e841a', 'e8420', 'e8422', 'e842b', 'e8435', 'e843b',
           'e843c', 'e8445')
NEXT = ('s.instruction_literal(0xe844bu); {const auto target=0x16c620u;'
        's.push(0xe844bu,0xe8450u);dispatch(s,target,0xe844bu,false);}\n')


def prepare(raw):
    lines = raw.splitlines(keepends=True)
    gate, ray = ''.join(lines[:len(GATE_SITES)]), ''.join(lines[len(GATE_SITES):])
    if (digest(gate), digest(ray)) != ORIGINAL:
        raise ValueError('Canonical E83EA gate or argument phase changed')
    references = tuple(re.sub(r'selected\((0x[0-9a-f]+u),s\.image\)', r'\1',
                              ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase))
                       for phase in (gate, ray))
    if tuple(map(digest, references)) != PREPARED:
        raise ValueError('Prepared E83EA gate or argument phase changed')
    return references


def bound_stages(references):
    gate, ray = references
    if (tuple(CALLBACK.findall(gate)) != GATE_SITES or not gate.startswith(delta.AFTER) or
            gate.count('goto Le85f6;') != 1 or tuple(CALLBACK.findall(ray)) != RAY_SITES or ray.count('s.push(') != 6):
        raise ValueError('Prepared E83EA child, bypass or ray argument order changed')
    prefix = (delta.NATIVE_HANDOFF
              + '    case 0: break;\n'
              + f'    case 0xe83fbu: goto {RAY};\n'
              + '    case 0xe85f6u: goto Le85f6;\n'
              + '    default: throw std::logic_error("Unexpected E83EA gate continuation");\n'
              + '    }\n' + gate.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,'))
    ray = ray.replace('_mm_mul_ss(', 'halo2::native_tu15_leaves::ordered_mul_ss(')
    ray = ray.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    resumes = []
    for pc in RESUMES:
        marker = f's.instruction_literal(0x{pc}u);'
        label = f'L_e82a0_ray_setup_resume_{pc}'
        if ray.count(marker) != 1:
            raise ValueError(f'Prepared E83FB ray argument resume changed at {pc}')
        ray = ray.replace(marker, f'{label}: {marker}', 1)
        resumes.append(f'    case 0x{pc}u: goto {label};\n')
    return (prefix,
            (f'{RAY}:\n'
             f'    switch ({DETAIL}::arguments(s)) {{\n'
             '    case 0: break;\n'
             f'    case 0xe844bu: goto {JOIN};\n'
             + ''.join(resumes)
             + '    default: throw std::logic_error("Unexpected E83FB ray continuation");\n'
             '    }\n' + ray))


def install(canonical, output):
    raw = function(canonical, 'run_e82a0')
    owner = function(output, 'run_e82a0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    if (not original or not current or output.count(owner) != 1 or
            owner.count(f'\n{delta.INGRESS}:') != 1 or owner.count('\nLe85f6:') != 1):
        raise ValueError('Canonical E83EA ray setup owner changed')
    references = prepare(original[0])
    bound = ''.join(bound_stages(references))
    after = owner[current.end():]
    if current[0] == bound and output.count(INCLUDE) == owner.count(f'\n{JOIN}:') == 1:
        if after.startswith((f'{JOIN}: ' + NEXT, f'{JOIN}:\n')):
            return output, list(ENTRIES)
    if (current[0] != f'{delta.INGRESS}: ' + ''.join(references) or
            INCLUDE in output or not after.startswith(NEXT)):
        raise ValueError('Prepared E83EA gate, ray argument continuation or legacy child changed')
    return INCLUDE + output.replace(owner, owner[:current.start()] + bound + f'{JOIN}: ' + after, 1), list(ENTRIES)
