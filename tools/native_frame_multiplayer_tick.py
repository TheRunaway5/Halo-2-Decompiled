"""Complete the TU1.5 stock multiplayer tick after its existing observer gates."""

import hashlib
import re

from native_frame_misc_replacements import body


INCLUDE = '#include "gameplay/multiplayer/native_tu15_frame_multiplayer_tick.hpp"\n'
CANONICAL = '1caff100ae59ec016c8546e6163359f0e0ec9afc673097048a78ac8c863c3f22'
# Includes the stock tick and player-lifetime prefixes and both observer gates.
PREPARED = {
    '15eba0': '65d7d104b883d0597523ffc86a8ab9bf41303350c3e67130bb084a7038e650a1',
    '15e540': '9942f329d92979575971567430fb1cdb60f57f95c1efddca18345224d7cecc4c',
    '15ea50': '296dc951e7e52cd9910d84b13988c62691f7a8a513982c13d72baa70d1c0468d',
    '1649b0': 'c8d94cda889da0e91237eb7e4189bf03cbee2e73bf5154966bb2f2fb7f3c5e17',
    '15e440': 'd6e94c4435aa375440587ef37d76fded58550a925c56f0e0ea2a312ea9f06b37',
    '1654b0': '17631083c9529b18f9c25bec75342952681745d35e2e9848d7fe79fdfa79475f',
    '161720': '17634115f4a1d17fddabb883a38db80e32c367741a2834207fd6d8320dbe1652',
    '15dc90': 'e281bb249e1efd441ea9ac7f77c7d6cd31c846160efaeb26bed18b7300601385',
    '2489f0': 'c503d542d6c81b1275fe89576ce92daa30fa14286fd4a0f3ba096077bfe5423b',
    '2482f0': 'e14236cc51370b4dccab61d5127f803782964abff7850ecf7c7b58d2a636b8b2',
}
# 15eba0 already appears in the entry inventory for the stock tick prefix.
ENTRIES = tuple(name for name in PREPARED if name != '15eba0')
JOINS = {'15eba0': '15ed59', '15e540': '15e6bc'}
RETURNS = {
    '15eba0': ('15ee71', '15eeca'),
    '15e540': ('15e723', '15e77a', '15e7a8'),
    '15ea50': ('15ea71', '15eab6', '15eb87'),
    '1649b0': ('164a2e',),
    '15e440': ('15e494', '15e4a7'),
    '1654b0': ('165556',),
    '161720': ('161785',),
    '15dc90': ('15dcb4', '15dd06'),
    '2489f0': ('248a3c', '248a4e'),
    '2482f0': ('248334',),
}
DIRECT = {
    '1649b0': ('18a240',),
    '15e440': ('15b740',),
    '15dc90': ('154bd0',),
    '2489f0': ('2486f0', '2490d0'),
    '2482f0': ('18c500',),
}


def bridge(name):
    start = JOINS.get(name, name)
    cases = ''.join(f'case 0x{pc}u:goto L{pc};' for pc in RETURNS[name])
    calls = ''.join(f'case 0x{pc}u:run_{pc}(v);return;' for pc in DIRECT.get(name, ()))
    if name == '15e440':
        calls += 'case 0x15ddc0u:v.required(site,target,false);return;'
    if name in DIRECT and name != '15dc90':
        default = '(void)site;throw std::logic_error("Unknown TU1.5 multiplayer tick child");'
    else:
        default = 'dispatch(v,target,site,false);return;'
    # The indirect 15dcae child can have the very same address as the direct
    # child at 15dd01. Preserve its dispatch path even in that case.
    if name == '15dc90':
        calls = 'case 0x154bd0u:if(site==0x15dd01u){run_154bd0(v);return;}break;'
    return (f'// TU1.5 multiplayer tick {start}\n'
            f'    switch (halo2::native_frame_multiplayer_tick::run<0x{start}u>(s,\n'
            '        [](auto &v, std::uint32_t target, std::uint32_t site){'
            f'switch(target){{{calls}default:break;}}{default}}}, native_single_spill)) {{\n'
            f'    case 0:return;case 0xffffffffu:break;{cases}\n'
            '    default:throw std::logic_error("Unknown TU1.5 multiplayer continuation");\n'
            '    }\n')


def install(canonical, prepared):
    if hashlib.sha256(canonical.encode()).hexdigest() != CANONICAL or INCLUDE in prepared:
        raise ValueError('TU1.5 multiplayer image or installation order changed')
    for name, pin in PREPARED.items():
        current = body(prepared, name, complete_cfg=True)
        if not current or hashlib.sha256(current[0].encode()).hexdigest() != pin:
            raise ValueError(f'TU1.5 multiplayer {name} preimage changed')
        text = current[0]
        start = (text.index(f's.instruction_literal(0x{JOINS[name]}u);')
                 if name in JOINS else text.index('\n') + 1)
        prefix, suffix = text[:start], text[start:]
        for pc in RETURNS[name]:
            suffix, count = re.subn(rf'^(?:L{pc}: )?(?=s\.instruction_literal\(0x{pc}u\);)',
                                    f'L{pc}: ', suffix, flags=re.MULTILINE)
            if count != 1:
                raise ValueError(f'TU1.5 multiplayer {name} return {pc} changed')
        if name == '15eba0':
            suffix = suffix.replace('L15ef91: ', 'L15ef91: if(halo2::native_frame_multiplayer_tick::finish(s))return;\n')
        # Pin the left-hand NaN payload on literal paths as on the typed path.
        for op in ('add_ss', 'mul_ss', 'sub_ss'):
            suffix = suffix.replace('_mm_' + op + '(', 'halo2::native_frame_player::' + op + '(')
        prepared = (prepared[:current.start()] + prefix + bridge(name) + suffix +
                    prepared[current.end():])
    return INCLUDE + prepared
