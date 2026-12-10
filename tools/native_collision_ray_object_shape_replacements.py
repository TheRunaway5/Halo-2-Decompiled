"""Bind the exact 16C620 object-shape test, result, and list continuation."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = '16cbb7'
OWNER = '16c620'
INGRESS = 'L_native_observed_object_shape'
RESULT = 'L_native_observed_object_shape_result'
INCLUDE = '#include "physics/runtime/native_tu15_observed_collision_ray_object_shape.hpp"\n'
DETAIL = 'halo2::native_tu15_observed_collision_ray_object_shape'
ORIGINAL = '860a53d62df36a1886bce7b1a79a0fde4c9c3907b5e6129779189eef3770c154'
PREPARED = '5824927e4e596bd5476f6f3e923c7a4f187eb410323971782f451895e33051bd'
SITES = ('16cbb7','16cbbe','16cbbf','16cbc1','16cbc8','16cbc9','16cbcd','16cbce','16cbd5','16cbd6',
         '16cbd7','16cbd8','16cbd9','16cbdb','16cbdc','16cbe1','16cbe3','16cbe5','16cbe8','16cbed',
         '16cbef','16cbf2','16cbf6','16cbf8','16cbfa','16cc05','16cc07','16cc0b','16cc0c','16cc10',
         '16cc15','16cc17','16cc1a')
CALLS = (('16cbdc','16c370','16cbe1'), ('16cc10','ba9e0','16cc15'))
CHILD_PINS = {'16c370': '14d78ba4050e8764bd3e6d01fda745a4756851c7ce098c4b4c12636319fc6788',
              'ba9e0': '13279004973ad04670f1645d518483b494d1bfe12192d4fc4c734cfd40f9c9c1'}
SPAN = re.compile(r'^(?:L_native_observed_object_shape:|if\(s\.services\.instruction\)\{'
                  r's\.services\.instruction\(0x16cbb7u\);\})[\s\S]*?(?=^L16cc20:)', re.M)


def result_branch(entry):
    return (f'    if ({DETAIL}::enabled()) {{\n'
            f'        if ({DETAIL}::stop_search<{DETAIL}::ResultEntry::{entry}>(s)) goto L16cc20;\n'
            '        goto L16cc07;\n    }\n')


def bound_stage(reference):
    if (digest(reference) != PREPARED or tuple(CALLBACK.findall(reference)) != SITES or
            any(reference.count(f's.push(0x{site}u,0x{successor}u);run_{child}(s);') != 1
                for site, child, successor in CALLS) or reference.count('s.push(') != 12):
        raise ValueError('Prepared 16CBB7 object shape or real child routes changed')
    fallback = reference.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    result_marker = 's.instruction_literal(0x16cbe1u);'
    if fallback.count(result_marker) != 1:
        raise ValueError('Prepared 16CBB7 shape result ingress changed')
    fallback = fallback.replace(result_marker, f'{RESULT}:\n' + result_branch('returned') + result_marker, 1)
    next_branch = (f'    if ({DETAIL}::enabled()) {{\n'
                   f'        if ({DETAIL}::advance(s, [](auto &v) {{ run_ba9e0(v); }})) goto L16cb3d;\n'
                   '        goto L16cc20;\n    }\n')
    for label, native in (('L16cbef',result_branch('miss')),('L16cbf2',result_branch('saved_hit')),
                          ('L16cc07',next_branch)):
        if fallback.count(f'{label}: ') != 1:
            raise ValueError(f'Prepared 16CBB7 original branch ingress changed at {label}')
        fallback = fallback.replace(f'{label}: ', f'{label}:\n' + native, 1)
    return (f'{INGRESS}:\n'
            f'    if ({DETAIL}::enabled()) {{\n'
            f'        {DETAIL}::test_shape(s, [](auto &v) {{ run_16c370(v); }});\n'
            f'        goto {RESULT};\n'
            '    }\n' + fallback)


def install(canonical, output):
    raw = function(canonical, 'run_' + OWNER)
    prepared = function(output, 'run_' + OWNER)
    original, current = SPAN.search(raw), SPAN.search(prepared)
    if (not original or not current or digest(original[0]) != ORIGINAL or output.count(prepared) != 1 or
            any(digest(function(canonical,'run_' + child)) != pin for child,pin in CHILD_PINS.items())):
        raise ValueError('Canonical 16CBB7 object shape or original child changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original[0])
    bound = bound_stage(reference)
    if any(prepared.count(f'\n{label}:') != 1 for label in ('L16cb3d','L16cc20',INGRESS)):
        raise ValueError('Prepared 16CBB7 object shape lost a stable edge')
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if current[0] != f'{INGRESS}: ' + reference or INCLUDE in output:
        raise ValueError('Prepared 16CBB7 object shape ingress changed')
    owner = prepared[:current.start()] + bound + prepared[current.end():]
    return INCLUDE + output.replace(prepared, owner, 1), [ENTRY]
