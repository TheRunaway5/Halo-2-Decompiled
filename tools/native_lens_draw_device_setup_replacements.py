"""Bind the authenticated TU1.5 Lens Draw nonzero-state route."""

from native_lens_draw_device_state_replacements import CALLBACK, CANONICAL_PIN, OWNER, POSITIVE
from native_model_marker_lookup_replacements import digest, function


INCLUDE = '#include "rendering/effects/native_tu15_lens_draw_device_setup.hpp"\n'
DETAIL = 'halo2::native_lens_draw_device_setup'
ENTRY = f'{POSITIVE}: '
FALLTHROUGH = 's.instruction_literal(0x404598u);'
FALL_LABEL = 'L_lens_draw_setup_404598'
BRANCH_LABEL = 'L4045a7'
PREPARED_PIN = '0d463897a0ceda8937ce8bfd5a69abecd50af7e901b73de392506bdeb8be5a85'
SITES = ('404532','404535','404538','404539','40453a','40453d','40453f','404545','404547',
         '404549','404553','404559','40455c','404562','404568','40456e','404571','404577',
         '404579','40457c','404582','404588','40458e','404590','404596')
SHADER_CHANGE = ('w(s.memory,s.observe,0x404549u,(0x411570u),4,'
                 's.flags.logic((r(s.memory,(0x411570u),4))|(0x2000u),4));')
SUCCESSOR_CALL = 'dispatch(s,target,0x4045a2u,false);'


def install(canonical, prepared):
    if digest(function(canonical,OWNER)) != CANONICAL_PIN:
        raise ValueError('Canonical Lens Draw nonzero-state owner changed')
    owner = function(prepared,OWNER)
    if (prepared.count(owner) != 1 or INCLUDE in prepared or owner.count(ENTRY) != 1 or
            owner.count(FALLTHROUGH) != 1 or owner.count(f'goto {POSITIVE};') != 2 or
            owner.count(f'\n{BRANCH_LABEL}: s.instruction_literal(0x4045a7u);') != 1):
        raise ValueError('Prepared Lens Draw nonzero-state route changed')
    head, block = owner.split(ENTRY,1)
    phase, tail = block.split(FALLTHROUGH,1)
    if (digest(phase) != PREPARED_PIN or tuple(CALLBACK.findall(phase)) != SITES or
            phase.count(SHADER_CHANGE) != 1 or tail.count(SUCCESSOR_CALL) != 1):
        raise ValueError('Prepared Lens Draw nonzero-state phase or successor call changed')
    phase = (phase.replace(SHADER_CHANGE,f'{DETAIL}::mark_shader_change(s);',1)
             .replace('s.push(','halo2::native_two_bone_solve::push_word(s,'))
    replacement = (head + ENTRY + '\n'
        f'    switch ({DETAIL}::run(s)) {{\n'
        '    case 0: break;\n'
        f'    case 0x404598u: goto {FALL_LABEL};\n'
        f'    case 0x4045a7u: goto {BRANCH_LABEL};\n'
        '    default: throw std::logic_error("Unexpected Lens Draw device-setup continuation");\n'
        '    }\n' + phase + f'{FALL_LABEL}: ' + FALLTHROUGH + tail)
    return INCLUDE + prepared.replace(owner,replacement,1)
