"""Bind the live-support copy of the authored TU1.5 curve sampler."""

import re

from native_model_marker_lookup_replacements import digest, function


ENTRY = '17f8a0'
ORIGINAL = 'efd8ec81a65f60d77b99aa1ff186c2b5aad8e480a6efcbafeae3f1b374bb3e1b'
PREPARED = 'de36b8930ddd1479229ba6ce31c7ed864bc588525a66d973357a274b3da2e000'
INCLUDE = '#include "rendering/effects/native_tu15_live_support_curve_17f8a0.hpp"\n'
NAMESPACE = 'halo2::native_live_support_curve_detail'
IMAGE = 's.image==SourcePhysicsContactImage::TitleUpdate15'
REMAINDER = 'dispatch(v,0x37dc0au,0x17f8e9u,false);'
PUSHES = ('17f8cc', '17f8e9')
RESUMES = (
    '17f8b3', '17f8cc', '17f8cd', '17f8d6', '17f8dd', '17f8e9', '17f8ee', '17f8f4',
    '17f8fc', '17f900', '17f906', '17f90a', '17f90e', '17f912', '17f91e', '17f927',
    '17f933', '17f93d', '17f943', '17f94a', '17f951', '17f97b',
)
PATCHED_FP = (
    ('s.fp.push(ext(f(r(s.memory,(0x4u+s.gp[4]),4))));',
     f'{NAMESPACE}::push_single(s,r(s.memory,(0x4u+s.gp[4]),4));', 2),
    ('s.fp.push(static_cast<long double>(std::bit_cast<double>(native_read64(s.memory,(0x46a1d0u)))));',
     f'{NAMESPACE}::push_double(s,native_read64(s.memory,0x46a1d0u));', 1),
    ('w(s.memory,s.observe,0x17f8fcu,(0xcu+s.gp[4]),4,u(spill(s.fp.st(0))));s.fp.pop();',
     'halo2::native_two_bone_solve::x87::store_pop(s,0x17f8fcu,s.gp[4]+0xcu);', 1),
    ('w(s.memory,s.observe,0x17f90au,(0x8u+s.gp[4]),4,integer_spill(s.fp.st(0),s.fp.status));s.fp.pop();',
     f'{NAMESPACE}::store_index(s,s.gp[4]+8u);', 1),
)


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical or INCLUDE in prepared:
        return prepared, []
    try:
        original = function(canonical, 'run_' + ENTRY)
        owner = function(prepared, 'run_' + ENTRY)
    except ValueError:
        return prepared, []
    if (digest(original) != ORIGINAL or digest(owner) != PREPARED or prepared.count(owner) != 1 or
            canonical.count('case 0x17f8a0u:run_17f8a0(s);break;') != 1 or
            canonical.count('case 0x17f8a0u:run_17f8a0(s);return;') != 1):
        return prepared, []

    body = owner
    for site in PUSHES:
        pattern = rf's\.push\((0x{site}u,[^;]+)\);'
        def precise_push(match):
            return f'if({IMAGE}){{halo2::native_two_bone_solve::push_word(s,{match[1]});}}else{{{match[0]}}}'
        body, count = re.subn(pattern, precise_push, body)
        if count != 1:
            raise ValueError(f'Live-support curve stack write {site} changed')
    for old, new, count in PATCHED_FP:
        if body.count(old) != count:
            raise ValueError('Live-support curve x87 construct changed')
        body = body.replace(old, f'if({IMAGE}){{{new}}}else{{{old}}}')
    for site in RESUMES:
        literal = f's.instruction_literal(0x{site}u);'
        pattern = rf'(L{site}: )?{re.escape(literal)}'
        body, count = re.subn(pattern, lambda m: (m[1] or '') + f'L_native_live_curve_{site}: {literal}', body)
        if count != 1:
            raise ValueError(f'Live-support curve continuation {site} changed')

    hook = (f'\n    switch ({NAMESPACE}::bridge(s,native_read64,[](WorldState &v) {{ {REMAINDER} }})) {{\n'
            f'    case {NAMESPACE}::done: return;\n'
            + ''.join(f'    case 0x{pc}u: goto L_native_live_curve_{pc};\n' for pc in RESUMES)
            + '    default: break;\n    }\n')
    opening = body.index('{') + 1
    return INCLUDE + prepared.replace(owner, body[:opening] + hook + body[opening:], 1), [ENTRY]
