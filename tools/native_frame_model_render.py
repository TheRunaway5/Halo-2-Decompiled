"""Bind TU1.5 model lighting callers after object lookup and RGB conversion."""

from native_frame_move_contacts import body, calls, digest, labeled
from native_model_marker_lookup_replacements import function
from native_selected_operand_binding import require_selected_identity

HEADER = 'rendering/models/native_tu15_frame_model_render.hpp'
CANONICAL = '02e9f3dc4cb6cbfc8f168bd18ae508b376ed9ba8a46839589944b5e1f820a113'
SELECTOR = '57359239fb680e03adea12fc0ce9e509fad6bef6ce05f9c03a9a37e7012d16db'
# The color leaf remains the production provider's direct call. The resource
# lookup remains an external dispatch. Pin both raw and literal adapters.
ROUTES = {
    'source_run_model_render_tu15': (
        'e44f8143c0d7e6515073c08cd5d5de212d81e236fee71783e15728708a88d190',
        '2bd559dd5626511799706a4a2337ea81eb8161a8e1e23e8dc1cf27f6d0b5b670'),
    'dispatch': (
        'f928af6956a3965aef767189095b9732744dcbdb209a345a3aec57baa618e0d1',
        'c112d857c78bf307a089c1297c9b000870c293149fd78edd9852012887dd439d'),
    'run_1346c0': (
        '9cfe8e2844b9bfa48fb1937a27057e48e247565e092b99f6c748d466cf5107e2',
        'ebec75698759968f0cb0ca87d7cc90023935ccc632a6aff5c0f95a107f4c1439'),
}
OWNERS = {
    'd5ae0': ('resolve_color_stream',
              'ad7c0eb4e139b1d606030bc70d7e22ea0cd454a1036f8e4ad7205a6d90b81e01',
              '41599f79fcf4fc3b0cc35d5b96ce34bb86ef8ecc4b782db571ca3cfb22a4fbb4'),
    'd5b70': ('interpolate_triangle_color',
              '9ccdce37159b5d2d30746a4cd7d26bf35a80910e8e4a2350715650ae489100a0',
              '14f5f738ac42d764678220aa95f57f50a269c5e873d7e09ab867903d1a56357e'),
}


def hook(entry, original):
    direct, external, required, returns = calls(original)
    if entry == 'd5ae0' and external == ['130980'] and not direct:
        child = ('[](WorldState& v, std::uint32_t site, std::uint32_t target) '
                 '{dispatch(v,target,site,false);}')
        end = 'd5b63'
    elif entry == 'd5b70' and direct == ['1346c0'] and not external:
        child = '[](WorldState& v, std::uint32_t, std::uint32_t) {run_1346c0(v);}'
        end = 'd5d2d'
    else:
        raise ValueError('Unexpected model lighting child')
    if required or len(returns) != (1 if external else 3):
        raise ValueError('Incomplete model lighting continuations')
    after = ''.join(f'    case 0x{pc}u:goto L{pc};\n' for pc in returns)
    return (f'    switch(halo2::native_frame_callbacks::run(s,0x{entry}u,0x{end}u,\n'
            f'        {child},\n'
            f'        &halo2::native_frame_model_render::Lighting<WorldState>::{OWNERS[entry][0]})) {{\n'
            '    case 0u:return;\n' + after +
            '    case 0xffffffffu:break;\n'
            '    default:throw std::logic_error("Unexpected model lighting continuation");\n    }\n')


def install(canonical, prepared):
    include = f'#include "{HEADER}"\n'
    if digest(canonical) != CANONICAL or include in prepared or digest(function(prepared, 'selected')) != SELECTOR:
        raise ValueError('TU1.5 model lighting source or image changed')
    literal = 's.instruction_literal(' in body(prepared, 'd5ae0')
    for name, pins in ROUTES.items():
        if digest(function(prepared, name)) != pins[literal]:
            raise ValueError('TU1.5 model lighting call route changed ' + name)
    for entry, (_, raw, specialized) in OWNERS.items():
        original = body(canonical, entry)
        require_selected_identity(canonical, original, (SELECTOR,))
        current = body(prepared, entry)
        if digest(original) != raw or digest(current) != (specialized if literal else raw):
            raise ValueError('TU1.5 model lighting body changed ' + entry)
        edited = labeled(original, current).replace('{\n', '{\n' + hook(entry, original), 1)
        prepared = prepared.replace(current, edited, 1)
    return include + prepared, {entry: row[0] for entry, row in OWNERS.items()}
