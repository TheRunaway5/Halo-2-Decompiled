"""Bind the original TU1.5 weapon body animation request, including its scopes."""

from hashlib import sha256

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_weapon_reload_replacements import function


INCLUDE = '#include "gameplay/weapons/native_tu15_weapon_body_activity.hpp"\n'
CHANNEL_INCLUDE = '#include "gameplay/weapons/native_tu15_weapon_body_animation_channels.hpp"\n'
PLAYBACK_INCLUDE = '#include "gameplay/weapons/native_tu15_weapon_animation_playback.hpp"\n'
RAW = '02ecdeec35c424c11a113da0a1e7692459fd50c41d9ff917742d6007006dfb35'
PREPARED = '645682376d8e73eb6da62195649f4809352dd10f6f9f064e9b9b2510ad68a621'
REPLACEMENT = (
    'static void run_116570(WorldState &s) {\n'
    '    SourceWeaponAnimationQueryScopeTu15 weapon_body_request_scope(\n'
    '        s.memory,r(s.memory,s.gp[4],4),r(s.memory,s.gp[4]+8u,4));\n'
    '    auto open_scope = [](WorldState &v, std::uint32_t site, std::uint32_t request) {\n'
    '        return SourceWeaponAnimationQueryScopeTu15{v.memory,site,request};\n'
    '    };\n'
    '    halo2::native_tu15_weapon_body_activity::select(s, open_scope,\n'
    '        [](WorldState &v, std::uint32_t target) {\n'
    '            switch (target) {\n'
    '            case 0x1e3150u: run_1e3150(v); return;\n'
    '            case 0x1d37d0u: run_1d37d0(v); return;\n'
    '            case 0x1cf5b0u: run_1cf5b0(v); return;\n'
    '            case 0xbc380u: run_bc380(v); return;\n'
    '            case 0x111d10u: run_111d10(v); return;\n'
    '            case 0x111b10u: run_111b10(v); return;\n'
    '            default: throw std::logic_error("Unknown TU1.5 body animation owner");\n'
    '            }\n'
    '        });\n'
    + PARTITIONED_NATIVE_OWNER_END
)

CHANNEL_OWNERS = {
    '1d37d0': (
        '7a8bb469c32183ba24731380d3ec828ab0151eecf88b2de1c6c03d1cc454b417',
        'c79108ae7675d4202ae72554a78abb92c0c7b338f7944cd8a10d674e875d16ff',
        '    halo2::native_tu15_weapon_body_animation_channels::choose_channel_animation(\n'
        '        s, [](auto &v) { run_1e3f30(v); }, [](auto &v) { run_1d36c0(v); });\n',
    ),
    '1cf5b0': (
        '27f447fb9c20e4df69933f50b59198c6e7ad58502622604902ea1955c2013e38',
        'bebdd21ebf41b59807767e4d03fe65d642b41bf0b1a3c75fa61e16324a612f12',
        '    halo2::native_tu15_weapon_body_animation_channels::channel_transition_allowed(\n'
        '        s, [](auto &v) { run_1e3150(v); });\n',
    ),
    'bc380': (
        '66b0802470c6df925a315df98f11c720976f67772debf770292b817d965f7e8a',
        '58105cd7bdca937d791a145ebf117a450d077789ff83ca56d1880a46dea8b31f',
        '    halo2::native_tu15_weapon_body_animation_channels::apply_transition(\n'
        '        s, [](auto &v) { run_1d38a0(v); },\n'
        '        [](auto &v) { dispatch(v,0xb9390u,0xbc3f3u,false); });\n',
    ),
}

PLAYBACK_OWNERS = {
    '1d36c0': (
        '24d9a580dfedc412a7b7fd612c79009ef3cede7b1b30b39d646ab42769a78842',
        'f484da2037784646530a6c1c281c4bbc26626eabd9da90d3698f9a5833c266e7',
        '    halo2::native_tu15_weapon_animation_playback::start_clip(\n'
        '        s, [](auto &v) { run_1d3660(v); }, [](auto &v) { run_1ce720(v); },\n'
        '        [](auto &v) { run_1ce810(v); });\n',
    ),
    '1d38a0': (
        '185415e64aa8c909870dcd0d312b2c5505361481e8f9a1bc74f79d632560da16',
        'd239606569cf99cc1c3eabdc2adf316fae676e5cb12e036951ef21b29bfe8667',
        '    halo2::native_tu15_weapon_animation_playback::capture_transition_pose(\n'
        '        s, [](auto &v) { run_1e16e0(v); }, [](auto &v) { run_1e14f0(v); });\n',
    ),
}


def install_owners(canonical, output, entries, owners, include):
    for entry in entries:
        raw, prepared, native = owners[entry]
        original = function(canonical, entry)
        current = function(output, entry)
        if sha256(original.encode()).hexdigest() != raw:
            raise ValueError(f'Canonical TU1.5 weapon animation owner {entry} changed')
        replacement = (
            f'static void run_{entry}(WorldState &s) {{\n'
            + native
            + PARTITIONED_NATIVE_OWNER_END
        )
        if current != replacement:
            if sha256(current.encode()).hexdigest() != prepared:
                raise ValueError(f'Prepared TU1.5 weapon animation owner {entry} changed')
            output = output.replace(current, replacement, 1)
    if include not in output:
        output = include + output
    return output, list(entries)


def install_channels(canonical, output, entries=tuple(CHANNEL_OWNERS)):
    return install_owners(canonical, output, entries, CHANNEL_OWNERS, CHANNEL_INCLUDE)


def install_playback(canonical, output, entries=tuple(PLAYBACK_OWNERS)):
    return install_owners(canonical, output, entries, PLAYBACK_OWNERS, PLAYBACK_INCLUDE)


def install(canonical, output):
    original = function(canonical, '116570')
    prepared = function(output, '116570')
    if sha256(original.encode()).hexdigest() != RAW:
        raise ValueError('Canonical TU1.5 body animation owner changed')
    if prepared != REPLACEMENT:
        if sha256(prepared.encode()).hexdigest() != PREPARED:
            raise ValueError('Prepared TU1.5 body animation owner changed')
        output = output.replace(prepared, REPLACEMENT, 1)
    if INCLUDE not in output:
        output = INCLUDE + output
    return output, ['116570']
