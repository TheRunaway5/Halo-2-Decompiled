"""Bind the TU1.5 area damage helpers in CombatAction and SandboxSpecial."""

import re

import native_frame_effect_combat as combat
import native_frame_move_contacts as contact
from native_frame_effect_runtime import calls, literal_operands
from native_frame_move_contacts import body, digest, labeled
from native_frame_misc_replacements import DETAIL, DIRECT, DISPATCH

HEADER = 'gameplay/units/native_tu15_waterworks_damage.hpp'
OWNERS = {
    'd94e0': ('TU1.5 radial damage obstruction tests',
              '03e36f5e9cd43bac6ab492aeb2b9c4858e172349d0a3a0404b6ceda20c75e1cb',
              '2179cd182f9542eb7d3815fe11c0237452cf0a4094fa566e14fa5bc170eddc8a'),
    'd9830': ('TU1.5 damage target eligibility',
              '07f532e1f98eda230b4569a8b526c0f6bb1308ca549f10ef30b720ff490d5e1c',
              '56d9fae1d3a6bce665ef5bf224df704b7f1eaef08afa0aa5b5cc2a724d39193b'),
    'd9910': ('TU1.5 damage filtering and random test',
              '0850a03b47a49cb70df8877ad059f09729730daf180945a8395bc6bad26126c3',
              '21b0d4dcbd9b6a0e1d616ce8b20a9e1aafeb5790f7919b17f04ba9fb592c0e83'),
    'd9a00': ('TU1.5 active damage response scan',
              '9cdb6a34095153965b5771167ce177d306e9b589988b18bd251680527d4db666',
              'fdac11a3a605ce0de07725f1df2cf1ddadbab92c9b93698d29bbbbea7628b3fa'),
    'd9a30': ('TU1.5 radial damage and propagation',
              '84e6a0599fb878f3475eec964c12941c00d827d6ff6a1c9daed0814b5d725063',
              '03e017e354dba11f556118f8f10a4991d300d695ee719772981e592e61dd70bc'),
    'bd020': ('TU1.5 object damage origin and direction',
              'b4705f1d2ca17f80de1bf075ebac70170512b9eea5bc4152c4de9a22023ce517',
              'b9256e80784ce5212970f478bded119d4907230725690ac62715e741166e95fb'),
    'd91d0': ('TU1.5 area damage target traversal',
              '4157e261b0a77f2ad771ebb6156266b56fa1424311e483c986c069b03d74cd49',
              'f37924424ee552340e38122b8113bb47bdd3ce01a7c815cddd34ba59578c91d3'),
}
SANDBOX = ('d91d0',)
COMBAT = tuple(e for e in OWNERS if e not in SANDBOX)
SELECTOR = '0fddb23fd6f15344aa915c1c50b845847dd34460782d49467474e9e1cfed5fed'
BRANCH = '168fa78af9aff7cb056075c0511609bfb6c45991834d2032c4d557e178fa8026'


def helper(source, name, sandbox=False):
    if name == 'native_single_spill' or (name == 'selected' and not sandbox):
        return combat.helper(source, name)
    pin = {'canonical_branch': BRANCH, 'selected': SELECTOR}[name]
    found = re.search(r'^std::uint32_t ' + name + r'\([^\n]+', source, re.M)
    if not found or digest(found[0]) != pin:
        raise ValueError('Changed TU1.5 damage helper ' + name)
    return found[0]


def authenticate(source, entry, selector=None):
    raw = body(source, entry)
    if digest(raw) != OWNERS[entry][1]:
        raise ValueError('Changed damage source ' + entry)
    if source.count(f'case 0x{entry}u:run_{entry}(s);break;') != 1 or source.count(
            f'if(target==selected(0x{entry}u,s.image)){{run_{entry}(s);return;}}') != 1:
        raise ValueError('Changed damage entry route ' + entry)
    if selector is None:
        selector = helper(source, 'selected', entry in SANDBOX)
    values = set(re.findall(r'selected\((0x[0-9a-f]+u),s.image\)', raw))
    if any(f'case {value}:return {value};' not in selector for value in values):
        raise ValueError('Changed damage operand ' + entry)
    direct, external, required, returns = calls(raw)
    if required or len(returns) != raw.count('dispatch(') + len(re.findall(r'run_[a-f0-9]+\(s\);', raw)):
        raise ValueError('Changed damage continuation ' + entry)
    for child in direct:
        body(source, child)
    for child in external:
        if f'static void run_{child}(WorldState &s) {{' in source:
            raise ValueError('Changed damage external ' + child)
    return raw


def reference(entry, original):
    # Verification replays the recorded children, preserving this unit's
    # actual call positions. LiveSupport's diagnostic wrappers are absent.
    name = f'native_damage_reference_{entry}'
    text = literal_operands(original).replace('run_' + entry + '(', name + '(', 1)
    text = DIRECT.sub(lambda m: f'{DETAIL}::replay(s,0x{m[1]}u)', text)
    text = DISPATCH.sub(lambda m: f'{DETAIL}::replay(s,{m[1]})', text)
    text = text.replace('_mm_mul_ss(', 'halo2::native_scalar_sse::mul_scalar(')
    text = text.replace('_mm_add_ss(', 'halo2::native_scalar_sse::add_scalar(')
    if text.count('::replay(') != len(calls(original)[3]) or 'dispatch(' in text or DIRECT.search(text):
        raise ValueError('Changed damage verifier route ' + entry)
    return text + '\n'


def prefix(entry, original):
    hook = contact.prefix(entry, literal_operands(original))
    arguments = ',native_damage_reference_' + entry
    if entry == 'd94e0':
        # The jump table is data. Resolve its actual entry, including errors.
        arguments += ',canonical_branch'
    if hook.count('})) {') != 1:
        raise ValueError('Changed damage child route ' + entry)
    return hook.replace('})) {', '}' + arguments + ')) {', 1).replace(
        'native_move_contacts::', 'native_area_damage::').replace(
        'Unexpected contact', 'Unexpected damage')


def bind(source, current, entry, installed, selector):
    original = authenticate(source, entry, selector)
    hook = prefix(entry, original)
    clean = current
    if installed:
        if not current.split('\n', 1)[1].startswith(hook):
            raise ValueError('Missing damage hook ' + entry)
        clean = current.replace(hook, '', 1)
        for pc in calls(original)[3]:
            if f'\nL{pc}: ' not in original:
                clean = clean.replace(f'\nL{pc}: ', '\n', 1)
    if digest(clean) not in OWNERS[entry][1:]:
        raise ValueError('Changed prepared damage ' + entry)
    bound = labeled(original, clean).replace('{\n', '{\n' + hook, 1)
    if installed and bound != current:
        raise ValueError('Changed damage binding ' + entry)
    return bound


def install(canonical, prepared):
    sandbox = 'void source_run_sandbox_special_tu15(' in canonical
    if not sandbox and 'void source_run_combat_action_tu15(' not in canonical:
        raise ValueError('Expected the TU1.5 combat or sandbox source')
    include = f'#include "{HEADER}"\n'
    installed = include in prepared
    selector = helper(canonical, 'selected', sandbox)
    if not sandbox:
        for name in ('canonical_branch', 'native_single_spill'):
            if helper(canonical, name) != helper(prepared, name):
                raise ValueError('Changed damage helper ' + name)
    names = {}
    for entry in SANDBOX if sandbox else COMBAT:
        description = OWNERS[entry][0]
        current = body(prepared, entry)
        bound = bind(canonical, current, entry, installed, selector)
        replay = reference(entry, body(canonical, entry))
        if not installed:
            prepared = prepared.replace(current, replay + bound, 1)
        elif prepared.count(replay + bound) != 1:
            raise ValueError('Changed damage verifier ' + entry)
        names[entry] = description
    return (prepared if installed else include + prepared), names
