"""Authenticated TU1.5 LiveSupport vehicle commands and orientation."""

import re

from native_frame_move_contacts import body, calls, digest, labeled

HEADER = 'physics/runtime/native_tu15_vehicle_command.hpp'
COSINE = 'cf89f62db28bc71dd32f516c2c4f9cfaa508914770c6b8b8101b6869383cfb9c'
OWNERS = {
    '11f9c0': ('TU1.5 LiveSupport perpendicular basis',
               '446643c3980853303431a0c14749b5e78283840f42d7e08fc89c2c17fe47a2ea',
               'd2382ce2a29ce9f56726e688e819ad6f64c0c1cab00df1152ef38ea0c51c1e45'),
    'f8320': ('TU1.5 vehicle tilt threshold',
              'ea89fcf042d07bbf531211153eab24be6054b975ee86455f8e302f3824006da6',
              'e1a763b86fe3e503dd2de39605d3425c15bdd6f63641c714b542a8e860626db2'),
    'f0f10': ('TU1.5 vehicle motion and handle reset',
              '38c0eb20fd72de960dfd5721378091323f7d8a117df3fde54b44f4fa1cefacb3',
              '0d9ebf32ffe53b52d0fc742d39276fb4aed52593c90c1a18acafe087c69fbfbd'),
    'f10e0': ('TU1.5 vehicle initialization and starting animation',
              '688f00c8f67da4bedbf66bed64808371023c23e9ed90a3f934b4254e10758d30',
              'f5b4693754f7699c6f9fd79cf67adfff009d5131a37b0edd07f160026f22e464'),
}


def cosine(source):
    function = re.search(r'^long double native_fcos\(.*?\n\}', source, re.M | re.S)
    if not function or digest(function[0]) != COSINE:
        raise ValueError('Changed TU1.5 vehicle cosine')
    return function[0]


def authenticate(source, entry):
    original = body(source, entry)
    if digest(original) != OWNERS[entry][1]:
        raise ValueError('Changed TU1.5 vehicle command ' + entry)
    if entry == 'f8320':
        cosine(source)
    for route in ('break', 'return'):
        if source.count(f'case 0x{entry}u:run_{entry}(s);{route};') != 1:
            raise ValueError('Changed TU1.5 vehicle dispatcher ' + entry)
    direct, external, required, _ = calls(original)
    if required:
        raise ValueError('Unexpected TU1.5 vehicle service ' + entry)
    for child in direct:
        body(source, child)
    for child in external:
        if 'static void run_' + child + '(WorldState &s) {' in source:
            raise ValueError('Changed TU1.5 vehicle child ' + child)
    return original


def prefix(entry, original):
    direct, external, _, returns = calls(original)
    end = re.findall(r's.services.instruction\(0x([a-f0-9]+)u\);', original)[-1]
    route = 'nullptr'
    if returns:
        site = 'site' if external else ''
        route = (f'[](WorldState& v,std::uint32_t target,std::uint32_t {site}) {{\n'
                 '            switch(target) {\n')
        for target in direct:
            route += f'            case 0x{target}u:run_{target}(v);return;\n'
        for target in external:
            route += f'            case 0x{target}u:dispatch(v,target,site,false);return;\n'
        route += ('            default:throw std::logic_error("Unexpected vehicle command child");\n'
                  '            }\n        }')
    labels = ''.join(f'    case 0x{pc}u:goto L{pc};\n' for pc in returns)
    math = 'native_fcos' if entry == 'f8320' else 'nullptr'
    return (f'    switch(halo2::native_vehicle_command::bridge<0x{entry}u,0x{end}u>(s,\n'
            '        ' + route + ',' + math + ')) {\n    case 0u:return;\n' + labels +
            '    case 0xffffffffu:break;\n'
            '    default:throw std::logic_error("Unexpected vehicle command continuation");\n    }\n')


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        raise ValueError('Expected LiveSupport vehicle commands')
    include = f'#include "{HEADER}"\n'
    installed = include in prepared
    names = {}
    for entry, (description, pin, literal) in OWNERS.items():
        raw = authenticate(canonical, entry)
        current = body(prepared, entry)
        hook = prefix(entry, raw)
        unbound = current
        if installed:
            if not current.split('\n', 1)[1].startswith(hook):
                raise ValueError('Missing TU1.5 vehicle bridge ' + entry)
            unbound = current.replace(hook, '', 1)
            for pc in calls(raw)[3]:
                if f'\nL{pc}: ' not in raw:
                    unbound = unbound.replace(f'\nL{pc}: ', '\n', 1)
        if digest(unbound) not in (pin, literal):
            raise ValueError('Changed prepared TU1.5 vehicle command ' + entry)
        # The first resumed operation may be part of a grouped register POP.
        # Enter the group, which checks tracing before taking its direct path.
        if entry == 'f10e0':
            group = 'if(!s.try_pop_registers<7,6,5>(0xf11b5u)){'
            unbound = unbound.replace(group, 'Lf11b3: ' + group, 1)
        bound = labeled(raw, unbound).replace('{\n', '{\n' + hook, 1)
        if installed and current != bound:
            raise ValueError('Inconsistent vehicle command ' + entry)
        if not installed:
            prepared = prepared.replace(current, bound, 1)
        names[entry] = description
    return (prepared if installed else include + prepared), names
