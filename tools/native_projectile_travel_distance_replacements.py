"""Bind the original TU1.5 projectile travel-distance update."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK
from native_projectile_update_boundaries_replacements import SCOPE


ENTRY = 'fe997'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_travel_distance.hpp"\n'
DETAIL = 'halo2::native_projectile_travel_distance'
SPAN = re.compile(r'^Lfe997:[\s\S]*?(?=^Lfea40:)', re.M)
RAW_PIN = '90ea018208b2e17e948ccba964be26ffbe5d6ec1f7f99fb9935ae171bec26014'
PREPARED_PIN = '1741b2eb3e49b0ecf3499c38c08f0b4247567cc366434bd986e600a4ad057d02'
RESUMES = (
    'fe99d', 'fe9ac', 'fe9b9', 'fe9be', 'fe9c3', 'fe9c8', 'fe9cb', 'fe9ce',
    'fe9d2', 'fe9d9', 'fe9db', 'fe9df', 'fe9e2', 'fe9e5', 'fe9e9', 'fe9f4',
    'fe9f8', 'fea01', 'fea0a', 'fea13', 'fea18', 'fea1e', 'fea22', 'fea2a',
    'fea30', 'fea37',
)


def bound(reference):
    sites = CALLBACK.findall(reference)
    if (digest(reference) != PREPARED_PIN or not reference.startswith('Lfe997: ') or
            len(sites) != 39 or not set(RESUMES).issubset(sites)):
        raise ValueError('Prepared projectile travel-distance instructions changed')
    body = reference.removeprefix('Lfe997: ')
    for before, after, count in (
        ('_mm_sub_ss(', f'{DETAIL}::ordered_difference_ss(', 3),
        ('s.push(0xfea13u,0xfea18u);', 'halo2::native_two_bone_solve::push_word(s,0xfea13u,0xfea18u);', 1),
        ('s.fp.st(0)=add(s.fp.st(0),ext(f(r(s.memory,(0x168u+s.gp[5]),4))));',
         f'{DETAIL}::accumulate_distance(s);', 1),
        ('w(s.memory,s.observe,0xfea24u,(0x168u+s.gp[5]),4,u(spill(s.fp.st(0))));s.fp.pop();',
         f'{DETAIL}::publish_distance(s);', 1),
    ):
        if body.count(before) != count:
            raise ValueError('Prepared projectile travel-distance operation changed')
        body = body.replace(before, after)
    routes = [f'    case 0x{label}u: goto L{label};\n' for label in ('fefc3', 'fea79', 'fea40')]
    for pc in RESUMES:
        label = f'L_projectile_travel_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        body = body.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return ('Lfe997:\n'
            + f'    switch ({DETAIL}::run(s, [&](auto target, auto site, bool tail) {{\n'
            + '        dispatch(s,target,site,tail);\n'
            + '    })) {\n'
            + '    case 0: break;\n'
            + ''.join(routes)
            + '    default: throw std::logic_error("Unexpected projectile travel-distance continuation");\n'
            + '    }\n' + body)


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, []
    raw = function(canonical,'run_fdeb0')
    owner = function(prepared,'run_fdeb0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    if (not original or not current or digest(original[0]) != RAW_PIN or raw.count(SCOPE) != 1 or
            owner.count(SCOPE) != 1 or prepared.count(owner) != 1 or
            any(owner.count(f'\nL{label}:') != 1 for label in ('fea40', 'fea79', 'fefc3'))):
        raise ValueError('Canonical projectile travel-distance owner or edge changed')
    labels = set(re.findall(r'^L([0-9a-f]+):',original[0],re.M))
    outside = raw[:original.start()] + raw[original.end():]
    incoming = [pc for pc in re.findall(r'goto L([0-9a-f]+);',outside) if pc in labels]
    if labels != {ENTRY} or incoming != [ENTRY]:
        raise ValueError('Projectile travel-distance incoming edge changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);',original[0])
    replacement = bound(reference)
    if current[0] == replacement and prepared.count(INCLUDE) == 1:
        return prepared, [ENTRY]
    if current[0] != reference or INCLUDE in prepared:
        raise ValueError('Prepared projectile travel-distance span changed')
    body = owner[:current.start()] + replacement + owner[current.end():]
    return INCLUDE + prepared.replace(owner,body,1), [ENTRY]
