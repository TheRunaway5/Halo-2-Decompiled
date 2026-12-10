"""Bind both vehicle slip-vector routes and the original contact clamp."""

from native_vehicle_contact_surface_20f187_replacements import DETAIL as SURFACE, OWNER, SITES, digest


INCLUDE = '#include "physics/vehicles/native_tu15_vehicle_contact_weight_20f209.hpp"\n'
DETAIL = 'halo2::native_vehicle_contact_weight_20f209_detail'
START = 'L_contact_surface_20a909: '
RAW_START = 'if(s.services.instruction){s.services.instruction(0x20a909u);}'
END = 's.instruction_literal(0x20a9d7u);'
RAW_END = 'if(s.services.instruction){s.services.instruction(0x20a9d7u);}'
RAW = 'a60b1fdd30ceb41b014a2950387cba8d005a28b2b52ac0a5bc8e27ab0a959b84'
PREPARED = 'c9fc066c297acf58aedc57442cb6c408d0865fb7a3a4fcb94725bcc03e9443c4'
DISPATCH = 'L_vehicle_contact_weight_dispatch:\n    switch ('+DETAIL+'::bridge(s, contact_weight_entry)) {\n'


def interval(body, begin, end):
    start = body.index(begin)
    stop = body.index(end, start)
    return start, stop, body[start:stop]


def reference(phase):
    for old, new in (
        ('w(s.memory,s.observe,0x20a940u,(0x28u+s.gp[4]),4,u(spill(s.fp.st(0))));s.fp.pop();',
         SURFACE+'::store_length_reference<true,0x20a940u,4,0x28u>(s);'),
        ('_mm_sub_ss(', 'halo2::native_tu15_leaves::ordered_difference_ss('),
        ('_mm_div_ss(', 'halo2::native_vehicle_wheel_response_20e6c3_detail::ordered_divide_ss('),
    ):
        if old not in phase:
            raise ValueError('Vehicle slip-weight reference arithmetic changed')
        phase = phase.replace(old,new)
    return phase


def install(canonical, output):
    original, prepared = OWNER.search(canonical), OWNER.search(output)
    if not original or not prepared:
        raise ValueError('Vehicle contact weight owner unavailable')
    if DISPATCH in prepared[0] and output.count(INCLUDE) == 1:
        return output, ['20f209']
    _, _, raw = interval(original[0],RAW_START,RAW_END)
    start, stop, phase = interval(prepared[0],START,END)
    pcs = SITES.findall(phase)
    if (digest(raw)!=RAW or digest(phase)!=PREPARED or len(set(pcs))!=44 or INCLUDE in output):
        raise ValueError('Vehicle contact weight interval changed')

    # The variable is assigned at both original entrances, including a
    # trace reopening at the surface stage's first post-hook instruction.
    fallback = reference(phase.removeprefix(START))
    for pc in pcs:
        marker = f's.instruction_literal(0x{pc}u);'
        fallback = fallback.replace(marker,f'L_contact_weight_{pc}: {marker}',1)
    fallback = fallback.replace('L20a94c: ', '', 1)
    routes = ''.join(f'    case 0x{pc}u: goto L_contact_weight_{pc};\n' for pc in pcs)
    candidate = (
        '    std::uint32_t contact_weight_entry;\n'
        + START + 'contact_weight_entry=0x20a909u; goto L_vehicle_contact_weight_dispatch;\n'
        'L20a94c: contact_weight_entry=0x20a94cu;\n'
        + DISPATCH + routes +
        '    case 0x20a9d7u: goto L_contact_weight_20a9d7;\n'
        '    case 0x20aaa8u: goto L20aaa8;\n'
        '    case 0: if (contact_weight_entry==0x20a94cu) goto L_contact_weight_20a94c; break;\n'
        '    default: throw std::logic_error("Unknown vehicle contact weight continuation");\n'
        '    }\n' + fallback + 'L_contact_weight_20a9d7: '
    )
    return (INCLUDE+output[:prepared.start()+start]+candidate+output[prepared.start()+stop:], ['20f209'])
