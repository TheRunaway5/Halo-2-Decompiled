"""Bind the authored TU1.5 placement request in both live B9960 copies."""

from native_model_marker_lookup_replacements import digest, function
from native_sandbox_dispatch_preservation import RESOLVER_PIN
from native_selected_operand_binding import require_selected_identity


INCLUDE = '#include "gameplay/objects/native_tu15_placement_request.hpp"\n'
OWNER = 'run_b9960'
COPIES = {
    'source_run_sandbox_special_tu15': (
        '7e8550d61685861c5ffc6a39f7d8f1df339796c75ab80ce08c345e2c3ddd73d6',
        '7c9ce471aaa3aafab444e845468103ecb830c9b2f0e8bf580436676f63ffa8b0',
        'run_bcdf0(value);',
    ),
    'source_run_physics_live_support_tu15': (
        '9f6fed2031b4b83719f1199ad5ecad8624b1d3359b0d912cc806d10ccf38d1be',
        '7f9e8b9bb2394291b2d42dadad40a4e1a03f989f79b9cfab598d3a79897533f1',
        'dispatch(value,0xbcdf0u,0xb99d3u,false);',
    ),
}


def install(canonical, output):
    entry, = [name for name in COPIES if f'void {name}(' in canonical]
    raw_pin, prepared_pin, lookup = COPIES[entry]
    raw = function(canonical, OWNER)
    if entry == 'source_run_sandbox_special_tu15':
        require_selected_identity(canonical, raw, {RESOLVER_PIN})
    if digest(raw) != raw_pin:
        raise ValueError(f'Canonical TU1.5 placement request in {entry} changed')
    prepared = function(output, OWNER)
    # The SandboxSpecial copy already invokes its own local BCDF0.
    routed = '<true>' if entry == 'source_run_physics_live_support_tu15' else ''
    native = f'''static void {OWNER}(WorldState &s) {{
    halo2::native_tu15_placement_request::initialize{routed}(s, [](WorldState &value) {{ {lookup} }});
}}'''
    if prepared == native and output.count(INCLUDE) == 1:
        return output, ['b9960']
    if digest(prepared) != prepared_pin or INCLUDE in output:
        raise ValueError(f'Prepared TU1.5 placement request in {entry} changed')
    return INCLUDE + output.replace(prepared, native, 1), ['b9960']
