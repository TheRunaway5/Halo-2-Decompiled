"""Bind the observed surface-contact scan in its two TU1.5 providers."""

import re

from native_bsp_contact_visit_replacements import CALLBACK, digest, owner_body
from native_model_marker_lookup_replacements import function


ENTRY = '180c10'
CALLER = '182bb0'
CALL_SITES = ('182c4f', '1839a2')
INCLUDE = '#include "physics/runtime/native_bsp_surface_scan.hpp"\n'
OWNERS = {
    'source_run_physics_live_support_tu15': 'bc53bdd5117ea29ee798d6a8b30aee4eb42c7e03c765f1e8eef1b6940004bf60',
    'source_run_map_world_support_tu15': '8e10961e6448b65ad8d2b2cc2bf38b6299f087a769e5185923c2cb8336ea39c4',
}
CHILD_SITES = {
    '180c64': '14ce30', '180c72': '11f910', '180cab': '180790', '180e78': '2439e0',
    '180f17': '120fa0', '1810e3': '123150', '18123d': '120fa0',
}


def install(canonical, prepared, *, literal):
    from specialize_native_operands import CALL, CASE, MAPPING, group_literal_stack_pops

    owner, = (name for name in OWNERS if f'void {name}(' in canonical)
    live = owner == 'source_run_physics_live_support_tu15'
    raw = owner_body(canonical, ENTRY, 'WorldState')
    current = owner_body(prepared, ENTRY, 'WorldState')
    raw_caller = owner_body(canonical, CALLER, 'WorldState')
    current_caller = owner_body(prepared, CALLER, 'WorldState')
    if digest(raw) != OWNERS[owner] or len(CALLBACK.findall(raw)) != 431:
        raise ValueError(f'Canonical surface scan changed in {owner}')

    expected = raw
    if not live:
        mapping, = MAPPING.finditer(canonical)
        selected = dict(CASE.findall(mapping['cases']))
        operands = {operand for operand, _ in CALL.findall(raw)}
        operands.add(f'0x{ENTRY}')
        operands.update(f'0x{int(site, 16)+5:x}' for site in CALL_SITES)
        if any(operand != selected.get(operand) for operand in operands):
            raise ValueError(f'Surface scan operands remapped in {owner}')
        if literal:
            expected = CALL.sub(lambda match: f'{match[1]}u', expected)
    if literal:
        expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
        if live:
            expected, _ = group_literal_stack_pops(expected)
    if current != expected or INCLUDE in prepared:
        raise ValueError(f'Prepared surface scan changed in {owner}: {digest(current)}')

    for source, caller, selected_callbacks in ((canonical, raw_caller, False), (prepared, current_caller, literal)):
        public = function(source, owner)
        dispatch = function(source, 'dispatch')
        if ('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;' not in public or
                public.count(f'case 0x{ENTRY}u:run_{ENTRY}(s);break;') != 1):
            raise ValueError(f'Surface scan public image or route changed in {owner}')
        if live:
            internal = f'case 0x{ENTRY}u:run_{ENTRY}(s);return;'
        else:
            target = f'0x{ENTRY}u' if selected_callbacks else f'selected(0x{ENTRY}u,s.image)'
            internal = f'if(target=={target}){{run_{ENTRY}(s);return;}}'
        if dispatch.count(internal) != 1 or source.count(f'run_{ENTRY}(s);') != 4:
            raise ValueError(f'Surface scan dispatch or caller count changed in {owner}')
        for addr in CALL_SITES:
            site, returned = f'0x{addr}u', f'0x{int(addr, 16)+5:x}u'
            callback = f's.instruction_literal({site});' if selected_callbacks else \
                f'if(s.services.instruction){{s.services.instruction({site});}}'
            if not live and not selected_callbacks:
                returned = f'selected({returned},s.image)'
            if caller.count(f'{callback} s.push({site},{returned});run_{ENTRY}(s);') != 1:
                raise ValueError(f'Surface scan caller frame changed in {owner} at {addr}')

    tag = 'true' if literal else 'false'
    direct = tuple(dict.fromkeys(CHILD_SITES.values()))
    if not live:
        direct = tuple(child for child in direct if child not in ('14ce30', '120fa0'))
    routes = ''.join(f'                case 0x{child}u: run_{child}(v); return;\n' for child in direct)
    fallback = ('throw std::runtime_error("Unexpected LiveSupport surface scan child");' if live else
                'dispatch(v, target, site, false); return;')
    wrapper = (current.split('\n', 1)[0] + '\n'
        f'    halo2::native_bsp_surface_scan::run<{tag}>(s,\n'
        '        [](auto &v, std::uint32_t target, std::uint32_t site) {\n'
        '            switch (target) {\n' + routes +
        f'                default: {fallback}\n'
        '            }\n'
        '        });\n'
        '}')
    return INCLUDE + prepared.replace(current, wrapper, 1), {
        ENTRY: dict(owner=owner, original_body_sha256=digest(raw), observation_sites=431,
                    literal_callbacks=literal, reference_body_retained=False,
                    caller=CALLER, caller_sites=CALL_SITES, child_sites=CHILD_SITES)
    }
