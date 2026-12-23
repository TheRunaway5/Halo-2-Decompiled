"""Bind the TU1.5 damage timer and vehicle contact query owners."""
from hashlib import sha256
import re


INCLUDE = '#include "physics/runtime/native_tu15_update_support.hpp"\n'
SELECTORS = {
    'ObservedDamageState': '682e06da08e85507ffd39c8b5dacaf6fb18dd748c191059636b02ada342dd668',
    'MathState': 'e619fa5505d32593b7c76e8c653ce60b5b044a75ed979d996344a806483f41c2',
}
OBSERVATION = '''std::uint32_t damage_observation_pc(std::uint32_t disc,std::uint32_t tu15,
    const ObservedDamageState &state) {
    return state.selected_observation_pcs && state.image==SourcePhysicsContactImage::TitleUpdate15?tu15:disc;
}'''
BRANCH = 'fd41232c2bb822bcb7d3250b52ec10f47893d9cc4664f0c8d7972228a35e8ef3'
PINS = {
    '159ef0': ('ObservedDamageState', '8fe005d366f3d2e7f16ad2cd298b07dc1d34c9baa28d14d728147d4fe900727e',
               '99f4ac907eb8abbab3eddf05985e00e2cceec6ed8792dbe6334e8704c90d8eeb'),
    'da150': ('ObservedDamageState', 'c6028b2f5953bfd0fe613a7b83801260d680919080f7baa3147de84905fb4b32',
              '9565cfcd6568f42fe9426112624a549a38030685d808f59596cc5134b17ae6af'),
    '183c50': ('MathState', '440f191049022e65938a272ff5484dd59f649cf855dc3b181edc34f8de01fbe2',
               '31b95a1f6160d949091f53220aa8df1419aef74cceaa49beda9a86d9e8296a1d'),
    '32e3f8': ('MathState', '7102241ec83feadafa143001ac47af8a9649869367ef751c84cff6e500c4f19b',
               'df7954fe8658a9cb5b4910952597360b2ee4aec26380e86329536346a1581b37'),
}
RESUME = ('183d10', '183d37', '183d51', '183d60')


def body(source, name):
    state = PINS[name][0]
    return re.search(rf'^static void run_{name}\({state} &s\) \{{.*?^\}}', source, re.M | re.S)


def reference(name, original):
    state = PINS[name][0]
    ref = f'[]({state} &s) {{\n' + ''.join('        ' + line + '\n' for line in original.splitlines()[1:-1]) + '    }'
    if name == '183c50':
        replay = 'halo2::native_object_tick_detail::replay(s,'
        # As with the math unit's public ABI, the return addresses are
        # relocated while instruction and store observations stay canonical.
        ref = ref.replace('run_327866(s)', replay + '0x32b3d6u)')
        ref = ref.replace('run_327855(s)', replay + '0x32b3c5u)')
        ref = ref.replace('dispatch(s,target,0x183d34u,false)', replay + 'target)')
        if ref.count(replay) != 4 or 'dispatch(' in ref:
            raise ValueError('Vehicle query child routes changed')
    return ref


def prepare(name, original, current):
    args = f's, {reference(name, original)}'
    if name == 'da150':
        args += ', damage_mulss'
    if name == '159ef0':
        args += ', canonical_branch'
    if name == '183c50':
        args += ', run_327866, run_327855, dispatch'
        for pc in RESUME:
            pattern = rf'^(?:L{pc}: )?(?=(?:if\(s\.services\.instruction\)\{{s\.services\.instruction|s\.instruction_literal)\(0x{pc}u\);)'
            current, count = re.subn(pattern, f'L{pc}: ', current, flags=re.M)
            if count != 1:
                raise ValueError(f'Vehicle query return {pc} changed')
    bridge = f'halo2::native_update_support::bridge<0x{name}u>({args})'
    if name == '183c50':
        labels = ''.join(f'        case 0x{pc}u:goto L{pc};\n' for pc in RESUME)
        call = (f'    switch({bridge}){{\n        case 0:return;\n' + labels + '        case 0xffffffffu:break;\n'
                '        default:throw std::logic_error("Invalid vehicle query continuation");\n    }\n')
    else:
        call = f'    if({bridge} == 0)return;\n'
    start = current.index('\n') + 1
    return current[:start] + call + current[start:]


def install(canonical, output):
    selector = re.search(r'^std::uint32_t selected\([^\n]+', canonical, re.M)
    if not selector or INCLUDE in output:
        return output, []
    installed = []
    for name, (state, raw, folded) in PINS.items():
        if sha256(selector[0].encode()).hexdigest() != SELECTORS[state]:
            continue
        if state == 'ObservedDamageState' and OBSERVATION not in canonical:
            continue
        if name == '159ef0':
            branch = re.search(r'^std::uint32_t canonical_branch\([^\n]+', canonical, re.M)
            if not branch or sha256(branch[0].encode()).hexdigest() != BRANCH or branch[0] not in output:
                continue
        original, current = body(canonical, name), body(output, name)
        if (not original or not current or sha256(original[0].encode()).hexdigest() != raw
                or sha256(current[0].encode()).hexdigest() not in (raw, folded)):
            continue
        replacement = prepare(name, original[0], current[0])
        output = output[:current.start()] + replacement + output[current.end():]
        installed.append(name)
    return (INCLUDE + output if installed else output), installed
