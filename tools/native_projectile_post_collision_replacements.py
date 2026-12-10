"""Bind the TU1.5 projectile state exit and its two original epilogues."""

import re

from native_model_marker_lookup_replacements import function, digest
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK
from native_projectile_update_boundaries_replacements import SCOPE


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_post_collision.hpp"\n'
DETAIL = 'halo2::native_projectile_post_collision'
PHASES = (
    ('fefd2','fefea',
     '16868c2749587e41697f373c4c1ee3f0b8e85468148f1b5f49b9c17c7e6f4262',
     '3db1eb902677ceb66701084c8ff40af29ed014a824520130ca02402840958ded'),
    ('ff048','ff055',
     '2b58a860424d45c47908ebbbd8476e9d0eb62b2cfdfbde276cf548ec11661803',
     '145a32a9a565e2f8527d0b4e3620d2bf0fc2264164d005bd152b49a27ca79d3f'),
    ('ff0ed',None,
     '9d0aaf148825bb422aed80b35416c2b1efbb630005dafb5ee0071b8e4df8e153',
     '74b2ac3a8a419f69e2105ad72d383637d318dc368f39a5525f7ad0dd96987c90'),
)


def span(owner, first, next_pc):
    start = rf'^(?:L{first}: )?[^\n]*instruction(?:_literal)?\(0x{first}u\);'
    if first == 'ff048':
        start = r'^(?:if\(!s\.try_pop_registers<7,6,5,3>\(0xff04bu\)\)\{\n)?' + start[1:]
    if next_pc:
        end = rf'(?=^(?:L{next_pc}: )?[^\n]*instruction(?:_literal)?\(0x{next_pc}u\);)'
    else:
        end = r'(?=^throw std::runtime_error)'
    match = re.search(start+r'[\s\S]*?'+end, owner, re.M)
    if match is None:
        raise ValueError(f'Expected a projectile phase at {first}')
    return match


def prepared_reference(original, first):
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original)
    if first not in ('ff048', 'ff0ed'):
        return reference
    lines = reference.splitlines(keepends=True)
    group_start = int(first == 'ff0ed')
    registers, last = ('6,5,3','ff0f0') if group_start else ('7,6,5,3','ff04b')
    group = (f'if(!s.try_pop_registers<{registers}>(0x{last}u)){{\n'
             + ''.join('    '+line for line in lines[group_start:4]) + '}\n')
    return ''.join(lines[:group_start])+group+''.join(lines[4:])


def build_phase(reference, first):
    label = f'L{first}: '
    body = reference.removeprefix(label)
    sites = CALLBACK.findall(body)
    if len(sites) != 6 or sites[0] != first:
        raise ValueError(f'Unexpected projectile instruction sequence at {first}')
    if first == 'fefd2':
        operation = 'classify(s)'
        routes = {pc:f'L{pc}' for pc in ('fefea','ff055','ff0ed')}
        resumes = ('fefd9',)
        done = ''
    else:
        operation = f'epilogue(s,0x{first}u)'
        routes = {}
        resumes = tuple(sites[1:5])
        done = f'    case {DETAIL}::returned: return;\n'
    for pc in resumes:
        marker = f's.instruction_literal(0x{pc}u);'
        if body.count(marker) != 1:
            raise ValueError(f'Projectile continuation changed at {pc}')
        routes[pc] = f'L_projectile_post_resume_{pc}'
        body = body.replace(marker,f'{routes[pc]}: {marker}',1)
    return (
        (label+'\n    ' if reference.startswith(label) else '    ')
        + f'switch ({DETAIL}::{operation}) {{\n'
        + '    case 0: break;\n'
        + done
        + ''.join(f'    case 0x{pc}u: goto {target};\n' for pc,target in routes.items())
        + '    default: throw std::logic_error("Unexpected projectile post-collision continuation");\n'
        + '    }\n'
        + body
    )


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, []
    raw = function(canonical,'run_fdeb0')
    owner = function(prepared,'run_fdeb0')
    if raw.count(SCOPE) != 1 or owner.count(SCOPE) != 1 or prepared.count(owner) != 1:
        raise ValueError('Original projectile effect observation scope changed')
    if INCLUDE in prepared:
        for first, end, raw_pin, reference_pin in PHASES:
            original = span(raw,first,end)[0]
            reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);',original)
            if digest(original) != raw_pin or digest(reference) != reference_pin or build_phase(prepared_reference(original,first),first) not in owner:
                raise ValueError(f'Previously installed projectile post-collision phase changed at {first}')
        return prepared, [phase[0] for phase in PHASES]

    edits = []
    for first, end, raw_pin, reference_pin in PHASES:
        original = span(raw,first,end)[0]
        before = span(owner,first,end)
        reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original)
        if digest(original) != raw_pin or digest(reference) != reference_pin or before[0] != prepared_reference(original,first):
            raise ValueError(f'Unrecognized projectile post-collision phase at {first}')
        edits.append((before.start(),before.end(),build_phase(before[0],first)))
    body = owner
    for start,stop,phase in reversed(edits):
        body = body[:start]+phase+body[stop:]
    return INCLUDE+prepared.replace(owner,body,1), [phase[0] for phase in PHASES]
