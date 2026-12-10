"""Bind the vehicle slip-speed and surface-coefficient stage."""

import re

from native_vehicle_wheel_offset_20e414_replacements import OWNER, digest


INCLUDE = '#include "physics/vehicles/native_tu15_vehicle_contact_surface_20f187.hpp"\n'
DETAIL = 'halo2::native_vehicle_contact_surface_20f187_detail'
START = 'L20a887: '
END = 's.instruction_literal(0x20a909u);'
RAW_END = 'if(s.services.instruction){s.services.instruction(0x20a909u);}'
RAW = '8dd4a983715aae915d2f156821f54ce72f730e03e133c26e0121c6281211ae5a'
PREPARED = 'dd8eb84f1cc1132fbb8d3c86f02ce3dbccbbe2e92cdfd2b89bbc12a05ebe7848'
SITES = re.compile(r's\.instruction_literal\(0x([0-9a-f]+)u\)')
HOOK = 'L20a887:\n    switch ('+DETAIL+'::bridge(s)) {\n'


def interval(body, end):
    start = body.index(START)
    stop = body.index(end, start)
    return start, stop, body[start:stop]


def reference(phase):
    for pc, reg, offset, pop in (('20a8ad', 4, '28', False), ('20a8b1', 7, '90', True)):
        old = f'w(s.memory,s.observe,0x{pc}u,(0x{offset}u+s.gp[{reg}]),4,u(spill(s.fp.st(0))));'
        if pop:
            old += 's.fp.pop();'
        if phase.count(old) != 1:
            raise ValueError(f'Vehicle slip-speed publication changed at {pc}')
        phase = phase.replace(old,
            f'{DETAIL}::store_length_reference<{str(pop).lower()},0x{pc}u,{reg},0x{offset}u>(s);')
    return phase


def install(canonical, output):
    original, prepared = OWNER.search(canonical), OWNER.search(output)
    if not original or not prepared:
        raise ValueError('Vehicle contact surface owner unavailable')
    if HOOK in prepared[0] and output.count(INCLUDE) == 1:
        return output, ['20f187']
    _, _, raw = interval(original[0], RAW_END)
    start, stop, phase = interval(prepared[0], END)
    pcs = SITES.findall(phase)
    if (digest(raw) != RAW or digest(phase) != PREPARED or len(set(pcs)) != 39 or
            original[0].count('goto L20a887;') != 1 or INCLUDE in output):
        raise ValueError('Vehicle contact surface producer or entry routes changed')
    routed = ''.join(f'    case 0x{pc}u: goto L_contact_surface_{pc};\n' for pc in pcs[1:])
    routed += ('    case 0x20a909u: goto L_contact_surface_20a909;\n'
               '    case 0x20a94cu: goto L20a94c;\n'
               '    case 0: break;\n'
               '    default: throw std::logic_error("Unknown vehicle contact surface continuation");\n'
               '    }\n')
    fallback = reference(phase.removeprefix(START))
    for pc in pcs[1:]:
        # Keep authored labels and add a distinct continuation for a reopened cursor.
        marker = f's.instruction_literal(0x{pc}u);'
        fallback = fallback.replace(marker, f'L_contact_surface_{pc}: {marker}', 1)
    candidate = HOOK + routed + fallback + 'L_contact_surface_20a909: '
    return (INCLUDE + output[:prepared.start()+start] + candidate + output[prepared.start()+stop:], ['20f187'])
