"""Authenticated TU1.5 LiveSupport vehicle-function values and limits."""

import re

from native_frame_move_contacts import body, calls, digest, labeled

HEADER = 'gameplay/objects/native_tu15_vehicle_function_values.hpp'
BRANCH_PIN = 'ae5eb187fe637c52b86294e1af52b013ef272673e0acc0e9c668686babe60724'
OWNERS = {
    'f9270': ('TU1.5 vehicle compiled symbol tree and function values',
              '61333ac724adc3b2f000562a513d91b05af8c00375c5fe75a8c7ea41b6e0c1f8',
              '5e5cf823bd9d742d19d190a9f9d764a47ccd1c49f08a0adc9cb2903c76a9a43e'),
    'f9e10': ('TU1.5 vehicle guarded ratio',
              'b3078d934757b62bca53247c9ee00fce3323d715356df65650dfec19b6cc2fd5',
              '5cec7cda6ed1634a81ed1639311847ea6f300dc5ae89dee713932eac7d8cdbd6'),
    'f9e40': ('TU1.5 vehicle definition limit and paired maxima',
              '3f604a7a01904beafa4c392c1d5cd88626c64451df9006344ced4d03b57354c9',
              '6bae919785ca6648cac10d72cde3111febe948bee825ef6cdbdd1a424c5c9b4e'),
}


def authenticate(source, entry):
    original = body(source, entry)
    if digest(original) != OWNERS[entry][1]:
        raise ValueError('Changed vehicle value body ' + entry)
    for action in ('break', 'return'):
        if source.count(f'case 0x{entry}u:run_{entry}(s);{action};') != 1:
            raise ValueError('Changed vehicle value dispatcher ' + entry)
    if entry == 'f9270':
        direct, external, required, after = calls(original)
        if required or len(after) != 34 or original.count('source_object_function_compiled_symbol_tu15(') != 33:
            raise ValueError('Changed vehicle value callback tree')
        for child in direct:
            body(source, child)
        for child in external:
            if 'static void run_' + child + '(WorldState &s) {' in source:
                raise ValueError('Changed vehicle value route ' + child)
    if entry == 'f9e40':
        branch = re.search(r'^std::uint32_t canonical_branch\([^\n]+', source, re.M)
        if not branch or digest(branch[0]) != BRANCH_PIN:
            raise ValueError('Changed vehicle limit jump table resolver')
        targets = re.findall(r'case 0x([a-f0-9]+)u:goto L', original)
        if len(targets) != 9 or any(f'case 0x{x}u:return 0x{x}u;' not in branch[0] for x in targets):
            raise ValueError('Vehicle limit jump table relocation changed')
    return original


def prefix(entry, original):
    direct, external, _, returns = calls(original)
    route = 'nullptr'
    if entry == 'f9e40':
        route = 'canonical_branch'
    elif entry == 'f9270':
        route = ('[](WorldState& v,std::uint32_t target,std::uint32_t site) {\n'
                 '            switch (target) {\n')
        for child in direct:
            route += f'            case 0x{child}u:run_{child}(v);return;\n'
        for child in external:
            route += f'            case 0x{child}u:dispatch(v,target,site,false);return;\n'
        route += ('            default:throw std::logic_error("Unexpected vehicle value child");\n'
                  '            }\n        }')
    labels = ''.join(f'    case 0x{pc}u:goto L{pc};\n' for pc in returns)
    return (f'    switch(halo2::native_vehicle_values::bridge<0x{entry}u>(s,\n'
            '        ' + route + ')) {\n    case 0u:return;\n' + labels +
            '    case 0xffffffffu:break;\n'
            '    default:throw std::logic_error("Unexpected vehicle value continuation");\n    }\n')


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        raise ValueError('Expected LiveSupport vehicle values')
    include = f'#include "{HEADER}"\n'
    installed = include in prepared
    entries = {}
    for entry, (description, _, pinned) in OWNERS.items():
        raw = authenticate(canonical, entry)
        current = body(prepared, entry)
        hook = prefix(entry, raw)
        unbound = current
        if installed:
            if not current.split('\n', 1)[1].startswith(hook):
                raise ValueError('Missing vehicle value bridge ' + entry)
            unbound = current.replace(hook, '', 1)
            for after in calls(raw)[3]:
                if f'\nL{after}: ' not in raw:
                    unbound = unbound.replace(f'\nL{after}: ', '\n', 1)
        if digest(unbound) != pinned:
            raise ValueError('Changed prepared vehicle value body ' + entry)
        code = labeled(raw, unbound).replace('{\n', '{\n' + hook, 1)
        if installed and current != code:
            raise ValueError('Inconsistent vehicle value continuation ' + entry)
        if not installed:
            prepared = prepared.replace(current, code, 1)
        entries[entry] = description
    return (prepared if installed else include + prepared), entries
