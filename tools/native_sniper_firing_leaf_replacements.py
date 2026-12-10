"""Bind Sandbox TU1.5 normalization and firing activity owners."""

from hashlib import sha256

from native_weapon_reload_replacements import function


NORMALIZE_INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_normalize_vector.hpp"\n'
ACTIVITY_INCLUDE = '#include "gameplay/weapons/native_tu15_weapon_player_activity.hpp"\n'
ANIMATION_INCLUDE = '#include "gameplay/weapons/native_tu15_weapon_fire_animation.hpp"\n'
EXACT = {
    '30bd0': ('1fe41889b094a40563ffcd25bcbd3b307ed26320f99268326b3debf911d357c8',
              '6bc541d080e39ed1f8e1b6be77716b45ba20fc08c8a3767cb4dd8ce8ec613aee'),
    'f0be0': ('efd45ecbf0c7f18d9701f3516b75e80417df1bcfcc4c2ee0daa415913153b780',
              'c17840ace9882bd91308d2aa7492203c2f118c287a0374686f5f3342d37bb941'),
    '1e1360': ('88564b60d208d7ea60232ad6efbd59bf9d9624c5e66be1d84681c5f5d39d63ba',
               '7e129db88cd485242336e80a74957c8fb5771aa8e5a2e5ddf12a4f3d9bd65466'),
    '1eec30': ('8d6924f874d179603c88e627560a09cacb4d2c06d21bf477a536232cfd25c0cd',
               'a66d144c83a2f8cc378cf8b93aca0512740213d37e2906407f76d6b4ce4fb6aa'),
}
NATIVE = {
    '30bd0': '    halo2::native_tu15_projectile_normalize_vector::normalize(s);',
    'f0be0': '''    auto provider = [](WorldState &value, std::uint32_t target, std::uint32_t site) {
        dispatch(value, target, site, false);
    };
    halo2::native_tu15_weapon_player_activity::Activity{s, provider}.run();''',
    '1e1360': '''    halo2::native_tu15_weapon_fire_animation::Animation{s}.play(
        [](WorldState &value) { run_1e11b0(value); },
        [](WorldState &value) { run_1e1200(value); });''',
    '1eec30': '    halo2::native_tu15_weapon_fire_animation::Animation{s}.record();',
}
PRESENTATION = {
    'e8e10': ('1ddb33cbff3f2c7669256daf0702aee26437558a591992617ffc292b9fd8983c',
              '5557d7ccba81fea1021b9f96e1fb99a8018897e8c8ef046d0577800ec4799bfb',
              'present', 'run_e8e50(value);'),
    'e8e50': ('c56164bd27e07374905e648df3af00df846f7154fe177f1c0c152f4d5afcb5a8',
              'be366ed90f54c08f91f74d7f1d4e3ead5c074efd5de8d724e49c7f6319fce629',
              'play_descriptor', 'run_1efa70(value);'),
    'e9990': ('609a9a6d6b61abd03761762055b5b1628fc88b6e10c27351bfd2d17231187959',
              'd31ecfeba86404ad8a59ecc9965d681a1e7b223b3860d2cdb198f6269c15e7e6',
              'select_animation', 'run_116570(value);'),
    '1efa70': ('67822b30efd5773580fdfbb1dbb181121d7db7bf27a4455fcbcfd27abffebcff',
               '699b203737aa4eda143cd947b050a54f08071c4cfebb80edddddf30d75edf259',
               'activity_history', 'dispatch(value, 0x1eec30u, 0x1efaa5u, true);'),
}


def digest(value):
    return sha256(value.encode()).hexdigest()


def install(canonical, prepared):
    retired = {}
    for entry, (source_pin, output_pin) in EXACT.items():
        owner = function(canonical, entry)
        output = function(prepared, entry)
        if digest(owner) != source_pin or digest(output) != output_pin:
            raise ValueError(f'Authenticated Sandbox TU1.5 firing leaf {entry} changed: {digest(output)}')
        retired[entry] = output
    for entry, owner in retired.items():
        replacement = f'static void run_{entry}(WorldState &s) {{\n{NATIVE[entry]}\n}}'
        if prepared.count(owner) != 1:
            raise ValueError(f'Ambiguous Sandbox TU1.5 firing leaf {entry}')
        prepared = prepared.replace(owner, replacement, 1)
    return NORMALIZE_INCLUDE + ACTIVITY_INCLUDE + ANIMATION_INCLUDE + prepared, sorted(retired)


def install_presentation(canonical, prepared):
    for entry, (source_pin, output_pin, method, child) in PRESENTATION.items():
        owner = function(canonical, entry)
        output = function(prepared, entry)
        if digest(owner) != source_pin or digest(output) != output_pin or prepared.count(output) != 1:
            raise ValueError(f'Authenticated TU1.5 activity descriptor {entry} changed: {digest(output)}')
        replacement = f'''static void run_{entry}(WorldState &s) {{
    auto provider = [](WorldState &value, std::uint32_t target, std::uint32_t site) {{
        dispatch(value, target, site, false);
    }};
    halo2::native_tu15_weapon_player_activity::Activity{{s, provider}}.{method}(
        [](WorldState &value) {{ {child} }});
}}'''
        prepared = prepared.replace(output, replacement, 1)
    return ACTIVITY_INCLUDE + prepared, list(PRESENTATION)


def install_live_normalization(canonical, prepared):
    original = function(canonical, '30bd0')
    output = function(prepared, '30bd0')
    if (digest(original) != 'f008fad6a49d5842229fed6c7ddd2e59f49646346d6af437d5d438604bc90a66' or
            digest(output) != 'afddbc6b4a979e11d3b690002c7628e9bfd00e88b94e1ac9d2c67f096ff03299' or
            prepared.count(output) != 1):
        raise ValueError('Authenticated TU1.5 LiveSupport normalization owner changed')
    replacement = f'static void run_30bd0(WorldState &s) {{\n{NATIVE["30bd0"]}\n}}'
    if NORMALIZE_INCLUDE not in prepared:
        prepared = NORMALIZE_INCLUDE + prepared
    return prepared.replace(output, replacement, 1)
