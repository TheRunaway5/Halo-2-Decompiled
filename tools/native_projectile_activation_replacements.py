"""Bind TU1.5 projectile activation for the selected simulation mode."""

from native_model_marker_lookup_replacements import digest, function
from native_sandbox_dispatch_preservation import RESOLVER_PIN
from native_selected_operand_binding import require_selected_identity


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_simulation_reporting.hpp"\n'
OWNERS = (
    ('b1a70', 'activate', '7d5ca2ee28171d6a6e0b51943723f0cfc29652cd176d51f1ea0a7fe0db545235',
     'e19f532971e514ad4b489dd356e608e2d98df56d4e71b4eec427766d781472e6'),
    ('b1f80', 'publish_shot', '8bfa91c554d91607ff41e8c1c2e578ef48985be5d2ebccb4beafbfec9ea5530b',
     '3fb51ed90ad93c034067d96ecb18cbbb4f0b76d24b4de3910c43fa047fa89079'),
)
NATIVE = '''    halo2::native_tu15_projectile_simulation_reporting::{method}(s,
        [](WorldState &live, std::uint32_t target, std::uint32_t site) {
            dispatch(live,target,site,false);
        });'''


def install(canonical, prepared):
    active = prepared.count(INCLUDE) == 1
    entries = []
    for entry, method, canonical_pin, prepared_pin in OWNERS:
        owner = 'run_' + entry
        source = function(canonical, owner)
        require_selected_identity(canonical, source, {RESOLVER_PIN})
        if digest(source) != canonical_pin:
            raise ValueError(f'Canonical TU1.5 projectile report owner {entry} changed')
        current = function(prepared, owner)
        native = f'static void {owner}(WorldState &s) {{\n' + NATIVE.replace('{method}', method) + '\n}'
        if active:
            if current != native:
                raise ValueError(f'TU1.5 projectile report owner {entry} is partially installed')
        else:
            if digest(current) != prepared_pin or prepared.count(current) != 1:
                raise ValueError(f'Prepared TU1.5 projectile report owner {entry} changed')
            prepared = prepared.replace(current, native, 1)
        entries.append(entry)
    return (prepared if active else INCLUDE + prepared), entries
