"""Bind LiveSupport resource prediction, preserving the required service at 1714AC."""
import re


PINS = {
    '171440': 'c63ce7ef1579ff454a570c7e992b8afa678809640385d0140276a3b365e926e6',
    '1717b0': '456f5d545e94ce65c43e3f12c84edb5c6c433bc428c267323d76c08087798dbb',
}
DIRECT = {
    '171440': ('12f720', '1307c0', '1715d0', '171610', '171680', '1716f0', '171750', '1717b0', '1718c0'),
    '1717b0': ('1307c0',),
}
RESUME = {
    '171440': ('1714b1', '1714db', '1714e9', '17151c', '171534', '171546',
               '171558', '171563', '17156e', '171579'),
    '1717b0': ('1717f1', '17186c'),
}
INCLUDE = '#include "rendering/models/native_tu15_frame_prediction.hpp"\n'


def owners():
    result = {}
    for name, pin in PINS.items():
        children = ''.join(f'case 0x{k}u:run_{k}(v);return;' for k in DIRECT[name])
        if name == '171440':
            # There is also a local 3BCA0. The prediction site explicitly
            # requires the external owner, including its observed caller ABI.
            children += 'case 0x3bca0u:v.required(pc,target,false);return;'
        result[name] = dict(
            pin=pin, unit='void source_run_physics_live_support_tu15(', include=INCLUDE,
            continuations=RESUME[name], complete_cfg=True, direct=DIRECT[name], dispatched=(),
            bridge=('halo2::native_frame_prediction::run<0x' + name + 'u>(s,[](auto &v){{{reference}(v);}},'
                    '[](auto &v,std::uint32_t target,std::uint32_t pc){{(void)pc;switch(target){{' +
                    children + 'default:throw std::logic_error("Unknown TU1.5 prediction child");}}}},'
                    'canonical_branch)'))
    return result


def resume_labels(text, name):
    if text.startswith('void native_frame_misc_reference_'):
        return text
    for pc in RESUME[name]:
        pattern = (rf'^(?:L{pc}: )?(?=(?:if\(s\.services\.instruction\)\{{s\.services\.instruction'
                   rf'|s\.instruction_literal|s\.instruction)\(0x{pc}u\);)')
        text, count = re.subn(pattern, f'L{pc}: ', text, flags=re.MULTILINE)
        if count != 1:
            raise ValueError(f'TU1.5 prediction {name} return {pc} changed')
    return text
