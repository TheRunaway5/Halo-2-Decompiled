"""Qualify native vehicle transforms against their complete MotionState bodies."""
import hashlib
import re

INCLUDE = '#include "physics/vehicles/native_tu15_motion_integration.hpp"\n'
PINS = {
    '2090a0': ('eacbd8fe152ed9169407f8388c2cae5f9f6524c6d2d1082fe9a2ccd62eb4bf6f',
               '5f55230d339e37a154a206f3fb369fac1aa8e231f4998dad72a9a4eee911db70'),
    '2095a0': ('b06744c4acbaf7958168a721ac340f78052a155a344947272621b169f5cbfd48',
               '3067e477d87d718bdd7a0740b2323d87176d86a5a1ead8ff0bad1bcf4c4515ec'),
    '143580': ('a011d411e1fb77c3a2f70414d2457b5fb541cbc564f40685e6a591b9b6313400',
               '68716ba7ea80d82982a530bde3e4fe4a7202865d8860e3772deed990ba20c448'),
    '1441d0': ('26e9382d7a34ef4d0cc5174a0b7c39b04c30affbb056952b0d68380db2e87580',
               '28839f704d6cd9110da6268ade54f0d3035d387baeb9445e99342ceff9e43d6d'),
    '144620': ('cceb4648d8d76971ea8721a00a2c0de7b373cc85e28c5bec39ef663574f43843',
               'd162b29e171f8e2879d24c56ddcc94244832ff66a5620b1028c0ad708a8d6cb2'),
}
CONTEXT = {
    'std::uint32_t selected(': '771300930484d824648b4efc363e270e680eae6c45ec6ff73b04312731cab022',
    'static void dispatch(MotionState': '256b7dcb6f209e0f424b18208ae7f67b530185f594c7805a947a3afc45736624',
}


def digest(text):
    return hashlib.sha256(text.encode()).hexdigest()


def owner(text, name):
    matches = list(re.finditer(r'static void run_' + name + r'\(MotionState &s\) \{.*?\n\}', text, re.S))
    if len(matches) != 1:
        raise ValueError(f'Expected one vehicle motion transform {name}')
    return matches[0]


def prefix(name, body):
    pcs = list(dict.fromkeys(re.findall(
        r'if\(s.services.instruction\)\{s.services.instruction\((0x[0-9a-f]+u)\);\}', body)))
    if not pcs or pcs[0] != '0x' + name + 'u':
        raise ValueError('Unrecognized vehicle transform instruction table')
    sites = ''.join('        ' + ','.join(pcs[n:n+8]) + ',\n' for n in range(0, len(pcs), 8))
    table = '\n    static constexpr std::uint32_t motion_sites[]{\n' + sites + '    };\n'
    if name == '2090a0':
        return table + '''    if(halo2::native_motion_transforms::integrate_motion(s,motion_sites,
        [](MotionState& v,std::uint32_t site,std::uint32_t target){
            switch(site) {
            case 0x209101u:run_209a50(v);return;
            case 0x209192u:case 0x2091d2u:case 0x209526u:dispatch(v,target,site,false);return;
            case 0x209271u:case 0x20928cu:run_144620(v);return;
            case 0x20927fu:run_1442f0(v);return;
            default:throw std::logic_error("Unexpected TU1.5 vehicle integration child");
            }
        }))return;'''
    if name == '2095a0':
        return table + '''    if(halo2::native_motion_transforms::contact_setup(s,motion_sites,
        [](MotionState& v,std::uint32_t site){
            switch(site) {
            case 0x20963bu:dispatch(v,0xbc200u,site,false);return;
            case 0x20964eu:run_1d4510(v);return;
            case 0x209689u:run_1d45a0(v);return;
            case 0x2096a6u:run_bb050(v);return;
            case 0x209762u:run_30bd0(v);return;
            case 0x20984bu:case 0x209921u:run_b9c20(v);return;
            case 0x2099e4u:run_1d34b0(v);return;
            case 0x209a2eu:run_1d3580(v);return;
            default:throw std::logic_error("Unexpected TU1.5 vehicle contact child");
            }
        }))return;'''
    return table + '    if(halo2::native_motion_transforms::run<0x' + name + 'u>(s,motion_sites))return;'


def install(canonical, emitted):
    lines = canonical.splitlines()
    for label, pin in CONTEXT.items():
        matches = [line for line in lines if line.startswith(label) and '{' in line]
        if len(matches) != 1 or digest(matches[0]) != pin:
            raise ValueError('Vehicle transform caller changed ' + label)
    for name, (raw, prepared) in PINS.items():
        original = owner(canonical, name)[0]
        current = owner(emitted, name)
        if digest(original) != raw:
            raise ValueError('Vehicle transform source changed ' + name)
        block = prefix(name, original)
        at = current[0].index('{') + 1
        stripped = current[0][:at] + current[0][at:].removeprefix(block)
        if digest(stripped) != prepared:
            raise ValueError('Vehicle transform compiled input changed ' + name + ' ' + digest(stripped))
        emitted = emitted[:current.start()] + stripped[:at] + block + stripped[at:] + emitted[current.end():]
    if INCLUDE not in emitted:
        emitted = INCLUDE + emitted
    if emitted.count(INCLUDE) != 1:
        raise ValueError('Duplicate vehicle transform admission')
    return emitted, list(PINS)
