"""Bind the original projectile-update prologue and collision admission."""

import re

from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK, OWNER, digest


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_update_boundaries.hpp"\n'
DETAIL = 'halo2::native_projectile_update_boundaries'
SCOPE = 'SourceProjectileUpdateScope projectile_scope(s.memory,r(s.memory,s.gp[4]+4u,4));\n'
INITIAL_EFFECTS = 'L_projectile_initial_effects'
COLLISION_PATH = 'L_projectile_collision_path'
OPEN = re.compile(
    r'(?<=' + re.escape(SCOPE) + r')[\s\S]+?(?=^(?:'+INITIAL_EFFECTS+r':|[^\n]*instruction(?:_literal)?\(0xfdf22u\);))',
    re.M)
EFFECTS = re.compile(
    r'^(?:'+INITIAL_EFFECTS+r':|[^\n]*instruction(?:_literal)?\(0xfdf22u\);)[\s\S]+?(?=^Lfdf59:)', re.M)
ADMISSION = re.compile(
    r'^Lfe018:[\s\S]+?(?=^(?:'+COLLISION_PATH+r':|[^\n]*instruction(?:_literal)?\(0xfe09au\);))', re.M)
PINS = (
    ('5c296a000fb484a46df446959dc3be7195e31ee37899c12736d989738985318a',
     '33206b28ad86de1f49eea1fd9fb8ab20884c76493d39cc15420c8fe60efb41c4'),
    ('ab6437c50fe22aac3752ee3a053fbfb6aea49f449640c3fc29bd66ce28531af3',
     'c803c9cd287aa0beb05005aa21c886e126db27ac2aedffdaad502427457b59f7'),
    ('577daf0367e48ad4375ccf86a76cf2130fc5f24695706ee1056288a49d9c48b0',
     'b01377a429f5ee16237572d7523a95318ad08938a9c96b2bd5921331b8c85d9b'),
)


def original_phase(owner, pattern, hashes, inbound):
    match = pattern.search(owner)
    if not match or digest(match[0]) != hashes[0]:
        raise ValueError('Canonical projectile update phase changed')
    labels = set(re.findall(r'^L([0-9a-f]+):', match[0], re.M))
    other = owner[:match.start()]+owner[match.end():]
    incoming = [pc for pc in re.findall(r'goto L([0-9a-f]+);', other) if pc in labels]
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', match[0])
    if incoming != inbound or digest(reference) != hashes[1]:
        raise ValueError('Canonical projectile update phase routing changed')
    return reference


def hook(operation, routes):
    return (f'switch ({DETAIL}::{operation}) {{\n'
            '    case 0: break;\n'
            + ''.join(f'    case 0x{pc}u: goto {label};\n' for pc, label in routes.items())
            + '    default: throw std::logic_error("Unexpected projectile update continuation");\n'
            '    }\n')


def resume_labels(phase, sites):
    routes = {}
    for pc in sites:
        literal = f's.instruction_literal(0x{pc}u);'
        label = f'L_projectile_boundary_resume_{pc}'
        if phase.count(literal) != 1:
            raise ValueError('Projectile update resume site changed')
        phase = phase.replace(literal, f'{label}: {literal}', 1)
        routes[pc] = label
    return phase, routes


def bound_prologue(reference):
    sites = CALLBACK.findall(reference)
    if len(sites) != 29 or sites[0] != 'fdeb0':
        raise ValueError('Original projectile prologue sites changed')
    for pc in ('fdeb6', 'fdeb7', 'fdeb8', 'fdeb9'):
        old = f's.push(0x{pc}u,'
        if reference.count(old) != 1:
            raise ValueError('Projectile saved register store changed')
        reference = reference.replace(old, f'halo2::native_two_bone_solve::push_word(s,0x{pc}u,', 1)
    fallback, routes = resume_labels(reference, sites[1:])
    return hook('open(s)', {'fdf22': INITIAL_EFFECTS, 'fdf59': 'Lfdf59', **routes}) + fallback


def bound_admission(reference):
    sites = CALLBACK.findall(reference)
    if len(sites) != 28 or sites[:4] != ['fe018', 'fe01b', 'fe01e', 'fe024']:
        raise ValueError('Original projectile collision admission sites changed')
    fallback, routes = resume_labels(reference, sites[4:])
    routes = {'fe09a': COLLISION_PATH, 'fefd2': 'Lfefd2', **routes}
    for entry in ('fe018', 'fe024'):
        marker = f'L{entry}: '
        scoped = hook(f'collision_admission(s,0x{entry}u)', routes)
        if fallback.count(marker) != 1:
            raise ValueError('Projectile collision entry label changed')
        fallback = fallback.replace(marker, marker+'\n    '+scoped, 1)
    return fallback


def bound_effects(reference):
    sites = CALLBACK.findall(reference)
    if len(sites) != 13 or sites[0] != 'fdf22':
        raise ValueError('Original initial projectile effect sites changed')
    for pc in ('fdf24', 'fdf32', 'fdf41', 'fdf46', 'fdf4a'):
        old = f's.push(0x{pc}u,'
        if reference.count(old) != 1:
            raise ValueError('Original projectile initial-effect stack store changed')
        reference = reference.replace(old, f'halo2::native_two_bone_solve::push_word(s,0x{pc}u,', 1)
    fallback, routes = resume_labels(reference, sites[1:])
    original_children = '''initial_effects(s, [](WorldState &live, auto target, auto site) {
            switch (target) {
            case 0x102410u: run_102410(live); break;
            case 0x17f710u: run_17f710(live); break;
            case 0x16e8a0u: dispatch(live, target, site, false); break;
            case 0x102460u: run_102460(live); break;
            default: throw std::logic_error("Unexpected projectile initial-effect child");
            }
        })'''
    return INITIAL_EFFECTS+':\n    '+hook(original_children, {'fdf59': 'Lfdf59', **routes})+fallback


def install(canonical, output):
    original = OWNER.search(canonical)
    emitted = OWNER.search(output)
    if not original or not emitted:
        raise ValueError('Projectile update owner missing')
    body = emitted[0]
    changes = []
    for pattern, pins, inbound, build in (
        (OPEN, PINS[0], [], bound_prologue),
        (ADMISSION, PINS[1], ['fe018', 'fe018', 'fe018', 'fe024'], bound_admission),
        (EFFECTS, PINS[2], [], bound_effects),
    ):
        reference = original_phase(original[0], pattern, pins, inbound)
        current = pattern.search(body)
        native = build(reference)
        if not current or current[0] not in (reference, native):
            raise ValueError('Prepared projectile update phase changed')
        if current[0] == reference:
            changes.append((current.start(), current.end(), native))
    marker = 's.instruction_literal(0xfe09au);'
    continuation = COLLISION_PATH+': '+marker
    vector_continuation = COLLISION_PATH+': \n    switch (halo2::native_projectile_collision_vector::run(s)) {'
    if (body.count(marker) != 1 or
            body.count(continuation) + body.count(vector_continuation) != (not changes)):
        raise ValueError('Projectile update continuation label changed')
    if not changes and output.count(INCLUDE) == 1:
        return output, ['fdeb0', 'fe018', 'fdf22']
    if len(changes) != 3 or INCLUDE in output:
        raise ValueError('Partially bound projectile update')
    for start, stop, native in sorted(changes, reverse=True):
        body = body[:start]+native+body[stop:]
    body = body.replace(marker, continuation, 1)
    return INCLUDE+output[:emitted.start()]+body+output[emitted.end():], ['fdeb0', 'fe018', 'fdf22']
