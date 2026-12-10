"""Bind the TU1.5 projectile contact notification and time-loop join."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK
from native_projectile_update_boundaries_replacements import SCOPE


ENTRY = 'fef81'
DETAIL = 'halo2::native_projectile_contact_notification'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_contact_notification.hpp"\n'
SPAN = re.compile(r'^Lfef81:[\s\S]*?(?=^Lfefd2:)', re.M)
RAW_PIN = '176b3564204887226e40ea663e4132b935d603c4193853c712f09cf0bfe01e5a'
PREPARED_PIN = '026c08a5858ddfe874a45b1e9ef1140c802356f199d8afa55f51c2b5d698f6f0'
NOTIFY_RESUMES = ('fef87','fef8e','fef96','fef9f','fefad','fefae','fefb7','fefb9')
FINISH_RESUMES = ('fefc9',)


def hook(entry, operation, routes):
    return (f'L{entry}:\n'
            + f'    switch ({DETAIL}::{operation}) {{\n'
            + '    case 0: break;\n'
            + ''.join(f'    case 0x{pc}u: goto {label};\n' for pc,label in routes.items())
            + '    default: throw std::logic_error("Unexpected projectile contact notification continuation");\n'
            + '    }\n')


def bound(reference):
    if digest(reference) != PREPARED_PIN or len(CALLBACK.findall(reference)) != 20:
        raise ValueError('Prepared projectile contact notification changed')
    if reference.count('s.push(') != 4 or reference.count('_mm_sub_ss(') != 1:
        raise ValueError('Prepared projectile contact notification operands changed')
    body = reference.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    body = body.replace('_mm_sub_ss(', f'{DETAIL}::ordered_difference_ss(')
    routes = {}
    for pc in NOTIFY_RESUMES + FINISH_RESUMES:
        marker = f's.instruction_literal(0x{pc}u);'
        if body.count(marker) != 1:
            raise ValueError('Projectile contact notification resume changed')
        label = f'L_projectile_contact_notification_resume_{pc}'
        body = body.replace(marker,f'{label}: {marker}',1)
        routes[pc] = label
    notify_children = '''notify(s, [&](auto target) {
        switch (target) {
        case 0x102410u: run_102410(s); break;
        case 0x17ea60u: run_17ea60(s); break;
        default: throw std::logic_error("Unexpected projectile contact notification child");
        }
    })'''
    notify_routes = {'fefc0':'Lfefc0', **{pc:routes[pc] for pc in NOTIFY_RESUMES}}
    finish_routes = {'fe024':'Lfe024', 'fefd2':'Lfefd2', **{pc:routes[pc] for pc in FINISH_RESUMES}}
    for pc,operation,branches in (
        (ENTRY,notify_children,notify_routes),
        ('fefc0','finish(s,0xfefc0u)',finish_routes),
        ('fefc3','finish(s,0xfefc3u)',finish_routes),
    ):
        marker = f'L{pc}: '
        if body.count(marker) != 1:
            raise ValueError('Projectile contact notification label changed')
        body = body.replace(marker,hook(pc,operation,branches),1)
    return body


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, []
    raw = function(canonical,'run_fdeb0')
    owner = function(prepared,'run_fdeb0')
    original,current = SPAN.search(raw),SPAN.search(owner)
    if (not original or not current or digest(original[0]) != RAW_PIN or
            raw.count(SCOPE) != 1 or owner.count(SCOPE) != 1 or prepared.count(owner) != 1 or
            any(owner.count(f'\nL{pc}:') != 1 for pc in (ENTRY,'fefc0','fefc3','fe024','fefd2'))):
        raise ValueError('Original projectile contact notification owner or edge changed')
    labels = set(re.findall(r'^L([a-f0-9]+):',original[0],re.M))
    outside = raw[:original.start()] + raw[original.end():]
    inbound = [
        (site,target) for site,target in re.findall(
            r'^if\(s\.services\.instruction\)\{s\.services\.instruction\(0x([a-f0-9]+)u\);\}[^\n]*goto L([a-f0-9]+);',
            outside, re.M) if target in labels
    ]
    if (labels != {ENTRY,'fefc0','fefc3'} or
            inbound != [('fe9a2','fefc3'),('fe9ae','fefc3'),('fef69',ENTRY)] or
            sum(outside.count(f'goto L{pc};') for pc in labels) != len(inbound)):
        raise ValueError('Original projectile contact notification incoming edges changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);',original[0])
    replacement = bound(reference)
    if current[0] == replacement and prepared.count(INCLUDE) == 1:
        return prepared, [ENTRY]
    if current[0] != reference or INCLUDE in prepared:
        raise ValueError('Unexpected prepared projectile contact notification span')
    body = owner[:current.start()] + replacement + owner[current.end():]
    return INCLUDE + prepared.replace(owner,body,1), [ENTRY]
