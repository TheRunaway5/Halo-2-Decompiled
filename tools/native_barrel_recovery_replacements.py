"""Bind the TU1.5 DeathCycle and LiveSupport recovery intervals."""

from hashlib import sha256

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_model_marker_lookup_replacements import function
from native_selected_operand_binding import require_selected_identity


INCLUDE = '#include "gameplay/weapons/native_tu15_barrel_recovery.hpp"\n'
RESOLVER = 'cc3118fc8d131fc3d8beb8e314827a9412e84288f99b72509be63ff966688b61'
ROUTE = '[](auto &v, std::uint32_t target, std::uint32_t site) { dispatch(v,target,site,false); }'
PINS = {
    '108f30': ('567ffcb2ad4130a198adff039845d45e49c01d9269e5665c6ca6870d381e0f62',
               '04c38801ddf1280cd9df4221925fc9a9fb54ccdd47c0851e77f5bb9a64fa8989'),
    '109030': ('3ee4e24aa8a116768869eaa7a7fea87d8bfde54e7e26a95f739755d7c4810e0b',
               'e29fe0676bbeb0746b2123ffe6bc37bac1f5d1edeafe8cf62a76e7b5b6f83e1e'),
    '108ea0': ('d77f165549b4509c505c2ae45b763878c4aa0d4dfa64f0ead60a306a14598257',
               'e84ca3f9c25223cfa41cfba64124060ffca40d787f3e45e2aeb30bbb5dff301c'),
}
LIVE_PINS = {
    '108f30': ('c7dbda0bc1e488ed0bae4dd45455a5f8b259e1e1f268d73fe4aac6ef1339fccb',
               '883e3c233c4e45ed67d607c5e7d76b5faa71a56c2908e76459a1563c448dd3ba'),
    '109030': ('01203e5191a4014cd71dde2c92740e9336eea50270dc3c3aa5703277ba1e61de',
               '01a87fa096c11fd8b39a99d0384d970fb79e0a91468ac5b8e99413bb1caae43a'),
}
CALLS = {
    '108f30': ('halo2::native_barrel_recovery_tu15::begin(s,\n'
               f'        {ROUTE}, native_double_spill, native_single_spill);'),
    '109030': ('halo2::native_barrel_recovery_tu15::finish(s,\n'
               f'        {ROUTE}, native_double_spill,\n'
               '        [](auto &v) { run_108ea0(v); });'),
    '108ea0': 'halo2::native_tu15_weapon_reload::reset_barrel(s);',
}
LIVE_ROUTE = ('''[](auto &v, std::uint32_t target, std::uint32_t site) {
            if(target==0x32b199u) { run_32b199(v); return; }
            if(target==0x32cc0cu) { run_32cc0c(v); return; }
            dispatch(v,target,site,false);
        }''')
LIVE_SPILL_DOUBLE = '[](long double value, std::uint16_t &) { return native_double_spill(value); }'
LIVE_SPILL_SINGLE = '[](long double value, std::uint16_t &) { return u(spill(value)); }'
LIVE_CALLS = {
    '108f30': ('halo2::native_barrel_recovery_tu15::begin(s,\n'
               f'        {LIVE_ROUTE},\n        {LIVE_SPILL_DOUBLE},\n        {LIVE_SPILL_SINGLE});'),
    '109030': ('halo2::native_barrel_recovery_tu15::finish(s,\n'
               f'        {LIVE_ROUTE},\n        {LIVE_SPILL_DOUBLE},\n'
               '        [](auto &v) { run_108ea0(v); }, native_integer_multiply);'),
}


def digest(text):
    return sha256(text.encode()).hexdigest()


def replacement(entry, live_support=False):
    calls = LIVE_CALLS if live_support else CALLS
    return (f'static void run_{entry}(WorldState &s) {{\n'
            f'    {calls[entry]}\n' + PARTITIONED_NATIVE_OWNER_END)


def install(canonical, output, *, live_support=False):
    pins = LIVE_PINS if live_support else PINS
    if live_support and function(output, 'run_108ea0') != replacement('108ea0'):
        raise ValueError('LiveSupport recovery requires the native TU1.5 barrel reset')
    for entry, (original_pin, prepared_pin) in pins.items():
        name = 'run_' + entry
        original = function(canonical, name)
        prepared = function(output, name)
        if digest(original) != original_pin:
            raise ValueError(f'Canonical TU1.5 recovery owner {entry} changed')
        if not live_support:
            require_selected_identity(canonical, original, {RESOLVER})
        native = replacement(entry, live_support)
        if prepared == native:
            continue
        if digest(prepared) != prepared_pin:
            raise ValueError(f'Prepared TU1.5 recovery owner {entry} changed')
        output = output.replace(prepared, native, 1)
    if INCLUDE not in output:
        output = INCLUDE + output
    return output, list(pins)
