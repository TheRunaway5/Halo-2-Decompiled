"""Bind TU1.5's authored projectile spread angle and normal return."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK
from native_sandbox_dispatch_preservation import RESOLVER_PIN
from native_selected_operand_binding import require_selected_identity


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_spread_angle.hpp"\n'
DETAIL = 'halo2::native_projectile_spread_angle'
PHASES = {
    '10a680': ('10a727', 'fe112038888461f7f049a4239b63ea6232a5795d8503e72dd234368d51c7d303',
              '3efd1b73b3a876a557af406ef1ecccefa4c12f6f78d5732ee6ed79d83d3dbcc6'),
    '10a727': ('10a80c', '3b68dd1958b82f24c6050d6f28e948e0c6e5e37fef5ab889f83166ab2042e627',
              '9120d6ad304072adcd7481bb26e53d089e5357ccf01e94aa6005785909678d02'),
    '10a80c': (None, '851aed1f090dbdb057b7d6485c5f9d4e6ca725e2d68bbb64578bc2c0bbbd57a6',
              '5ee81a4daff4656ed1d5f734275ad37586c31ad536d301eca3042838257e8ff0'),
}
BOUND = {
    '10a680': f'    if (!{DETAIL}::rotation_requested(s)) goto L10a80c;\n',
    '10a727': f'    {DETAIL}::rotate_direction(s);\n',
    '10a80c': f'L10a80c: {DETAIL}::finish(s); return;\n',
}


def span(entry):
    end = PHASES[entry][0]
    first = rf'[^\n]*instruction(?:_literal)?\(0x{entry}u\);[^\n]*\n'
    stop = (rf'[^\n]*instruction(?:_literal)?\(0x{end}u\);|' + re.escape(BOUND[end])
            if end else 'throw std::runtime_error')
    return re.compile(r'^(?:' + first + '|' + re.escape(BOUND[entry]) + r')[\s\S]*?(?=^(?:' + stop + '))', re.M)


def install(canonical, prepared):
    original = function(canonical, 'run_10a680')
    owner = function(prepared, 'run_10a680')
    result = owner
    installed = prepared.count(INCLUDE) == 1
    for entry, (_, raw_pin, literal_pin) in PHASES.items():
        pattern = span(entry)
        raw, current = pattern.search(original), pattern.search(result)
        if not raw or not current or digest(raw[0]) != raw_pin:
            raise ValueError(f'Original projectile spread angle phase changed at {entry}')
        require_selected_identity(canonical, raw[0], {RESOLVER_PIN})
        literal = re.sub(r'selected\((0x[0-9a-f]+u),s.image\)', r'\1', raw[0])
        literal = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', literal)
        if digest(literal) != literal_pin:
            raise ValueError(f'Original projectile spread angle routes changed at {entry}')
        if installed and current[0] == BOUND[entry]:
            continue
        if installed or current[0] != literal:
            raise ValueError(f'Prepared projectile spread angle phase changed at {entry}')
        result = result[:current.start()] + BOUND[entry] + result[current.end():]
    if installed:
        return prepared, ['10a680']
    if INCLUDE in prepared or prepared.count(owner) != 1:
        raise ValueError('Expected one projectile spread angle owner')
    return INCLUDE + prepared.replace(owner, result, 1), ['10a680']
