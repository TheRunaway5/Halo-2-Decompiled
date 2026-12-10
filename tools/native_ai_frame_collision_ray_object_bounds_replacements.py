"""Bind the AI Frame object-bounds decision before its object-shape phase."""

import re

from native_ai_frame_collision_ray_opening_replacements import (
    CANONICAL, IMAGE, INCLUDE, MAP_CASE, OWNER, PUBLIC_IMAGE, PUSH, SELECTION,
    digest, function, prepared,
)
from native_collision_ray_object_shape_replacements import INGRESS as SHAPE
from native_projectile_timer_fdf59_replacements import CALLBACK


ENTRY = '16cb3d'
ORIGINAL = 'c0e370ed15020e2d9069b35144d8951cf2765939f58b2972bfbc648a9d2b6a8b'
PREPARED = 'cc8dbcad84fcdc11e1692b306867bed8592cf45253658b55a24b269b917322d8'
CHILD = 'bb2af8e4d92a651b827d620099da1f6298039065d568276c2bd2c1a361b335e4'
CHILD_PREPARED = 'dc44859db2ae0e2dd5742d7504872a9ed7c17951a0fc07aef07830219c177590'
CALL = ('16cb9a','120fa0','16cb9f')
LABEL = 'L16cb3d'
RAW = re.compile(r'^L16cb3d:[\s\S]*?(?=^if\(s\.services\.instruction\)\{s\.services\.instruction\(0x16cbb7u\);\})', re.M)
SPAN = re.compile(r'^L16cb3d:[\s\S]*?(?=^'+SHAPE+r':)', re.M)
DETAIL = 'halo2::native_tu15_observed_collision_ray_entry'
OLD_SHIFT = 's.set(2,s.flags.shift(s.reg(2,4,0),s.reg(1,1,0),4),4,0);'
NATIVE_SHIFT = f's.set(2,{DETAIL}::shift_object_category(s.flags,s.reg(2,4,0),s.reg(1,1,0)),4,0);'
HOOK = (f'{LABEL}:\n'
        f'    if ({IMAGE} && !s.active_mmx &&\n'
        '        !halo2::native_collision_ray_detail::reference_mode() &&\n'
        '        !halo2::native_collision_ray_detail::bypass()) {\n'
        f'        using {DETAIL}::ObjectBounds;\n'
        f'        switch ({DETAIL}::test_object_bounds(s, [](auto &v) {{ run_120fa0(v); }})) {{\n'
        '        case ObjectBounds::visited: goto L16cc07;\n'
        '        case ObjectBounds::filtered: goto L16cbf2;\n'
        '        case ObjectBounds::missed: goto L16cbef;\n'
        f'        case ObjectBounds::test_shape: goto {SHAPE};\n'
        '        }\n'
        '    }\n')


def authenticate(canonical):
    owner = function(canonical, 'run_' + OWNER)
    span = RAW.search(owner)
    child = function(canonical, 'run_' + CALL[1])
    if (digest(owner) != CANONICAL or not span or digest(span[0]) != ORIGINAL or not PUBLIC_IMAGE.search(canonical) or
            digest(child) != CHILD or digest(prepared(child)) != CHILD_PREPARED):
        raise ValueError('Canonical AI Frame object bounds or its local sphere child changed')
    selected = dict(MAP_CASE.findall(function(canonical, 'selected')))
    if any(selected.get(key) != key for key in SELECTION.findall(span[0] + child)):
        raise ValueError('AI Frame object bounds or sphere child operand selection changed')
    return prepared(span[0])


def bound_stage(reference):
    site, child, after = CALL
    if (digest(reference) != PREPARED or len(CALLBACK.findall(reference)) != 33 or reference.count(OLD_SHIFT) != 1 or
            reference.count(f's.push(0x{site}u,0x{after}u);run_{child}(s);') != 1):
        raise ValueError('Prepared AI Frame object bounds or actual call edge changed')
    fallback = reference.removeprefix(f'{LABEL}: ')
    fallback = fallback.replace(OLD_SHIFT, f'if ({IMAGE}) {{ {NATIVE_SHIFT} }} else {{ {OLD_SHIFT} }}', 1)

    def rollback_push(match):
        return (f'if ({IMAGE}) {{ halo2::native_two_bone_solve::push_word(s,{match[1]}); }} '
                f'else {{ {match[0]} }}')

    rollback,count = PUSH.subn(rollback_push, fallback)
    if count != 2:
        raise ValueError('Prepared AI Frame object bounds push count changed')
    return HOOK + rollback


def install(canonical, output):
    reference = authenticate(canonical)
    bound = bound_stage(reference)
    owner = function(output, 'run_' + OWNER)
    span = SPAN.search(owner)
    if (not span or output.count(owner) != 1 or output.count(INCLUDE) != 1 or
            digest(function(output, 'run_' + CALL[1])) != CHILD_PREPARED or
            any(owner.count(f'\n{label}:') != 1 for label in (SHAPE,'L16cc07','L16cbf2','L16cbef'))):
        raise ValueError('Prepared AI Frame object bounds lost an original join or its local sphere child')
    if span[0] == bound:
        return output, [ENTRY]
    if span[0] != reference:
        raise ValueError('Prepared AI Frame object bounds changed')
    new_owner = owner[:span.start()] + bound + owner[span.end():]
    return output.replace(owner, new_owner, 1), [ENTRY]
