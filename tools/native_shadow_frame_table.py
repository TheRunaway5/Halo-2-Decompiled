"""Bind the TU1.5 shadow frame's transparent hash table operations."""

from native_model_marker_lookup_replacements import digest, function
from native_selected_operand_binding import require_selected_identity


INCLUDE = '#include "rendering/shadows/native_tu15_shadow_frame_table.hpp"\n'
DETAIL = 'halo2::native_shadow_frame_table'
CANONICAL = 'c4546187aa8b20b1fc773a5e793c6c8b16f7ce448838fb49bdfb21a2b764b9aa'
SELECTED_PIN = 'dd420e389ace10e043973198d59268c875bebb8a0e7ed2d2f2d04ea2f4f46981'
PUBLIC_PIN = '1163f96ebf1972f2af38ed4383edc5de5fdef6b530827dcce25c540877d1282f'
OWNERS = {
    '1e8a0': ('9db2c4a5d0da5ca8814f615e235575cb7e2bf35727f9f5247ee6470adbf1f160', 'hash()'),
    '1e1a0': ('27307aa46932d13a26e030966e6c102808d09ac0280473fde5db3fdd0b415228', 'populate(dispatch)'),
    '22690': ('23af52795080af8c1c66f72effdb198079e29150a3197c77bbf92e53846d53cb', 'reset(dispatch)'),
}


def install(canonical, prepared):
    if (digest(canonical) != CANONICAL or INCLUDE in prepared or
            digest(function(prepared, 'source_run_shadow_frame_tu15')) != PUBLIC_PIN):
        raise ValueError('TU1.5 shadow table source or entry changed')
    for name, (pin, method) in OWNERS.items():
        original = function(canonical, 'run_' + name)
        require_selected_identity(canonical, original, (SELECTED_PIN,))
        owner = function(prepared, 'run_' + name)
        declaration = f'static void run_{name}(WorldState &s) {{\n'
        if digest(owner) != pin or not owner.startswith(declaration) or prepared.count(owner) != 1:
            raise ValueError(f'TU1.5 shadow table body changed at {name}')
        body = owner[len(declaration):]
        continuation = ''
        if name == '1e1a0':
            instruction = 's.instruction_literal(0x1e1fau);'
            if body.count(instruction) != 1:
                raise ValueError('TU1.5 shadow hash child return changed')
            body = body.replace(instruction, 'L1e1fa: ' + instruction)
            continuation = '    case 0x1e1fau: goto L1e1fa;\n'
        bound = (declaration + f'    switch ({DETAIL}::Frame<WorldState>{{s}}.{method}) {{\n'
                 '    case 0u: return;\n'
                 '    case 0xffffffffu: break;\n' + continuation +
                 '    default: throw std::logic_error("Unexpected TU1.5 shadow table continuation");\n'
                 '    }\n' + body)
        prepared = prepared.replace(owner, bound, 1)
    return INCLUDE + prepared
