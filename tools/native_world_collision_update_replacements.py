"""Bind the authenticated World collision update, retaining canonical observability."""
import hashlib
import importlib.util
from pathlib import Path
import re

INCLUDE = '#include "physics/runtime/native_tu15_world_bound_sweep.hpp"\n'
PINS = {
    '2e68d0': ('2ea380', 'ba0d2680f909831b1e9ae5c46fdbc88236c8f3f08bd0e04c2372555f29eb4731',
               '1180d6643c3b6daa6873883a66e5a0d0bf1d817dd7735c3f96e4a9a4bdbd1709'),
    '2e5e20': ('2e98d0', '45ead1979ff258311b8bccefdb531734df122d6864e00fbda7b2459d06e5be93',
               '45ead1979ff258311b8bccefdb531734df122d6864e00fbda7b2459d06e5be93'),
}
PREFIX = {
    '2e68d0': ('\n    if(halo2::native_world_collision_update::sweep(s,collision_sites,'
               'native_sweep_reference_2e68d0,[](auto& v){run_2df780(v);}))return;'),
    '2e5e20': '\n    if(halo2::native_world_collision_update::groups(s,collision_sites,[](auto& v){run_2e5e20(v);}))return;',
}


def world_helper():
    path = Path(__file__).with_name('native_world_leaves_replacements.py')
    spec = importlib.util.spec_from_file_location('collision_update_metadata', path)
    world = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(world)
    return world


def digest(text):
    return hashlib.sha256(text.encode()).hexdigest()


def pcs(body):
    return list(dict.fromkeys(re.findall(
        r's\.services\.instruction\(world_observation_pc\((0x[0-9a-f]+u),', body)))


def prefix(name, body):
    addresses = pcs(body)
    rows = ''.join('        ' + ','.join(addresses[i:i+8]) + ',\n'
                   for i in range(0, len(addresses), 8))
    return '\n    static constexpr std::uint32_t collision_sites[]{\n' + rows + '    };' + PREFIX[name]


def sweep_operands(body, resolved):
    operands = {int(x, 16) for x in re.findall(r'selected\(0x([a-f0-9]+)u,s\.image\)', body)}
    constants = {0x418c00: 0x41c680, 0x418c10: 0x41c690, 0x418c20: 0x41c6a0}
    returns = {int(x, 16) for x in re.findall(r'selected\(0x([a-f0-9]+)u,s\.image\)\);run_2df780\(s\);', body)}
    return (len(returns) == 14 and operands == set(constants) | returns and
            resolved.get(0x2df780) == 0x2e3250 and
            all(resolved.get(key) == value for key, value in constants.items()) and
            all(resolved.get(addr) == addr + 0x3ab0 for addr in returns))


def sweep_replay(body):
    # Reproduce the array grow boundary without allocating twice. The live
    # route uses the existing World child, including its capacity policy.
    if body.count('run_2df780(s);') != 14:
        raise ValueError('Unexpected array growth site in World collision sweep')
    return body.replace('run_2e68d0(', 'native_sweep_reference_2e68d0(', 1).replace(
        'run_2df780(s);', 'halo2::native_world_leaves_detail::replay_child(s,0x2e3250u);')


def install(canonical, output):
    world = world_helper()
    resolved = world.mapping(canonical)
    installed = []
    for name, (entry, pin, prepared) in PINS.items():
        original = world.body(canonical, name)
        if not original or original[1] != world.STATE or digest(original[0]) != pin:
            continue
        if resolved.get(int(name, 16)) != int(entry, 16):
            continue
        current = world.body(output, name)
        if not current or current[1] != world.STATE or PREFIX[name] in current[0]:
            continue
        if digest(current[0]) not in {pin, prepared}:
            raise ValueError('Unexpected prepared World update ' + name)
        body = current[0]
        replay = ''
        if name == '2e68d0':
            if not sweep_operands(original[0], resolved):
                continue
            body = world.reference(body)
            replay = sweep_replay(body) + '\n\n'
        start = body.index('{') + 1
        bound = replay + body[:start] + prefix(name, original[0]) + body[start:]
        output = output[:current.start()] + bound + output[current.end():]
        installed.append(entry)
    if installed and INCLUDE not in output:
        output = INCLUDE + output
    return output, installed
