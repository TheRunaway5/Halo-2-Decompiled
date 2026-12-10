"""Bind the TU1.5 B9770 object pose update in the Vehicle Update unit."""

from hashlib import sha256
import re


OWNER = 'b8630'
ENTRY = 'b9770'
CANONICAL = 'b82fc6e7915a06797647f43d6137a769d77bc0f0b4752f6167d30e37e4bf8b05'
PREPARED = '4516c0d6e85acfb7e635a70e28ec9125f91a65ccacd95510367066ac1d20caaa'
INCLUDE = '#include "physics/vehicles/native_tu15_vehicle_pose_update.hpp"\n'
OPEN = 'static void run_b8630(VehicleState &s) {\n'
DETAIL = 'halo2::native_tu15_vehicle_pose_update'
HOOK = (f'    if ({DETAIL}::enabled(s.image)) {{\n'
        f'        {DETAIL}::update(s, dispatch);\n'
        '        return;\n'
        '    }\n')
CALLBACK = re.compile(r'\.instruction_literal\(0x([0-9a-f]+)u\)')
SELECTED = re.compile(r'selected\((0x[0-9a-f]+u),s\.image\)')
OPERANDS = {'0xb6760u': '0xb7e50u', '0xb86afu': '0xb97efu', '0x4e78d0u': '0x4ecbd0u'}
OWNER_BODY = re.compile(re.escape(OPEN) + r'.*?\n\}', re.S)
SELECTOR = re.compile(r'^std::uint32_t selected\(std::uint32_t p,SourcePhysicsContactImage image\)\{.*?\}\}', re.M)


def owner_body(text):
    matches = OWNER_BODY.findall(text)
    if len(matches) != 1:
        raise ValueError('Expected one Vehicle Update B9770 body')
    return matches[0]


def digest(text):
    return sha256(text.encode()).hexdigest()


def reference(canonical):
    owner = owner_body(canonical)
    selected = SELECTOR.findall(canonical)
    if len(selected) != 1:
        raise ValueError('Expected one Vehicle Update address selector')
    mapping = dict(re.findall(r'case (0x[0-9a-f]+u):return (0x[0-9a-f]+u);', selected[0]))
    if (digest(owner) != CANONICAL
            or set(SELECTED.findall(owner)) != OPERANDS.keys()
            or any(mapping.get(word) != value for word, value in (OPERANDS | {'0xb8630u': '0xb9770u'}).items())):
        raise ValueError('Canonical Vehicle Update B9770 owner or selected operands changed')
    prepared = SELECTED.sub(lambda match: f'(s.image==SourcePhysicsContactImage::MapPack11?{match[1]}:'
                                          f'{OPERANDS[match[1]]})', owner)
    prepared = re.sub(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}',
                      r's.instruction_literal(\1);', prepared)
    if digest(prepared) != PREPARED or len(set(CALLBACK.findall(prepared))) != 47:
        raise ValueError('Prepared Vehicle Update B9770 owner changed')
    return prepared


def install(canonical, output):
    prepared = reference(canonical)
    owner = owner_body(output)
    if (output.count('case 0xb8630u:run_b8630(s);break;') != 1
            or output.count('if(target==(s.image==SourcePhysicsContactImage::MapPack11?0xb8630u:0xb9770u))'
                            '{run_b8630(s);return;}') != 1):
        raise ValueError('Prepared Vehicle Update B9770 entry route changed')
    bound = prepared.replace(OPEN, OPEN + HOOK, 1)
    if owner == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if owner != prepared or INCLUDE in output:
        raise ValueError('Prepared Vehicle Update B9770 retained owner changed')
    return INCLUDE + output.replace(owner, bound, 1), [ENTRY]
