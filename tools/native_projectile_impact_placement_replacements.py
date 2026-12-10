"""Bind the original B95D0 placement call and two motion continuations."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK
from native_projectile_update_boundaries_replacements import SCOPE


ENTRY = 'fe4b9'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_impact_placement.hpp"\n'
DETAIL = 'halo2::native_projectile_impact_placement'
INGRESS = 'L_projectile_impact_vector_fe4b9'
SPAN = re.compile(
    rf'^(?:{INGRESS}:|[^\n]*instruction(?:_literal)?\(0xfe4b9u\);)[\s\S]*?(?=^Lfe4e1:)', re.M,
)
RAW_PIN = '3ef830656ab6c45c32988f3fbcf25d3f318ced19a2e328bd5999b9bd0804d0cd'
PREPARED_PIN = 'de813952eabbf99a54fadcfc89821d8413e2e730ce793843e18fdda4560c48a2'
CHILD_PIN = '1bd5ae71d09f86348fc95e94cbd8035908e967ccebc822e8882b9bcd8c5a6b17'
ENTRIES = ('fe4b9','fe4d7','fe4dc')
SITES = ('fe4b9','fe4c0','fe4c2','fe4c4','fe4c5','fe4c9','fe4d0','fe4d2','fe4d7','fe4da','fe4dc','fe4df')
RESUMES = ('fe4c0','fe4c2','fe4c4','fe4c5')


def hook(label, operation, routes):
    return (f'{label}:\n'
            f'    switch ({DETAIL}::run(s, &{DETAIL}::Frame::{operation})) {{\n'
            '    case 0: break;\n'
            + ''.join(f'    case 0x{pc}u: {action}\n' for pc,action in routes)
            + '    default: throw std::logic_error("Unexpected projectile impact placement continuation");\n'
            '    }\n')


def bound(reference):
    if digest(reference) != PREPARED_PIN or tuple(CALLBACK.findall(reference)) != SITES:
        raise ValueError('Prepared projectile impact placement changed')
    body = reference.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    entries = [('b95d0','run_b95d0(s); goto Lfe4d7;')]
    for pc in RESUMES:
        label = f'L_projectile_impact_placement_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        body = body.replace(marker,f'{label}: {marker}',1)
        entries.append((pc,f'goto {label};'))
    for entry,operation,target in (('fe4d7','continue_motion','fe4e5'),('fe4dc','continue_gate','fe4eb')):
        label = f'L{entry}'
        body = body.replace(f'{label}: ',hook(label,operation,((target,f'goto L{target};'),)),1)
    return hook(INGRESS,'prepare_placement',entries) + body


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, []
    raw = function(canonical,'run_fdeb0')
    owner = function(prepared,'run_fdeb0')
    original,current = SPAN.search(raw),SPAN.search(owner)
    if (not original or not current or digest(original[0]) != RAW_PIN or
            digest(function(canonical,'run_b95d0')) != CHILD_PIN or raw.count(SCOPE) != 1 or
            owner.count(SCOPE) != 1 or prepared.count(owner) != 1 or
            any(owner.count(f'\nL{pc}:') != 1 for pc in ('fe4d7','fe4dc','fe4e1','fe4e5','fe4eb'))):
        raise ValueError('Original projectile impact placement owner or edge changed')
    outside = raw[:original.start()] + raw[original.end():]
    ingress = re.findall(r'instruction\(0x([0-9a-f]+)u\);\}[^\n]*goto L(fe4d7|fe4dc);',outside)
    predecessor = 's.push(0xfe4b4u,0xfe4b9u);run_30bd0(s);\n'
    if (ingress != [('fe27d','fe4d7'),('fe293','fe4d7'),('fe3c4','fe4dc')] or
            not raw[:original.start()].endswith(predecessor) or owner.count(f'\n{INGRESS}:') != 1):
        raise ValueError('Original projectile impact placement ingress changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);',original[0])
    replacement = bound(reference)
    if current[0] == replacement and prepared.count(INCLUDE) == 1:
        return prepared, list(ENTRIES)
    if current[0] not in (f'{INGRESS}: {reference}',f'{INGRESS}:\n{reference}') or INCLUDE in prepared:
        raise ValueError('Expected the original impact placement after the registered vector stage')
    body = owner[:current.start()] + replacement + owner[current.end():]
    return INCLUDE + prepared.replace(owner,body,1), list(ENTRIES)
