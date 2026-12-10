"""Bind the high-slip impulse before the original projected-normal join."""

from native_vehicle_contact_surface_20f187_replacements import OWNER, SITES, digest


INCLUDE = '#include "physics/vehicles/native_tu15_vehicle_slip_impulse_20f2d7.hpp"\n'
DETAIL = 'halo2::native_vehicle_slip_impulse_20f2d7_detail'
START = 'L_contact_weight_20a9d7: '
RAW_START = 'if(s.services.instruction){s.services.instruction(0x20a9d7u);}'
END = 'L20aaa8:'
RAW = '0bce7879ef83b3823e13dd168a6535be4913b63930f0892aa9b8e031b71f631d'
PREPARED = '9dcf2ddcc01bebff437f8e31fba6a82a06993d52621fdded02f3076e782df12e'
HOOK = START+'\n    switch ('+DETAIL+'::bridge(s)) {\n'


def interval(body, entry):
    start = body.index(entry)
    stop = body.index(END,start)
    return start, stop, body[start:stop]


def reference(phase):
    for pc, offset, pop in (('20a9f7','28',True),('20aa19','14',False)):
        old = f'w(s.memory,s.observe,0x{pc}u,(0x{offset}u+s.gp[4]),4,u(spill(s.fp.st(0))));'
        if pop:
            old += 's.fp.pop();'
        if phase.count(old)!=1:
            raise ValueError(f'Vehicle slip impulse spill {pc} changed')
        phase = phase.replace(old,f'{DETAIL}::store_length_reference<{str(pop).lower()},0x{pc}u,0x{offset}u>(s);')
    for old, new in (
        ('s.fp.st(0)=std::fabs(s.fp.st(0));',DETAIL+'::absolute_axis_length(s);'),
        ('_mm_sub_ss(', 'halo2::native_tu15_leaves::ordered_difference_ss('),
        ('_mm_mul_ss(', 'halo2::native_tu15_leaves::ordered_mul_ss('),
        ('_mm_div_ss(', 'halo2::native_vehicle_wheel_response_20e6c3_detail::ordered_divide_ss('),
    ):
        if old not in phase:
            raise ValueError('Vehicle slip impulse arithmetic changed')
        phase = phase.replace(old,new)
    return phase


def install(canonical, output):
    original, prepared = OWNER.search(canonical), OWNER.search(output)
    if not original or not prepared:
        raise ValueError('Vehicle slip impulse owner unavailable')
    if HOOK in prepared[0] and output.count(INCLUDE)==1:
        return output,['20f2d7']
    _,_,raw = interval(original[0],RAW_START)
    start,stop,phase = interval(prepared[0],START)
    pcs = SITES.findall(phase)
    if digest(raw)!=RAW or digest(phase)!=PREPARED or len(set(pcs))!=51 or INCLUDE in output:
        raise ValueError('Vehicle slip impulse phase changed')
    fallback = reference(phase.removeprefix(START))
    for pc in pcs[1:]:
        marker = f's.instruction_literal(0x{pc}u);'
        fallback = fallback.replace(marker,f'L_slip_impulse_{pc}: {marker}',1)
    routes = ''.join(f'    case 0x{pc}u: goto L_slip_impulse_{pc};\n' for pc in pcs[1:])
    candidate = (HOOK+routes+'    case 0x20aafcu: goto L20aafc;\n'
                 '    case 0: break;\n'
                 '    default: throw std::logic_error("Unknown vehicle slip impulse continuation");\n'
                 '    }\n'+fallback)
    return (INCLUDE+output[:prepared.start()+start]+candidate+output[prepared.start()+stop:],['20f2d7'])
