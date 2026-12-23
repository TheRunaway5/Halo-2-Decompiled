"""Bind TU1.5 lens texture descriptors, linear pitch and device commands."""

from native_lens_draw_device_state_replacements import PUBLIC_PIN, SELECTED_PIN
from native_lens_frame_projection import CANONICAL
from native_model_marker_lookup_replacements import digest, function
from native_selected_operand_binding import require_selected_identity


INCLUDE = '#include "rendering/effects/native_tu15_lens_frame_texture.hpp"\n'
DETAIL = 'halo2::native_lens_frame_texture'
OWNERS = {
    '139080': ('8182eed33a6460b7154a7086f0d218dab2f5055a7664edcee1859e20972d726b', 'pitch()', ()),
    '1301e0': ('8e9154ec1822f2af6e09fb4ac3af054a914f9668a5ec65fbf5b99da09fb5b702',
               'texture(run_139080,run_359d0)', ('130238', '1302c5')),
    '4000d0': ('5397565c227137e5d099363d94b32c8418991f317954df0922049f21e0a8cdd3', 'commands()', ()),
}


def install(canonical, prepared):
    if (digest(canonical) != CANONICAL or INCLUDE in prepared or
            digest(function(prepared, 'source_run_lens_draw_tu15')) != PUBLIC_PIN):
        raise ValueError('TU1.5 lens texture source or entry changed')
    for name, (pin, method, resumes) in OWNERS.items():
        original = function(canonical, 'run_' + name)
        require_selected_identity(canonical, original, (SELECTED_PIN,))
        owner = function(prepared, 'run_' + name)
        declaration = f'static void run_{name}(WorldState &s) {{\n'
        if digest(owner) != pin or not owner.startswith(declaration) or prepared.count(owner) != 1:
            raise ValueError(f'TU1.5 lens texture body changed at {name}')
        body = owner[len(declaration):]
        routes = []
        for pc in resumes:
            instruction = f's.instruction_literal(0x{pc}u);'
            if body.count(instruction) != 1:
                raise ValueError(f'TU1.5 lens texture return changed at {pc}')
            body = body.replace(instruction, f'L{pc}: ' + instruction)
            routes.append(f'    case 0x{pc}u: goto L{pc};\n')
        bound = (declaration + f'    switch ({DETAIL}::Frame<WorldState>{{s}}.{method}) {{\n'
                 '    case 0u: return;\n'
                 '    case 0xffffffffu: break;\n' + ''.join(routes) +
                 '    default: throw std::logic_error("Unexpected TU1.5 lens texture continuation");\n'
                 '    }\n' + body)
        prepared = prepared.replace(owner, bound, 1)
    return INCLUDE + prepared
