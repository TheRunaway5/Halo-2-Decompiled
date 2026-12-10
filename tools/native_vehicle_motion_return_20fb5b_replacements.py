"""Bind the original vehicle support result and RET 12 epilogue."""

from native_vehicle_contact_surface_20f187_replacements import OWNER, SITES, digest


INCLUDE = '#include "physics/vehicles/native_tu15_vehicle_motion_return_20fb5b.hpp"\n'
DETAIL = 'halo2::native_vehicle_motion_return_20fb5b_detail'
START = 'L20b25b: '
END = 'throw std::runtime_error("Original solver fell outside authenticated CFG");'
RAW = 'd359e729dde37cf8e03bea64d67046ed830b14d98921ca02ebb7efcf5508ce22'
PREPARED = '6e1fcf475092e14381b04dc8408c722b281abef78935c183d4978633b70ec3a3'
HOOK = 'L20b25b:\n    switch ('+DETAIL+'::bridge(s)) {\n'


def interval(body):
    start = body.index(START)
    stop = body.index(END,start)
    return start,stop,body[start:stop]


def install(canonical, output):
    original, prepared = OWNER.search(canonical), OWNER.search(output)
    if not original or not prepared:
        raise ValueError('Vehicle motion epilogue owner unavailable')
    if HOOK in prepared[0] and output.count(INCLUDE)==1:
        return output,['20fb5b']
    _,_,raw = interval(original[0])
    start,stop,phase = interval(prepared[0])
    pcs = SITES.findall(phase)
    if digest(raw)!=RAW or digest(phase)!=PREPARED or len(set(pcs))!=26 or INCLUDE in output:
        raise ValueError('Vehicle motion epilogue changed')
    if raw.count('s.pop();s.gp[4]+=12u;return;')!=2:
        raise ValueError('Vehicle motion return stack cleanup changed')
    fallback = phase.removeprefix(START)
    for pc in pcs[1:]:
        original_line = f's.instruction_literal(0x{pc}u);'
        fallback = fallback.replace(original_line,f'L_motion_return_{pc}: {original_line}',1)
    routes = ''.join(f'    case 0x{pc}u: goto L_motion_return_{pc};\n' for pc in pcs[1:])
    candidate = (HOOK + routes + f'    case {DETAIL}::returned: return;\n'
                 '    case 0: break;\n'
                 '    default: throw std::logic_error("Unknown vehicle motion epilogue continuation");\n'
                 '    }\n' + fallback)
    return (INCLUDE+output[:prepared.start()+start]+candidate+output[prepared.start()+stop:],['20fb5b'])
