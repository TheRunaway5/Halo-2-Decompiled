"""Bind TU1.5's shot observation ring and category counters."""

from native_model_marker_lookup_replacements import digest, function
from native_sandbox_dispatch_preservation import RESOLVER_PIN
from native_selected_operand_binding import require_selected_identity


INCLUDE = '#include "gameplay/weapons/native_tu15_weapon_fire_observation.hpp"\n'
DETAIL = 'halo2::native_tu15_weapon_fire_observation'
OWNERS = (
    ('15f6e0', 'record(s, [](WorldState &live) { run_19b8f0(live); },\n'
               '        [](WorldState &live) { run_19b860(live); })',
     '64dc4faacc6773e32aa777796a110bf68658298b8ea447197eddda4044e14a4c',
     '15435797db6832353604ee310ea1b6f636417911048399599a8622562ee8f0dd'),
    ('19b860', 'increment_observation_count(s)',
     '686c38ba66440e1bac8e04c5fd330530500b0152983b3a6bbacd0320180d6de4',
     '060af3e395bb1b9442a37ea52ba9898eec76cc1383c29d58c6329a9205d01c1e'),
    ('19b8f0', 'observation_category(s)',
     '8151c0741b807cbbf203fe83fe06d422129021b20d363a5db8b789d3bca2f996',
     '0080143c03f57d846c54c2fb5379b496506531f107225019b06f9d3445cf80c3'),
)


def install(canonical, prepared):
    active = prepared.count(INCLUDE) == 1
    entries = []
    for entry, expression, original_pin, prepared_pin in OWNERS:
        owner = 'run_' + entry
        original = function(canonical, owner)
        require_selected_identity(canonical, original, {RESOLVER_PIN})
        if digest(original) != original_pin:
            raise ValueError(f'Canonical TU1.5 shot observation owner {entry} changed')
        current = function(prepared, owner)
        native = f'static void {owner}(WorldState &s) {{\n    {DETAIL}::{expression};\n}}'
        if active:
            if current != native:
                raise ValueError(f'TU1.5 shot observation owner {entry} is partially bound')
        else:
            if digest(current) != prepared_pin or prepared.count(current) != 1:
                raise ValueError(f'Prepared TU1.5 shot observation owner {entry} changed')
            prepared = prepared.replace(current, native, 1)
        entries.append(entry)
    return (prepared if active else INCLUDE + prepared), entries
