"""Bind the original DECD1 difficulty-weight phase in Live Support DEAE0."""

import re

from native_deae0_effect_flag_replacements import JOIN
from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'decd1'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_difficulty_weight.hpp"\n'
DETAIL = 'halo2::native_deae0_difficulty_weight'
SPAN = re.compile(rf'^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xdecd1u\);)[\s\S]*?(?=^Lded37:)',re.M)
ORIGINAL = '0494c29b53835497455bd12b53280de717bacd5d598fabb33bcd9fd7939d191e'
PREPARED = 'd9cf8f6c40f74ff6683d3aac1bee81747dba45bf3ae26a8fea78366fbc5cabcb'
RESUMES = ('decd7','dece0','dece3','decf3','decf5','decfa','ded0b','ded11',
           'ded15','ded1d','ded23','ded27','ded2d','ded31')
EXISTING = {'decf3':'Ldecf3','ded1d':'Lded1d'}
X87 = {
    'ded11': ('integer(s.gp[4]+0x24u)',0,1),
    'ded17': ('add(0x46a0c8u)',1,0),
    'ded1d': ('multiply(0x46aa8cu)',1,0),
    'ded23': ('multiply(s.gp[4]+0x28u)',1,0),
    'ded27': ('add(0x46a0d0u)',1,0),
    'ded2d': ('spill(s.gp[4]+0x28u)',1,0),
}


def bound_stage(reference):
    sites = CALLBACK.findall(reference)
    if (digest(reference) != PREPARED or len(sites) != 26 or sites[0] != ENTRY or sites[-1] != 'ded31'
            or not set(RESUMES).issubset(sites) or reference.count('goto Lded37;') != 1 or
            reference.count('target=0x1f1950u;s.push(0xdecf5u,0xdecfau);dispatch(s,target,0xdecf5u,false);') != 1):
        raise ValueError('Original DECD1 difficulty-weight sites changed')
    body = reference.replace('s.push(','halo2::native_two_bone_solve::push_word(s,')
    division = 's.quotient(s.reg(1,4,0),false);'
    if body.count(division) != 1:
        raise ValueError('Original DECD1 division changed')
    body = body.replace(division,f'{DETAIL}::divide_remainder(s);',1)
    for pc,(operation,used,extra) in X87.items():
        marker = f's.instruction_literal(0x{pc}u); '
        pattern = re.compile(re.escape(marker)+r'([^\n]+)')
        match = pattern.search(body)
        if not match or len(pattern.findall(body)) != 1:
            raise ValueError(f'Original DECD1 x87 operation changed at {pc}')
        exact = (marker + f'if (!{DETAIL}::literal_x87(s,{used},{extra},'
                 f'[&]({DETAIL}::Arithmetic &fp) {{ fp.{operation}; }})) '
                 + '{' + match[1] + '}')
        body = body[:match.start()] + exact + body[match.end():]
    routes = {'ded37':'Lded37'}
    for pc in RESUMES:
        marker = f's.instruction_literal(0x{pc}u);'
        label = EXISTING.get(pc,f'L_deae0_difficulty_weight_resume_{pc}')
        if body.count(marker) != 1:
            raise ValueError(f'Original DECD1 difficulty-weight resume changed at {pc}')
        if pc in EXISTING:
            if body.count(f'{label}: {marker}') != 1:
                raise ValueError(f'Original DECD1 local branch changed at {pc}')
        else:
            body = body.replace(marker,f'{label}: {marker}',1)
        routes[pc] = label
    return (f'{JOIN}:\n'
            + f'    switch ({DETAIL}::run(s,[&](auto target,auto site,bool tail) {{\n'
            + '        dispatch(s,target,site,tail);\n'
            + '    })) {\n'
            + '    case 0: break;\n'
            + ''.join(f'    case 0x{pc}u: goto {label};\n' for pc,label in routes.items())
            + '    default: throw std::logic_error("Unexpected DECD1 difficulty-weight continuation");\n'
            + '    }\n' + body)


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, []
    original = function(canonical,'run_deae0')
    owner = function(prepared,'run_deae0')
    phase,current = SPAN.search(original),SPAN.search(owner)
    if (not phase or not current or digest(phase[0]) != ORIGINAL or prepared.count(owner) != 1 or
            any(owner.count(f'\n{label}:') != 1 for label in (JOIN,'Ldecf3','Lded1d','Lded37'))):
        raise ValueError('Canonical DECD1 difficulty-weight owner changed')
    outside = original[:phase.start()] + original[phase.end():]
    if any(f'goto {label};' in outside for label in ('Ldecf3','Lded1d')):
        raise ValueError('Canonical DECD1 difficulty-weight has a new interior branch')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);',phase[0])
    replacement = bound_stage(reference)
    if current[0] == replacement and prepared.count(INCLUDE) == 1:
        return prepared, [ENTRY]
    if current[0] != f'{JOIN}: '+reference or INCLUDE in prepared:
        raise ValueError('Prepared DECD1 difficulty-weight owner changed')
    body = owner[:current.start()] + replacement + owner[current.end():]
    return INCLUDE + prepared.replace(owner,body,1), [ENTRY]
