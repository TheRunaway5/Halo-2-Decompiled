"""Bind the original TU1.5 projectile hit response before FE969."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK
from native_projectile_update_boundaries_replacements import SCOPE


ENTRY = 'fe8ee'
DETAIL = 'halo2::native_projectile_hit_response'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_hit_response.hpp"\n'
SPAN = re.compile(r'^Lfe8ee:[\s\S]*?(?=^Lfe969:)', re.M)
RAW_PIN = '78fe1667e2914418e181bd212b9dd4cae4bc4c4b3879eefa12b6cfd2fbf2c7df'
PREPARED_PIN = '898cff4baa73bd64983caeddf0efacd1ed09f21563f9375f10a9cac297c6fef1'
PHASES = (
    ('fe8ee','prepare_initial_capture',4,'1d2ca0',('fe8f5','fe8f6','fe8f7')),
    ('fe8fc','prepare_impact_effect',15,'ffa60',('fe900','fe905','fe909','fe910','fe911',
                                                 'fe916','fe91e','fe91f','fe92d')),
    ('fe932','prepare_final_capture',10,'1d2940',('fe936','fe93f','fe941','fe949','fe94b','fe94c','fe94d')),
    ('fe952','load_impact_result',5,None,('fe958','fe95e','fe964')),
)


def label(pc):
    return 'L'+pc if pc in (ENTRY,'fe997') else 'L_projectile_hit_response_'+pc


def bind_phase(phase, body, after):
    first,operation,count,target,resumes = phase
    sites = CALLBACK.findall(body)
    if len(sites) != count or sites[0] != first or not set(resumes).issubset(sites):
        raise ValueError('Projectile hit response instruction sequence changed')
    body = body.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    if target:
        routes = [f'    case 0x{target}u: run_{target}(s); goto {label(after)};\n']
    else:
        routes = [f'    case 0x{after}u: goto {label(after)};\n']
    for pc in resumes:
        marker = f's.instruction_literal(0x{pc}u);'
        resume = f'L_projectile_hit_response_resume_{pc}'
        body = body.replace(marker,f'{resume}: {marker}',1)
        routes.append(f'    case 0x{pc}u: goto {resume};\n')
    return (f'{label(first)}:\n'
            + f'    switch ({DETAIL}::run(s,&{DETAIL}::Frame::{operation})) {{\n'
            + '    case 0: break;\n' + ''.join(routes)
            + '    default: throw std::logic_error("Unexpected projectile hit response continuation");\n'
            + '    }\n' + body)


def bound(reference):
    if digest(reference) != PREPARED_PIN or not reference.startswith('Lfe8ee: '):
        raise ValueError('Prepared projectile hit response changed')
    lines = reference.removeprefix('Lfe8ee: ').splitlines(keepends=True)
    result = []
    cursor = 0
    next_labels = [phase[0] for phase in PHASES[1:]] + ['fe997']
    for phase,after in zip(PHASES,next_labels,strict=True):
        count = phase[2]
        result.append(bind_phase(phase,''.join(lines[cursor:cursor+count]),after))
        cursor += count
    if cursor != len(lines):
        raise ValueError('Prepared projectile hit response contains more source steps')
    return ''.join(result)


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, []
    raw = function(canonical,'run_fdeb0')
    owner = function(prepared,'run_fdeb0')
    original,current = SPAN.search(raw),SPAN.search(owner)
    if (not original or not current or digest(original[0]) != RAW_PIN or raw.count(SCOPE) != 1 or
            owner.count(SCOPE) != 1 or prepared.count(owner) != 1 or
            any(owner.count(f'\nL{pc}:') != 1 for pc in (ENTRY,'fe969','fe997'))):
        raise ValueError('Original projectile hit response owner or label changed')
    before = raw[:original.start()]
    after = raw[original.end():]
    edge = 'if(s.services.instruction){s.services.instruction(0xfe8e3u);} if(s.flags.cf||s.flags.zf)goto Lfe8ee;'
    if (set(re.findall(r'^L([0-9a-f]+):',original[0],re.M)) != {ENTRY} or
            before.count(edge) != 1 or (before+after).count('goto Lfe8ee;') != 1):
        raise ValueError('Original projectile hit response incoming edges changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);',original[0])
    replacement = bound(reference)
    if current[0] == replacement and prepared.count(INCLUDE) == 1:
        return prepared, [ENTRY]
    if current[0] != reference or INCLUDE in prepared:
        raise ValueError('Unexpected prepared projectile hit response span')
    body = owner[:current.start()] + replacement + owner[current.end():]
    return INCLUDE + prepared.replace(owner,body,1), [ENTRY]
