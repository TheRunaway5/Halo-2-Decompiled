"""Bind original TU1.5 projectile initialization after the object factory."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK
from native_sandbox_dispatch_preservation import RESOLVER_PIN
from native_selected_operand_binding import require_selected_identity


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_birth.hpp"\n'
DETAIL = 'halo2::native_projectile_birth'
PHASES = {
    '10a2b0': ('10a2c9', 'f54db219f603953d34f32aa7ec953a51ae6d1ffb9857d0b3e65e7cf60013eb53',
              'e4e1b4de66ca08c0485f5db7cb06c56710aee8fc2414c53f2f050df1803e7f77'),
    '10a2c9': ('10a379', '5fb796d2e9f96cf7019bddf2293863d536b46796bde292f0262fde278c332ac2',
              'b253385401cabcd2d9af579067f44ff19bc69b72d442edd7f72fc61c450fbd9d'),
    '10a379': ('10a387', 'b993fae7016db8b6b927506aa729734b3fe69e77be2580f9bd47d72d3ac5a39f',
              '9ad458c9c1a2706710b7505d4feca450a5ade31c8cdd883f8d931ce5c715660c'),
    '10a387': ('10a395', '9b39e027636d00eeba9c2504601a64db8f9a656904431e8941dcf7547dbbe6d5',
              'c0039b57f791184d10f9eaa16f95fdef6ee77ac73fbf09a975e26c624abfa6e9'),
    '10a395': ('10a39a', '9a33832c9d2979476e697d7bd4c12c52256a40c6571170e0ae3fc647a121803b',
              'e88698829ba01b7d56dfeed2d736951cf463aba46ad1b3cb5fedbe8881c6676a'),
}
BOUND = {
    '10a2b0': (f'L10a2b0: if (!{DETAIL}::invoke_factory(s, [](WorldState &live) {{ '
               'dispatch(live,0xb9b70u,0x10a2c4u,false); })) goto L10a49e;\n'),
    '10a2c9': f'    if (!{DETAIL}::initialize(s)) goto L10a49e;\n',
    '10a379': f'L10a379: {DETAIL}::activate_if_requested(s, [](WorldState &live) {{ run_b1a70(live); }});\n',
    '10a387': f'L10a387: {DETAIL}::set_source_weapon(s);\n',
    '10a395': f'    {DETAIL}::launch(s, [](WorldState &live) {{ run_ff100(live); }});\n',
}


def span(entry):
    end = PHASES[entry][0]
    first = rf'[^\n]*instruction(?:_literal)?\(0x{entry}u\);[^\n]*\n'
    next_line = rf'[^\n]*instruction(?:_literal)?\(0x{end}u\);'
    if end in BOUND:
        next_line += '|' + re.escape(BOUND[end])
    if end == '10a39a':
        next_line += r'|    launch_frame\.synchronize_attachment\(\);'
    return re.compile(r'^(?:' + first + '|' + re.escape(BOUND[entry]) + r')[\s\S]*?(?=^(?:' + next_line + '))', re.M)


def install(canonical, prepared):
    original = function(canonical, 'run_109220')
    owner = function(prepared, 'run_109220')
    result = owner
    installed = prepared.count(INCLUDE) == 1
    for entry, (_, raw_pin, literal_pin) in PHASES.items():
        pattern = span(entry)
        raw = pattern.search(original)
        current = pattern.search(result)
        if not raw or not current or digest(raw[0]) != raw_pin:
            raise ValueError(f'Original projectile birth phase changed at {entry}')
        require_selected_identity(canonical, raw[0], {RESOLVER_PIN})
        literal = re.sub(r'selected\((0x[0-9a-f]+u),s.image\)', r'\1', raw[0])
        literal = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', literal)
        if digest(literal) != literal_pin:
            raise ValueError(f'Original projectile birth phase sites changed at {entry}')
        if installed and current[0] == BOUND[entry]:
            continue
        if installed or current[0] != literal:
            raise ValueError(f'Prepared projectile birth phase changed at {entry}')
        result = result[:current.start()] + BOUND[entry] + result[current.end():]
    if installed:
        return prepared, list(PHASES)
    if INCLUDE in prepared or prepared.count(owner) != 1:
        raise ValueError('Expected one projectile birth owner')
    return INCLUDE + prepared.replace(owner, result, 1), list(PHASES)
