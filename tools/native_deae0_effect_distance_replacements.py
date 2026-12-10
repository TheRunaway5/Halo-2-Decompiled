"""Bind the exact x87 distance, spill and publication ending at DF0CC."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'df084'
ENTRY_LABEL = 'L_native_deae0_df084'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_effect_distance.hpp"\n'
DETAIL = 'halo2::native_deae0_effect_distance'
SPAN = re.compile(
    rf'^(?:{ENTRY_LABEL}:|(?:if\(s\.services\.instruction\)\{{s\.services\.instruction|s\.instruction_literal)'
    rf'\(0xdf084u\);)[\s\S]*?(?=^Ldf0cc:)', re.M,
)
ORIGINAL = '166aae9fb75b84cd9442ec4b3fbe50685163a97923bd7294eb028e7c658f5256'
PREPARED = 'bc7b1e7d54cff6c00f67866ac00fbd06db56b66f0c033459528d4855aec2220e'
SITES = ('df084', 'df088', 'df08c', 'df090', 'df094', 'df096', 'df098', 'df09a',
         'df09c', 'df09e', 'df0a0', 'df0a2', 'df0a4', 'df0a8', 'df0ae', 'df0b4',
         'df0b8', 'df0ba', 'df0bc', 'df0be', 'df0c1', 'df0c7')


def bound_stage(reference):
    if tuple(CALLBACK.findall(reference)) != SITES or reference.count('goto Ldf0c1;') != 1:
        raise ValueError('Prepared DF084 x87 distance sites or join changed')
    sites = ''.join(f'        case 0x{pc}u: s.instruction_literal(0x{pc}u); return;\n' for pc in SITES)
    portable = re.sub(
        r's\.instruction_literal\((0x[a-f0-9]+u)\);',r'observe_distance_site(\1);',reference)
    return (f'{ENTRY_LABEL}: {{\n'
            '    const auto observe_distance_site = [&](std::uint32_t pc) {\n'
            '        switch (pc) {\n' + sites +
            '        default: throw std::logic_error("Unexpected DF084 distance instruction");\n'
            '        }\n'
            '    };\n'
            f'    if ({DETAIL}::run(s,observe_distance_site)) goto Ldf0cc;\n'
            + portable + '}\n')


def install(canonical, output):
    original = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if (not phase or not current or digest(phase[0]) != ORIGINAL or output.count(owner) != 1 or
            original.count('goto Ldf0c1;') != 1 or owner.count('\nLdf0cc:') != 1):
        raise ValueError('Canonical DF084 x87 distance or publication changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);',phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared DF084 x87 distance changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    unbound = current[0].removeprefix(ENTRY_LABEL+': ').removeprefix(ENTRY_LABEL+':\n')
    if unbound != reference or INCLUDE in output:
        raise ValueError('Prepared DF084 x87 distance entry changed')
    body = owner[:current.start()] + bound + owner[current.end():]
    return INCLUDE + output.replace(owner,body,1), [ENTRY]
