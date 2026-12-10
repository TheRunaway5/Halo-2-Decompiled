"""Bind the original projectile mark and BABA0 call before FF048."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_post_collision_replacements import DETAIL as EPILOGUE_DETAIL
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK
from native_projectile_update_boundaries_replacements import SCOPE


ENTRY = 'ff03f'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_post_collision_mark.hpp"\n'
DETAIL = 'halo2::native_projectile_post_collision_mark'
JOIN = 'L_projectile_post_collision_mark_ff048'
RESUME = 'L_projectile_post_collision_mark_resume_ff043'
EPILOGUE = f'    switch ({EPILOGUE_DETAIL}::epilogue(s,0xff048u)) {{\n'
SPAN = re.compile(
    rf'^Lff03f:[\s\S]*?(?=^(?:{JOIN}:|{re.escape(EPILOGUE)}|'
    r'[^\n]*instruction(?:_literal)?\(0xff048u\);))', re.M,
)
RAW_PIN = 'c56a3173139fe2e47985ceda9722901d7735bf2acc961b3e579372674343bada'
PREPARED_PIN = '68360a53cfc644d2484900955f714c5e6a021c804cb6d226cba415321123bd3b'
CHILD_PIN = 'd4f7112ccbdf574874ee841581b3ef64021e5eae9f54716d9dc21b2fba67295d'
SITES = ('ff03f', 'ff043')


def bound(reference):
    if digest(reference) != PREPARED_PIN or tuple(CALLBACK.findall(reference)) != SITES:
        raise ValueError('Prepared projectile post-collision mark changed')
    _, call = reference.removeprefix('Lff03f: ').splitlines(keepends=True)
    mark = f's.instruction_literal(0xff03fu); {DETAIL}::mark_object(s);\n'
    call = f'{RESUME}: '+call.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,', 1)
    return (
        'Lff03f:\n'
        f'    switch ({DETAIL}::run(s, [&] {{ run_baba0(s); }})) {{\n'
        '    case 0: break;\n'
        f'    case 0xff043u: goto {RESUME};\n'
        f'    case 0xff048u: goto {JOIN};\n'
        '    default: throw std::logic_error("Unexpected projectile post-collision mark continuation");\n'
        '    }\n' + mark + call
    )


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, []
    raw = function(canonical, 'run_fdeb0')
    owner = function(prepared, 'run_fdeb0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    ingress = 'if(s.services.instruction){s.services.instruction(0xff02fu);} if(s.flags.zf)goto Lff03f;'
    predecessor = 's.push(0xff03au,0xff03fu);run_c0f60(s);\n'
    if (not original or not current or digest(original[0]) != RAW_PIN or
            digest(function(canonical, 'run_baba0')) != CHILD_PIN or raw.count(SCOPE) != 1 or
            owner.count(SCOPE) != 1 or prepared.count(owner) != 1 or raw.count(ingress) != 1 or
            raw.count('goto Lff03f;') != 1 or not raw[:original.start()].endswith(predecessor)):
        raise ValueError('Original projectile post-collision mark owner or edge changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original[0])
    replacement = bound(reference)
    if current[0] == replacement and prepared.count(INCLUDE) == owner.count(f'{JOIN}:\n') == 1:
        return prepared, [ENTRY]
    if (current[0] != reference or INCLUDE in prepared or f'{JOIN}:' in owner or
            not owner[current.end():].startswith(EPILOGUE)):
        raise ValueError('Expected the original mark before the registered FF048 epilogue')
    body = owner[:current.start()] + replacement + f'{JOIN}:\n' + owner[current.end():]
    return INCLUDE + prepared.replace(owner, body, 1), [ENTRY]
