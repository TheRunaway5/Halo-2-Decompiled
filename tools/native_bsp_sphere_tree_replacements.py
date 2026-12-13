"""Authenticate the complete shared-layout 3D sphere traversal owners."""

from native_bsp_contact_visit_replacements import CALLBACK, digest, occurrence, owner_body


INCLUDE = '#include "physics/runtime/native_bsp_contact_tree.hpp"\n'
OWNERS = {
    'source_run_physics_live_support_tu15': ('tu15','WorldState','1e6150','1e64d0',
        '5799ce713f0eb0771f11bc2d7359cfd1fc717e18298416b6bc30ddc0d63202d4'),
    'source_run_death_startup_bodies_1_1': ('map_pack','State','1e1890','1e1c10',
        '9b91eda1e148a63d09e4d4590328374235eafb85b45bfc1e29ed6353da3bc28c'),
}


def install(canonical, prepared, children, *, literal):
    names=[name for name in OWNERS if f'void {name}(' in canonical]
    if len(names)!=1 or INCLUDE in prepared:
        raise ValueError('Expected one configured BSP 3D traversal owner')
    name,=names
    image,state,entry,child,pin=OWNERS[name]
    raw=owner_body(canonical,entry,state)
    current=owner_body(prepared,entry,state)
    if digest(raw)!=pin or len(CALLBACK.findall(raw))!=260 or (literal and image=='map_pack'):
        raise ValueError(f'{entry} canonical BSP 3D traversal body or image changed')
    expected=raw
    if literal:
        from specialize_native_operands import group_literal_stack_pops
        expected=CALLBACK.sub(r's.instruction_literal(\1);',raw)
        expected,_=group_literal_stack_pops(expected)
    if current!=expected:
        raise ValueError(f'{entry} prepared BSP 3D traversal body changed')
    if raw.count(f'run_{entry}(s);')!=3 or raw.count(f'run_{child}(s);')!=1:
        raise ValueError(f'{entry} BSP 3D traversal direct children changed')
    receipt=children.get(child)
    if not receipt or receipt['image']!=image or receipt['observation_sites']!=52 or receipt['reference_body_retained']:
        raise ValueError(f'{entry} BSP projected-tree child is absent from native preparation')
    for output in (canonical,prepared):
        public=occurrence(output,rf'^void {name}\(.*?^}}',name)
        dispatch=occurrence(output,rf'^static void dispatch\({state} &s,[^\n]+\{{[^\n]+','BSP 3D traversal dispatcher')
        if public.count(f'case 0x{entry}u:run_{entry}(s);break;')!=1:
            raise ValueError(f'{entry} public BSP 3D traversal route changed')
        route=(f'case 0x{entry}u:run_{entry}(s);return;' if image=='tu15' else
              f'if(target==0x{entry}u){{run_{entry}(s);return;}}')
        if dispatch.count(route)!=1:
            raise ValueError(f'{entry} internal BSP 3D traversal route changed')
    tag='true' if literal else 'false'
    opening=current[:current.index('{')+1]
    wrapper=(f'{opening}\n'
             f'    halo2::native_bsp_contact_visit_detail::visit_sphere_tree<{tag},\n'
             f'        halo2::native_bsp_contact_visit_detail::{image}>(s,\n'
             f'        [](auto &active) {{ run_{child}(active); }});\n'
             '}')
    return INCLUDE+prepared.replace(current,wrapper,1), {entry:dict(
        image=image,owner=name,child=child,original_body_sha256=pin,
        observation_sites=260,literal_callbacks=literal,reference_body_retained=False)}
