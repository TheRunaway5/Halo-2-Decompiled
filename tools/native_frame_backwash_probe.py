"""Install TU1.5 CombatAction sphere probes, including the nested object list."""

import re

import native_frame_effect_combat as combat
import native_frame_move_contacts as contact
from native_frame_effect_runtime import calls, literal_operands
from native_frame_move_contacts import body, digest, labeled

HEADER = 'gameplay/units/native_tu15_backwash_probe.hpp'
BRANCH = '168fa78af9aff7cb056075c0511609bfb6c45991834d2032c4d557e178fa8026'
OWNERS = {
    '16cf00': ('TU1.5 instance sphere intersection and local projection',
               'f92ecc37eb01e9afb430c1ae3dbbb93b3a68d4d93363fdf85642b5bb44c36a3d',
               '16ffe5721c2049c1e36e9dd17fbd21a6a86da78b392211eb49498fbdf520b56f'),
    '16d0e0': ('TU1.5 object sphere traversal and feature dispatch',
               'c9c7907c7cb20150fee1f7c88858b2239e7e7ae62f0b52b2ba2df7a6d62649f4',
               'c65c172ebc275c1c757ee6bc2bb4a1fc454fdc3112c309b6ef1237aa7204953c'),
    '16d2a0': ('TU1.5 cluster sphere probe and feature collection',
               'bc851ec4adeb6492dc1f7092f72a2d7e4a0b8271958b1dd2bd88835e5b37eb4a',
               'ac37161e59c7b88af047bfda4f611850fed75a2a71a58fbc6815047cbabb8084'),
}


def branch(source):
    resolver = re.search(r'^std::uint32_t canonical_branch\([^\n]+', source, re.M)
    if not resolver or digest(resolver[0]) != BRANCH:
        raise ValueError('Changed TU1.5 CombatAction jump resolver')
    return resolver[0]


def authenticate(source, entry, selector):
    raw = body(source, entry)
    if digest(raw) != OWNERS[entry][1]:
        raise ValueError('Changed TU1.5 sphere probe ' + entry)
    if source.count(f'case 0x{entry}u:run_{entry}(s);break;') != 1 or source.count(
            f'if(target==selected(0x{entry}u,s.image)){{run_{entry}(s);return;}}') != 1:
        raise ValueError('Changed sphere probe dispatcher ' + entry)
    values = set(re.findall(r'selected\((0x[0-9a-f]+u),s.image\)', raw))
    if any(f'case {value}:return {value};' not in selector for value in values):
        raise ValueError('Changed sphere probe operand ' + entry)
    direct, external, required, returns = calls(raw)
    if required or len(returns) != raw.count('dispatch(') + len(re.findall(r'run_[a-f0-9]+\(s\);', raw)):
        raise ValueError('Changed sphere probe continuations ' + entry)
    for child in direct:
        body(source, child)
    for child in external:
        if f'static void run_{child}(WorldState &s) {{' in source:
            raise ValueError('Changed sphere probe external dispatch ' + child)
    return raw


def prefix(entry, original):
    hook = contact.prefix(entry, literal_operands(original))
    hook = hook.replace('native_move_contacts::', 'native_sphere_probe::')
    hook = hook.replace('Unexpected contact', 'Unexpected sphere probe')
    # The object type table remains in the image, so the original resolver
    # must validate its destination even for an otherwise native call.
    args = {'16d2a0': 'native_single_spill,nullptr', '16d0e0': 'nullptr,canonical_branch',
            '16cf00': 'nullptr,nullptr'}[entry]
    if hook.count('})) {') != 1:
        raise ValueError('Changed sphere probe callback seam')
    return hook.replace('})) {', '},' + args + ')) {', 1)


def bind(source, current, entry, installed, selector):
    raw = authenticate(source, entry, selector)
    hook = prefix(entry, raw)
    clean = current
    if installed:
        if not current.split('\n', 1)[1].startswith(hook):
            raise ValueError('Missing sphere probe hook ' + entry)
        clean = clean.replace(hook, '', 1)
        for pc in calls(raw)[3]:
            if f'\nL{pc}: ' not in raw:
                clean = clean.replace(f'\nL{pc}: ', '\n', 1)
    if digest(clean) not in OWNERS[entry][1:]:
        raise ValueError('Changed prepared sphere probe ' + entry)
    bound = labeled(raw, clean).replace('{\n', '{\n' + hook, 1)
    if installed and current != bound:
        raise ValueError('Changed sphere probe binding ' + entry)
    return bound


def install(canonical, prepared):
    if 'void source_run_combat_action_tu15(' not in canonical:
        raise ValueError('Expected the TU1.5 CombatAction source')
    include = f'#include "{HEADER}"\n'
    installed = include in prepared
    selector = combat.helper(canonical, 'selected')
    if (prepared.count(include) > 1 or branch(canonical) != branch(prepared)
            or combat.helper(canonical, 'native_single_spill') != combat.helper(prepared, 'native_single_spill')):
        raise ValueError('Changed sphere probe resolver or x87 conversion')
    names = {}
    for entry, (description, _, _) in OWNERS.items():
        current = body(prepared, entry)
        bound = bind(canonical, current, entry, installed, selector)
        if not installed:
            prepared = prepared.replace(current, bound, 1)
        names[entry] = description
    return (prepared if installed else include + prepared), names
