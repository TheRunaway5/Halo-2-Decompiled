"""Bind both TU1.5 copies of the projectile firing-context queries."""

from native_barrel_recovery_replacements import RESOLVER as DEATH_CYCLE_RESOLVER
from native_model_marker_lookup_replacements import digest, function
from native_sandbox_dispatch_preservation import RESOLVER_PIN as SANDBOX_RESOLVER
from native_selected_operand_binding import require_selected_identity


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_firing_context.hpp"\n'
LEAVES = (
    ('106760', 'check_equipped_weapon()',
     '[](WorldState &value, std::uint32_t target, std::uint32_t site) { dispatch(value,target,site,false); }',
     '9517c9f1eda05dec7aff30fcdb297754bd8fb7be92d58c0f5707740cc1ccc09b',
     '038e0a8fded3350e9c32b2cae39be62ece3d087d3efa2a2fdc50d52493df20fe'),
    ('d39d0', 'damage_scale()', 'nullptr',
     '0a06cee9788b2d5026e0aa9d02d15c9f23a1b1641fb4ac2b6f2a828681cd5c1d',
     'a9dc301b6a136c3efacab7a8168ae69ff8c360b0c370c33b0e4613e84ab07bcb'),
)
SANDBOX_DISPERSION = (
    '102fb0', 'update_barrel_dispersion(native_single_spill)',
    '''[](WorldState &value, std::uint32_t target, std::uint32_t) {
        if (target == 0x106760u) run_106760(value);
        else run_d39d0(value);
    }''',
    '453e1cabbc9379d817ae5f6b6a41e8e0128254c8d2f23946018dbe67de822e42',
    '966ff5eec667622f2babf5b766c2ab37fa75830289ae8e4700948610ab239701',
)


def install(canonical, output):
    active = output.count(INCLUDE) == 1
    entries = []
    owners = LEAVES + (SANDBOX_DISPERSION,) if 'void source_run_sandbox_special_tu15(' in canonical else LEAVES
    for entry, method, dispatch, canonical_pin, prepared_pin in owners:
        symbol = 'run_' + entry
        raw = function(canonical, symbol)
        require_selected_identity(canonical, raw, {SANDBOX_RESOLVER, DEATH_CYCLE_RESOLVER})
        if digest(raw) != canonical_pin:
            raise ValueError(f'Canonical TU1.5 firing context {entry} changed')
        prepared = function(output, symbol)
        native = f'''static void {symbol}(WorldState &s) {{
    halo2::native_tu15_projectile_firing_context::FiringContext{{s,{dispatch}}}.{method};
}}'''
        if active:
            if prepared != native:
                raise ValueError(f'TU1.5 firing context {entry} was partially installed')
        else:
            if digest(prepared) != prepared_pin or output.count(prepared) != 1:
                raise ValueError(f'Prepared TU1.5 firing context {entry} changed')
            output = output.replace(prepared, native, 1)
        entries.append(entry)
    return (output if active else INCLUDE + output), entries
