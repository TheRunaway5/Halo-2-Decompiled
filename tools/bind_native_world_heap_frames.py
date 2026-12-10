"""Bind the shared native Process SEH frame owners in the paired-image World.

The offline statement records restore the exact source expected by the
existing observation generator and its frozen whole-world reference hash.
"""
from hashlib import sha256
import re

INCLUDE = '#include "halo2/detail/native_process_startup.hpp"\n'
MARKER = 'namespace halo2 {\nnamespace {\nusing namespace physics_world_runtime_detail;\n'
OBSERVATION_OFFSET = 0x3b70
REFERENCE = {
    0x326b74: ("124a8b5e75bc8fa186416224eb3aa5d1509ae6e4ea451b2073aceec0f1c3aa47", (
        (0x326b74, 's.push({observation},selected(0x326bc8u,s.image));'),
        (0x326b79, 's.set(0,r(s.memory,(0x0u+s.fs_base),4),4,0);'),
        (0x326b7f, 's.push({observation},s.reg(0,4,0));'),
        (0x326b80, 's.set(0,r(s.memory,(0x10u+s.gp[4]),4),4,0);'),
        (0x326b84, 'w(s.memory,s.observe,{observation},(0x10u+s.gp[4]),4,s.reg(5,4,0));'),
        (0x326b88, 's.set(5,(0x10u+s.gp[4]),4,0);'),
        (0x326b8c, 's.set(4,s.flags.minus(s.reg(4,4,0),s.reg(0,4,0),4),4,0);'),
        (0x326b8e, 's.push({observation},s.reg(3,4,0));'),
        (0x326b8f, 's.push({observation},s.reg(6,4,0));'),
        (0x326b90, 's.push({observation},s.reg(7,4,0));'),
        (0x326b91, 's.set(0,r(s.memory,(0xfffffff8u+s.gp[5]),4),4,0);'),
        (0x326b94, 'w(s.memory,s.observe,{observation},(0xffffffe8u+s.gp[5]),4,s.reg(4,4,0));'),
        (0x326b97, 's.push({observation},s.reg(0,4,0));'),
        (0x326b98, 's.set(0,r(s.memory,(0xfffffffcu+s.gp[5]),4),4,0);'),
        (0x326b9b, 'w(s.memory,s.observe,{observation},(0xfffffffcu+s.gp[5]),4,0xffffffffu);'),
        (0x326ba2, 'w(s.memory,s.observe,{observation},(0xfffffff8u+s.gp[5]),4,s.reg(0,4,0));'),
        (0x326ba5, 's.set(0,(0xfffffff0u+s.gp[5]),4,0);'),
        (0x326ba8, 'w(s.memory,s.observe,{observation},(0x0u+s.fs_base),4,s.reg(0,4,0));'),
        (0x326bae, 's.pop();s.gp[4]+=0u;return;'),
    )),
    0x326baf: ("7f959537a08a75d68f9ee9a0268dd856da9c9d0f7ea3b508eb54d4afb426d858", (
        (0x326baf, 's.set(1,r(s.memory,(0xfffffff0u+s.gp[5]),4),4,0);'),
        (0x326bb2, 'w(s.memory,s.observe,{observation},(0x0u+s.fs_base),4,s.reg(1,4,0));'),
        (0x326bb9, 's.set(1,s.pop(),4,0);'),
        (0x326bba, 's.set(7,s.pop(),4,0);'),
        (0x326bbb, 's.set(6,s.pop(),4,0);'),
        (0x326bbc, 's.set(3,s.pop(),4,0);'),
        (0x326bbd, 's.gp[4]=s.gp[5];s.gp[5]=s.pop();'),
        (0x326bbe, 's.push({observation},s.reg(1,4,0));'),
        (0x326bbf, 's.pop();s.gp[4]+=0u;return;'),
    )),
}

def reference_body(entry):
    pin, rows = REFERENCE[entry]
    output = f'static void run_{entry:x}(ObservedWorldState &s) {{\n'
    for pc, body in rows:
        observation = f'world_observation_pc(0x{pc:x}u,0x{pc + OBSERVATION_OFFSET:x}u,s)'
        output += f'if(s.services.instruction){{s.services.instruction({observation});}} '
        output += body.replace('{observation}', observation) + '\n'
    output += 'throw std::runtime_error("Original solver fell outside authenticated CFG");\n}\n'
    if sha256(output.encode()).hexdigest() != pin:
        raise ValueError(f'The offline World heap frame record changed for {entry:x}')
    return output


def native_body(entry):
    if entry == 0x326b74:
        operation = 'enter_exception_frame'
        arguments = 's, [&](auto address) { return selected(address, s.image); }'
    else:
        operation = 'leave_exception_frame'
        arguments = 's'
    owner = f'halo2::native_process_startup::{operation}'
    return (
        f'static void run_{entry:x}(ObservedWorldState &s) {{\n'
        '    if (s.selected_observation_pcs && s.image == SourcePhysicsContactImage::TitleUpdate15)\n'
        f'        {owner}<0x{OBSERVATION_OFFSET:x}u>({arguments});\n'
        '    else\n'
        f'        {owner}({arguments});\n'
        '}\n'
    )


def install_world_heap_frames(source):
    if source.count(MARKER) != 1 or INCLUDE in source:
        raise ValueError('Unexpected World heap frame include boundary')
    resolver, = re.findall(r'^std::uint32_t selected\([^\n]+', source, re.M)
    if not all(f'case 0x{disc:x}u:return 0x{disc + OBSERVATION_OFFSET:x}u;'
               in resolver for disc in (0x326b74, 0x326baf, 0x326bc8)):
        raise ValueError('World heap frame selected address changed')
    for entry in REFERENCE:
        old = reference_body(entry)
        if source.count(old) != 1:
            raise ValueError(f'Expected the authenticated World heap frame at {entry:x}')
        source = source.replace(old, native_body(entry), 1)
    return source.replace(MARKER, INCLUDE + MARKER, 1)


def remove_world_heap_frames(source):
    if INCLUDE not in source:
        if any(native_body(entry) in source for entry in REFERENCE):
            raise ValueError('Incomplete World heap frame binding')
        return source
    if source.count(INCLUDE) != 1:
        raise ValueError('Multiple World heap frame binding headers')
    for entry in REFERENCE:
        body = native_body(entry)
        if source.count(body) != 1:
            raise ValueError(f'Expected one native World heap frame at {entry:x}')
        source = source.replace(body, reference_body(entry), 1)
    return source.replace(INCLUDE, '', 1)
