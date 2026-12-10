"""Bind two original projectile impact-vector stages and their normalization calls."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK
from native_projectile_update_boundaries_replacements import SCOPE


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_impact_vectors.hpp"\n'
DETAIL = 'halo2::native_projectile_impact_vectors'
ENTRIES = ('fe3ca','fe417')
EXIT = 'fe4b9'
CHILD_PIN = 'f008fad6a49d5842229fed6c7ddd2e59f49646346d6af437d5d438604bc90a66'
RAW_PINS = ('e1ef765a017117e621252910469fec7dffc3e1730f7e1b3f61b5ac21bcd70d81',
            'f250d1980a4ddf26d48df510153f56eca9f5693ee3834cbb3287fb34f18724c0')
PREPARED_PINS = ('6d38ddf741207aa2c67ab398b6b5bf5e61556d738af33dd05dbedd28fb868392',
                 '684d87ca6dcdce4b5fc6d787e1e18ffc703ca84520f1547e5154d7ade3ff5eb0')
SITES = (
    ('fe3ca','fe3d1','fe3d8','fe3df','fe3e6','fe3e9','fe3f0','fe3f2','fe3f9','fe3fc','fe3ff','fe403','fe40a','fe40e','fe412'),
    ('fe417','fe420','fe426','fe42f','fe435','fe43b','fe444','fe447','fe44b','fe44e','fe452','fe456',
     'fe45a','fe45d','fe461','fe465','fe468','fe46c','fe470','fe474','fe477','fe47a','fe47e','fe482',
     'fe486','fe48a','fe48e','fe492','fe496','fe49a','fe49e','fe4a2','fe4a8','fe4ae','fe4b4'),
)
RESUMES = (
    ('fe3d1','fe3d8','fe3df','fe3e6','fe3f0','fe3f2','fe3f9','fe3fc','fe3ff','fe403','fe40e','fe412'),
    ('fe420','fe426','fe42f','fe435','fe43b','fe444','fe4a8','fe4ae','fe4b4'),
)


def label(pc):
    return f'L_projectile_impact_vector_{pc}'


def marker(pc):
    return rf'(?:{label(pc)}:|[^\n]*instruction(?:_literal)?\(0x{pc}u\);)'


SPANS = tuple(re.compile(rf'^{marker(first)}[\s\S]*?(?=^{marker(last)})',re.M)
              for first,last in zip(ENTRIES,(*ENTRIES[1:],EXIT),strict=True))


def bound(index, reference):
    if digest(reference) != PREPARED_PINS[index] or tuple(CALLBACK.findall(reference)) != SITES[index]:
        raise ValueError('Prepared projectile impact vector changed')
    entry = ENTRIES[index]
    next_pc = ENTRIES[index+1] if index+1 < len(ENTRIES) else EXIT
    body = reference.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    body = body.replace('_mm_mul_ss(',f'{DETAIL}::ordered_mul_ss(')
    body = body.replace('_mm_sub_ss(',f'{DETAIL}::ordered_difference_ss(')
    routes = {next_pc:label(next_pc)}
    for pc in RESUMES[index]:
        literal = f's.instruction_literal(0x{pc}u);'
        resume = f'L_projectile_impact_vector_resume_{pc}'
        if body.count(literal) != 1:
            raise ValueError('Original projectile impact vector resume changed')
        body = body.replace(literal,f'{resume}: {literal}',1)
        routes[pc] = resume
    return (
        f'{label(entry)}:\n'
        f'    switch ({DETAIL}::run(s, 0x{entry}u, [&] {{ run_30bd0(s); }})) {{\n'
        '    case 0: break;\n'
        + ''.join(f'    case 0x{pc}u: goto {route};\n' for pc,route in routes.items())
        + '    default: throw std::logic_error("Unexpected projectile impact vector continuation");\n'
        + '    }\n' + body
    )


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, []
    raw = function(canonical,'run_fdeb0')
    owner = function(prepared,'run_fdeb0')
    if (raw.count(SCOPE) != 1 or owner.count(SCOPE) != 1 or prepared.count(owner) != 1 or
            digest(function(canonical,'run_30bd0')) != CHILD_PIN):
        raise ValueError('Original projectile impact vector owner changed')
    edits = []
    installed = prepared.count(INCLUDE) == 1
    for index,(entry,span) in enumerate(zip(ENTRIES,SPANS,strict=True)):
        original,current = span.search(raw),span.search(owner)
        if not original or not current or digest(original[0]) != RAW_PINS[index]:
            raise ValueError('Original projectile impact vector span changed')
        reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);',original[0])
        replacement = bound(index,reference)
        if installed and current[0] == replacement:
            continue
        if INCLUDE in prepared or current[0] not in (reference,f'{label(entry)}: '+reference):
            raise ValueError('Unexpected prepared projectile impact vector')
        edits.append((current.start(),current.end(),replacement))
    if installed:
        if any(owner.count(f'\n{label(pc)}:') != 1 for pc in (*ENTRIES,EXIT)):
            raise ValueError('Prepared projectile impact vector boundary changed')
        return prepared, list(ENTRIES)
    end = edits[-1][1]
    marker = f's.instruction_literal(0x{EXIT}u);'
    if not owner[end:].startswith(marker) or owner.count(marker) != 1:
        raise ValueError('Original projectile impact vector exit changed')
    body = owner[:end] + f'{label(EXIT)}: ' + owner[end:]
    for first,last,replacement in reversed(edits):
        body = body[:first]+replacement+body[last:]
    return INCLUDE + prepared.replace(owner,body,1), list(ENTRIES)
