"""Bind the original FE665 projectile contact length and branch gates."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_contact_motion_replacements import JOIN
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK
from native_projectile_update_boundaries_replacements import SCOPE


ENTRY = 'fe665'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_contact_length.hpp"\n'
DETAIL = 'halo2::native_projectile_contact_length'
LANDING = 'L_projectile_contact_length_fe6a3'
SPAN = re.compile(
    rf'^(?:{JOIN}:|[^\n]*instruction\(0xfe665u\);)[\s\S]*?'
    rf'(?=^(?:{LANDING}:|[^\n]*instruction(?:_literal)?\(0xfe6a3u\);))', re.M,
)
RAW_PIN = '46282777ff03bcc1236e6efbed983847ce585b7408a38c9dcc223a7455247684'
PREPARED_PIN = '5cdf98306029d856cc6dcf1bca4cb169008717315c000f372dd49d07db631239'
SITES = ('fe665', 'fe66a', 'fe672', 'fe675', 'fe67c', 'fe67f', 'fe680', 'fe683',
         'fe689', 'fe690', 'fe692', 'fe69a', 'fe69d', 'fe69e', 'fe6a1')
RESUMES = ('fe66a', 'fe672', 'fe67c', 'fe689', 'fe690', 'fe69a')


def bound(reference):
    if digest(reference) != PREPARED_PIN or tuple(CALLBACK.findall(reference)) != SITES:
        raise ValueError('Prepared projectile contact length changed')
    body = reference
    for before, after in (
        ('s.push(0xfe665u,0xfe66au);', 'halo2::native_two_bone_solve::push_word(s,0xfe665u,0xfe66au);'),
        ('s.fp.st(0)=add(s.fp.st(0),ext(f(r(s.memory,(0xacu+s.gp[4]),4))));',
         f'{DETAIL}::memory_arithmetic<false>(s,s.gp[4]+0xacu);'),
        ('s.fp.st(0)=mul(s.fp.st(0),ext(f(r(s.memory,(0x46a0ccu),4))));',
         f'{DETAIL}::memory_arithmetic<true>(s,0x46a0ccu);'),
        ('w(s.memory,s.observe,0xfe689u,(0x80u+s.gp[4]),4,u(spill(s.fp.st(0))));s.fp.pop();',
         f'{DETAIL}::publish_length(s);'),
    ):
        if body.count(before) != 1:
            raise ValueError('Prepared projectile contact length operand changed')
        body = body.replace(before, after, 1)
    routes = {'fe6a3': LANDING, 'fe6c5': 'Lfe6c5'}
    for pc in RESUMES:
        label = f'L_projectile_contact_length_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        body = body.replace(marker, f'{label}: {marker}', 1)
        routes[pc] = label
    return (
        f'{JOIN}:\n    switch ({DETAIL}::run(s, [&](auto target, auto site, bool tail) {{\n'
        '        dispatch(s,target,site,tail);\n'
        '    })) {\n'
        '    case 0: break;\n'
        + ''.join(f'    case 0x{pc}u: goto {target};\n' for pc, target in routes.items())
        + '    default: throw std::logic_error("Unexpected projectile contact length continuation");\n'
        '    }\n' + body
    )


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, []
    raw = function(canonical, 'run_fdeb0')
    owner = function(prepared, 'run_fdeb0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    if (not original or not current or digest(original[0]) != RAW_PIN or
            raw.count(SCOPE) != 1 or owner.count(SCOPE) != 1 or prepared.count(owner) != 1 or
            owner.count(f'\n{JOIN}:') != 1 or owner.count('\nLfe6c5:') != 1):
        raise ValueError('Canonical projectile contact length owner or edge changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original[0])
    replacement = bound(reference)
    if current[0] == replacement and prepared.count(INCLUDE) == owner.count(f'\n{LANDING}:') == 1:
        return prepared, [ENTRY]
    landing = 's.instruction_literal(0xfe6a3u);'
    if (current[0] != f'{JOIN}: ' + reference or INCLUDE in prepared or
            not owner[current.end():].startswith(landing) or owner.count(landing) != 1):
        raise ValueError('Prepared projectile contact length ingress or continuation changed')
    body = owner[:current.start()] + replacement + f'{LANDING}: ' + owner[current.end():]
    return INCLUDE + prepared.replace(owner, body, 1), [ENTRY]
