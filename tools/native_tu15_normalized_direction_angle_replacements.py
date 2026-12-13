"""Bind the two complete TU1.5 normalized direction angle providers."""

from native_bsp_contact_visit_replacements import CALLBACK, digest, owner_body
from native_model_marker_lookup_replacements import function


ENTRY = '11f910'
INCLUDE = '#include "physics/runtime/native_tu15_normalized_direction_angle.hpp"\n'
LIVE = 'source_run_physics_live_support_tu15'
WORLD = 'source_run_map_world_support_tu15'
OWNERS = {
    LIVE: '387cd540e9770e6645dfdbe802851123f916a45aa80abb2bd6edd3595a62e94b',
    WORLD: 'f5c6e2ba41d554cce2117a5fd37bfc0bde55cafb9b571ccec9d4ca75e3487d0e',
}
CRT = {'11f981':'11f986','11f9a2':'11f9a7'}
CALLS = {LIVE:{'cb633':'cb638','cb651':'cb656','180c72':'180c77'},WORLD:{'180c72':'180c77'}}


def literal_address(address, selected):
    return f'selected(0x{address}u,s.image)' if selected else f'0x{address}u'


def install(canonical, prepared, *, literal):
    from specialize_native_operands import CALL, CASE, MAPPING, group_literal_stack_pops

    owner, = (name for name in OWNERS if f'void {name}(' in canonical)
    live = owner == LIVE
    original = owner_body(canonical,ENTRY,'WorldState')
    current = owner_body(prepared,ENTRY,'WorldState')
    if digest(original) != OWNERS[owner] or len(CALLBACK.findall(original)) != 50:
        raise ValueError(f'Canonical normalized direction angle changed in {owner}')
    expected = original
    if not live:
        mapping, = MAPPING.finditer(canonical)
        selected = dict(CASE.findall(mapping['cases']))
        addresses = {operand for operand,_ in CALL.findall(original)} | {'0x11f910','0x180c77'}
        if any(selected.get(address) != address for address in addresses):
            raise ValueError('MapWorldSupport normalized direction operand shares a remapped address')
        if literal:
            expected = CALL.sub(lambda match: f'{match[1]}u',expected)
    if literal:
        expected = CALLBACK.sub(r's.instruction_literal(\1);',expected)
        if live:
            expected,_ = group_literal_stack_pops(expected)
    if expected != current or INCLUDE in prepared:
        raise ValueError(f'Prepared normalized direction angle changed in {owner}: {digest(current)}')

    for text,body,is_prepared in ((canonical,original,False),(prepared,current,True)):
        remap = not live and not (is_prepared and literal)
        dispatch = function(text,'dispatch')
        public = function(text,owner)
        route = (f'case 0x{ENTRY}u:run_{ENTRY}(s);return;' if live else
                 f'if(target=={literal_address(ENTRY,remap)}){{run_{ENTRY}(s);return;}}')
        if (dispatch.count(route) != 1 or public.count(f'case 0x{ENTRY}u:run_{ENTRY}(s);break;') != 1 or
                'constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;' not in public):
            raise ValueError(f'Normalized direction angle owner route changed in {owner}')
        if live:
            if dispatch.count('case 0x32ccd8u:run_32ccd8(s);return;') != 1:
                raise ValueError('LiveSupport lost the local CRT arccosine owner')
        elif ('0x32ccd8u' in dispatch or 's.required(site,target,tail);' not in dispatch):
            raise ValueError('MapWorldSupport arccosine target no longer reaches the required owner')
        for site,resume in CRT.items():
            push = f's.push(0x{site}u,{literal_address(resume,remap)});'
            child = (push+'run_32ccd8(s);' if live else
                     f'const auto target={literal_address("32ccd8",remap)};'+push+f'dispatch(s,target,0x{site}u,false);')
            if body.count(child) != 1:
                raise ValueError(f'{owner} arccosine call changed at {site}')
        for site,resume in CALLS[owner].items():
            if site == '180c72' and is_prepared and 'native_bsp_surface_scan::run<' in text:
                call = 'case 0x11f910u: run_11f910(v); return;'
            else:
                call = f's.push(0x{site}u,{literal_address(resume,remap)});run_11f910(s);'
            if text.count(call) != 1:
                raise ValueError(f'{owner} normalized direction angle caller changed at {site}')

    tag,signature = str(literal).lower(),current.split('\n',1)[0]
    child = ('[](auto &active, auto, auto) { run_32ccd8(active); }' if live else
             '[](auto &active, auto target, auto site) { dispatch(active,target,site,false); }')
    wrapper = (f'{signature}\n'
               f'    halo2::native_normalized_direction_angle::run<{tag}>(s,\n'
               f'        {child});\n'
               '}')
    return INCLUDE+prepared.replace(current,wrapper,1), {ENTRY:dict(
        owner=owner,original_body_sha256=OWNERS[owner],observation_sites=50,literal_callbacks=literal,
        child='32ccd8',child_route='local' if live else 'required',child_sites=CRT,
        source_callers=CALLS[owner],reference_body_retained=False)}
