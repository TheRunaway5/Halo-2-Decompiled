"""Authenticate and bind both outer BSP sphere contact query owners."""

from native_bsp_contact_visit_replacements import CALLBACK, digest, occurrence, owner_body
from native_bsp_sphere_tree_replacements import OWNERS as TREE_OWNERS


INCLUDE = '#include "physics/runtime/native_bsp_contact_query.hpp"\n'
QUERIES = {
    'tu15': ('1e60c0','cb773ef7436dc99e6f091d15e034ccca527b962a6fa5688de44928aeabe3e418'),
    'map_pack': ('1e1800','41153852cd203de6be3a2645b90234a55d2cb6ae392d662d6a07391e76fe8301'),
}


def install(canonical, prepared, tree, *, literal):
    configured = [name for name in TREE_OWNERS if f'void {name}(' in canonical]
    if len(configured) != 1 or INCLUDE in prepared:
        raise ValueError('Expected one configured BSP sphere contact query owner')
    owner, = configured
    image,state,child,_,_ = TREE_OWNERS[owner]
    entry,pin = QUERIES[image]
    original = owner_body(canonical,entry,state)
    body = owner_body(prepared,entry,state)
    if digest(original) != pin or len(CALLBACK.findall(original)) != 35:
        raise ValueError(f'{entry} canonical BSP sphere contact query changed')
    expected = original
    if literal:
        from specialize_native_operands import group_literal_stack_pops
        expected = CALLBACK.sub(r's.instruction_literal(\1);',expected)
        expected,_ = group_literal_stack_pops(expected)
    if body != expected:
        raise ValueError(f'{entry} prepared BSP sphere contact query changed')
    if original.count(f'run_{child}(s);') != 1:
        raise ValueError(f'{entry} original BSP sphere traversal route changed')
    receipt = tree.get(child)
    if not receipt or receipt['image'] != image or receipt['observation_sites'] != 260 or receipt['reference_body_retained']:
        raise ValueError(f'{entry} native BSP sphere traversal child is absent')
    for source in (canonical,prepared):
        public = occurrence(source,rf'^void {owner}\(.*?^}}',owner)
        dispatch = occurrence(source,rf'^static void dispatch\({state} &s,[^\n]+\{{[^\n]+','BSP sphere query dispatcher')
        route = (f'case 0x{entry}u:run_{entry}(s);return;' if image == 'tu15' else
                 f'if(target==0x{entry}u){{run_{entry}(s);return;}}')
        if public.count(f'case 0x{entry}u:run_{entry}(s);break;') != 1 or dispatch.count(route) != 1:
            raise ValueError(f'{entry} public or internal BSP sphere contact query route changed')
    tag = 'true' if literal else 'false'
    signature = body.split('\n',1)[0]
    wrapper = (f'{signature}\n'
               f'    halo2::native_bsp_contact_visit_detail::query_sphere_contacts<{tag},\n'
               f'        halo2::native_bsp_contact_visit_detail::{image}>(s,\n'
               f'        [](auto &active) {{ run_{child}(active); }});\n'
               '}')
    return INCLUDE+prepared.replace(body,wrapper,1), {entry:dict(
        owner=owner,image=image,child=child,original_body_sha256=pin,observation_sites=35,
        literal_callbacks=literal,reference_body_retained=False)}
