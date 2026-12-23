"""Bind the four TU1.5 CombatAction feature-ray owners, preserving traced continuations."""

import re

from native_frame_effect_combat import helper
from native_frame_effect_runtime import calls, literal_operands
from native_frame_move_contacts import body, digest, labeled, prefix as route_prefix

HEADER = 'gameplay/units/native_tu15_backwash_effect.hpp'
OWNERS = {
    '24f4b0': ('TU1.5 vertex sphere intersection',
               '7571ca1ac34b13e00d459f5690e1e8596219f6da77db612629d203210b1e30a8',
               '1c8763dba4036daf275b383ef7eb4c447a4c491298e61771ffca0431ec2ebca1'),
    '24f670': ('TU1.5 finite edge intersection',
               '33dba938952259907ac8924cb7b4fe5742332da4108afbe85731d80b30a26fed',
               'e5de1ee39932ffbf6b28779e29b0eae7ee0a656b81f4f085dd6a9cc25c0f0eac'),
    '24f9c0': ('TU1.5 surface slab and polygon clipping',
               '23f16fbc0cd1c63114e26ad88a3e868aef29fdbb3c8be613eef9539af49738fd',
               'b5bce863591cfbeab3f44a70703c2fd3a00af0bb32b43993aeff6ed5a80b4cfa'),
    '24fcc0': ('TU1.5 nearest opposing ray feature',
               '688622537fd2158169dc7c0cb66c2fa9945ea3c65c01a258aa64431bbe285b2c',
               '1f50fc791f8e84a46252dbd6a146cdf6e67a8e8714aba3aaa53b28503682523b'),
}


def authenticate(source, entry, selector):
    original = body(source, entry)
    if digest(original) != OWNERS[entry][1]:
        raise ValueError('Changed CombatAction ray owner ' + entry)
    if source.count(f'case 0x{entry}u:run_{entry}(s);break;') != 1 or source.count(
            f'if(target==selected(0x{entry}u,s.image)){{run_{entry}(s);return;}}') != 1:
        raise ValueError('Changed CombatAction ray dispatcher ' + entry)
    values = set(re.findall(r'selected\((0x[0-9a-f]+u),s.image\)', original))
    if any(f'case {v}:return {v};' not in selector for v in values):
        raise ValueError('Changed CombatAction ray operand ' + entry)
    direct, external, required, returns = calls(original)
    if (required or set(direct) - OWNERS.keys() or set(external) - {'30bd0'}
            or len(returns) != len(direct) + len(external)
            or 'static void run_30bd0(WorldState &s) {' in source):
        raise ValueError('Changed CombatAction ray call boundary ' + entry)
    return original


def prefix(entry, original):
    hook = route_prefix(entry, literal_operands(original))
    hook = hook.replace('native_move_contacts::', 'native_backwash_effect::')
    if hook.count('})) {') != 1:
        raise ValueError('Changed CombatAction ray callback shape ' + entry)
    return hook.replace('})) {', '},native_single_spill)) {', 1)


def bind(original, current, entry, installed):
    hook = prefix(entry, original)
    unbound = current
    if installed:
        if not current.split('\n', 1)[1].startswith(hook):
            raise ValueError('Missing CombatAction ray bridge ' + entry)
        unbound = current.replace(hook, '', 1)
        for pc in calls(original)[3]:
            if f'\nL{pc}: ' not in original:
                unbound = unbound.replace(f'\nL{pc}: ', '\n', 1)
    if digest(unbound) not in OWNERS[entry][1:]:
        raise ValueError('Changed prepared CombatAction ray ' + entry)
    result = labeled(original, unbound).replace('{\n', '{\n' + hook, 1)
    if installed and current != result:
        raise ValueError('Changed CombatAction ray continuation ' + entry)
    return result


def install(canonical, prepared):
    if 'void source_run_combat_action_tu15(' not in canonical:
        raise ValueError('Expected the TU1.5 CombatAction source')
    include = f'#include "{HEADER}"\n'
    installed = include in prepared
    selector = helper(canonical, 'selected')
    if helper(canonical, 'native_single_spill') != helper(prepared, 'native_single_spill'):
        raise ValueError('Changed CombatAction ray single spill')
    for entry in OWNERS:
        original = authenticate(canonical, entry, selector)
        current = body(prepared, entry)
        result = bind(original, current, entry, installed)
        if not installed:
            prepared = prepared.replace(current, result, 1)
    return (prepared if installed else include + prepared), {k: row[0] for k, row in OWNERS.items()}
