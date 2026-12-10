"""Bind the main TU1.5 projectile ray request and its result routing."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_ray_query.hpp"\n'
DETAIL = 'halo2::native_projectile_ray_query'
PHASES = {
    '101030': ('1010ab', 'ec7b8213a62da99adb19c8ee11d57c4f17e1456c80a40a14e31f72473856d70a',
               '6a2d42b9a4d7bd464c28b6ed2614d87783e93c79740961f9aadc4527a54c452f'),
    '1010ab': ('1010b0', 'a7c88f24a1cc2b344d43a5e38160b3706602833223aee9f6242391abceaf195b',
               'ffe1f7b8d373e7922e1cc920e2ac6f5a75c80a39a7625e7f2810fb67efbb37e8'),
    '1010b0': ('1010e1', 'afa7090b464bf3bc1a542b94b715da271650ea5d16037ff4219a910dd1227f69',
               'be00c38984954ab5c6d7e2f09f492b27e6c4a48e511c06019de60601510da2ca'),
    '101319': (None, 'a4dae52a1e5fc8f9e5698b4844d276586fcef7abc7e1f5a5e39e5c669c72c492',
               '8ee8593c7889d792cdad21dc0abd7ebd4b4f711b3c80a7f1c51f1638a8fe45ca'),
}
BOUND = {
    '101030': f'    {DETAIL}::prepare(s);\n',
    '1010ab': f'    {DETAIL}::invoke_primary(s, [](WorldState &live) {{ run_16c620(live); }});\n',
    '1010b0': (
        f'    switch ({DETAIL}::route(s)) {{\n'
        '    case 0x1010b4u: goto L1010b4;\n'
        '    case 0x101319u: goto L101319;\n'
        '    case 0x1010e1u: goto L_projectile_auxiliary_rays;\n'
        '    default: throw std::logic_error("Unexpected projectile ray continuation");\n'
        '    }\n'
        f'L1010b4: {DETAIL}::finish<true>(s); return;\n'
        'L_projectile_auxiliary_rays:\n'
    ),
    '101319': f'L101319: {DETAIL}::finish<false>(s); return;\n',
}


def marker(pc):
    literal = rf'[^\n]*instruction(?:_literal)?\(0x{pc}u\);'
    native = re.escape(BOUND[pc].splitlines()[0]) if pc in BOUND else '(?!)'
    return f'(?:{literal}|{native})'


def span(entry):
    end = PHASES[entry][0]
    stop = marker(end) if end else 'throw std::runtime_error'
    return re.compile(r'^' + marker(entry) + r'[^\n]*\n[\s\S]*?(?=^' + stop + ')', re.M)


def install(canonical, prepared):
    original = function(canonical, 'run_101030')
    owner = function(prepared, 'run_101030')
    result = owner
    already_installed = prepared.count(INCLUDE) == 1
    for entry, (_, raw_pin, literal_pin) in PHASES.items():
        pattern = span(entry)
        raw = pattern.search(original)
        current = pattern.search(result)
        if not raw or not current or digest(raw[0]) != raw_pin:
            raise ValueError(f'Original projectile ray phase changed at {entry}')
        literal = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', raw[0])
        if digest(literal) != literal_pin:
            raise ValueError(f'Original projectile ray sites changed at {entry}')
        native = BOUND[entry]
        if already_installed and current[0] == native:
            continue
        if already_installed or current[0] != literal:
            raise ValueError(f'Prepared projectile ray phase changed at {entry}')
        result = result[:current.start()] + native + result[current.end():]
    if already_installed:
        return prepared, ['101030']
    if INCLUDE in prepared or prepared.count(owner) != 1:
        raise ValueError('Expected one projectile ray owner')
    return INCLUDE + prepared.replace(owner, result, 1), ['101030']
