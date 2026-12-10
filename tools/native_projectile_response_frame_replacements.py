"""Bind the native TU1.5 projectile response frames after FECD3."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK
from native_projectile_update_boundaries_replacements import SCOPE


ENTRY = 'feef3'
DETAIL = 'halo2::native_projectile_response_frame'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_response_frame.hpp"\n'
SPAN = re.compile(r'^Lfeef3:[\s\S]*?(?=^Lfef81:)', re.M)
RAW_PIN = '96dca3593c14a99815e49992b24b4d4981a1b6356078b0c97b094c96b9a3256a'
PREPARED_PIN = 'f654bc7e5c451de58330c23e4af7b438dd88fd2a608ca7419bf4182b30cef19c'
PHASES = (
    ('feef3','prepare_object_placement',9,'b95d0','fef11',('feefa','feefc','fef04','fef05')),
    ('fef16','prepare_linear_velocity',5,'b9770','fef20',('fef18',)),
    ('fef25','prepare_component_velocity',5,'1cd6a0','fef2e',('fef27','fef28')),
    ('fef33','check_speed',13,None,None,('fef39','fef46','fef53','fef69')),
    ('fef6b','prepare_body_wake',3,'bbbc0','fef6e',('fef6c',)),
    ('fef73','prepare_update_mark',2,'b9390','fef75',()),
    ('fef7a','prepare_object_publication',2,'bda50','fef7c',()),
)


def label(site):
    return 'L'+site if site in (ENTRY, 'fef81') else 'L_projectile_response_frame_'+site


def phase_bound(phase, body, after):
    first, operation, count, target, call, resumes = phase
    sites = CALLBACK.findall(body)
    if len(sites) != count or sites[0] != first or not set(resumes).issubset(sites):
        raise ValueError('Projectile response frame instruction sequence changed')
    body = body.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    if target:
        if target == 'b95d0':
            dispatch = 'run_b95d0(s);'
        else:
            dispatch = f'dispatch(s,0x{target}u,0x{call}u,false);'
        routes = [f'    case 0x{target}u: {dispatch} goto {label(after)};\n']
    else:
        body = body.replace('_mm_add_ss(', f'{DETAIL}::ordered_add_ss(')
        body = body.replace('_mm_mul_ss(', f'{DETAIL}::ordered_mul_ss(')
        routes = [f'    case 0x{site}u: goto {label(site)};\n' for site in (after, 'fef81')]
    for site in resumes:
        marker = f's.instruction_literal(0x{site}u);'
        resume = f'L_projectile_response_resume_{site}'
        body = body.replace(marker,f'{resume}: {marker}',1)
        routes.append(f'    case 0x{site}u: goto {resume};\n')
    return (f'{label(first)}:\n'
            + f'    switch ({DETAIL}::run(s,&{DETAIL}::Frame::{operation})) {{\n'
            + '    case 0: break;\n'
            + ''.join(routes)
            + '    default: throw std::logic_error("Unexpected projectile response continuation");\n'
            + '    }\n' + body)


def bound(reference):
    if digest(reference) != PREPARED_PIN or not reference.startswith('Lfeef3: '):
        raise ValueError('Prepared projectile response frame changed')
    lines = reference.removeprefix('Lfeef3: ').splitlines(keepends=True)
    cursor = 0
    result = []
    next_labels = [phase[0] for phase in PHASES[1:]] + ['fef81']
    for phase, after in zip(PHASES,next_labels,strict=True):
        count = phase[2]
        result.append(phase_bound(phase,''.join(lines[cursor:cursor+count]),after))
        cursor += count
    if cursor != len(lines):
        raise ValueError('Prepared projectile response frame contains additional source')
    return ''.join(result)


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, []
    raw = function(canonical,'run_fdeb0')
    owner = function(prepared,'run_fdeb0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    if (not original or not current or digest(original[0]) != RAW_PIN or
            raw.count(SCOPE) != 1 or owner.count(SCOPE) != 1 or prepared.count(owner) != 1 or
            owner.count('\nLfeef3:') != 1 or owner.count('\nLfef81:') != 1):
        raise ValueError('Original projectile response owner or label changed')
    labels = set(re.findall(r'^L([a-f0-9]+):',original[0],re.M))
    outside = raw[:original.start()] + raw[original.end():]
    incoming = re.findall(
        rf'^if\(s\.services\.instruction\)\{{s\.services\.instruction\(0x([a-f0-9]+)u\);\}}[^\n]*goto L{ENTRY};',
        outside, re.M)
    if labels != {ENTRY} or outside.count(f'goto L{ENTRY};') != 2 or incoming != ['fecc1', 'feccd']:
        raise ValueError('Original projectile response incoming edge changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);',original[0])
    replacement = bound(reference)
    if current[0] == replacement and prepared.count(INCLUDE) == 1:
        return prepared, [ENTRY]
    if current[0] != reference or INCLUDE in prepared:
        raise ValueError('Unexpected prepared projectile response frame')
    body = owner[:current.start()] + replacement + owner[current.end():]
    return INCLUDE + prepared.replace(owner,body,1), [ENTRY]
