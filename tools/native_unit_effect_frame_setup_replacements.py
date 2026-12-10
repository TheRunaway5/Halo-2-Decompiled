"""Bind the original TU1.5 DEAE0 unit effect setup through its first BBE00 call."""

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'deae0'
RETURN = 'deb90'
JOIN = 'L_native_deae0_deb90'
DETAIL = 'halo2::native_unit_effect_frame_setup'
INCLUDE = '#include "gameplay/units/native_tu15_unit_effect_frame_setup.hpp"\n'
OWNER_OPEN = 'static void run_deae0(WorldState &s) {\n'
OWNER_PIN = '5d69d3a21a2f7b7a6450d2a91dbf64e110e1427e97d0af3e8bf6d057e22bd77d'
RAW_PIN = '5977cb3d83f1b56a11da802627086bfad849e5aaa360a6d65677098258fee6f9'
PREPARED_PIN = 'a84fe1d0f0eef5de1529c4988300958eeb84a5cfb94c9c02917f27646e052c4d'
RESUMES = (
    'deaed','deaf3','deaf6','deb07','deb08','deb0c','deb0e','deb14',
    'deb21','deb28','deb2e','deb32','deb38','deb39','deb40','deb46',
    'deb47','deb4d','deb51','deb5d','deb65','deb78','deb7d','deb88',
)


def prefix(owner, marker):
    if not owner.startswith(OWNER_OPEN) or owner.count(marker) != 1:
        raise ValueError('Original unit effect setup continuation changed')
    return owner[len(OWNER_OPEN):owner.index(marker)]


def bound(reference):
    sites = CALLBACK.findall(reference)
    edge = 's.instruction_literal(0xdeb8bu); s.push(0xdeb8bu,0xdeb90u);run_bbe00(s);\n'
    if (digest(reference) != PREPARED_PIN or len(sites) != 42 or sites[0] != ENTRY or sites[-1] != 'deb8b'
            or not set(RESUMES).issubset(sites) or not reference.endswith(edge)):
        raise ValueError('Prepared unit effect setup sequence changed')
    body = reference.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    for reg,count in (('0',2),('0',4),('7',5)):
        old = f's.flags.shift(s.reg({reg},4,0),0x{count:x}u,4)'
        if body.count(old) != 1:
            raise ValueError('Original unit effect setup shift changed')
        body = body.replace(old,f'{DETAIL}::shift_left<{count}>(s,s.reg({reg},4,0))',1)
    routes = {RETURN:JOIN}
    for pc in RESUMES:
        marker = f's.instruction_literal(0x{pc}u);'
        label = f'L_native_deae0_resume_{pc}'
        if body.count(marker) != 1:
            raise ValueError(f'Original unit effect setup resume changed at {pc}')
        body = body.replace(marker,f'{label}: {marker}',1)
        routes[pc] = label
    return (f'    switch ({DETAIL}::run(s,[&]() {{ run_bbe00(s); }})) {{\n'
            '    case 0: break;\n'
            + ''.join(f'    case 0x{pc}u: goto {label};\n' for pc,label in routes.items())
            + '    default: throw std::logic_error("Unexpected unit effect setup continuation");\n'
            + '    }\n' + body + f'{JOIN}: ')


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, []
    original = function(canonical,'run_deae0')
    current = function(prepared,'run_deae0')
    original_prefix = prefix(original,'if(s.services.instruction){s.services.instruction(0xdeb90u);}')
    landing = f'\n{JOIN}:'
    if landing in current:
        # The independently bound continuation retains this same entry label.
        marker = f'{JOIN}:'
        if current.count(landing) != 1 or current.count('s.instruction_literal(0xdeb90u);') != 1:
            raise ValueError('Prepared unit effect setup return boundary changed')
    else:
        marker = 's.instruction_literal(0xdeb90u);'
    current_prefix = prefix(current,marker)
    if (digest(original) != OWNER_PIN or digest(original_prefix) != RAW_PIN or prepared.count(current) != 1
            or canonical.count('case 0xdeae0u:run_deae0(s);break;') != 1):
        raise ValueError('Authenticated TU1.5 unit effect setup owner changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);',original_prefix)
    replacement = bound(reference)
    if marker.endswith(':'):
        replacement = replacement.removesuffix(f'{JOIN}: ')
    if current_prefix == replacement and prepared.count(INCLUDE) == 1:
        return prepared, [ENTRY]
    if current_prefix != reference or INCLUDE in prepared:
        raise ValueError('Unexpected prepared unit effect setup owner')
    new_owner = OWNER_OPEN + replacement + current[len(OWNER_OPEN)+len(current_prefix):]
    return INCLUDE + prepared.replace(current,new_owner,1), [ENTRY]
