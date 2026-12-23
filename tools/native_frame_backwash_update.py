"""Bind the TU1.5 collision geometry builders in CombatAction."""

import re

import native_frame_effect_combat as combat
import native_frame_move_contacts as contact
from native_frame_effect_runtime import calls, literal_operands
from native_frame_move_contacts import body, digest, labeled

HEADER = 'gameplay/units/native_tu15_backwash_update.hpp'
OWNERS = {
    '24e850': ('TU1.5 collision edge filtering and transform',
               '01033e8b5200ce21f3542c56fb39edf976f02d8bc932dd16fbea9c1f61ab87dd',
               '68439ef5f7f00c09548a043458af66bcc297009c8bc9b1d359c171003ab54fdd'),
    '24e580': ('TU1.5 collision surface projection',
               'a1846717a6a72c83dc0e5eae1079bf3413bfe3b27d168cb9cd4360d0a0cb94ce',
               'a4cb00e7fe38e0019806227973d61d4c0f7f5e251b8162de4e5fae7ed4fc6fa8'),
    '24eb60': ('TU1.5 collision surface transform',
               '2192cf4769b6c14abc43c22cba77d46471beaea40a09c25a9ee1de67a07d9c90',
               'c49d18696bfaa1fc246edd8991c069d0fedf89b6072f8e5d0922fc0b6c69a351'),
    '1e6050': ('TU1.5 collision BSP boundary walk',
               'd7635fda746c9e9257fd0d5d7dfe766fa895e233a9a6fce9ed087c453115465b',
               'a84d44c30b438ab272aaa35ccacfbdab746e23b27508f21febad31b14ef3935e'),
    '24edb0': ('TU1.5 collision feature list traversal',
               '6c9a5a15a5f84baf3f1627112e26b0abe066d1c4333f38a0c1bf8205941d3623',
               'f52c3ce95a720eb0cb01fc549fa00b0b6a8b99af445293de4b4cb511dc4680b4'),
    '24e0f0': ('TU1.5 swept collision edge and side walls',
               '491b60941ee55f183bd09c1d94f8fbc36e2fc5936b0883ac0e01cdd765d9b812',
               '474dc524225103307d1311db5d784e2ec66d713936f14bb16b84e0dfaf710eec'),
    '24e710': ('TU1.5 collision vertex transform',
               '381206c55265b6036b5a83c756d5af560010dc247d908abc9e3e019ed0e1819b',
               '09878be91eaab950382bf9c6628dc63e3d17c25f43be5f014e715ee0dc7479aa'),
    '24dfb0': ('TU1.5 swept collision vertex',
               'f47f7df43acd06dc40025cd7fb12b262138e499a567a7e0e1e621666640aafca',
               '56c9aa6bca76d358c6e9283ca39e5bfc503684fe46b103bd63291333f81765ef'),
}


def authenticate(source, entry, selector=None):
    raw = body(source, entry)
    if digest(raw) != OWNERS[entry][1]:
        raise ValueError('Changed collision feature source ' + entry)
    if source.count(f'case 0x{entry}u:run_{entry}(s);break;') != 1 or source.count(
            f'if(target==selected(0x{entry}u,s.image)){{run_{entry}(s);return;}}') != 1:
        raise ValueError('Changed collision feature entry route ' + entry)
    if selector is None:
        selector = combat.helper(source, 'selected')
    values = set(re.findall(r'selected\((0x[0-9a-f]+u),s.image\)', raw))
    if any(f'case {value}:return {value};' not in selector for value in values):
        raise ValueError('Changed collision feature operand ' + entry)
    direct, external, required, returns = calls(raw)
    if (required or not set(direct) <= OWNERS.keys()
            or not set(external) <= {'123210', '14ce30'}
            or len(returns) != raw.count('dispatch(') + len(re.findall(r'run_[a-f0-9]+\(s\);', raw))):
        raise ValueError('Changed collision feature continuation ' + entry)
    for child in external:
        if f'static void run_{child}(WorldState &s) {{' in source:
            raise ValueError('Changed collision feature external ' + child)
    return raw


def prefix(entry, original):
    hook = contact.prefix(entry, literal_operands(original))
    if entry == '24e0f0':
        # The wall normal is rounded through the original x87 spill helper.
        hook = hook.replace('})) {', '},native_single_spill)) {', 1)
        if 'native_single_spill' not in hook:
            raise ValueError('Missing collision wall precision conversion')
    return hook.replace('native_move_contacts::', 'native_collision_features::').replace(
        'Unexpected contact', 'Unexpected collision feature')


def bind(source, current, entry, installed, selector):
    original = authenticate(source, entry, selector)
    hook = prefix(entry, original)
    clean = current
    if installed:
        if not current.split('\n', 1)[1].startswith(hook):
            raise ValueError('Missing collision feature hook ' + entry)
        clean = current.replace(hook, '', 1)
        for pc in calls(original)[3]:
            if f'\nL{pc}: ' not in original:
                clean = clean.replace(f'\nL{pc}: ', '\n', 1)
    if digest(clean) not in OWNERS[entry][1:]:
        raise ValueError('Changed prepared collision feature ' + entry)
    bound = labeled(original, clean).replace('{\n', '{\n' + hook, 1)
    if installed and bound != current:
        raise ValueError('Changed collision feature binding ' + entry)
    return bound


def install(canonical, prepared):
    if 'void source_run_combat_action_tu15(' not in canonical:
        raise ValueError('Expected the TU1.5 CombatAction source')
    include = f'#include "{HEADER}"\n'
    installed = include in prepared
    selector = combat.helper(canonical, 'selected')
    if combat.helper(canonical, 'native_single_spill') != combat.helper(prepared, 'native_single_spill'):
        raise ValueError('Changed collision geometry x87 conversion')
    names = {}
    for entry, (description, _, _) in OWNERS.items():
        current = body(prepared, entry)
        bound = bind(canonical, current, entry, installed, selector)
        if not installed:
            prepared = prepared.replace(current, bound, 1)
        names[entry] = description
    return (prepared if installed else include + prepared), names
