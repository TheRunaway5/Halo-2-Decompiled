"""Bind TU1.5's delayed barrel-to-projectile dispatch owner."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK
from native_sandbox_dispatch_preservation import RESOLVER_PIN
from native_selected_operand_binding import require_selected_identity


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_pending_shots.hpp"\n'
HEADER = 'static void run_102980(WorldState &s) {'
BODY = re.compile(r'^' + re.escape(HEADER) + r'[\s\S]*?^\}', re.M)
CALL = '    halo2::native_projectile_pending_shots::run(s, [](WorldState &live) { run_109220(live); });'
NATIVE = HEADER + '\n' + CALL + '\n}'
ORIGINAL = '99de20fc8911c2548358f4a32f2ae1288828f18214434337582ccdc1954db94d'
PREPARED = '0b88f65e8cb81c1a8489175e78134418affd9013b3aa13de299acbe690e1f1e5'
POPS = ''.join(f's.instruction_literal(0x{pc}u); s.set({gp},s.pop(),4,0);\n'
               for pc, gp in (('1029f9', 7), ('1029fa', 5), ('1029fb', 3)))
GROUPED = ('if(!s.try_pop_registers<7,5,3>(0x1029fbu)){\n'
           + ''.join(f'    {line}' for line in POPS.splitlines(keepends=True)) + '}\n')


def install(canonical, prepared):
    original = function(canonical, 'run_102980')
    current = function(prepared, 'run_102980')
    if digest(original) != ORIGINAL:
        raise ValueError('Original pending projectile shot owner changed')
    require_selected_identity(canonical, original, {RESOLVER_PIN})
    literal = re.sub(r'selected\((0x[0-9a-f]+u),s.image\)', r'\1', original)
    literal = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', literal)
    if digest(literal) != PREPARED or literal.count(POPS) != 1:
        raise ValueError('Original pending projectile shot routes changed')
    if current == NATIVE and prepared.count(INCLUDE) == 1:
        return prepared, ['102980']
    if (current not in (literal, literal.replace(POPS, GROUPED, 1)) or
            INCLUDE in prepared or prepared.count(current) != 1):
        raise ValueError('Prepared pending projectile shot owner changed')
    return INCLUDE + prepared.replace(current, NATIVE, 1), ['102980']
