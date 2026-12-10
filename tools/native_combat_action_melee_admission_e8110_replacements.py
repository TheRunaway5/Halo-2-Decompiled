"""Bind the call-free opening and partner descriptor admission of E8110."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK
from native_selected_operand_binding import require_selected_identity


ENTRY = 'e8110'
OPEN = 'static void run_e8110(WorldState &s) {\n'
JOIN = 'Le8187'
INCLUDE = '#include "gameplay/units/native_tu15_combat_action_melee_admission.hpp"\n'
DETAIL = 'halo2::native_combat_action_melee_admission'
HOOK = f'    if ({DETAIL}::run(s)) goto {JOIN};\n'
CANONICAL_OWNER = 'b5c39f622634b704406e7e00e2033e7c06c56b04503ec0a62342e90d312c7034'
CANONICAL = 'cf2ebfb630b8fef3be0cddf7a3c14f45acceb6626fe9970489afd52ac3e15394'
PREPARED = '468340f6d67357cc004a49636c9c42a910810be541f2dc91e7ee126bd996a619'
RESOLVER = '7b1e3e35e2876b19b074a87b5235526135a7effaaa31c63b2e86450091613d75'
SPAN = re.compile(rf'(?<=^{re.escape(OPEN)})[\s\S]*?(?=^{JOIN}:)', re.M)
SITES = ('e8110', 'e8113', 'e8114', 'e8115', 'e8119', 'e811b', 'e8120', 'e8121', 'e8127', 'e812a',
         'e812d', 'e8131', 'e8139', 'e813c', 'e8140', 'e8148', 'e814a', 'e814d', 'e8154', 'e8156',
         'e8159', 'e815b', 'e815e', 'e8163', 'e8166', 'e816a', 'e816c', 'e8171', 'e8177', 'e817a',
         'e817e', 'e8184')
CHILDREN = (('e819d', 'e82a0', 'e81a2'), ('e81a8', 'e8900', 'e81ad'), ('e81d3', 'e82a0', 'e81d8'),
            ('e81e5', 'e82a0', 'e81ea'), ('e81f0', 'e8900', 'e81f5'), ('e81fd', 'e8900', 'e8202'))
NEXT = f'{JOIN}: s.instruction_literal(0xe8187u); s.flags.minus(r(s.memory,(0x2cu+s.gp[4]),4),0xffffffffu,4);\n'


def prepare(canonical):
    original = function(canonical, 'run_e8110')
    prefix = SPAN.search(original)
    if digest(original) != CANONICAL_OWNER or not prefix or digest(prefix[0]) != CANONICAL:
        raise ValueError('Canonical E8110 Combat Action admission changed')
    for site, target, resume in CHILDREN:
        line = f's.push(0x{site}u,selected(0x{resume}u,s.image));run_{target}(s);'
        if original.count(line) != 1:
            raise ValueError(f'Canonical Combat Action E8110 child at {site} changed')
    require_selected_identity(canonical, prefix[0], {RESOLVER})
    return re.sub(r'selected\((0x[0-9a-f]+u),s\.image\)', r'\1',
                  ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', prefix[0]))


def bound_stage(reference):
    shift = 's.flags.shift(s.reg(2,4,0),0x4u,4)'
    if (digest(reference) != PREPARED or tuple(CALLBACK.findall(reference)) != SITES
            or reference.count('s.push(') != 3 or reference.count(shift) != 1):
        raise ValueError('Prepared E8110 Combat Action admission changed')
    return HOOK + reference.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,').replace(
        shift, f'{DETAIL}::tag_index(s,s.reg(2,4,0))')


def install(canonical, output):
    reference = prepare(canonical)
    bound = bound_stage(reference)
    owner = function(output, 'run_e8110')
    current = SPAN.search(owner)
    if not current or output.count(owner) != 1 or owner.count(f'\n{JOIN}:') != 1:
        raise ValueError('Prepared Combat Action E8110 admission owner changed')
    after = owner[current.end():]
    if current[0] == bound and output.count(INCLUDE) == 1 and after.startswith((NEXT, f'{JOIN}:\n')):
        return output, [ENTRY]
    if current[0] != reference or INCLUDE in output or not after.startswith(NEXT):
        raise ValueError('Prepared Combat Action E8110 admission or continuation changed')
    return INCLUDE + output.replace(owner, owner[:current.start()] + bound + after, 1), [ENTRY]
