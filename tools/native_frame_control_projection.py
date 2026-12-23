"""Bind LiveSupport movement projection, active unit actions and player selection."""

import re


PINS = {
    'e8a30': '4b78f327a9a8dbf37d5382bc842805e3d50ddb7cce5e8219c95781078d81e801',
    'e8f10': 'a3240fcf95ae9777e235401f086d6d7f7934de2f0108400e7e7572512f6330ae',
    '14f8f0': 'd2af777dab41370d3c9f3b6fc357423d3913ca6726683130c1a96cbbef2a1729',
    '13b590': '60ca37f763a17351b93ffafb838bf734f2bceba960e957911de62ae376cb822f',
}
RESUME = {
    'e8a30': ('e8a60', 'e8ac6', 'e8b71'),
    'e8f10': ('e8f43',),
    '14f8f0': ('14f98b', '14f99f', '14f9da', '14fa54', '14fa5f', '14fa68', '14fae9', '14fb10',
               '14fb22', '14fb34'),
    '13b590': ('13b5bf', '13b5ce'),
}
DIRECT = {
    'e8a30': ('122b60', '30bd0'),
    '14f8f0': ('151490', '151da0', '1d2920', '6ca40', 'ce650', 'e65a0'),
}
DISPATCH = {'14f8f0': ('16ea60', 'bcdf0'), '13b590': ('bcdf0', 'bcfb0')}
DETAIL = 'halo2::native_frame_control_projection'
INCLUDE = '#include "physics/runtime/native_tu15_frame_control_projection.hpp"\n'


def owners():
    result = {}
    for name, pin in PINS.items():
        children = ''.join(f'case 0x{target}u:run_{target}(v);return;' for target in DIRECT.get(name, ()))
        default = ('default:(void)site;throw std::logic_error("Unknown TU1.5 projection child");'
                   if name == 'e8a30' else 'default:dispatch(v,target,site,false);return;')
        result[name] = dict(
            pin=pin, unit='void source_run_physics_live_support_tu15(', include=INCLUDE,
            continuations=RESUME[name],
            bridge=(DETAIL + '::run<0x' + name + 'u>(s,[](auto &v){{{reference}(v);}},'
                    '[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{' +
                    children + default + '}}}})'),
            direct=DIRECT.get(name, ()), dispatched=DISPATCH.get(name, ()))
    return result


def resume_labels(text, name):
    # Keep the destination's NaN payload and the original scalar operand order
    # in the fallback and replay even under a commutative optimizer.
    for op, expected in zip(('add_ss', 'mul_ss', 'sub_ss'), (10, 15, 7) if name == 'e8a30' else (0, 0, 0)):
        if text.count('_mm_' + op + '(') != expected:
            raise ValueError(f'TU1.5 control {name} scalar {op} sites changed')
        text = text.replace('_mm_' + op + '(', 'halo2::native_frame_player::' + op + '(')
    if text.startswith('void native_frame_misc_reference_'):
        return text
    for pc in RESUME[name]:
        pattern = (rf'^(?:L{pc}: )?(?=(?:if\(s\.services\.instruction\)\{{s\.services\.instruction'
                   rf'|s\.instruction_literal|s\.instruction)\(0x{pc}u\);)')
        text, count = re.subn(pattern, f'L{pc}: ', text, flags=re.MULTILINE)
        if count != 1:
            raise ValueError(f'TU1.5 control {name} child return {pc} changed')
    return text
