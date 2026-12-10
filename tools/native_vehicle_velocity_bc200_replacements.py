"""Bind TU1.5 inherited object and component velocities in the vehicle update unit."""

from hashlib import sha256
import re


INCLUDE = '#include "physics/vehicles/native_tu15_vehicle_velocity_bc200.hpp"\n'
NAMESPACE = 'halo2::native_vehicle_velocity_bc200_detail'
OWNERS = (
    ('bb0c0', 'bc200', '62b2e7ecdce9fa2f2912ba743c7fc667c67feba0d0d6edb1901bb88af7a8933e', 'inherited_velocities(s)'),
    ('1d43c0', '1d8c80', 'd3abe4cba5a3125e7c90183c367d10c38b302f9185b6e8bc8b11c90f4ede9f34', 'component_velocity(s, false)'),
    ('1d44c0', '1d8d80', '96088bc890569901b432312b511cb0051101d4ba230dbae9fc4b59c4f31c2695', 'component_velocity(s, true)'),
)
OPERANDS = {'bb176': 'bc2b6', 'bb1a3': 'bc2e3', '4e78d0': '4ecbd0',
            '526248': '52be5c', '46fc44': '474d04'}


def declaration(entry):
    return f'static void run_{entry}(VehicleState &s) {{'


def native_branch(operation):
    return ('\n    if (s.image == SourcePhysicsContactImage::TitleUpdate15) {\n'
            f'        {NAMESPACE}::{operation};\n'
            '        return;\n'
            '    }')


def install(canonical, output):
    entries = []
    for old, new, pin, operation in OWNERS:
        start = declaration(old)
        body = re.search(re.escape(start) + r'.*?^}', canonical, re.M | re.S)
        if not body or sha256(body[0].encode()).hexdigest() != pin:
            raise ValueError(f'Vehicle velocity owner {new} changed')
        if canonical.count(f'case 0x{old}u:run_{old}(s);break;') != 1 or output.count(start) != 1:
            raise ValueError(f'Vehicle velocity dispatch {new} changed')
        if canonical.count(f'case 0x{old}u:return 0x{new}u;') != 1:
            raise ValueError(f'Vehicle velocity image entry {new} changed')
        branch = start + native_branch(operation)
        if branch not in output:
            output = output.replace(start, branch, 1)
        entries.append(new)
    for old, new in OPERANDS.items():
        if canonical.count(f'case 0x{old}u:return 0x{new}u;') != 1:
            raise ValueError(f'Vehicle velocity operand {new} changed')
    if INCLUDE not in output:
        output = INCLUDE + output
    if output.count(INCLUDE) != 1:
        raise ValueError('Vehicle velocity include appears more than once')
    return output, entries
