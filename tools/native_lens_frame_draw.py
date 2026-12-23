"""Bind TU1.5 lens reflections and quad submission, with an independent test extract."""
from pathlib import Path
import sys
import tempfile

from native_model_marker_lookup_replacements import digest, function
from native_lens_draw_device_state_replacements import PUBLIC_PIN

CANONICAL = 'fe7fd6b301a6fd0e9f958b0d4dcd14e0a47c41c821df81657f96240670d2025f'
INCLUDE = '#include "rendering/effects/native_tu15_lens_frame_draw.hpp"\n'
PREPARED = {
    '2e9c0': 'bd68c2627e9d44523aa8207788ddc8509f2021025f79bc3efb9bd7bed8750321',
    '48090': '6647bf3cb7e4c8ef6625bb2d22bf628c06cf812679cff35cb128610b3122ab17',
}
MATH = ('native_single_spill', 'native_fpatan', 'native_fsin', 'native_fcos')
SOURCE = ('2e3d0', '20d60', '166a80', '13e670', '2f2b0', '13de70', '13e960',
          '47fc0', '3ff5d0', '400920', '401020', '400470', '400270', '134a50')
QUAD = ('48af0', '1cf30', '40b080', '4054c0', '405560')


def routes(children):
    # Static direct calls, except for the original 404BC0 driver refill.
    arms = ''.join(f'if constexpr (target == 0x{name}u) run_{name}(v);\n        else '
                   for name in children)
    return (f'[]<std::uint32_t target>(auto &v, std::uint32_t pc) {{\n        {arms}'
            '{static_assert(target == 0x404bc0u);dispatch(v,target,pc,false);}\n    }')


def install(canonical, prepared):
    if (digest(canonical) != CANONICAL or INCLUDE in prepared or
            digest(function(prepared, 'source_run_lens_draw_tu15')) != PUBLIC_PIN):
        raise ValueError('TU1.5 lens draw owner or dispatch changed')
    for helper in MATH:
        if function(canonical, helper) != function(prepared, helper):
            raise ValueError(f'TU1.5 lens arithmetic {helper} changed')
    for entry, pin in PREPARED.items():
        name = 'run_' + entry
        header = f'static void {name}(WorldState &s) {{\n'
        body = function(prepared, name)
        if digest(body) != pin or not body.startswith(header) or prepared.count(body) != 1:
            raise ValueError(f'Prepared TU1.5 lens entry {entry} changed')
        children = SOURCE + QUAD if entry == '2e9c0' else QUAD
        prefix = (f'    if (halo2::native_lens_frame_draw::run<0x{entry}u>(s,'
                  f'{routes(children)},{{{", ".join(MATH)}}})) return;\n')
        prepared = prepared.replace(body, body.replace(header, header + prefix, 1), 1)
    return INCLUDE + prepared


def extract(source, output):
    text = source.read_text()
    if digest(text) != CANONICAL:
        raise ValueError('TU1.5 lens reference changed')
    items = [function(text, name) for name in ('selected', 'sign_extend', *MATH)]
    items += [f'static void run_{name}(WorldState &s){{external(s,0x{name}u);}}'
              for name in SOURCE + QUAD]
    items += [function(text, 'run_48090'), function(text, 'run_2e9c0')]
    with tempfile.TemporaryDirectory(dir=output.parent) as directory:
        generated = Path(directory) / output.name
        generated.write_text('\n'.join(items) + '\n')
        generated.replace(output)


if __name__ == '__main__':
    extract(*map(Path, sys.argv[1:]))
