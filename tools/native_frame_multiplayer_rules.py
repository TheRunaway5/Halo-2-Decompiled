"""Install the TU1.5 multiplayer engine rules and player queries."""

import hashlib
import re

from native_frame_misc_replacements import body
from native_frame_multiplayer_tick import CANONICAL


INCLUDE = '#include "gameplay/multiplayer/native_tu15_frame_multiplayer_rules.hpp"\n'
PREPARED = {
    '2c5fb0': 'a1f2cad2295509ae026c5a6cd0d53a0a465d7951d8a9abf7c048751428601f92',
    '15f450': 'fbf78201b5b2ab832f7f515824fae91ba58b9f8fa9bef54c860b29edf62032a0',
    '25c250': '93e4577b267ac104bbb3cb7e4053c30d4b7abdf2eaa46b5a1778eb7e1787d9d7',
    '2c5f80': 'dcfeb79a74874bd9acc4047aab9268bebf9020f0674f2a902d8c4eae66b7c865',
    '15ba10': 'c5f91efd62dc914238f2bb34d1a5e056314a21e4b99ec13adfc5c290a3a3f593',
    '15efa0': '05be46e4fc4cd709828ab9d58bf83181735b37e720bae6ace3ee327d79b26510',
    '31d520': '10c7af22ecd8afb5c00dd98326d03c966d6f486612ae7c4189aada0f4ddcf635',
    '13b990': 'e05b3443cb218c31c835bd9e98f5c8fc5fc1bb94d5eab39f16b0dc1fe9e03ac3',
    'ce940': '8ea0ce547bf7e441a3b84330c6b76030ffbc53313a8b625923274302c5e6ddd7',
    '25bd70': 'df84f8cc979fe55d41391c33a289d0fd56dce9161336d0a1633cdb04f5f27cf9',
    '1f1030': 'ec2c42fd68592b8e5fa402eecee24f8278fd1a56235919764357e3f349b4de41',
    '25bc50': 'a232cfa5fdbf3525cc6f900a43a62e28b1a5a785f2914d4027b7870ffda82eb1',
    '25bc40': '2a69f04115ab2f82a19bb002c7ffe2807bcb0cd66d63c8c78947343a89a6c925',
}
ENTRIES = tuple(PREPARED)
RETURNS = {
    '2c5fb0': ('2c5fd7',),
    '15f450': ('15f4b1', '15f4b9', '15f4e2', '15f4e7', '15f4f1', '15f4f6', '15f51c',
               '15f531', '15f538', '15f552', '15f557', '15f58e', '15f5a5', '15f5ae',
               '15f5bd', '15f5c2', '15f5cd'),
    '2c5f80': ('2c5fac',),
    '15ba10': ('15ba58',),
    '15efa0': ('15efd4', '15efee', '15eff7', '15f033', '15f038', '15f041', '15f085',
               '15f0d6', '15f0e3', '15f105', '15f136'),
    '13b990': ('13b9da',),
    'ce940': ('ce9e7', 'cea0b', 'cea52'),
    '1f1030': ('1f109e', '1f112a'),
}
DIRECT = {
    '15f450': ('15dd50', '15e420', '15efa0', '15f140', '160750', '1628d0', '19acb0',
               '19ae30'),
    '13b990': ('18bac0',),
    '1f1030': ('1eecb0', '1f1030'),
}


def bridge(name):
    cases = ''.join(f'case 0x{pc}u:goto L{pc};' for pc in RETURNS.get(name, ()))
    if name not in RETURNS:
        child = 'nullptr'
    else:
        child = '[](auto &v, std::uint32_t target, std::uint32_t site){'
        if name in DIRECT:
            child += 'switch(target){'
            child += ''.join(f'case 0x{pc}u:run_{pc}(v);return;' for pc in DIRECT[name])
            if name == '15f450':
                child += 'case 0x15ddc0u:v.required(site,target,false);return;'
            child += 'default:break;}'
        if name in ('13b990', '1f1030'):
            child += '(void)site;throw std::logic_error("Unknown TU1.5 multiplayer rules child");}'
        else:
            child += 'dispatch(v,target,site,false);}'
    return (f'    switch (halo2::native_frame_multiplayer_rules::run<0x{name}u>(s, {child})) {{\n'
            f'    case 0:return;case 0xffffffffu:break;{cases}\n'
            '    default:throw std::logic_error("Unknown TU1.5 multiplayer rules continuation");\n'
            '    }\n')


def install(canonical, prepared):
    if hashlib.sha256(canonical.encode()).hexdigest() != CANONICAL or INCLUDE in prepared:
        raise ValueError('TU1.5 multiplayer rules source or installation order changed')
    for name, pin in PREPARED.items():
        current = body(prepared, name, complete_cfg=True)
        if not current or hashlib.sha256(current[0].encode()).hexdigest() != pin:
            raise ValueError(f'TU1.5 multiplayer rules {name} preimage changed')
        text = current[0]
        for pc in RETURNS.get(name, ()):
            text, count = re.subn(rf'^(?:L{pc}: )?(?=s\.instruction_literal\(0x{pc}u\);)',
                                  f'L{pc}: ', text, flags=re.MULTILINE)
            if count != 1:
                raise ValueError(f'TU1.5 multiplayer rules {name} return {pc} changed')
        if name == '13b990':
            text = text.replace('_mm_mul_ss(', 'halo2::native_frame_player::mul_ss(')
        start = text.index('\n') + 1
        prepared = (prepared[:current.start()] + text[:start] + bridge(name) + text[start:] +
                    prepared[current.end():])
    return INCLUDE + prepared
