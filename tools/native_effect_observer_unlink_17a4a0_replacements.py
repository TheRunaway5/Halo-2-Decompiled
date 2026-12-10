"""Bind the authenticated TU1.5 effect observer unlink owner."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_world_leaves_replacements import mapping


ENTRY = '17a4a0'
ORIGINAL = '542704060356a76396538d8093315e1133afaddb081aa0d642b4cc51df3f5012'
PREPARED = '8b9b9f63a23446c4cba16bfa7b026273b3abc56861870948ba25aa4a4a8d8662'
INCLUDE = '#include "rendering/effects/native_tu15_effect_observer_unlink_17a4a0.hpp"\n'
NAMESPACE = 'halo2::native_effect_observer_unlink_detail'
IMAGE = 's.image==SourcePhysicsContactImage::TitleUpdate15'
PUSHES = ('17a4a0', '17a4a1', '17a4a2', '17a4e9', '17a521')
RESUMES = (
    '17a4a1', '17a4a2', '17a4a3', '17a4b2', '17a4b5', '17a4c4', '17a4c7', '17a4ce',
    '17a4ee', '17a4f1', '17a503', '17a506', '17a50b', '17a516', '17a51d', '17a526',
    '17a527', '17a528', '17a52b', '17a532', '17a53d', '17a545', '17a552', '17a557',
    '17a560', '17a561', '17a562', '17a565',
)
UPDATES = (
    ('17a506', '(0x4u+s.gp[1]+s.gp[2]*8u)', 1, '|(0x2u)'),
    ('17a54d', '(0xcu+s.gp[0]+s.gp[6]*1u)', 2, '&(s.reg(2,2,0))'),
    ('17a55c', '(0x2u+s.gp[7])', 1, '|(0x44u)'),
)


def install(canonical, prepared):
    if 'void source_run_death_cycle_runtime_tu15(' not in canonical or INCLUDE in prepared:
        return prepared, []
    try:
        original = function(canonical, 'run_' + ENTRY)
        owner = function(prepared, 'run_' + ENTRY)
    except ValueError:
        return prepared, []
    if (digest(original) != ORIGINAL or digest(owner) != PREPARED or prepared.count(owner) != 1 or
            canonical.count('case 0x17a4a0u:run_17a4a0(s);break;') != 1):
        return prepared, []
    operands = {int(value, 16) for value in re.findall(r'selected\(0x([0-9a-f]+)u,s\.image\)', original)}
    resolved = mapping(canonical)
    if any(resolved.get(value) != value for value in operands | {int(ENTRY,16)}):
        return prepared, []

    body = owner
    for site in PUSHES:
        anchor = rf's\.push\((0x{site}u,[^;]+)\);'
        def precise_push(match):
            return f'if({IMAGE}){{halo2::native_two_bone_solve::push_word(s,{match[1]});}}else{{{match[0]}}}'
        body, count = re.subn(anchor, precise_push, body)
        if count != 1:
            raise ValueError(f'Effect observer unlink stack write {site} changed')
    for site, address, width, update in UPDATES:
        old = (f'w(s.memory,s.observe,0x{site}u,{address},{width},'
               f's.flags.logic((r(s.memory,{address},{width})){update},{width}));')
        new = (f'{NAMESPACE}::update_bits(s,0x{site}u,{address},{width},'
               f'[&](auto bits){{return bits{update};}});')
        if body.count(old) != 1:
            raise ValueError(f'Effect observer unlink read-modify-write {site} changed')
        body = body.replace(old, f'if({IMAGE}){{{new}}}else{{{old}}}', 1)
    for site in RESUMES:
        literal = f's.instruction_literal(0x{site}u);'
        pattern = rf'(L{site}: )?{re.escape(literal)}'
        body, count = re.subn(pattern, lambda m: (m[1] or '') + f'L_native_observer_unlink_{site}: {literal}', body)
        if count != 1:
            raise ValueError(f'Effect observer unlink continuation {site} changed')

    hook = (f'\n    switch ({NAMESPACE}::bridge(s,run_17a420,run_17a380)) {{\n'
            f'    case {NAMESPACE}::done: return;\n'
            + ''.join(f'    case 0x{pc}u: goto L_native_observer_unlink_{pc};\n' for pc in RESUMES)
            + '    default: break;\n    }\n')
    opening = body.index('{') + 1
    return INCLUDE + prepared.replace(owner, body[:opening] + hook + body[opening:], 1), [ENTRY]
