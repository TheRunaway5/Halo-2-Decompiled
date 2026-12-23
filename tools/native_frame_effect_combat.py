"""TU1.5 CombatAction effect location and lookup closures."""

import re

import native_frame_move_contacts as contact
from native_frame_effect_runtime import calls, helper as runtime_helper, literal_operands
from native_frame_move_contacts import body, digest, labeled

HEADER = 'gameplay/units/native_tu15_effect_combat.hpp'
SELECTOR = '7b1e3e35e2876b19b074a87b5235526135a7effaaa31c63b2e86450091613d75'
OWNERS = {
    '1af2e0': ('TU1.5 aim result ordering',
               'b49520186c70d9fbece6b6908d2a998f1603167ec4b32e4389dd0a3ab0b1e514',
               '7759b77f4348e12f61d17659c3fe794ce40a4383e3b674d2ef0fb47c357974bb'),
    'c6920': ('TU1.5 pickup line of sight',
               'f4ac62d5132a1301bbec2c0c97e4a99cab18d1521b6ffa69e3ad9fbf20834c8f',
               '04287ee81eae5542902407af4fc4e345004e92187bcc1e02701c84f4352b17ff'),
    'fcec0': ('TU1.5 pickup marker projection',
               '67a968a9036bac5d1d628ac1f137871cf047039184f1349fc7a5492d242467c1',
               '5ebda67ea1cadab7aacc50d3c3776e83234ed521207a19059bf99ebdcb8b87b9'),
    '17ef70': ('TU1.5 attachment emission and interpolation',
               '6fa2fd7ce56305bd425bf0e13d5c7000922a2113f3009a32537d426b28949609',
               '4d0c2132965962f4d3eda0f1f7168873754c45beea2aa1ee4f0f57a001e4c790'),
    '43810': ('TU1.5 release linked effects',
               '3b248ab3430de4f3f89542569a959e83d088bc6f0ef9064932cdc49081ccd05f',
               '663172e0160f4fb60143b39d1d80619f322c8516421e10d1270b925715badd41'),
    '1806a0': ('TU1.5 unlink effect chain',
               '24ecc700ba7571edb512687530d73e559e3664b1efa5f800487001b7a0a9394c',
               'ba657ab882668f45854eee27730b8eaaf52de7ce6cf5486d1094b54d28d352a0'),
    '17ed80': ('TU1.5 emission range sampler',
               '2a0960bd0394725e12642617abf2f3daa23c9bec84c108cc1bf6cf3b73a0bfa6',
               '3250c33950db79f116c44c8cc2d8b5b2a0abef80e420fe13588777eadf0c7ab0'),
    '17eed0': ('TU1.5 emission interval countdown',
               '5e7bc9c42de01bb010a82b4cc858bc4428c7e9fddc604a730a4e43933d53f5da',
               'bdc8bcea2e7452ec4e32e24e8ba63d9d36f931372f464e62b3427582759245ca'),
    '165370': ('TU1.5 queued weapon state',
               '87b66a708db81703e606a0f3f7fd2e28bd9531297b4ccddb25bc6b225be36859',
               '114ed17b7537c9beeeb2caecd6bc74212faf6f93b040814077ec82bd8c7c213a'),
    '169151': ('TU1.5 weapon channel presence',
               '21526d919dc28e70b4088fb3fdeeb91e8b0d0794da0633b51c0a885465269beb',
               '9fda01480a0b3da43764b475093277c90909d3e82539dba2f98acce2b8f3a284'),
    '169376': ('TU1.5 weapon channel address',
               'cc51f6d29d5a8c8c77b6ba9dd2c6751c4cd8128e13cd25009708264327917999',
               'b5fac9af62639e0c9afa1dec5364f44f9ed5e7ac54888de8ff5bcefa50ffd67f'),
    '16945e': ('TU1.5 weapon channel selection',
               '85e81975508f23ebc0d1163da09ded27218c542a722de21508681419ed6eee7a',
               'c18e65f7d6b2323483467e70d4e444696d13eeae63d35bdd3c46f1447415be9f'),
    'd50f0': ('TU1.5 surface effect submission',
               '260d911afb453c314f6de79f1f33394f78d25deb31a932c1d4928255d76159f4',
               'aa46fb94a428d39e863ba0a0c7c34bcc4e1d76215ca5aceb9f704a39533476b1'),
    '14dc50': ('TU1.5 surface contact material',
               'cc69951af0acd4c0a9fc82e3edccb7106fd6db62af9628659de809cf344b41ac',
               '4273501a40e2b6a6e0a33af20ddcd3fee27944cf973af37fa38c3a4ac93b8a78'),
    '17e460': ('TU1.5 effect color selection',
               '9d62353c1da099a33e11ae380a6be989150d0b7bf4d9e34ade9d5046e7a11d11',
               '5c7a781c7648deecba24eb31cadd720b45fa786682d7b7d87630f2e386e77a03'),
    '17b880': ('TU1.5 effect location cluster lookup',
               '8fb62b4f97670dbba81eee67855cc39c3486344f3b8218c7c9ad14b4dede468c',
               '8bdfc68b3474fbbe424c5cde5bb9b653221bb76383d76910af7a1995c804db9b'),
    '22ac90': ('TU1.5 effect channel query',
               '8f685bd7d74d35484c4bcd98de3df539d6ac546b3faf286f1f05a0a604234f14',
               'ccca19b87f86f1de3881903132bcf289be073dad99b0b0e710b51bd2689753aa'),
}


def helper(source, name):
    if name == 'native_single_spill':
        return runtime_helper(source, name)
    found = re.search(r'^std::uint32_t selected\([^\n]+', source, re.M)
    if name != 'selected' or not found or digest(found[0]) != SELECTOR:
        raise ValueError('Changed TU1.5 CombatAction selector')
    return found[0]


def authenticate(source, entry, selector=None):
    original = body(source, entry)
    if digest(original) != OWNERS[entry][1]:
        raise ValueError('Changed TU1.5 CombatAction effect ' + entry)
    if source.count(f'case 0x{entry}u:run_{entry}(s);break;') != 1 or source.count(
            f'if(target==selected(0x{entry}u,s.image)){{run_{entry}(s);return;}}') != 1:
        raise ValueError('Changed TU1.5 CombatAction dispatcher ' + entry)
    if selector is None:
        selector = helper(source, 'selected')
    values = set(re.findall(r'selected\((0x[0-9a-f]+u),s.image\)', original))
    if any(f'case {value}:return {value};' not in selector for value in values):
        raise ValueError('Changed TU1.5 CombatAction operand ' + entry)
    direct, external, required, returns = calls(original)
    if required or len(returns) != original.count('dispatch(') + len(
            re.findall(r'run_[a-f0-9]+\(s\);', original)):
        raise ValueError('Changed CombatAction effect return sites ' + entry)
    for child in direct:
        body(source, child)
    for child in external:
        if 'static void run_' + child + '(WorldState &s) {' in source:
            raise ValueError('Changed CombatAction effect child ' + child)
    return original


def prefix(entry, original):
    hook = contact.prefix(entry, literal_operands(original))
    if entry == '17ef70':
        hook = hook.replace('})) {', '},native_single_spill)) {', 1)
        if 'native_single_spill' not in hook:
            raise ValueError('Missing native range sample conversion')
    return hook.replace('native_move_contacts::', 'native_effect_combat::')


def bind(source, current, entry, installed, selector):
    return bind_owner(authenticate(source, entry, selector), current, entry, installed)


def bind_owner(original, current, entry, installed):
    hook = prefix(entry, original)
    unbound = current
    if installed:
        if not current.split('\n', 1)[1].startswith(hook):
            raise ValueError('Missing CombatAction effect bridge ' + entry)
        unbound = current.replace(hook, '', 1)
        for pc in calls(original)[3]:
            if f'\nL{pc}: ' not in original:
                unbound = unbound.replace(f'\nL{pc}: ', '\n', 1)
    if digest(unbound) not in OWNERS[entry][1:]:
        raise ValueError('Changed prepared CombatAction effect ' + entry)
    bound = labeled(original, unbound).replace('{\n', '{\n' + hook, 1)
    if installed and bound != current:
        raise ValueError('Inconsistent CombatAction effect bridge ' + entry)
    return bound


LIVE_CHANNELS = {
    '169151': '474f5a6bc4b9ebf7b126447af93f5bbd4774c82156ece7925d015a26be78edc7',
    '16945e': 'f775257d5d9d9df6a3617ac6ead0c79cc70d76366f11cdbc3cbd30d950a40d39',
}


def install_live_channels(canonical, prepared):
    """The LiveSupport copies use literal addresses and a switch dispatcher."""
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        raise ValueError('Expected the TU1.5 LiveSupport source')
    include = f'#include "{HEADER}"\n'
    installed = include in prepared
    for entry, pin in LIVE_CHANNELS.items():
        raw = body(canonical, entry)
        if digest(raw) != pin or any(
                canonical.count(f'case 0x{entry}u:run_{entry}(s);{end};') != 1
                for end in ('break', 'return')):
            raise ValueError('Changed TU1.5 LiveSupport weapon channel ' + entry)
        current = body(prepared, entry)
        bound = bind_owner(raw, current, entry, installed)
        if not installed:
            prepared = prepared.replace(current, bound, 1)
    return (prepared if installed else include + prepared), {k: OWNERS[k][0] for k in LIVE_CHANNELS}


def install(canonical, prepared):
    if 'void source_run_combat_action_tu15(' not in canonical:
        raise ValueError('Expected the TU1.5 CombatAction source')
    include = f'#include "{HEADER}"\n'
    installed = include in prepared
    selector = helper(canonical, 'selected')
    if helper(canonical, 'native_single_spill') != helper(prepared, 'native_single_spill'):
        raise ValueError('Changed CombatAction single precision conversion')
    names = {}
    for entry, (description, _, _) in OWNERS.items():
        current = body(prepared, entry)
        result = bind(canonical, current, entry, installed, selector)
        if not installed:
            prepared = prepared.replace(current, result, 1)
        names[entry] = description
    return (prepared if installed else include + prepared), names
