"""Native TU1.5 player commands, frame timers and vehicle candidates."""

import re


RESUME = {
    '153f20': ('153f72', '153f84', '153fb2', '1540bf'),
    '1503d0': ('1504ac', '1504f9', '150574', '150625', '15062e', '150650', '150670', '150686', '15068d',
               '1506a6', '150725', '150732', '1507e3', '15080f', '150829', '15082f', '150841', '15088c'),
    '1522e0': ('152345', '152378', '1523a7', '1523d6', '152438', '152445', '1524f8', '15256e', '152589',
               '1525a1', '1525b2', '15260d', '15261a', '152655', '15265c', '1526b9', '1526eb', '1526fa',
               '15270a', '152787', '1527af', '1527d1', '152821', '152929', '1529cd', '152a76', '152b42',
               '152b6f', '152c2f', '152cbd', '152ccd'),
}
DIRECT = {
    '153f20': ('ce5a0', '153e10'),
    '1503d0': ('12e360', '153360', '154d00', '156700', '156800', '1eee80', 'ce940'),
    '1522e0': ('106230', '106390', '1063d0', '106410', '111f70', '154470', '1545d0', '1546b0', '154740',
               '1547c0', '1549d0', 'b3000', 'b35c0', 'bbe00', 'bce50', 'c9550', 'ce8a0', 'cf200',
               'e65a0', 'e8e10', 'e8e50'),
}
DISPATCH = {
    '153f20': ('f8320', 'cb3d0'),
    '1503d0': ('179610', 'b9390', 'b1e80', '1a8740', 'd8bb0', 'd8c20', 'da0d0', 'b7e50', '11eba0'),
    '1522e0': (),
}
BINDINGS = {
    '153f20': ('c2c8c4a361d6f0b1c0a837bcdf7be9a955b642cf2890108562f147175f0512c7',
               'combat_action', 'vehicle'),
    '1503d0': ('e22d5be15b0fd799040a52532f79c65dbcdf0f80c55328d690117c9332535890',
               'multiplayer_engines', 'phase'),
    '1522e0': ('e2e10df5b0fe146474d146d25945c658991075ac24d4486412c2813dbd739783',
               'physics_live_support', 'commands'),
}
SCALAR = {'153f20': (4, 4, 3), '1503d0': (0, 3, 0), '1522e0': (2, 12, 4)}
DETAIL = 'halo2::native_frame_player'


def owners():
    result = {}
    for name, (pin, owner, role) in BINDINGS.items():
        children = ''.join(f'case 0x{target}u:run_{target}(v);return;' for target in DIRECT[name])
        default = ('default:dispatch(v,target,site,false);return;' if DISPATCH[name] else
                   'default:(void)site;throw std::logic_error("Unknown TU1.5 player command child");')
        result[name] = dict(
            pin=pin, unit=f'void source_run_{owner}_tu15(',
            include=f'#include "physics/runtime/native_tu15_frame_player_{role}.hpp"\n',
            selected_identity=name == '153f20', continuations=RESUME[name],
            bridge=(DETAIL + '::' + role + '(s,[](auto &v){{{reference}(v);}},'
                    '[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{' +
                    children + default + '}}}}' + (',native_fpatan' if name == '1522e0' else '') + ')'),
            direct=DIRECT[name], dispatched=DISPATCH[name])
    return result


def resume_labels(text, name):
    # Keep the destination's NaN payload and the original scalar operand order
    # in the fallback and replay even under a commutative optimizer.
    for op, expected in zip(('add_ss', 'mul_ss', 'sub_ss'), SCALAR[name]):
        if text.count('_mm_' + op + '(') != expected:
            raise ValueError(f'TU1.5 player {name} scalar {op} sites changed')
        text = text.replace('_mm_' + op + '(', DETAIL + '::' + op + '(')
    if text.startswith('void native_frame_misc_reference_'):
        return text
    for pc in RESUME[name]:
        pattern = (rf'^(?:L{pc}: )?(?=(?:if\(s\.services\.instruction\)\{{s\.services\.instruction'
                   rf'|s\.instruction_literal|s\.instruction)\(0x{pc}u\);)')
        text, count = re.subn(pattern, f'L{pc}: ', text, flags=re.MULTILINE)
        if count != 1:
            raise ValueError(f'TU1.5 player {name} child return {pc} changed')
    return text
