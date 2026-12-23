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


# Bind *after* the observed contact owners have authenticated the complete
# scalar body. Keep its original one-argument route for all other clients
# and for the reference/verification reentry used by the collision bridge.
PREPARED_CALL = (
    f'    const auto primary_request = {DETAIL}::prepare(s);\n'
    f'    {DETAIL}::invoke_prepared(s, primary_request, [](WorldState &live) {{ run_16c620(live); }});\n'
)
SCALAR_CALL = BOUND['101030'] + BOUND['1010ab']
STATE = ('struct LiveState : physics_world_runtime_detail::WorldState {\n'
         '    using physics_world_runtime_detail::WorldState::WorldState;\n')
PREPARED_STATE = STATE + '    halo2::native_collision_ray_detail::PreparedArguments::Slot primary_ray;\n'


def bind_prepared_primary(canonical, output):
    import native_collision_ray_replacements as ray
    if ray.route(canonical) != 'live support':
        raise ValueError('Expected the TU1.5 LiveSupport collision ray')
    start = 'static void run_16c620(WorldState &s) {'
    original = start + ray.PREFIX
    prepared = original.replace('run_16c620(v);}))', 'run_16c620(v);}, s.primary_ray.take()))')
    if ', s.primary_ray.take()))' not in prepared:
        raise ValueError('Changed TU1.5 collision bridge signature')
    installed = PREPARED_STATE in output
    edits = ((STATE, PREPARED_STATE), (original, prepared), (SCALAR_CALL, PREPARED_CALL))
    if installed:
        for old, new in edits:
            if output.count(new) != 1:
                raise ValueError('Incomplete typed primary call binding')
            output = output.replace(new, old, 1)
    if output.count(INCLUDE) != 1 or output.count(ray.INCLUDE) != 1:
        raise ValueError('Expected the TU1.5 primary call and collision bridges')
    owner = ray.body(output, '101030')
    source = ray.body(canonical, '101030')
    # The observed contact body contains a nested block ending at column 0.
    child = function(output, 'run_16c620')
    if digest(child) != '1d1885daf89eea3b10311262e3d5c8785e498bf394eae2810bf2987fce270d92':
        raise ValueError('Changed TU1.5 primary contact continuations')
    if not owner or not source or not owner[0].startswith('static void run_101030(WorldState &s) {\n' + SCALAR_CALL):
        raise ValueError('Changed TU1.5 primary call placement')
    for site in ('101030', '1010ab'):
        raw = span(site).search(source[0])
        if not raw or digest(raw[0]) != PHASES[site][1]:
            raise ValueError('Changed TU1.5 primary call source ' + site)
    for old, new in edits:
        if output.count(old) != 1:
            raise ValueError('Missing or ambiguous TU1.5 primary call route')
        output = output.replace(old, new, 1)
    return output
