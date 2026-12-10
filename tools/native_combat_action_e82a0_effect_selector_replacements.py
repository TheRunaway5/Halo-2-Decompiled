"""Bind Combat Action's effect selector and genuine E1B40 call route."""

import re

import native_combat_action_e82a0_second_ray_result_replacements as ray
from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRIES = ('e85f6', 'e8633', 'e8638')
INGRESS = ray.JOIN
CALL = 'L_native_e82a0_e8633'
RETURN = 'L_native_e82a0_e8638'
ALTERNATE = 'Le8652'
JOIN = 'Le86b3'
INCLUDE = '#include "gameplay/units/native_tu15_e82a0_effect_selector.hpp"\n'
DETAIL = 'halo2::native_e82a0_effect_selector'
ORIGINAL = ('fb191453c81dc2a736a39fcb1877fda2d3440f5e04b31bc6e44d4f9c7c159cc0',
            'cdddd96cfe81b3f9ea83afc6e6565185613aa46dda7edc5cb1798eeb4aae7fe0',
            '41abaf8ede14140cd846fee1ec988c04833615fe9a5dfe2708d9f88815c2dec6')
PREPARED = ('2b97d786da4a1442b1ab8f70ba7e3bad0f4d059dadb90e57133e17d1749d5351',
            '4897faf155ac31b14d2d340328443b237510d3252225450319586dd20ed29bae',
            '18201a0f84f1a957f97bc1f540328ee79dab115ac0e86f43cf7e41fd3e41ac6f')
SPAN = re.compile(rf'^{INGRESS}:[\s\S]*?(?=^{ALTERNATE}:)', re.M)
BEFORE_SITES = ('e85f6', 'e85fd', 'e8603', 'e8606', 'e8608', 'e860d', 'e8610', 'e8613', 'e8617',
                'e861c', 'e861e', 'e8621', 'e8623', 'e8627', 'e8628', 'e862c', 'e862d', 'e8631')
CALL_SITES = ('e8633',)
AFTER_SITES = ('e8638', 'e863e', 'e8644', 'e8648', 'e864c', 'e8650')
GROUPS = (BEFORE_SITES, CALL_SITES, AFTER_SITES)
SITES = sum(GROUPS, ())
BEFORE_RESUMES = ('e85fd', 'e8603', 'e8606', 'e8617', 'e8628', 'e862d')
AFTER_RESUMES = ('e863e', 'e8644', 'e8648', 'e864c', 'e8650')
ORIGINAL_CALL = ('s.instruction_literal(0xe8633u); '
                 '{const auto target=0xe1b40u;s.push(0xe8633u,0xe8638u);dispatch(s,target,0xe8633u,false);}\n')
NEXT = f'{ALTERNATE}: s.instruction_literal(0xe8652u); s.set(0,r(s.memory,(0x44u+s.gp[7]),4),4,0);\n'


def prepare(raw):
    lines = iter(raw.splitlines(keepends=True))
    parts = tuple(''.join(next(lines, '') for _ in sites) for sites in GROUPS)
    if next(lines, None) is not None or tuple(map(digest, parts)) != ORIGINAL:
        raise ValueError('Canonical E85F6 Combat Action effect selector changed')
    references = tuple(re.sub(r'selected\((0x[0-9a-f]+u),s\.image\)', r'\1',
                              ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', part)) for part in parts)
    if tuple(map(digest, references)) != PREPARED:
        raise ValueError('Prepared E85F6 Combat Action effect selector changed')
    return references


def binding(label, reference, resumes, before):
    choices = ([f'    case 0xe8633u: goto {CALL};\n', f'    case 0xe8652u: goto {ALTERNATE};\n'] if before
               else [f'    case 0xe86b3u: goto {JOIN};\n'])
    for pc in resumes:
        marker = f's.instruction_literal(0x{pc}u);'
        resume = f'L_e82a0_effect_selector_resume_{pc}'
        if reference.count(marker) != 1:
            raise ValueError(f'Prepared E85F6 effect selector continuation changed at {pc}')
        reference = reference.replace(marker, f'{resume}: {marker}', 1)
        choices.append(f'    case 0x{pc}u: goto {resume};\n')
    return (f'{label}:\n'
            f'    switch ({DETAIL}::frame(s, {str(before).lower()})) {{\n'
            '    case 0: break;\n'
            + ''.join(choices)
            + '    default: throw std::logic_error("Unexpected E85F6 effect selector continuation");\n'
            '    }\n' + reference)


def bound_stages(references):
    before, call, after = references
    if (tuple(tuple(CALLBACK.findall(part)) for part in references) != GROUPS
            or not before.startswith(f'{INGRESS}: ') or before.count('s.push(') != 2
            or before.count(f'goto {ALTERNATE};') != 1 or after.count(f'goto {JOIN};') != 1
            or call != ORIGINAL_CALL):
        raise ValueError('Prepared E85F6 effect selector child or branches changed')
    before = before.removeprefix(f'{INGRESS}: ').replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    for original, observed in (
        ('s.flags.shift(s.reg(6,4,0),0x2u,4)', f'{DETAIL}::shift_left<false>(s,s.reg(6,4,0),2)'),
        ('s.flags.shift(s.reg(2,4,0),s.reg(1,1,0),4)', f'{DETAIL}::shift_left<true>(s,s.reg(2,4,0),s.reg(1,1,0))'),
    ):
        if before.count(original) != 1:
            raise ValueError('Prepared E85F6 effect selector shift changed')
        before = before.replace(original, observed, 1)
    call = (f'{CALL}:\n'
            f'    if ({DETAIL}::call(s, [&] {{ dispatch(s,0xe1b40u,0xe8633u,false); }})) goto {RETURN};\n'
            + call.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,'))
    return binding(INGRESS, before, BEFORE_RESUMES, True), call, binding(RETURN, after, AFTER_RESUMES, False)


def install(canonical, output):
    raw = function(canonical, 'run_e82a0')
    owner = function(output, 'run_e82a0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    if (not original or not current or output.count(owner) != 1
            or any(owner.count(f'\n{label}:') != 1 for label in (INGRESS, ALTERNATE, JOIN))):
        raise ValueError('Canonical E85F6 effect selector owner changed')
    references = prepare(original[0])
    bound = ''.join(bound_stages(references))
    after = owner[current.end():]
    if current[0] == bound and output.count(INCLUDE) == 1 and after.startswith((NEXT, f'{ALTERNATE}:\n')):
        return output, list(ENTRIES)
    if current[0] != ''.join(references) or INCLUDE in output or not after.startswith(NEXT):
        raise ValueError('Prepared E85F6 effect selector or alternate continuation changed')
    return INCLUDE + output.replace(owner, owner[:current.start()] + bound + after, 1), list(ENTRIES)
