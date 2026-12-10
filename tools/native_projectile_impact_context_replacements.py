"""Bind the two original TU1.5 FFA60 impact-context setup phases."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_direct_damage_gate_replacements import bound as DIRECT_DAMAGE_GATE
from native_projectile_incident_vector_replacements import BOUND as INCIDENT_VECTOR
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_impact_context.hpp"\n'
PHASES = {
    'ffa60': ('ffabb', 'enter',
              '55a40c48b192a39eaad9de215192479349b49e9a1b7c911e3c373f3ac9de952e',
              'a21fac0a09009266367c557141fdb04a5b760d22683930685724d6c5d4d6f582'),
    'ffb58': ('ffbae', 'initialize_effect_context',
              '3d8c29e673229432b315b138f4b01a5b29e7ceecad2492befeaa997f9180773e',
              'd861a5cdc7eeec190c6f36805407597f391d01fc9062a450aa8b78f29c41cae7'),
    'ffbae': ('ffbc5', 'read_damage_scale',
              '6db204f4c3f5bba3e5599421c84e09bc79b7b8b13f6745f02e6af9f32e20bf29',
              'f5bfaa43dbc7231719846e6befb7e9cdd79688c7edb2b286cbf6517235a04e95'),
    'ffc23': ('ffc29', 'save_damage_scale',
              '9fd64d4a83ee3a3e3579dcfc2a3f5392451f0010c77bb09e64ed1610b96dbf81',
              '887f56bce7059275f43cace05144c20542c569d99662b4bb793080acb24f0728'),
}


def bound(entry, name):
    label = f'L{entry}:\n' if entry != 'ffa60' else ''
    call = f'halo2::native_projectile_impact_context::{name}(s)'
    code = f'if ({call}) goto Lffc23;' if entry == 'ffbae' else f'{call};'
    return f'{label}    {code}\n'


def span(entry, end, name):
    callback = rf'[^\n]*instruction(?:_literal)?\(0x{entry}u\);[^\n]*\n'
    next_callback = rf'[^\n]*instruction(?:_literal)?\(0x{end}u\);'
    if end in PHASES:
        next_callback += '|' + re.escape(bound(end, PHASES[end][1]))
    elif end == 'ffabb':
        next_callback += '|' + re.escape(INCIDENT_VECTOR)
    elif end == 'ffc29':
        next_callback += '|' + re.escape(DIRECT_DAMAGE_GATE('ffc29', 'skip_to_material'))
    return re.compile(r'^(?:' + callback + '|' + re.escape(bound(entry, name)) +
                      r')[\s\S]*?(?=^(?:' + next_callback + '))', re.M)


def install(canonical, prepared):
    original = function(canonical, 'run_ffa60')
    owner = function(prepared, 'run_ffa60')
    result = owner
    already_installed = prepared.count(INCLUDE) == 1
    for entry, (end, name, original_pin, literal_pin) in PHASES.items():
        pattern = span(entry, end, name)
        raw = pattern.search(original)
        current = pattern.search(result)
        if not raw or not current or digest(raw[0]) != original_pin:
            raise ValueError(f'Original impact context phase changed at {entry}')
        literal = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', raw[0])
        if (digest(literal) != literal_pin or
                set(re.findall(r'^L([0-9a-f]+):', literal, re.M)) != ({entry} if entry != 'ffa60' else set())):
            raise ValueError(f'Original impact context routing changed at {entry}')
        native = bound(entry, name)
        if already_installed and current[0] == native:
            continue
        if already_installed or current[0] != literal:
            raise ValueError(f'Prepared impact context phase changed at {entry}')
        result = result[:current.start()] + native + result[current.end():]
    if already_installed:
        return prepared, list(PHASES)
    if INCLUDE in prepared or prepared.count(owner) != 1:
        raise ValueError('Expected one impact context owner')
    return INCLUDE + prepared.replace(owner, result, 1), list(PHASES)
