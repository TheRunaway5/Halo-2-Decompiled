"""Bind the authenticated TU1.5 projectile collision-vector block."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK
from native_projectile_update_boundaries_replacements import SCOPE


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"\n'
DETAIL = 'halo2::native_projectile_collision_vector'
ENTRY_LABEL = 'L_projectile_collision_path: '
EXIT_LABEL = 'L_projectile_vector_complete'
RAW_PIN = '6f6d1cb8a5dd58f0957ae71b85b6df216dccc113a2228a39427eaaac4aa3032d'
PREPARED_PIN = '50b2c6f72f79027a5b0fb065debd14b3b1e131313fe710519e6328d4d06fc8ba'
RESUMES = (
    'fe0a0', 'fe0a9', 'fe0af', 'fe0b1', 'fe0b7', 'fe0bc', 'fe0c1', 'fe0c7',
    'fe0cd', 'fe0d1', 'fe0d7', 'fe0dc', 'fe0df', 'fe0e8', 'fe0ee', 'fe0fb',
    'fe103', 'fe108', 'fe10c', 'fe110', 'fe11d', 'fe124',
)

# The original x87 operation, the minimum number of live lanes it needs and
# the number of new lanes it pushes. The retained operation remains the
# fallback for non-TU1.5 images and unsupported x87 topology.
X87 = {
    'fe09a': ('load(s.gp[5]+0x90u)', 0, 1),
    'fe0a6': ('load(s.gp[6]+4u)', 0, 1),
    'fe0af': ('load(s.gp[6])', 0, 1),
    'fe0b3': ('duplicate<0>()', 1, 1),
    'fe0b7': ('multiply<1>()', 2, 0),
    'fe0bc': ('duplicate<2>()', 3, 1),
    'fe0c1': ('multiply<3>()', 4, 0),
    'fe0cd': ('add_and_pop()', 2, 0),
    'fe0d1': ('duplicate<3>()', 4, 1),
    'fe0d7': ('multiply<4>()', 5, 0),
    'fe0e2': ('add_and_pop()', 2, 0),
    'fe0f0': ('square_root()', 1, 0),
    'fe110': ('store_and_pop<3>()', 4, 0),
    'fe112': ('store_and_pop<0>()', 1, 0),
    'fe114': ('store_and_pop<0>()', 1, 0),
    'fe116': ('spill(0xfe116u,s.gp[4]+0xacu,false)', 1, 0),
    'fe11d': ('spill(0xfe11du,s.gp[4]+0x80u,true)', 1, 0),
}


def span(owner):
    start = r'^(?:L_projectile_collision_path: )?[^\n]*instruction(?:_literal)?\(0xfe09au\);'
    stop = r'(?=^[^\n]*instruction(?:_literal)?\(0xfe12au\);)'
    match = re.search(start + r'[\s\S]*?' + stop, owner, re.M)
    if match is None:
        raise ValueError('Expected original projectile collision-vector block')
    return match


def build_phase(prepared):
    if digest(prepared) != PREPARED_PIN or not prepared.startswith(ENTRY_LABEL):
        raise ValueError('Projectile collision-vector prepared block changed')
    body = prepared.removeprefix(ENTRY_LABEL)
    sites = CALLBACK.findall(body)
    if len(sites) != 40 or not set(RESUMES + tuple(X87)).issubset(sites):
        raise ValueError('Projectile collision-vector instruction sequence changed')
    for pc, (operation, used, extra) in X87.items():
        marker = f's.instruction_literal(0x{pc}u); '
        line = next(line for line in body.splitlines() if line.startswith(marker))
        balance = line.removeprefix(marker)
        replacement = (marker
            + f'if (!{DETAIL}::literal_x87(s,{used},{extra},[&]({DETAIL}::Arithmetic &fp) {{ fp.{operation}; }})) '
            + f'{{ {balance} }}')
        body = body.replace(line, replacement, 1)
    for pc in RESUMES:
        body = body.replace(f's.instruction_literal(0x{pc}u);',
                            f'L_projectile_vector_resume_{pc}: s.instruction_literal(0x{pc}u);', 1)
    return (ENTRY_LABEL+'\n'
            + f'    switch ({DETAIL}::run(s)) {{\n'
            + '    case 0: break;\n'
            + f'    case 0xfe12au: goto {EXIT_LABEL};\n'
            + '    case 0xfe4e1u: goto Lfe4e1;\n'
            + ''.join(f'    case 0x{pc}u: goto L_projectile_vector_resume_{pc};\n' for pc in RESUMES)
            + '    default: throw std::logic_error("Unexpected projectile collision-vector continuation");\n'
            + '    }\n' + body + f'{EXIT_LABEL}: ')


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, []
    raw, owner = (function(text, 'run_fdeb0') for text in (canonical, prepared))
    original = span(raw)[0]
    if (digest(original) != RAW_PIN or raw.count(SCOPE) != 1 or owner.count(SCOPE) != 1 or
            prepared.count(owner) != 1 or owner.count('\nLfe4e1:') != 1):
        raise ValueError('Projectile collision-vector owner or boundary changed')
    expected = ENTRY_LABEL+ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original)
    new_phase = build_phase(expected)
    if INCLUDE in prepared:
        if owner.count(new_phase) != 1 or owner.count(ENTRY_LABEL) != 1:
            raise ValueError('Previously installed projectile collision-vector block changed')
        return prepared, ['fe09a']
    before = span(owner)
    if before[0] != expected or owner.count(ENTRY_LABEL) != 1:
        raise ValueError('Prepared projectile collision-vector route changed')
    body = owner[:before.start()] + new_phase + owner[before.end():]
    return INCLUDE+prepared.replace(owner, body, 1), ['fe09a']
