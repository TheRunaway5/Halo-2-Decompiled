"""Bind the TU1.5 deflection basis and alternate vector copy."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK
from native_projectile_update_boundaries_replacements import SCOPE


ENTRIES = ('feb85','feba6')
JOIN = 'L_projectile_deflection_projection_feb85'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_deflection_basis.hpp"\n'
DETAIL = 'halo2::native_projectile_deflection_basis'
SPAN = re.compile(rf'^(?:{JOIN}:|[^\n]*instruction\(0xfeb85u\);)[\s\S]*?(?=^Lfebbb:)',re.M)
RAW_PIN = 'c648f9eaa27e28bb96e6a4ad46c72274f5731e0b30bb27d8014deae55dfa21bf'
PREPARED_PIN = '834126acd73cb2794bde91dc27f96401ac4cc87a24a2ae4407fa0be9210dfe9d'
CHILDREN = {
    'run_11f9c0':'446643c3980853303431a0c14749b5e78283840f42d7e08fc89c2c17fe47a2ea',
    'run_30bd0':'f008fad6a49d5842229fed6c7ddd2e59f49646346d6af437d5d438604bc90a66',
}
SITES = ('feb85','feb8c','feb8d','feb90','feb92','feb96','feb9a','feb9f','feba4',
         'feba6','feba9','febac','febaf','febb3','febb7')


def hook(entry, label, body, resumes):
    routes = {'febbb':'Lfebbb'}
    for pc in resumes:
        resume = f'L_projectile_deflection_basis_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if body.count(marker) != 1:
            raise ValueError('Original projectile deflection basis resume changed')
        body = body.replace(marker,f'{resume}: {marker}',1)
        routes[pc] = resume
    return (
        f'{label}:\n'
        f'    switch ({DETAIL}::run(s, 0x{entry}u, [&] {{ run_11f9c0(s); }}, [&] {{ run_30bd0(s); }})) {{\n'
        '    case 0: break;\n'
        + ''.join(f'    case 0x{pc}u: goto {route};\n' for pc,route in routes.items())
        + '    default: throw std::logic_error("Unexpected projectile deflection basis continuation");\n'
        + '    }\n' + body
    )


def bound(reference):
    if digest(reference) != PREPARED_PIN or tuple(CALLBACK.findall(reference)) != SITES:
        raise ValueError('Prepared projectile deflection basis changed')
    basis,copy = reference.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,').split('Lfeba6: ')
    return (hook('feb85',JOIN,basis,('feb8c','feb9f','feba4')) +
            hook('feba6','Lfeba6',copy,('feba9','febac','febaf','febb3','febb7')))


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, []
    raw = function(canonical,'run_fdeb0')
    owner = function(prepared,'run_fdeb0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    if (not original or not current or digest(original[0]) != RAW_PIN or
            raw.count(SCOPE) != 1 or owner.count(SCOPE) != 1 or prepared.count(owner) != 1 or
            any(owner.count(f'\n{label}:') != 1 for label in (JOIN,'Lfeba6','Lfebbb')) or
            any(digest(function(canonical,name)) != pin for name,pin in CHILDREN.items())):
        raise ValueError('Original projectile deflection basis owner or edge changed')
    outside = raw[:original.start()] + raw[original.end():]
    if outside.count('goto Lfeba6;') != 1 or not re.search(r'instruction\(0xfeae6u\);\}[^\n]*goto Lfeba6;',outside):
        raise ValueError('Original projectile deflection basis incoming edge changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);',original[0])
    replacement = bound(reference)
    if current[0] == replacement and prepared.count(INCLUDE) == 1:
        return prepared, list(ENTRIES)
    if current[0] != f'{JOIN}: ' + reference or INCLUDE in prepared:
        raise ValueError('Unexpected prepared projectile deflection basis')
    body = owner[:current.start()] + replacement + owner[current.end():]
    return INCLUDE + prepared.replace(owner,body,1), list(ENTRIES)
