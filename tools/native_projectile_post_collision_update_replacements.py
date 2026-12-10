"""Bind the original post-collision object checks and calls before FF03F."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK
from native_projectile_update_boundaries_replacements import SCOPE


ENTRY = 'fefea'
DETAIL = 'halo2::native_projectile_post_collision_update'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_post_collision_update.hpp"\n'
SPAN = re.compile(r'^Lfefea:[\s\S]*?(?=^Lff03f:)', re.M)
RAW_PIN = 'a8341298ba492c93a5e98e486f643db70041843b1de7521607f196a3b2a8fda3'
PREPARED_PIN = '535e6017528474a26d2c876ba99f4c12c25e030e2dbe178309f521bc3f7b1f92'
OBJECT_RESUMES = ('fefef','feff3','fefff','ff002','ff006','ff00a','ff011','ff020')
UPDATE_RESUMES = ('ff033','ff035','ff037','ff039','ff03a')
OBJECT_RETURN = 'L_projectile_post_collision_update_ff02d'


def hook(label,operation,body,edges,resumes):
    routes = list(edges)
    for site in resumes:
        marker = f's.instruction_literal(0x{site}u);'
        if body.count(marker) != 1:
            raise ValueError('Prepared post-collision object update resume changed')
        continuation = f'L_projectile_post_collision_update_resume_{site}'
        body = body.replace(marker,f'{continuation}: {marker}',1)
        routes.append((site,f'goto {continuation};'))
    return (f'{label}:\n'
            + f'    switch ({DETAIL}::run(s,&{DETAIL}::Frame::{operation})) {{\n'
            + '    case 0: break;\n'
            + ''.join(f'    case 0x{pc}u: {action}\n' for pc,action in routes)
            + '    default: throw std::logic_error("Unexpected projectile post-collision object update continuation");\n'
            + '    }\n' + body)


def bound(reference):
    if digest(reference) != PREPARED_PIN or not reference.startswith('Lfefea: '):
        raise ValueError('Prepared projectile post-collision object update changed')
    sites = CALLBACK.findall(reference)
    if len(sites) != 23 or sites[:1] != [ENTRY] or sites[15] != 'ff02d' or reference.count('s.push(') != 7:
        raise ValueError('Post-collision object update instruction order changed')
    body = reference.removeprefix('Lfefea: ').replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    seam = body.index('s.instruction_literal(0xff02du);')
    first = hook('Lfefea','check_object',body[:seam],(
        ('ff0e7','goto Lff0e7;'),
        ('ff0ed','goto Lff0ed;'),
        ('bbd50',f'run_bbd50(s); goto {OBJECT_RETURN};'),
    ),OBJECT_RESUMES)
    rest = hook(OBJECT_RETURN,'prepare_object_update',body[seam:],(
        ('ff03f','goto Lff03f;'),
        ('c0f60','run_c0f60(s); goto Lff03f;'),
    ),UPDATE_RESUMES)
    return first + rest


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, []
    raw = function(canonical,'run_fdeb0')
    owner = function(prepared,'run_fdeb0')
    original,current = SPAN.search(raw),SPAN.search(owner)
    if (not original or not current or digest(original[0]) != RAW_PIN or raw.count(SCOPE) != 1 or
            owner.count(SCOPE) != 1 or prepared.count(owner) != 1 or
            any(owner.count(f'\nL{pc}:') != 1 for pc in (ENTRY,'fefd2','ff03f','ff0e7','ff0ed'))):
        raise ValueError('Original projectile post-collision object update owner or edge changed')
    outside = raw[:original.start()] + raw[original.end():]
    ingress = re.findall(r'instruction\(0x([a-f0-9]+)u\);\}[^\n]*goto Lfefea;',outside)
    if (set(re.findall(r'^L([a-f0-9]+):',original[0],re.M)) != {ENTRY} or
            ingress != ['ff0b4','ff0c1','ff0e2'] or outside.count('goto Lfefea;') != len(ingress)):
        raise ValueError('Original projectile post-collision object update incoming edges changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);',original[0])
    replacement = bound(reference)
    if current[0] == replacement and prepared.count(INCLUDE) == 1:
        return prepared, [ENTRY]
    if current[0] != reference or INCLUDE in prepared:
        raise ValueError('Unexpected prepared post-collision object update span')
    body = owner[:current.start()] + replacement + owner[current.end():]
    return INCLUDE + prepared.replace(owner,body,1), [ENTRY]
