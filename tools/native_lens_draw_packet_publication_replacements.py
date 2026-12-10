"""Bind the TU1.5 Lens Draw push-buffer packet publication path."""

from native_lens_draw_device_state_replacements import CALLBACK, CANONICAL_PIN, OWNER
from native_model_marker_lookup_replacements import digest, function


INCLUDE = '#include "rendering/effects/native_tu15_lens_draw_packet_publication.hpp"\n'
DETAIL = 'halo2::native_lens_draw_packet_publication'
ENTRY = 'L4045d7: '
FALLTHROUGH = 's.instruction_literal(0x40467fu);'
FALL_LABEL = 'L_lens_draw_packet_40467f'
BRANCH_LABEL = 'L4046a7'
PREPARED_PIN = 'b068da001d27fbc2df7c66fe17ed297595faee4f0cf6f5ff5d873d644672b71d'
SITES = ('4045d7','4045dd','4045e0','4045e5','4045e7','4045e9','4045f0','4045f3','4045f6',
         '4045fb','4045fd','404603','40460d','404613','40461d','404623','404629','40462f','404635',
         '40463f','404645','40464b','404650','404652','40465c','404662','404668','40466e',
         '404674','40467a','40467c','40467d')
REPEATS = ('4045e7','4045fb','404650')
ITERATION = ('const auto x=r(s.memory,s.gp[6],4);w(s.memory,s.observe,0x{pc}u,s.gp[7],4,x);'
             'const auto delta=(s.other_flags&1024u)?4294967292u:4u;'
             's.gp[6]+=delta;s.gp[7]+=delta;--s.gp[1];')


def install(canonical, prepared):
    if digest(function(canonical,OWNER)) != CANONICAL_PIN:
        raise ValueError('Canonical Lens Draw command owner changed')
    owner = function(prepared,OWNER)
    if (prepared.count(owner) != 1 or INCLUDE in prepared or owner.count(ENTRY) != 1 or
            owner.count(FALLTHROUGH) != 1 or owner.count(f'goto {ENTRY.strip()[:-1]};') != 1 or
            owner.count(f'\n{BRANCH_LABEL}: s.instruction_literal(0x4046a7u);') != 1):
        raise ValueError('Prepared Lens Draw command route changed')
    head, block = owner.split(ENTRY,1)
    phase, tail = block.split(FALLTHROUGH,1)
    if digest(phase) != PREPARED_PIN or tuple(CALLBACK.findall(phase)) != SITES:
        raise ValueError('Prepared Lens Draw command phase changed')
    if not head.endswith('s.instruction_literal(0x4045d2u); s.push(0x4045d2u,0x4045d7u);run_4000d0(s);\n'):
        raise ValueError('Prepared Lens Draw allocation continuation changed')
    for pc in REPEATS:
        loop = ITERATION.format(pc=pc)
        if phase.count(loop) != 1:
            raise ValueError(f'Prepared Lens Draw repeat at {pc} changed')
        phase = phase.replace(loop,f'{DETAIL}::copy_word(s,0x{pc}u);',1)
    replacement = (head + ENTRY + '\n'
        f'    switch ({DETAIL}::run(s)) {{\n'
        '    case 0: break;\n'
        f'    case 0x40467fu: goto {FALL_LABEL};\n'
        f'    case 0x4046a7u: goto {BRANCH_LABEL};\n'
        '    default: throw std::logic_error("Unexpected Lens Draw packet continuation");\n'
        '    }\n' + phase + f'{FALL_LABEL}: ' + FALLTHROUGH + tail)
    return INCLUDE + prepared.replace(owner,replacement,1)
