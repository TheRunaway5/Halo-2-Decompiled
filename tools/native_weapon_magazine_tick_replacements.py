"""Bind original TU1.5 magazine tick and chambering in their live units."""

from hashlib import sha256

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_selected_operand_binding import require_selected_identity
from native_weapon_reload_replacements import function


INCLUDE = '#include "gameplay/weapons/native_tu15_weapon_magazine_tick.hpp"\n'
NAMESPACE = 'halo2::native_tu15_weapon_reload'
PROFILES = {
    'source_run_death_cycle_runtime_tu15': (
        'cc3118fc8d131fc3d8beb8e314827a9412e84288f99b72509be63ff966688b61',
        {'102d50': ('4c861fd033b2a84c8e0347b4c7f1c9a48733ffdef4857ca7276059e16a8fd5a6',
                    'e0f5cf9d4e038ccf3896cb59d667fa62a6d47a2fff4fd5f427af0eef2646d014')},
    ),
    'source_run_combat_action_tu15': (
        '7b1e3e35e2876b19b074a87b5235526135a7effaaa31c63b2e86450091613d75',
        {'102d50': ('fca6e8919117cd08bde3e1fe8d46348fa1c3b927c8942900f454ffc65290a65d',
                    '4657a8d288992ebe738af9cfcacfaafd32b5278db24e4b86446b5377d02b456c')},
    ),
    'source_run_sandbox_special_tu15': (
        '0fddb23fd6f15344aa915c1c50b845847dd34460782d49467474e9e1cfed5fed',
        {'107aa0': ('8f5190acfbe8e36240e037c74bd68d1782b9434d7c06bf0b2bb3794cef1a9b5d',
                    'e8b81bd3f9e8fcf9e47df65f79e749449ce67b3f704d7153f3b771277733bbee'),
         '107d30': ('7a01af993f28d4c15d5f1c024a55f3593f23c657319413f912d5f8de14a99442',
                    '21234b75604b255058962460496041f6390fcadc054decfd942792a82ddb23d4'),
         '107d90': ('9f1443956cd24c89ba59c4fc3e954d1b7f4e80ea8646e44e2816eb1b56ea0749',
                    'bb78f4db3b123097c4c804b381bd22c25dc3a636b32a83f1688d358f5e967865')},
    ),
}
CHILDREN = {
    '107aa0': ('magazine_mode_is_two', ()),
    '107d30': ('finish_reload', ((0x10b060, 0x107d72), (0x10ab50, 0x107d7e))),
    '107d90': ('chamber', ((0x108a70, 0x107e02), (0x10a980, 0x107e0e), (0x10ab50, 0x107e1a))),
}


def install(canonical, output):
    owners = [name for name in PROFILES if f'void {name}(' in canonical]
    if len(owners) != 1:
        raise ValueError('Expected a TU1.5 magazine tick or chamber unit')
    owner, = owners
    resolver, pins = PROFILES[owner]
    for entry, (canonical_pin, prepared_pin) in pins.items():
        original = function(canonical, entry)
        prepared = function(output, entry)
        if sha256(original.encode()).hexdigest() != canonical_pin:
            raise ValueError(f'Canonical TU1.5 magazine tick owner {entry} changed')
        require_selected_identity(canonical, original, {resolver})
        opening = f'static void run_{entry}(WorldState &s) {{\n'
        if entry == '102d50':
            repeat = ('\n        if (target == 0x102c70u) { run_102c70(v); return; }'
                      if owner == 'source_run_combat_action_tu15' else '')
            expression = (f'    {NAMESPACE}::tick_magazine(s,\n'
                          '        [](WorldState &v, std::uint32_t target, std::uint32_t site) {'
                          + repeat + '\n        dispatch(v,target,site,false);\n    });\n')
        else:
            operation, children = CHILDREN[entry]
            callbacks = ''.join(',\n        [](WorldState &v) { '
                                f'dispatch(v,0x{target:x}u,0x{site:x}u,false); }}'
                                for target, site in children)
            expression = f'    {NAMESPACE}::{operation}(s{callbacks});\n'
        replacement = opening + expression + PARTITIONED_NATIVE_OWNER_END
        if prepared == replacement:
            continue
        if sha256(prepared.encode()).hexdigest() != prepared_pin:
            raise ValueError(f'Prepared TU1.5 magazine tick owner {entry} changed')
        output = output.replace(prepared, replacement, 1)
    if INCLUDE not in output:
        output = INCLUDE + output
    native_entries = list(pins)
    if owner == 'source_run_death_cycle_runtime_tu15':
        from native_weapon_clip_lookup_replacements import install as install_clip_lookup
        output, clip_entries = install_clip_lookup(canonical, output, live=False)
        native_entries += clip_entries
    return output, native_entries
