"""Bind the authenticated wheel seams around original child handoffs."""

from native_vehicle_wheel_offset_20e414_replacements import OWNER, digest


INCLUDE = '#include "physics/vehicles/native_tu15_vehicle_explicit_calls.hpp"\n'
DETAIL = 'halo2::native_vehicle_explicit_calls_detail'
MATCH_CALL = (0x20b24c,0x22c5b0,0x230eb0)
DESCRIPTOR_CALLS = ((0x20b0f8,0x229a90,0x22e390),(0x20b17f,0x22b5a0,0x22fea0))
CALLS = (
    (0x209dbe,0x184250,0x185670), (0x209f8d,0x17e370,0x17f790),
    (0x20a178,0x183c50,0x185070), (0x20a2d2,0x20b470,0x20fd70),
    (0x20ad4c,0x20b2b0,0x20fbb0), (0x20ad85,0x20b2b0,0x20fbb0),
    (0x20adca,0x20b3b0,0x20fcb0),
    *DESCRIPTOR_CALLS,
    MATCH_CALL,
)
ATOMIC_CALL_SITES = {site for site,_,_ in (*DESCRIPTOR_CALLS,MATCH_CALL)}
IMAGE_DELTA = 0x4900
ENTRIES = [f'{site+IMAGE_DELTA:x}' for site,_,_ in CALLS] + ['20ea2c']
RELOAD = ('s.instruction_literal(0x20a12cu); s.set(6,r(s.memory,(0x50u+s.gp[4]),4),4,0);\n'
          's.instruction_literal(0x20a130u); s.set(3,s.flags.logic((s.reg(3,4,0))^(s.reg(3,4,0)),4),4,0);')


def prepared_call(site, old_target, target, *, atomic=False):
    call = f'0x{site:x}u'
    predicate = 's.image==SourcePhysicsContactImage::MapPack11'
    resume = f'({predicate}?0x{site+5:x}u:0x{site+5+IMAGE_DELTA:x}u)'
    push = (f'halo2::native_two_bone_solve::push_word(s,{call},{resume});' if atomic
            else f's.push({call},{resume});')
    return (f's.instruction_literal({call}); {{const auto target=({predicate}?0x{old_target:x}u:0x{target:x}u);'
            f'{push}dispatch(s,target,{call},false);}}')


def bound_call(site, old_target, target):
    fallback = prepared_call(site,old_target,target,atomic=site in ATOMIC_CALL_SITES)
    return (f'if (!{DETAIL}::call<0x{site:x}u>(s,0x{target:x}u,'
            '[](auto &live,std::uint32_t callee,std::uint32_t site) {dispatch(live,callee,site,false);})) '
            + '{'+fallback+'}')


def bind_body(canonical, prepared):
    for site, old_target, target in CALLS:
        call, resume, legacy = f'0x{site:x}u', f'0x{site+5:x}u', f'0x{old_target:x}u'
        raw = (f'const auto target=selected({legacy},s.image);'
               f's.push({call},selected({resume},s.image));dispatch(s,target,{call},false);')
        translated = prepared_call(site,old_target,target)
        if canonical.count(raw)!=1 or prepared.count(translated)!=1:
            raise ValueError(f'Original vehicle call {site+IMAGE_DELTA:x} changed')
        prepared = prepared.replace(translated,bound_call(site,old_target,target),1)

    if prepared.count(RELOAD)!=1 or 'L20a132:' not in prepared:
        raise ValueError('Original vehicle wheel reload changed')
    native_reload = (f'switch ({DETAIL}::reload_wheel(s)) {{\n'
                     '    case 0x20a132u: goto L20a132;\n'
                     '    case 0x20a130u: goto L_vehicle_clear_wheel_index;\n'
                     '    case 0: break;\n'
                     '    default: throw std::logic_error("Unknown vehicle wheel reload continuation");\n'
                     '    }\n'+RELOAD.replace('\ns.instruction_literal(0x20a130u)',
                                              '\nL_vehicle_clear_wheel_index: s.instruction_literal(0x20a130u)'))
    return prepared.replace(RELOAD,native_reload,1)


def install(canonical, output):
    original, prepared = OWNER.search(canonical), OWNER.search(output)
    if not original or not prepared:
        raise ValueError('Vehicle wheel handoff owner unavailable')
    if output.count(INCLUDE)==1 and prepared[0].count(DETAIL+'::call<')==len(CALLS):
        if any(prepared[0].count(bound_call(*edge))!=1 for edge in DESCRIPTOR_CALLS):
            raise ValueError('Bound original vehicle descriptor call changed')
        return output,ENTRIES
    if INCLUDE in output:
        raise ValueError('Unexpected vehicle wheel handoff include')
    native = bind_body(original[0],prepared[0])
    return INCLUDE+output[:prepared.start()]+native+output[prepared.end():],ENTRIES
