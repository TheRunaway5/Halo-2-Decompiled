"""Bind the TU1.5 Live Support collision ray's clearance loop and return."""

import re

from native_collision_ray_observed_replacements import CANONICAL, OBSERVED_CONTACT, RAY
from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = '16cdb4'
INCLUDE = '#include "physics/runtime/native_tu15_observed_collision_ray_clearance_fraction.hpp"\n'
DETAIL = 'halo2::native_tu15_observed_collision_ray_clearance_fraction'
RECIPROCAL = 'L_native_observed_collision_ray_retained_reciprocal'
SPAN = re.compile(r'^L16cdb4:[\s\S]*?(?=^throw std::runtime_error\("Original solver fell outside authenticated CFG"\);\n\})', re.M)
ORIGINAL = 'ea7f2ac4efdddc415237bc2253aded6f27c805a0d43a51a52c3dcead4e568a8b'
RETAINED = '860017d1e9eec041e7076d55db5f7d21e57e7e09060ebd6f11bcaa85733bb736'
GROUPED = 'ef9b08d003c88289ca383ab0342256d20238e3067e4de4811b0c552d01f61cbe'
SITES = ('16cdb4', '16cdbb', '16cdc0', '16cdc5', '16cdca', '16cdcf', '16cdd3', '16cdd7',
         '16cddc', '16cde0', '16cde3', '16cde4', '16cde7', '16cded', '16cdef', '16cdf3',
         '16cdf5', '16cdfb', '16cdff', '16ce05', '16ce07', '16ce0f', '16ce10', '16ce15',
         '16ce19', '16ce1c', '16ce1e', '16ce21', '16ce28', '16ce2d', '16ce31', '16ce35',
         '16ce39', '16ce3d', '16ce40', '16ce45', '16ce4a', '16ce4f', '16ce54', '16ce59',
         '16ce5b', '16ce60', '16ce65', '16ce69', '16ce6b', '16ce6e', '16ce70', '16ce74',
         '16ce76', '16ce78', '16ce7a', '16ce7c', '16ce81', '16ce84', '16ce86', '16ce8a',
         '16ce8b', '16ce8c', '16ce8d', '16ce8e', '16ce94')
FP_SITES = SITES[14:18]
CALLS = (('16ce60', '11e600', '16ce65'), ('16ce7c', '14cdb0', '16ce81'))
POPS = tuple(f's.instruction_literal(0x{site}u); s.set({reg},s.pop(),4,0);'
             for site, reg in zip(SITES[55:59], (7, 6, 5, 3), strict=True))


def references(original):
    if digest(original) != ORIGINAL:
        raise ValueError('Canonical 16CDB4 collision-ray clearance tail changed')
    retained = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original)
    pop_lines = '\n'.join(POPS)
    grouped = retained.replace(pop_lines, 'if(!s.try_pop_registers<7,6,5,3>(0x16ce8du)){\n    '
                               + '\n    '.join(POPS) + '\n}', 1)
    if digest(retained) != RETAINED or digest(grouped) != GROUPED:
        raise ValueError('Cannot reconstruct exact retained 16CDB4 grouped POP')
    return retained, grouped


def bound_stage(retained):
    if digest(retained) not in (RETAINED, GROUPED) or tuple(CALLBACK.findall(retained)) != SITES:
        raise ValueError('Prepared 16CDB4 collision-ray clearance tail changed')
    start = retained.index('s.instruction_literal(0x16cdefu);')
    end = retained.index('s.instruction_literal(0x16cdffu);')
    fp = retained[start:end]
    for site in FP_SITES:
        fp = fp.replace(f's.instruction_literal(0x{site}u);', f'observe_reciprocal(0x{site}u);', 1)
    observer = ''.join(f'        case 0x{site}u: s.instruction_literal(0x{site}u); break;\n'
                       for site in FP_SITES)
    body = (retained[:start] + f'{RECIPROCAL}: {{\n'
            '    const auto observe_reciprocal = [&](std::uint32_t site) {\n'
            '        switch (site) {\n' + observer +
            '        default: throw std::logic_error("Unexpected collision-ray reciprocal instruction");\n'
            '        }\n'
            '    };\n'
            f'    if (!{DETAIL}::reciprocal<true>(s, observe_reciprocal)) {{\n' +
            ''.join('        ' + line + '\n' for line in fp.splitlines()) +
            '    }\n}\n' + retained[end:])
    for call, child, ret in CALLS:
        raw = f's.push(0x{call}u,0x{ret}u);run_{child}(s);'
        if body.count(raw) != 1:
            raise ValueError(f'16CDB4 original child handoff changed at {call}')
        body = body.replace(raw, f'halo2::native_two_bone_solve::push_word(s,0x{call}u,0x{ret}u);run_{child}(s);', 1)
    body = body.replace('_mm_mul_ss(', f'{DETAIL}::ordered_mul_ss(')
    body = body.replace('_mm_add_ss(', f'{DETAIL}::ordered_add_ss(')
    body = body.replace('L16ce86: ', f'L16ce86:\n    if ({DETAIL}::try_finish(s)) return;\n', 1)
    return ('L16cdb4:\n'
            f'    switch ({DETAIL}::run(s, [&] {{ run_11e600(s); }}, [&] {{ run_14cdb0(s); }})) {{\n'
            f'    case {DETAIL}::Result::complete: return;\n'
            f'    case {DETAIL}::Result::retained_reciprocal: goto {RECIPROCAL};\n'
            f'    case {DETAIL}::Result::retained: break;\n'
            '    }\n' + body.removeprefix('L16cdb4: '))


def install(canonical, output):
    original = function(canonical, 'run_' + RAY)
    owner = function(output, 'run_' + RAY)
    source, prepared = SPAN.search(original), SPAN.search(owner)
    if (digest(original) != CANONICAL[RAY] or not source or not prepared or
            owner.count(OBSERVED_CONTACT) != 1 or output.count(owner) != 1 or
            owner.count('\nL16cdb4:') != 1 or owner.count('\nL16ce86:') != 1):
        raise ValueError('Canonical Live Support ray or prepared clearance ingress changed')
    retained = references(source[0])
    phases = tuple(bound_stage(reference) for reference in retained)
    if prepared[0] in phases and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if prepared[0] not in retained or INCLUDE in output:
        raise ValueError('Prepared Live Support 16CDB4 clearance continuation changed')
    replacement = owner[:prepared.start()] + phases[retained.index(prepared[0])] + owner[prepared.end():]
    return INCLUDE + output.replace(owner, replacement, 1), [ENTRY]
