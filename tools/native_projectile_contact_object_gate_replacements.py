"""Bind FE12A's object lookup and original speed gate."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_collision_vector_replacements import EXIT_LABEL as ENTRY_LABEL
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'fe12a'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_contact_object_gate.hpp"\n'
DETAIL = 'halo2::native_projectile_contact_object_gate'
JOIN = 'L_projectile_contact_object_fe149'
SPAN = re.compile(
    rf'^(?:{ENTRY_LABEL}:|[^\n]*instruction(?:_literal)?\(0x{ENTRY}u\);)'
    rf'[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xfe149u\);))', re.M,
)
ORIGINAL = 'fe803accfe3ee5ab139f4e9dfcdb89794c99be8cc0551ec06a5a159827750478'
PREPARED = 'bdcbf9bca0e2cb291cb9cfaacbd2b404cc57f7f0bbb7ab584b377b840a806d38'
RESUMES = ('fe12b', 'fe130', 'fe140')


def bound_stage(reference):
    if len(CALLBACK.findall(reference)) != 7:
        raise ValueError('Original projectile object gate sites changed')
    body = reference
    for pc in ('fe12a', 'fe12b'):
        old = f's.push(0x{pc}u,'
        if body.count(old) != 1:
            raise ValueError(f'Projectile object gate push changed at {pc}')
        body = body.replace(old, f'halo2::native_two_bone_solve::push_word(s, 0x{pc}u, ')
    routes = [f'    case 0xfe149u: goto {JOIN};\n', '    case 0xfe4e1u: goto Lfe4e1;\n']
    for pc in RESUMES:
        label = f'L_projectile_contact_object_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if body.count(marker) != 1:
            raise ValueError(f'Projectile object gate resume site changed at {pc}')
        body = body.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'{ENTRY_LABEL}: switch ({DETAIL}::run(s, [&s](auto target, auto site, bool tail) {{\n'
            '        dispatch(s, target, site, tail);\n'
            '    })) {\n    case 0: break;\n' + ''.join(routes) +
            '    default: throw std::logic_error("Unexpected projectile object gate continuation");\n'
            '    }\n' + body)


def install(canonical, output):
    original = function(canonical, 'run_fdeb0')
    owner = function(output, 'run_fdeb0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical projectile object gate changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared projectile object gate source changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == owner.count(JOIN+':') == 1:
        return output, [ENTRY]
    marker = 's.instruction_literal(0xfe149u);'
    if (current[0] != f'{ENTRY_LABEL}: '+reference or INCLUDE in output or output.count(owner) != 1 or
            not owner[current.end():].startswith(marker) or owner.count(marker) != 1):
        raise ValueError('Prepared projectile object gate continuation changed')
    body = owner[:current.start()] + bound + f'{JOIN}: ' + owner[current.end():]
    return INCLUDE + output.replace(owner, body, 1), [ENTRY]
