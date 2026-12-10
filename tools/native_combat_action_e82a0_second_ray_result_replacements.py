"""Bind the second Combat Action ray's projection and endpoint selection."""

import re

import native_combat_action_e82a0_second_ray_replacements as second_ray
from native_combat_action_e82a0_ray_setup_replacements import ORIGINAL_SITE
from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRIES = ('e84ef', 'e85db', 'e85de')
HIT = second_ray.HIT
MISS = second_ray.MISS
FALLBACK = 'Le85de'
JOIN = 'Le85f6'
INCLUDE = '#include "gameplay/units/native_tu15_e82a0_second_ray_result.hpp"\n'
DETAIL = 'halo2::native_e82a0_second_ray_result'
ORIGINAL = ('edcacba000f92811d41c78b1ada160187ee006988397444f1ed5628b4729be39',
            '2ecd494d80c869f7a3131751290a15bdfc3b1dd9c0ec81c7912fd14482aaa375',
            '97317f76c2d9d0042a6bbdb13a5cccb9315b8b1b3afd7dcc620142b5c9e98a3a',
            '5a98112d84585a34a7ec27c798822aa80d41fe27d7d32bdc3429984ee5013eb0')
PREPARED = ('c47eb26fb5ff9306ba70ac0127ae5ce0f3624457b401a87bd17fc7d667f6b797',
            'ca2cda49cf76d2d253814097ff7bc57d15c39243a1f86ed38a07dbb7c1901193',
            '76a73afa85fbbe583961be29b6e5475e0e55d4d7fcaf11f73d0ed60f0e4ae8d0',
            '4670126657d0dc7a0c1e9108e5a426185b22bd3ed80f61174df24de7b7ea8fd5')
SPAN = re.compile(rf'^(?:{HIT}:|{ORIGINAL_SITE}\(0xe84efu\);)[\s\S]*?(?=^{JOIN}:)', re.M)
GROUPS = (
    ('e84ef', 'e84f5', 'e84fe', 'e8504', 'e850a', 'e8510', 'e8519', 'e8522', 'e8528', 'e852c', 'e8530',
     'e8536', 'e853a', 'e853e', 'e8544', 'e8548', 'e854c', 'e8552', 'e8556', 'e855a', 'e855e', 'e8564',
     'e8568', 'e856c', 'e8570', 'e8574', 'e8577', 'e857b', 'e8583', 'e8587', 'e858b', 'e858f', 'e8592'),
    ('e8594', 'e859d', 'e85a1', 'e85a5', 'e85ab', 'e85b4', 'e85b8', 'e85bc', 'e85c2', 'e85cb', 'e85cf',
     'e85d3', 'e85d9'),
    ('e85db',),
    ('e85de', 'e85e2', 'e85e6', 'e85ea', 'e85ee', 'e85f2'),
)
SITES = sum(GROUPS, ())
HIT_RESUMES = ('e84f5', 'e84fe', 'e8504', 'e850a', 'e8510', 'e8519', 'e8522', 'e8528', 'e8536', 'e8544',
               'e8552', 'e8564', 'e8583', 'e859d', 'e85ab', 'e85b4', 'e85c2', 'e85cb', 'e85d9')
FALLBACK_RESUMES = ('e85e2', 'e85e6', 'e85ea', 'e85ee', 'e85f2')
NEXT = f'{JOIN}: s.instruction_literal(0xe85f6u); s.set(5,r(s.memory,(0xdcu+s.gp[4]),4),4,0);\n'


def prepare(raw):
    lines = iter(raw.splitlines(keepends=True))
    parts = tuple(''.join(next(lines, '') for _ in sites) for sites in GROUPS)
    if next(lines, None) is not None or tuple(map(digest, parts)) != ORIGINAL:
        raise ValueError('Canonical E84EF second ray result changed')
    references = tuple(re.sub(r'selected\((0x[0-9a-f]+u),s\.image\)', r'\1',
                              ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', part)) for part in parts)
    if tuple(map(digest, references)) != PREPARED:
        raise ValueError('Prepared E84EF second ray result changed')
    return references


def binding(label, reference, resumes, hit):
    choices = [f'    case 0xe85f6u: goto {JOIN};\n']
    if hit:
        choices.append(f'    case 0xe85deu: goto {FALLBACK};\n')
    for pc in resumes:
        marker = f's.instruction_literal(0x{pc}u);'
        resume = f'L_e82a0_second_ray_result_resume_{pc}'
        if reference.count(marker) != 1:
            raise ValueError(f'Prepared E84EF second ray result resume changed at {pc}')
        reference = reference.replace(marker, f'{resume}: {marker}', 1)
        choices.append(f'    case 0x{pc}u: goto {resume};\n')
    return (f'{label}:\n'
            f'    switch ({DETAIL}::position(s, {str(hit).lower()})) {{\n'
            '    case 0: break;\n'
            + ''.join(choices)
            + '    default: throw std::logic_error("Unexpected E84EF second ray result continuation");\n'
            '    }\n' + reference)


def bound_stages(references):
    projection, correction, miss, fallback = references
    if (tuple(tuple(CALLBACK.findall(part)) for part in references) != GROUPS
            or projection.count(f'goto {FALLBACK};') != 1 or correction.count(f'goto {JOIN};') != 1
            or not miss.startswith(f'{MISS}: ') or not fallback.startswith(f'{FALLBACK}: ')):
        raise ValueError('Prepared second ray result branches changed')
    hit = projection + correction
    for intrinsic, operation in (('mul', 'native_tu15_leaves::ordered_mul_ss'),
                                 ('add', 'native_world_leaves_detail::ordered_add_ss'),
                                 ('sub', 'native_tu15_leaves::ordered_difference_ss')):
        hit = hit.replace(f'_mm_{intrinsic}_ss(', f'halo2::{operation}(')
    return (binding(HIT, hit, HIT_RESUMES, True),
            f'{MISS}:\n'
            f'    if ({DETAIL}::clear_miss(s)) goto {FALLBACK};\n' + miss.removeprefix(f'{MISS}: '),
            binding(FALLBACK, fallback.removeprefix(f'{FALLBACK}: '), FALLBACK_RESUMES, False))


def install(canonical, output):
    raw = function(canonical, 'run_e82a0')
    owner = function(output, 'run_e82a0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    if (not original or not current or output.count(owner) != 1 or owner.count(f'\n{HIT}:') != 1
            or any(owner.count(f'\n{label}:') != 1 for label in (MISS, FALLBACK, JOIN))
            or raw.count(f'goto {JOIN};') != 2):
        raise ValueError('Canonical E84EF second ray result owner changed')
    references = prepare(original[0])
    bound = ''.join(bound_stages(references))
    after = owner[current.end():]
    if current[0] == bound and output.count(INCLUDE) == 1 and after.startswith((NEXT, f'{JOIN}:\n')):
        return output, list(ENTRIES)
    if current[0] != f'{HIT}: ' + ''.join(references) or INCLUDE in output or not after.startswith(NEXT):
        raise ValueError('Prepared E84EF second ray result or legacy continuation changed')
    return INCLUDE + output.replace(owner, owner[:current.start()] + bound + after, 1), list(ENTRIES)
