"""Bind the TU1.5 projectile damage-owner fields and linked-effect lookup."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_impact_sources.hpp"\n'
DETAIL = 'halo2::native_projectile_impact_sources'
PHASES = {
    'be1c0': ('copy_damage_owner', '4bad23d50174ef796e1d81e30c3225a8ec00278b068094424b12ad196321dcf5',
              '629720c7997decbd636daa74213593b7db92b8ed095cb040b5633fefff8cfd5e'),
    '102410': ('find_linked_effect', '731d13e5c67159ed73cf9a61184fe2712d7c92c26c368eb6300fc71c5a992589',
               'b5b164b67663a40e608fb224d391a302f172e1c2e522bed10e7d9bb15d07da25'),
}


def bound(entry, name):
    return f'static void run_{entry}(WorldState &s) {{\n    {DETAIL}::{name}(s);\n}}'


def span(entry):
    return re.compile(r'^static void run_' + entry + r'\(WorldState &s\) \{[\s\S]*?^\}', re.M)


def install(canonical, prepared):
    installed = prepared.count(INCLUDE) == 1
    for entry, (name, raw_pin, literal_pin) in PHASES.items():
        key = 'run_' + entry
        raw = function(canonical, key)
        current = function(prepared, key)
        literal = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', raw)
        if digest(raw) != raw_pin or digest(literal) != literal_pin:
            raise ValueError(f'Original projectile source owner changed at {entry}')
        native = bound(entry, name)
        if installed and current == native:
            continue
        if installed or current != literal or prepared.count(current) != 1:
            raise ValueError(f'Prepared projectile source owner changed at {entry}')
        prepared = prepared.replace(current, native, 1)
    return (prepared if installed else INCLUDE + prepared), list(PHASES)
