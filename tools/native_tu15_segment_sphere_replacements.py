"""Bind both TU1.5 segment–sphere copies to the shared observed kernel."""

import re

from native_bsp_contact_visit_replacements import CALLBACK, digest, owner_body
from native_collision_ray_child_observed_replacements import OBSERVED_SPHERE
from native_mappack_segment_sphere_replacements import INCLUDE
from native_model_marker_lookup_replacements import function


ENTRY = '120fa0'
LIVE = 'source_run_physics_live_support_tu15'
AI = 'source_run_ai_frame_tu15'
NORMALIZED = '59747b6502f375e38a174ff998b58af9fe6939077ef7cc8f2fd0ac1f82079451'
CANONICAL = {LIVE:NORMALIZED, AI:'bb2af8e4d92a651b827d620099da1f6298039065d568276c2bd2c1a361b335e4'}
CALLS = {
    LIVE: {'16c05c':'16c061','16c3f3':'16c3f8','16cb9a':'16cb9f','180f17':'180f1c','18123d':'181242','1e6723':'1e6728'},
    AI: {'16c05c':'16c061','16cb9a':'16cb9f','1d103b':'1d1040'},
}
SELECTED = re.compile(r'selected\((0x[0-9a-f]+u),s\.image\)')


def install(canonical, prepared, owner, *, literal):
    original=owner_body(canonical,ENTRY,'WorldState')
    current=owner_body(prepared,ENTRY,'WorldState')
    if owner not in CANONICAL or digest(original)!=CANONICAL[owner]:
        raise ValueError('Canonical TU1.5 segment–sphere body or owner changed')
    if len(CALLBACK.findall(original))!=76 or digest(SELECTED.sub(r'\1',original))!=NORMALIZED:
        raise ValueError('TU1.5 segment–sphere original PC or operand coverage changed')
    if owner==AI:
        resolver=function(canonical,'selected')
        mapping=dict(re.findall(r'case (0x[0-9a-f]+u):return (0x[0-9a-f]+u);',resolver))
        if any(mapping.get(value)!=value for value in (*SELECTED.findall(original),'0x120fa0u')):
            raise ValueError('TU1.5 segment–sphere operand remapped in AI frame')
    expected=original
    if literal:
        from specialize_native_operands import group_literal_stack_pops
        expected=CALLBACK.sub(r's.instruction_literal(\1);',SELECTED.sub(r'\1',original))
        expected,_=group_literal_stack_pops(expected)
    if owner==LIVE and literal:
        if prepared.count(INCLUDE)!=1 or current.count(OBSERVED_SPHERE)!=1:
            raise ValueError('Selected LiveSupport segment–sphere observed prefix changed')
        expected=expected.replace('    if(halo2::native_segment_sphere_detail::bridge(s))return;\n',
            '    if(halo2::native_segment_sphere_detail::bridge(s))return;\n'+OBSERVED_SPHERE,1)
    elif INCLUDE in prepared:
        raise ValueError('Duplicate TU1.5 segment–sphere observed binding')
    if current!=expected:
        raise ValueError(f'Prepared TU1.5 segment–sphere body changed in {owner}: {digest(current)}')
    for text,selected,is_prepared in ((canonical,False,False),(prepared,literal,True)):
        public=function(text,owner)
        dispatch=function(text,'dispatch')
        route=(f'case 0x{ENTRY}u:run_{ENTRY}(s);return;' if owner==LIVE else
               f'if(target==0x{ENTRY}u){{run_{ENTRY}(s);return;}}' if selected else
               f'if(target==selected(0x{ENTRY}u,s.image)){{run_{ENTRY}(s);return;}}')
        if (public.count(f'case 0x{ENTRY}u:run_{ENTRY}(s);break;')!=1 or dispatch.count(route)!=1 or
                'constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;' not in public):
            raise ValueError('Public or private TU1.5 segment–sphere dispatch changed')
        for call,resume in CALLS[owner].items():
            if call=='1e6723' and is_prepared and 'native_bsp_contact_visit_detail::visit<' in text:
                if text.count('[](auto &active, auto, auto) { run_120fa0(active); }')!=1:
                    raise ValueError('TU1.5 sphere visit adapter lost its direct segment route')
                continue
            if owner==AI and selected and call=='16cb9a':
                from native_ai_frame_collision_ray_object_bounds_replacements import DETAIL, NATIVE_SHIFT
                anchor=f'{DETAIL}::test_object_bounds(s, [](auto &v) {{ run_120fa0(v); }})'
                fallback=f'else {{ s.push(0x{call}u,0x{resume}u); }}run_120fa0(s);'
                if text.count(anchor)!=1 or text.count(fallback)!=1 or NATIVE_SHIFT not in text:
                    raise ValueError('TU1.5 AI object-bounds segment route changed')
                continue
            resume=f'selected(0x{resume}u,s.image)' if owner==AI and not selected else f'0x{resume}u'
            if text.count(f's.push(0x{call}u,{resume});run_{ENTRY}(s);')!=1:
                raise ValueError(f'TU1.5 segment–sphere original call changed at {call}')
    header=current.split('\n',1)[0]
    tag='true' if literal else 'false'
    body=(f'{header}\n'
          '    halo2::native_tu15_observed_segment_sphere::test<\n'
          f'        halo2::native_tu15_observed_segment_sphere::title_entry, {tag}>(s);\n'
          '}')
    return ('' if INCLUDE in prepared else INCLUDE)+prepared.replace(current,body,1),{ENTRY:dict(
        owner=owner,image='tu15',original_body_sha256=CANONICAL[owner],observation_sites=76,
        literal_callbacks=literal,reference_body_retained=False,internal_callers=CALLS[owner])}
