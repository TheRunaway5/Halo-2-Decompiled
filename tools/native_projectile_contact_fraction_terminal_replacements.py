"""Bind the authentic second FFA30 call and unit fraction continuation."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_contact_fraction_replacements import CHILD_PIN
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK
from native_projectile_update_boundaries_replacements import SCOPE


ENTRIES = ('fe7bb','fe7d1')
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_contact_fraction_terminal.hpp"\n'
DETAIL = 'halo2::native_projectile_contact_fraction_terminal'
SPAN = re.compile(r'^Lfe7bb:[\s\S]*?(?=^Lfe7d9:)',re.M)
RAW_PIN = '7ce0a38c50709bd62e9fe04cab1b8e437389203ec353deef9f808544f24f50b1'
PREPARED_PIN = '4f15ce1fde6ef1b711e47f8d55c43e98239f2c0f89d430303c91f4e711a80c56'
SITES = ('fe7bb','fe7c2','fe7c7','fe7ca','fe7cf','fe7d1')
RESUMES = ('fe7c2','fe7cf')


def bound(reference):
    if digest(reference) != PREPARED_PIN or tuple(CALLBACK.findall(reference)) != SITES:
        raise ValueError('Prepared projectile terminal contact fraction changed')
    body = reference.replace('s.push(0xfe7cau,0xfe7cfu);',
                             'halo2::native_two_bone_solve::push_word(s,0xfe7cau,0xfe7cfu);',1)
    routes = {}
    for pc in RESUMES:
        marker = f's.instruction_literal(0x{pc}u);'
        label = f'L_projectile_contact_fraction_terminal_resume_{pc}'
        body = body.replace(marker,f'{label}: {marker}',1)
        routes[pc] = label
    for pc in ENTRIES:
        branches = routes if pc == 'fe7bb' else {}
        hook = (f'L{pc}:\n'
                f'    switch ({DETAIL}::run(s, 0x{pc}u, [&] {{ run_ffa30(s); }})) {{\n'
                '    case 0: break;\n'
                '    case 0xfe7d9u: goto Lfe7d9;\n'
                + ''.join(f'    case 0x{site}u: goto {label};\n' for site,label in branches.items())
                + '    default: throw std::logic_error("Unexpected terminal projectile contact fraction");\n'
                + '    }\n')
        body = body.replace(f'L{pc}: ',hook,1)
    return body


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, []
    raw = function(canonical,'run_fdeb0')
    owner = function(prepared,'run_fdeb0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    if (not original or not current or digest(original[0]) != RAW_PIN or
            digest(function(canonical,'run_ffa30')) != CHILD_PIN or raw.count(SCOPE) != 1 or
            owner.count(SCOPE) != 1 or prepared.count(owner) != 1 or
            any(owner.count(f'\nL{pc}:') != 1 for pc in (*ENTRIES,'fe7d9'))):
        raise ValueError('Original projectile terminal contact fraction owner changed')
    outside = raw[:original.start()] + raw[original.end():]
    ingress = re.findall(r'instruction\(0x([0-9a-f]+)u\);\}[^\n]*goto L(fe7bb|fe7d1);',outside)
    if ingress != [('fe764','fe7d1'),('fe789','fe7d1'),('fe792','fe7bb')]:
        raise ValueError('Original terminal contact fraction incoming edges changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);',original[0])
    replacement = bound(reference)
    if current[0] == replacement and prepared.count(INCLUDE) == 1:
        return prepared, list(ENTRIES)
    if current[0] != reference or INCLUDE in prepared:
        raise ValueError('Unexpected prepared projectile terminal contact fraction')
    body = owner[:current.start()] + replacement + owner[current.end():]
    return INCLUDE + prepared.replace(owner,body,1), list(ENTRIES)
