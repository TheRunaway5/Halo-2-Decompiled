"""Bind vehicle flight only to its original MotionState code and TU1.5 selectors."""
import hashlib
import re


INCLUDE = '#include "physics/vehicles/native_tu15_vehicle_flight.hpp"\n'
CONTEXT = {
    'std::uint32_t selected(': '771300930484d824648b4efc363e270e680eae6c45ec6ff73b04312731cab022',
    'static void dispatch(MotionState': '256b7dcb6f209e0f424b18208ae7f67b530185f594c7805a947a3afc45736624',
}
PINS = {
    'f29c0': ('f5db98f990ccf3b8169647ee87b40ce6b705d571f0fba0bda7a85fcef732f720',
              'ffffc3c86bf4b24d0ebed65ea6657b3d777b2d3788c45046abe09fd3ca90a91f'),
    'f5890': ('a7ed87fa307aba173f07085aebeb4757e633a63b5713242808975b2af741d728',
              '68cd1ca991319d667ba1f3f0999f3cbf0c8369eb2c880e06cc0f807379586916'),
    'f5ae0': ('beda434b34bc4042b3e4fbe672ccd211a62dda90d8c964df8fcb04cc6db99121',
              '920bd96916ea5f60f09e52be8a59c0eaab25f9cc935516fabe41748127f1c8e7'),
    'f5e40': ('4d9adac8f5a1e07d46d151ec5eab3e792b7d433d54685ae74e58bbdc38306581',
              'b34f8af2d1a53358bf0ded8ad88bf02e168781b417da127c1bcf17891bd45928'),
    '1436d0': ('5a1ec48a6590477d76c9e43fbaf4f66887ecd7e725ac14e2b094fcacded178b4',
               '7b5326cd561b86cfbb38d6b20bf63e28b3907d094772106608b0c56248b34e66'),
}


def digest(value):
    return hashlib.sha256(value.encode()).hexdigest()


def owner(text, name):
    matches = list(re.finditer(r'^static void run_' + name + r'\(MotionState &s\) \{.*?\n\}', text, re.M | re.S))
    if len(matches) != 1:
        raise ValueError('Changed flight owner ' + name)
    return matches[0]


def sites(raw):
    return list(dict.fromkeys(re.findall(r'services\.instruction\(0x([a-f0-9]+)u\)', raw)))


def children(raw):
    # The canonical call site controls both route and continuation.
    for line in raw.splitlines():
        if ';run_' not in line and ';dispatch(' not in line:
            continue
        pc, resume = re.search(r's\.push\(0x([a-f0-9]+)u,selected\(0x([a-f0-9]+)u,s\.image\)\)', line).groups()
        if int(resume, 16) != int(pc, 16) + 5:
            raise ValueError('Unexpected vehicle return ' + resume)
        yield pc, resume, line.split('));', 1)[-1].rstrip('}').replace('(s', '(v', 1)


def bind(name, raw, current):
    pcs = sites(raw)
    calls = list(children(raw))
    if not pcs or pcs[0] != name or pcs != sorted(pcs):
        raise ValueError('Unrecognized flight instruction table')
    # A traced route or a post-child continuation must keep the original
    # destination NaN payload just as the typed path does. Optimizers may
    # otherwise commute the scalar intrinsics when both inputs are NaNs.
    for operation in ('add', 'mul'):
        current = current.replace('_mm_' + operation + '_ss(',
                                  'halo2::native_scalar_sse::' + operation + '_scalar(')
    code = ['\n    static constexpr std::uint32_t flight_sites[]{']
    for n in range(0, len(pcs), 10):
        code.append('        ' + ','.join('0x' + p + 'u' for p in pcs[n:n+10]) + ',')
    code += ['    };', '    switch(halo2::native_vehicle_flight::run<0x' + name + 'u>(s,flight_sites,']
    if calls:
        code += ['        [](MotionState &v,std::uint32_t pc) {', '            switch(pc) {']
        for pc, _, route in calls:
            if route.startswith('dispatch'):
                target = re.search(r'const auto target=selected\((0x[a-f0-9]+u),s\.image\);s\.push\(0x' + pc, raw)[1]
                route = 'dispatch(v,selected(' + target + ',v.image),pc,false);'
            code.append('            case 0x' + pc + 'u:' + route + 'return;')
        code += ['            default:throw std::logic_error("Unexpected flight call");', '            }', '        })){']
    else:
        code.append('        nullptr)){')
    code += ['    case 0:return;', '    case 0xffffffffu:break;']
    for _, pc, _ in calls:
        label = 'flight_resume_' + pc
        marker = 's.instruction_literal(0x' + pc + 'u);'
        if marker not in current:
            marker = 'if(s.services.instruction){s.services.instruction(0x' + pc + 'u);}'
        if current.count(marker) != 1:
            raise ValueError('Missing flight continuation ' + pc)
        current = current.replace(marker, label + ': ' + marker)
        code.append('    case 0x' + pc + 'u:goto ' + label + ';')
    code += ['    default:throw std::logic_error("Unexpected flight continuation");', '    }']
    start = current.index('{') + 1
    return current[:start] + '\n'.join(code) + current[start:]


def install(canonical, prepared):
    if INCLUDE in prepared:
        return prepared, []
    for label, pin in CONTEXT.items():
        lines = [line for line in canonical.splitlines() if line.startswith(label) and '{' in line]
        if len(lines) != 1 or digest(lines[0]) != pin:
            raise ValueError('Changed vehicle selector or dispatch')
    for name, (raw, compiled) in PINS.items():
        source = owner(canonical, name)[0]
        current = owner(prepared, name)
        if digest(source) != raw or digest(current[0]) not in (raw, compiled):
            raise ValueError('Changed TU1.5 flight owner ' + name + ' ' + digest(current[0]))
        body = bind(name, source, current[0])
        prepared = prepared[:current.start()] + body + prepared[current.end():]
    return INCLUDE + prepared, list(PINS)
