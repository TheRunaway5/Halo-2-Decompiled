"""Bind the original FEBBB projectile deflection tail."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK
from native_projectile_update_boundaries_replacements import SCOPE


ENTRY = 'febbb'
DETAIL = 'halo2::native_projectile_deflection_tail'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_deflection_tail.hpp"\n'
SPAN = re.compile(r'^Lfebbb:[\s\S]*?(?=^Lfecc6:)', re.M)
RAW_PIN = '38f14ce5eba19be8d4ac43a8d4556963fc0b11486d0dc9401c65dc67dc6ea003'
PREPARED_PIN = '762be3365de661a53122acd10ae57641f1bbe1b1f083baec1d36ac689c23d47a'
RESUMES = (
    'febc1','febc7','febcd','febd3','febd9','febe1','febf9','fec09','fec17','fec44',
    'fec52','fec5b','fec6b','fec7b','fec89','fec8f','fec95','fecbb','fecc1',
)


def bound(reference):
    if digest(reference) != PREPARED_PIN or not reference.startswith('Lfebbb: '):
        raise ValueError('Prepared projectile deflection tail changed')
    sites = CALLBACK.findall(reference)
    if len(sites) != 56 or sites[0] != ENTRY or not set(RESUMES).issubset(sites):
        raise ValueError('Prepared projectile deflection tail instruction sequence changed')
    body = reference.removeprefix('Lfebbb: ')
    # A trace resume uses the original SSE destination operand for NaNs too.
    for original,exact,count in (
        ('_mm_mul_ss','ordered_mul_ss',19),
        ('_mm_add_ss','ordered_add_ss',5),
        ('_mm_sub_ss','ordered_difference_ss',7),
    ):
        if body.count(original+'(') != count:
            raise ValueError('Prepared projectile deflection tail operation changed')
        body = body.replace(original+'(',f'{DETAIL}::{exact}(')
    routes = {'feef3':'Lfeef3'}
    for pc in RESUMES:
        marker = f's.instruction_literal(0x{pc}u);'
        label = f'L_projectile_deflection_tail_resume_{pc}'
        if body.count(marker) != 1:
            raise ValueError(f'Prepared projectile deflection resume changed at {pc}')
        body = body.replace(marker,f'{label}: {marker}',1)
        routes[pc] = label
    return ('Lfebbb:\n'
            + f'    switch ({DETAIL}::run(s)) {{\n'
            + '    case 0: break;\n'
            + ''.join(f'    case 0x{pc}u: goto {label};\n' for pc,label in routes.items())
            + '    default: throw std::logic_error("Unexpected projectile deflection tail continuation");\n'
            + '    }\n' + body)


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, []
    raw = function(canonical,'run_fdeb0')
    owner = function(prepared,'run_fdeb0')
    original,current = SPAN.search(raw),SPAN.search(owner)
    if (not original or not current or digest(original[0]) != RAW_PIN or raw.count(SCOPE) != 1 or
            owner.count(SCOPE) != 1 or prepared.count(owner) != 1 or
            any(owner.count(f'\nL{pc}:') != 1 for pc in (ENTRY,'fecc6','feef3'))):
        raise ValueError('Original projectile deflection tail owner or label changed')
    before = raw[:original.start()]
    outside = before + raw[original.end():]
    ingress = re.findall(r'instruction\(0x([a-f0-9]+)u\);\}[^\n]*goto Lfebbb;',outside)
    fallthrough = ('if(s.services.instruction){s.services.instruction(0xfebb7u);} '
                   'w(s.memory,s.observe,0xfebb7u,(0x38u+s.gp[4]),4,s.reg(1,4,0));\n')
    if (set(re.findall(r'^L([0-9a-f]+):',original[0],re.M)) != {ENTRY} or
            ingress != ['feb90','feba4'] or outside.count('goto Lfebbb;') != len(ingress) or
            not before.endswith(fallthrough)):
        raise ValueError('Original projectile deflection tail incoming edges changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);',original[0])
    replacement = bound(reference)
    if current[0] == replacement and prepared.count(INCLUDE) == 1:
        return prepared, [ENTRY]
    if current[0] != reference or INCLUDE in prepared:
        raise ValueError('Unexpected prepared projectile deflection tail')
    body = owner[:current.start()] + replacement + owner[current.end():]
    return INCLUDE + prepared.replace(owner,body,1), [ENTRY]
