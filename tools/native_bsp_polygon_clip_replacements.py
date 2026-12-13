"""Bind the signed 2D half-plane clip in both TU1.5 providers."""

from native_bsp_contact_visit_replacements import CALLBACK, digest, owner_body
from native_model_marker_lookup_replacements import function


ENTRY = '2439e0'
CALLER = '180c10'
INCLUDE = '#include "physics/runtime/native_bsp_polygon_clip.hpp"\n'
OWNERS = {
    'source_run_physics_live_support_tu15': '4928650a190e091099ab5ae201be2e644cbcfd50a9e0516f8240721ba8c9e909',
    'source_run_map_world_support_tu15': '59dfb20ea887f1d211f783c56ed00cd29e43ad85cee24f61ab581586d2db49d7',
}
REPEAT_SITES = ('243a21', '243a28', '243d18', '243d1f', '243d51')


def install(canonical, prepared, *, literal):
    from specialize_native_operands import CALL, CASE, MAPPING, group_literal_stack_pops

    owner, = (name for name in OWNERS if f'void {name}(' in canonical)
    live = owner == 'source_run_physics_live_support_tu15'
    original = owner_body(canonical, ENTRY, 'WorldState')
    current = owner_body(prepared, ENTRY, 'WorldState')
    if digest(original) != OWNERS[owner] or len(CALLBACK.findall(original)) != 286:
        raise ValueError(f'Canonical polygon clip changed in {owner}')
    for site in REPEAT_SITES:
        if original.count(f'if(s.services.instruction)s.services.instruction(0x{site}u);') != 1:
            raise ValueError(f'Original repeat observation changed in {owner} at {site}')

    expected = original
    if not live:
        mapping, = MAPPING.finditer(canonical)
        operands = dict(CASE.findall(mapping['cases']))
        sites = {site for site, _ in CALL.findall(original)} | {'0x2439e0', '0x180e7d'}
        if any(operands.get(site) != site for site in sites):
            raise ValueError(f'Polygon clip operands remapped in {owner}')
        if literal:
            expected = CALL.sub(lambda match: f'{match[1]}u', expected)
    if literal:
        expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
        if live:
            expected, _ = group_literal_stack_pops(expected)
    if current != expected or INCLUDE in prepared:
        raise ValueError(f'Prepared polygon clip changed in {owner}: {digest(current)}')

    for source, selected in ((canonical, False), (prepared, literal)):
        public = function(source, owner)
        private = function(source, 'dispatch')
        caller = owner_body(source, CALLER, 'WorldState')
        target = '0x2439e0u' if live or selected else 'selected(0x2439e0u,s.image)'
        resume = '0x180e7du' if live or selected else 'selected(0x180e7du,s.image)'
        callback = ('s.instruction_literal(0x180e78u);' if selected else
                    'if(s.services.instruction){s.services.instruction(0x180e78u);}')
        dispatched = (f'case {target}:run_{ENTRY}(s);return;' if live else
                      f'if(target=={target}){{run_{ENTRY}(s);return;}}')
        if ('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;' not in public or
                public.count(f'case 0x{ENTRY}u:run_{ENTRY}(s);break;') != 1 or
                private.count(dispatched) != 1 or source.count(f'run_{ENTRY}(s);') != 3 or
                caller.count(f'{callback} s.push(0x180e78u,{resume});run_{ENTRY}(s);') != 1):
            raise ValueError(f'Polygon clip caller changed in {owner}')

    tag = 'true' if literal else 'false'
    wrapper = (
        current.split('\n', 1)[0] + '\n'
        f'    halo2::native_bsp_polygon_clip::run<{tag}>(s,\n'
        '        [](auto &v, std::uint32_t target, std::uint32_t site) {\n'
        '            dispatch(v, target, site, false);\n'
        '        });\n'
        '}')
    return INCLUDE + prepared.replace(current, wrapper, 1), {
        ENTRY: dict(owner=owner, original_body_sha256=digest(original), observation_sites=286,
                    repeat_sites=REPEAT_SITES, literal_callbacks=literal, reference_body_retained=False,
                    caller=CALLER, caller_site='180e78', child={'2439eb': '32a660'})
    }
