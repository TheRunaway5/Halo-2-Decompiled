"""Bind the authenticated TU1.5 projectile state word update at FFA30."""

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'ffa30'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_state_ffa30.hpp"\n'
DETAIL = 'halo2::native_projectile_state_ffa30'
ORIGINAL = 'd50271acd3e2a4f7af205f9dda7d21e5b3b985d1dc77d1c3e8a0e80cab02ee02'
PREPARED = '47954fa4a75e0e04d309a9391c232141a6fc002916a1a904903646c6f5d2c2c8'
RESUMES = ('ffa36', 'ffa39', 'ffa45', 'ffa4c')
DECLARATION = 'static void run_ffa30(WorldState &s) {\n'


def bound_stage(reference):
    if not reference.startswith(DECLARATION) or len(CALLBACK.findall(reference)) != 9:
        raise ValueError('Original projectile state owner sites changed')
    routes = ['    case 0xffa55u: goto Lffa55;\n']
    for pc in RESUMES:
        marker = f's.instruction_literal(0x{pc}u);'
        label = f'L_projectile_state_resume_{pc}'
        if reference.count(marker) != 1:
            raise ValueError(f'Projectile state resume site changed at {pc}')
        reference = reference.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (DECLARATION + f'    switch ({DETAIL}::run(s)) {{\n'
            '    case 0: break;\n'
            f'    case {DETAIL}::complete: return;\n'
            + ''.join(routes) +
            '    default: throw std::logic_error("Unexpected projectile state continuation");\n'
            '    }\n' + reference.removeprefix(DECLARATION))


def install(canonical, output):
    original = function(canonical, 'run_ffa30')
    current = function(output, 'run_ffa30')
    if digest(original) != ORIGINAL:
        raise ValueError('Canonical projectile state owner changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original)
    if digest(reference) != PREPARED:
        raise ValueError('Prepared projectile state owner changed')
    bound = bound_stage(reference)
    if current == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if current != reference or INCLUDE in output or output.count(current) != 1:
        raise ValueError('Prepared projectile state owner changed')
    return INCLUDE + output.replace(current, bound, 1), [ENTRY]
