"""TU1.5 recurring frame services shared across update callers."""
import re


RESUME = {
    '2b3e0': (), '106ff0': (), '2e12a0': ('2e12b5',),
    '18f1a0': ('18f1b5', '18f1c6', '18f1fd', '18f21a', '18f25e', '18f270', '18f303',
               '18f316', '18f32e', '18f342', '18f36f', '18f398', '18f3aa', '18f3f5'),
}
INCLUDE = '#include "physics/runtime/native_tu15_update_common.hpp"\n'


def resume_labels(text, name):
    if name in ('2b3e0', '18f1a0'):
        # Pin Xbox destination NaNs on the retained and replay routes.
        counts = (2, 0) if name == '2b3e0' else (9, 6)
        for op, count in zip(('mul', 'add'), counts):
            if text.count(f'_mm_{op}_ss(') != count:
                raise ValueError(f'{name} scalar {op} sites changed')
            text = text.replace(f'_mm_{op}_ss(', f'halo2::native_move_queries::{op}_ss(')
    if text.startswith('static void run_'):
        for site in RESUME[name]:
            pattern = (rf'^(?:L{site}: )?(?=(?:if\(s\.services\.instruction\)\{{s\.services\.instruction'
                       rf'|s\.instruction_literal|s\.instruction)\(0x{site}u\);)')
            text, count = re.subn(pattern, f'L{site}: ', text, flags=re.MULTILINE)
            if count != 1:
                raise ValueError(f'{name} update continuation {site} changed')
    return text


def _service(name, unit, pin, dispatched=()):
    args = ['s', '[](auto &v){{{reference}(v);}}']
    if dispatched:
        args.append('[](auto &v){{dispatch(v,0x2e11e0u,0x2e12b0u,false);}}')
    invoke = f'halo2::native_update_common::bridge<0x{name}u>(' + ','.join(args) + ')'
    return dict(pin=pin, unit=f'void source_run_{unit}_tu15(', include=INCLUDE,
                bridge=invoke if RESUME[name] else invoke + '==0', complete_cfg=True,
                direct=(), dispatched=dispatched, continuations=RESUME[name])


def owners():
    calls = ('bbd10', 'bc330', 'bac00', '145070', 'bc200', '11e010', '11e600', '127e70',
             '253130', '253170', '1902a0')
    routes = ''.join(f'case 0x{target}u:run_{target}(v);return;' for target in calls)
    sound = ('halo2::native_update_common::place_sound(s,[](auto &v){{{reference}(v);}},'
             '[](auto &v,auto target,auto pc){{switch(target){{' + routes +
             'default:dispatch(v,target,pc,false);return;}}}})')
    return {
        '2b3e0': _service('2b3e0', 'multiplayer_engines',
                          'cbe1a5113af8ae6f335d3de9d1ed21b94f1f4a97f03fad594bdbc67ed83ab8a9'),
        '106ff0': _service('106ff0', 'physics_live_support',
                           'fb04c89b0c1f15337d1c7cfc179b7550a84104a9b32226da7a9aa1dc87a96e57'),
        '2e12a0': _service('2e12a0', 'campaign_ai_actor_behavior',
                           '3796284e5bfebf9c66dd71eb52265e13f4c16c4fb179f77dd3dd8518bc99b7a6',
                           ('2e11e0',)),
        '18f1a0': dict(pin='fcd2812f2a12aeac6991aa197f3ae6e53d488cf83b6ae3abed0854d481a86d2f',
                       unit='void source_run_physics_live_support_tu15(',
                       include='#include "audio/native_tu15_update_attached_sound.hpp"\n',
                       bridge=sound, complete_cfg=True, direct=calls, dispatched=('bcdf0', '228220', '18bbc0'),
                       continuations=RESUME['18f1a0']),
    }


# The campaign units already bind 33216D with a different spill convention
# and two dispatched handlers. Pin the direct LiveSupport copy separately.
MATH_HEADER = '#include "physics/runtime/native_tu15_update_math_range.hpp"\n'
MATH_BRIDGE = 'halo2::native_update_common::check_range'
MATH_PIN = 'ae73f259f5084c1487a445d198cb38aabcb784f7c9e07d4e5bcf64eab273c6c9'
PREPARED_MATH_PIN = '268699cdf60697ca8fbdb033adcc0a6c062ce095b20c5470a955ee385a8f7be4'
CHANNEL_HEADER = '#include "gameplay/units/native_tu15_update_channels.hpp"\n'
CHANNEL_BRIDGE = 'halo2::native_update_common::channels::refresh'
CHANNEL_PIN = '2e6cd1eb72f09978f0ec96ba4844ce7e7be6c43ce75710a521014605b79b6a84'
PREPARED_CHANNEL_PIN = 'e372332b9b88ae9876cba7405b56e2b24e2c53c361585c3918d81c466a650078'
CHANNEL_RETURNS = ('115c83', '115c9d', '115cb8', '115cdb', '115cfd', '115d1b',
                   '115d39', '115d74', '115d8f', '115da0', '115dc2')


def reference(original, channels=False):
    from native_frame_misc_replacements import DETAIL, DIRECT
    replay = DIRECT.sub(lambda m: f'{DETAIL}::replay(s,0x{m[1]}u)', original)
    args = 'WorldState &s'
    if channels:
        callback = 'source_weapon_animation_body_query_symbol_tu15(s.memory,'
        if replay.count(callback) != 10:
            raise ValueError('TU1.5 animation symbol sites changed')
        replay = replay.replace(callback, 'symbols.replay(')
        args += ',auto &symbols'
    lines = replay.splitlines()[1:-1]
    return f'[]({args}){{\n' + ''.join('        ' + line + '\n' for line in lines) + '    }'


def _install(prepared, current, invoke, header, returns):
    entry, rest = current[0].split('\n', 1)
    labels = ''
    for pc in returns:
        instruction = f's.instruction_literal(0x{pc}u);'
        if rest.count(instruction) != 1:
            raise ValueError('TU1.5 update service continuation changed')
        rest = rest.replace(instruction, f'L{pc}: {instruction}')
        labels += f'        case 0x{pc}u:goto L{pc};\n'
    prefix = (f'    switch({invoke}){{\n        case 0:return;\n' + labels +
              '        case 0xffffffffu:break;\n'
              '        default:throw std::logic_error("Invalid native update continuation");\n    }\n')
    return header + prepared.replace(current[0], entry + '\n' + prefix + rest, 1)


def install_live_math(canonical, prepared):
    from native_frame_misc_replacements import body, digest
    original = body(canonical, '33216d', complete_cfg=True)
    current = body(prepared, '33216d', complete_cfg=True)
    if ('void source_run_physics_live_support_tu15(' not in canonical or not original or not current or
            digest(original) != MATH_PIN or not all(body(canonical, k) for k in ('332047', '332030'))):
        raise ValueError('TU1.5 LiveSupport math range body or children changed')
    if MATH_BRIDGE in current[0]:
        return prepared
    if digest(current) != PREPARED_MATH_PIN:
        raise ValueError('TU1.5 prepared LiveSupport math range body changed')
    invoke = (f'{MATH_BRIDGE}(s, {reference(original[0])}, '
              '[](WorldState &v,bool two){if(two)run_332030(v);else run_332047(v);})')
    return _install(prepared, current, invoke, MATH_HEADER, ('3321b0', '3321b7'))


def install_live_channels(canonical, prepared):
    from native_frame_misc_replacements import body, digest
    original = body(canonical, '115af0', complete_cfg=True)
    current = body(prepared, '115af0', complete_cfg=True)
    calls = ('1d3d80', '116a10', '1d4450')
    if ('void source_run_physics_live_support_tu15(' not in canonical or not original or not current or
            digest(original) != CHANNEL_PIN or not all(body(canonical, k) for k in calls)):
        raise ValueError('TU1.5 LiveSupport channel refresh body or children changed')
    if CHANNEL_BRIDGE in current[0]:
        return prepared
    if digest(current) != PREPARED_CHANNEL_PIN:
        raise ValueError('TU1.5 prepared LiveSupport channel refresh body changed')
    routes = ''.join(f'case 0x{key}u:run_{key}(v);return;' for key in calls)
    invoke = (f'{CHANNEL_BRIDGE}(s, {reference(original[0], True)}, '
              '[](WorldState &v,auto target,auto){switch(target){' + routes +
              'default:throw std::logic_error("Unknown native animation child");}},'
              'canonical_branch,source_weapon_animation_body_query_symbol_tu15)')
    return _install(prepared, current, invoke, CHANNEL_HEADER, CHANNEL_RETURNS)
