"""Bind the two TU1.5 copies of effect observer attachment cleanup."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_world_leaves_replacements import mapping


ENTRY = '17e320'
INCLUDE = '#include "rendering/effects/native_tu15_effect_observer_cleanup_17e320.hpp"\n'
NAMESPACE = 'halo2::native_effect_observer_cleanup_detail'
PROFILES = {
    'source_run_physics_live_support_tu15': (
        '8a9675177f89b6fa684af11ba28caeb4cc7232e77394a4a1202d98cd04198c8e',
        '917c89f8bd57122888325fa4a8d789f6e74fda90d7a780e45deedd1e4825e71f',
        ('dispatch(v,0x17a4a0u,0x17e340u,false);', 'run_17dce0', 'run_17dd50', 'run_145560', 'run_17b880'),
    ),
    'source_run_combat_action_tu15': (
        'a9fb7eb4c85ab33d0c326445a9e35c2adcba27b84f1fd5df2845af211f23808c',
        '1d140603e7fc25c204067baf89003bdc8342f31c52bfaf149869c4c63cd55701',
        ('dispatch(v,0x17a4a0u,0x17e340u,false);', 'dispatch(v,0x17dce0u,0x17e3eeu,false);',
         'run_17dd50', 'dispatch(v,0x145560u,0x17e418u,false);', 'run_17b880'),
    ),
}
PUSHES = ('17e32c', '17e32d', '17e340', '17e35e', '17e377', '17e3e6', '17e3ec',
          '17e3ed', '17e3ee', '17e40b', '17e413', '17e418', '17e448')
RESUMES = (
    '17e326', '17e329', '17e32d', '17e32e', '17e345', '17e350', '17e355', '17e35f',
    '17e363', '17e366', '17e377', '17e378', '17e387', '17e389', '17e38d', '17e393',
    '17e3ae', '17e3c2', '17e3c5', '17e3d4', '17e3d8', '17e3dc', '17e3e8', '17e3ed',
    '17e3ee', '17e3f3', '17e3ff', '17e410', '17e414', '17e41d', '17e423', '17e427',
    '17e42d', '17e430', '17e43a', '17e441', '17e448', '17e44d', '17e44e', '17e44f',
    '17e452', '17e457', '17e45a',
)


def install(canonical, prepared):
    profile = next((v for name,v in PROFILES.items() if f'void {name}(' in canonical), None)
    if profile is None or INCLUDE in prepared:
        return prepared, []
    original_pin, prepared_pin, child_ports = profile
    try:
        original = function(canonical, 'run_' + ENTRY)
        owner = function(prepared, 'run_' + ENTRY)
    except ValueError:
        return prepared, []
    if digest(original) != original_pin or digest(owner) != prepared_pin or prepared.count(owner) != 1:
        return prepared, []
    operands = {int(value,16) for value in re.findall(r'selected\(0x([0-9a-f]+)u,s\.image\)', original)}
    if operands:
        resolved = mapping(canonical)
        if any(resolved.get(value) != value for value in operands | {int(ENTRY,16)}):
            return prepared, []

    body = owner
    for site in PUSHES:
        anchor = rf's\.push\((0x{site}u,[^;]+)\);'
        def precise_push(match):
            return ('if(s.image==SourcePhysicsContactImage::TitleUpdate15){'
                    f'halo2::native_two_bone_solve::push_word(s,{match[1]});'
                    f'}}else{{{match[0]}}}')
        body, count = re.subn(anchor, precise_push, body)
        if count != 1:
            raise ValueError(f'Effect observer cleanup stack write {site} changed')
    for site in RESUMES:
        literal = f's.instruction_literal(0x{site}u);'
        pattern = rf'(L{site}: )?{re.escape(literal)}'
        body, count = re.subn(pattern, lambda m: (m[1] or '') + f'L_native_observer_cleanup_{site}: {literal}', body)
        if count != 1:
            raise ValueError(f'Effect observer cleanup continuation {site} changed')
    children = ','.join(f'[](WorldState &v) {{ {port} }}' if port.endswith(';') else port
                        for port in child_ports)
    hook = (f'\n    switch ({NAMESPACE}::bridge(s,{children})) {{\n'
            f'    case {NAMESPACE}::done: return;\n'
            + ''.join(f'    case 0x{pc}u: goto L_native_observer_cleanup_{pc};\n' for pc in RESUMES)
            + '    default: break;\n    }\n')
    opening = body.index('{') + 1
    return INCLUDE + prepared.replace(owner, body[:opening] + hook + body[opening:], 1), [ENTRY]
