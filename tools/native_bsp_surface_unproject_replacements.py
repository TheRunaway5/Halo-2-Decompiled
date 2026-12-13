"""Bind plane-point reconstruction in its two TU1.5 providers."""

from native_bsp_contact_visit_replacements import CALLBACK, digest, owner_body
from native_model_marker_lookup_replacements import function


ENTRY = '123150'
CALLER = '180c10'
INCLUDE = '#include "physics/runtime/native_bsp_surface_unproject.hpp"\n'
OWNERS = {
    'source_run_physics_live_support_tu15': 'f495e60fd658e4885682f5fb196951719ea2ce599ebb12cd53b646ec1fa51790',
    'source_run_map_world_support_tu15': 'f62266996728550937785c706dfca7a3b32ac7c6f378531849828179a4db10ff',
}


def install(canonical, prepared, *, literal):
    from specialize_native_operands import CALL, CASE, MAPPING, group_literal_stack_pops

    owner, = (name for name in OWNERS if f'void {name}(' in canonical)
    live = owner == 'source_run_physics_live_support_tu15'
    original = owner_body(canonical, ENTRY, 'WorldState')
    current = owner_body(prepared, ENTRY, 'WorldState')
    if digest(original) != OWNERS[owner] or len(CALLBACK.findall(original)) != 36:
        raise ValueError(f'Canonical surface unprojection changed in {owner}')

    expected = original
    if not live:
        mapping, = MAPPING.finditer(canonical)
        operands = dict(CASE.findall(mapping['cases']))
        needed = {site for site, _ in CALL.findall(original)} | {'0x123150', '0x1810e8'}
        if any(operands.get(site) != site for site in needed):
            raise ValueError(f'Surface unprojection operands remapped in {owner}')
        if literal:
            expected = CALL.sub(lambda match: f'{match[1]}u', expected)
    if literal:
        expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
        if live:
            expected, _ = group_literal_stack_pops(expected)
    if current != expected or INCLUDE in prepared:
        raise ValueError(f'Prepared surface unprojection changed in {owner}: {digest(current)}')

    for source, selected in ((canonical, False), (prepared, literal)):
        public = function(source, owner)
        private = function(source, 'dispatch')
        caller = owner_body(source, CALLER, 'WorldState')
        target = '0x123150u' if live or selected else 'selected(0x123150u,s.image)'
        resume = '0x1810e8u' if live or selected else 'selected(0x1810e8u,s.image)'
        callback = ('s.instruction_literal(0x1810e3u);' if selected else
                    'if(s.services.instruction){s.services.instruction(0x1810e3u);}')
        route = f'case {target}:run_{ENTRY}(s);return;' if live else f'if(target=={target}){{run_{ENTRY}(s);return;}}'
        if ('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;' not in public or
                public.count(f'case 0x{ENTRY}u:run_{ENTRY}(s);break;') != 1 or
                private.count(route) != 1 or source.count(f'run_{ENTRY}(s);') != 3 or
                caller.count(f'{callback} s.push(0x1810e3u,{resume});run_{ENTRY}(s);') != 1):
            raise ValueError(f'Surface unprojection route changed in {owner}')

    tag = 'true' if literal else 'false'
    wrapper = (current.split('\n', 1)[0] + '\n'
               f'    halo2::native_bsp_surface_unproject::run<{tag}>(s);\n}}')
    return INCLUDE + prepared.replace(current, wrapper, 1), {
        ENTRY: dict(owner=owner, original_body_sha256=digest(original), observation_sites=36,
                    literal_callbacks=literal, reference_body_retained=False,
                    caller=CALLER, caller_site='1810e3')
    }
