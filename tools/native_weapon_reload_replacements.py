"""Bind TU1.5 live reload admission, transfer, and barrel reset owners."""

from hashlib import sha256
import re

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END


INCLUDE = '#include "gameplay/weapons/native_tu15_weapon_reload.hpp"\n'
INCLUDE_STATE = '#include "gameplay/weapons/native_tu15_weapon_state_request.hpp"\n'
INCLUDE_ANIMATION = '#include "gameplay/weapons/native_tu15_weapon_animation_timing.hpp"\n'
NAMESPACE = 'halo2::native_tu15_weapon_reload'
PINS = {
    '106560': ('1c4ef2b7a88a2b24a52a7cfd8943030e7695d744cf29adbf33e3dd107436de70',
               'beb2b6bfac7705b89a204d2d36f1d3f2806474cc912043c95b72082dd3d317a8'),
    '107b50': ('48c3cbb284ec4423f0cdb5f7b9197630237f503b29610902c02a192896b7f7fc',
               'eed692abf85b5ddaed608818707f828b5023c4e3ffd804ae85d4a302ac1a5a75'),
    '107c60': ('c2688e89ee21a442a16e137a57a6ee718727bae289e7395521b1f157359a8307',
               'd13710d614534958a5a4f8144001dae70ab3501639dc8668f23fb83e7560bc0a'),
    '106f50': ('cc11a3f658b597d3a44a2b422532082a8ea9939a58722981f2da44f745f636f0',
               '1b117ee6b2f0286f754c94ecec78554b44c243e908ac033a6171a8fd6e8a0834'),
    '108ea0': ('b89bacf798c25729e8b266d8cbed7fda0d61f6d3e96cc9fb06861651ee5cde64',
               '16c997f8113da32fc71c0135dc0fd8ca7a1b5ee978a2dd8e24166aff6da035a5'),
    '10ab50': ('86e7dc3fe46093c0ac95ecea5ea4a948e1dbbf0fc70bea2bdade968815476b06',
               'a6836207506121da1af2ee7bcf674ee639e848089e349e09acda3a7463be87c0'),
    '10ac70': ('3df6a9e7b83b85743b9e00754765e70540bd15dc3f3a6acc334bd06e2b31ef14',
               'efff0d48fc73f765751ab332edbb06bfb813ccc926e3d17e887374a5dfc1539a'),
    '10a980': ('8baa94d060d0a9ff78448cfb0cad66a24d99317d6b60e7ce9396f3f84555f21a',
               'adb53fb725d8803d30d1cdd4cd03c715114248010d1f2a2714b0df1bfefdd0ec'),
    '169493': ('5b8f86e955ce72ba6f5ff172d144d041f7398fd84f7c9fca7893bcba46aa38b3',
               '660f07592e1f1fa942a68327e46b46b8f7612cf373fb3d001bf0a58b30ddbf1b'),
    '10b060': ('698eb3557abf00c74e3e042d3cf4e6be6127c70af6c23ce954ad0ff00c532266',
               '0fc1bcb2873c4660188a067546cf3a29e8c7c36a6d7e458e0203158d32b68db6'),
    '16b44a': ('d32d6c6f1f0086dd310636b6d56083d01bf272cce6dc64b16828ab307d59d47c',
               'b89eb527526a83c42b2e5a7295808146b9d51cb992a0e86763355c8fa2c93f27'),
    '1494f0': ('b83f054ec8f91817e876ba4d829793e7405855367f8b2e870cdde7535c2781b6',
               '3d24ca5cada9f039ef62f11382bfcd62641b1c589311809905b8e37bb7b898b5'),
    '169112': ('84cb8cab4290595e67756877606b6814f1f772644fee1197746391e339f6397b',
               '7d502627b51e4f9c0a5f7d4c120b1361f0ffed127c480efeb1df12aa24f67116'),
    '1e3060': ('83e142c396c2e50bbee3dcbfe8842a9f8ed954e595eb7e8be078812abd2e7000',
               '753acb4fff8eed4faaa710a51061391efa26cec5e5f8bbeb0c113252e0821a21'),
    '1e30d0': ('95fefd7e98e89cd8b2a7f4acc2e3b2bdb2825f9dc94e44eac36f107ca9149c65',
               '4d4d694357756b1007ec14f4018228bc036722a1cbc05d47696817bd45451ec5'),
}
CALLS = {
    '106560': ('request', 'run_107b50(v);', 'dispatch(v,0xb9390u,0x1065bcu,false);'),
    '107b50': ('admit', 'run_1059c0(v);', 'run_10a980(v);', 'run_10ab50(v);',
               'v.required(0x107c40u,0x108a70u,false);'),
    '107c60': ('transfer', 'run_1059c0(v);', 'dispatch(v,0x105c50u,0x107d00u,false);',
               'dispatch(v,0xb1f00u,0x107d1cu,false);'),
    '106f50': ('idle',),
    '108ea0': ('reset_barrel',),
    '10ab50': ('transition', 'run_169493(v);', 'run_16b44a(v);', 'run_10b060(v);'),
    '10ac70': ('activity_for_mode',),
    '10a980': ('request_state', 'dispatch(v,0xb9390u,0x10a9abu,false);', 'run_106ff0(v);',
               'run_cfb40(v);', 'run_1d5320(v);', 'dispatch(v,0xcc1e0u,0x10aad7u,false);'),
    '169493': ('activity_symbol',),
    '10b060': ('notify_activity', 'dispatch(v,0xf0be0u,0x10b0e4u,false);'),
    '16b44a': ('animation_timing', 'run_16b31b(v);'),
    '1494f0': ('animation_seconds_to_ticks',),
    '169112': ('first_person_user',),
    '1e3060': ('first_typed_animation_event',),
    '1e30d0': ('first_zero_animation_event',),
}


def function(source, entry):
    pattern = (rf'^static void run_{entry}\(WorldState &s\) \{{[\s\S]*?'
               r'^throw std::runtime_error\("Original solver fell outside authenticated CFG"\);\n\}')
    matches = re.findall(pattern, source, re.M)
    if len(matches) != 1:
        raise ValueError(f'Expected one complete TU1.5 reload owner {entry}')
    return matches[0]


def install_entry(canonical, output, entry):
    operation, *children = CALLS[entry]
    child_ports = ''.join(f',\n        [](WorldState &v) {{ {child} }}' for child in children)
    replacement = (f'static void run_{entry}(WorldState &s) {{\n'
                   f'    {NAMESPACE}::{operation}(s{child_ports});\n' + PARTITIONED_NATIVE_OWNER_END)
    original = function(canonical, entry)
    prepared = function(output, entry)
    canonical_pin, prepared_pin = PINS[entry]
    if sha256(original.encode()).hexdigest() != canonical_pin:
        raise ValueError(f'Canonical TU1.5 reload owner {entry} changed')
    if prepared == replacement:
        return output
    if sha256(prepared.encode()).hexdigest() != prepared_pin:
        raise ValueError(f'Prepared TU1.5 reload owner {entry} changed')
    return output.replace(prepared, replacement, 1)


def install(canonical, output):
    from native_weapon_clip_lookup_replacements import install as install_clip_lookup

    for entry in PINS:
        output = install_entry(canonical, output, entry)
    for include in (INCLUDE, INCLUDE_STATE, INCLUDE_ANIMATION):
        if include not in output:
            output = include + output
    output, clip_entries = install_clip_lookup(canonical, output, live=True)
    return output, list(PINS) + clip_entries
