"""Use the quiet native hit-fraction update with exact literal trace resumes."""

import re

from native_model_marker_lookup_replacements import digest, function
import native_projectile_collision_step_replacements as legacy
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = legacy.ENTRY
DETAIL = 'halo2::native_projectile_collision_step'
MARK = 'L_projectile_quiet_collision_step:'
SPAN = re.compile(rf'^(?:{MARK}|{re.escape(legacy.BOUND)})[\s\S]*?(?=^Lfe8ee:)', re.M)
RESUMES = (
    'fe85e', 'fe866', 'fe86c', 'fe871', 'fe877', 'fe87c', 'fe882', 'fe88c', 'fe892', 'fe898',
    'fe89c', 'fe8a4', 'fe8aa', 'fe8b3', 'fe8bf', 'fe8c8', 'fe8d1', 'fe8d7', 'fe8dd', 'fe8e3',
)


def bound_stage(reference):
    if len(CALLBACK.findall(reference)) != 28:
        raise ValueError('Original projectile hit fraction instruction sites changed')
    for intrinsic, operation in (('add', 'add'), ('sub', 'difference'), ('mul', 'mul')):
        namespace = 'native_world_leaves_detail' if operation == 'add' else 'native_tu15_leaves'
        reference = reference.replace(f'_mm_{intrinsic}_ss(', f'halo2::{namespace}::ordered_{operation}_ss(')
    routes = ['    case 0xfe8eeu: goto Lfe8ee;\n']
    for pc in RESUMES:
        label = f'L_projectile_collision_step_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if reference.count(marker) != 1:
            raise ValueError(f'Projectile hit fraction resume site changed at {pc}')
        reference = reference.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'{MARK}\n    switch ({DETAIL}::run(s)) {{\n'
            '    case 0: break;\n' + ''.join(routes) +
            '    default: throw std::logic_error("Unexpected projectile hit fraction continuation");\n'
            '    }\n' + reference)


def install(canonical, output):
    original = function(canonical, 'run_fdeb0')
    owner = function(output, 'run_fdeb0')
    phase = legacy.SPAN.search(original)
    current = SPAN.search(owner)
    if not phase or not current or digest(phase[0]) != legacy.RAW_PIN:
        raise ValueError('Canonical projectile hit fraction changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != legacy.LITERAL_PIN:
        raise ValueError('Prepared projectile hit fraction changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(legacy.INCLUDE) == 1:
        return output, [ENTRY]
    if current[0] != legacy.BOUND or output.count(legacy.INCLUDE) != 1 or output.count(owner) != 1:
        raise ValueError('Expected registered projectile hit fraction stage')
    body = owner[:current.start()] + bound + owner[current.end():]
    return output.replace(owner, body, 1), [ENTRY]
