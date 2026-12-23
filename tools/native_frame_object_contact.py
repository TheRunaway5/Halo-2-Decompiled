"""Authenticate FADC0 and its TU1.5 LiveSupport contact continuations."""

from native_frame_move_contacts import body, calls, digest, labeled, prefix as contact_prefix

HEADER = 'physics/runtime/native_tu15_object_contact.hpp'
OWNERS = {
    'fadc0': ('TU1.5 object sweep, support and orientation',
              '73b57da4d6882ced1d12c22e02643c8d21df9e05a2c19c17d73885218f2407a3',
              '102dc0fe8a06b91c5ca56982a4a3bf52a172873a9e4d7cc9cb39725ad76a9fc3'),
}


def authenticate(source, entry):
    original = body(source, entry)
    if digest(original) != OWNERS[entry][1]:
        raise ValueError('Changed TU1.5 object contact ' + entry)
    for route in ('break', 'return'):
        if source.count(f'case 0x{entry}u:run_{entry}(s);{route};') != 1:
            raise ValueError('Changed TU1.5 object contact dispatcher ' + entry)
    direct, external, required, continuations = calls(original)
    if required or len(continuations) != 24:
        raise ValueError('Changed TU1.5 object contact services')
    for target in direct:
        body(source, target)
    for target in external:
        if 'static void run_' + target + '(WorldState &s) {' in source:
            raise ValueError('Changed external contact target ' + target)
    return original


def prefix(entry, original):
    return contact_prefix(entry, original).replace('native_move_contacts::', 'native_object_contact::')


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        raise ValueError('Expected LiveSupport object contact')
    include = f'#include "{HEADER}"\n'
    installed = include in prepared
    entry = 'fadc0'
    description, source, literal = OWNERS[entry]
    raw = authenticate(canonical, entry)
    current = body(prepared, entry)
    unbound = current
    hook = prefix(entry, raw)
    if installed:
        if not current.split('\n', 1)[1].startswith(hook):
            raise ValueError('Missing TU1.5 object contact bridge')
        unbound = current.replace(hook, '', 1)
        for after in calls(raw)[3]:
            if f'\nL{after}: ' not in raw:
                unbound = unbound.replace(f'\nL{after}: ', '\n', 1)
    if digest(unbound) not in (source, literal):
        raise ValueError('Changed prepared object contact')
    bound = labeled(raw, unbound).replace('{\n', '{\n' + hook, 1)
    if installed and bound != current:
        raise ValueError('Inconsistent TU1.5 object contact bridge')
    if not installed:
        prepared = include + prepared.replace(current, bound, 1)
    return prepared, {entry: description}
