"""Bind the authenticated TU1.5 Sandbox FF100 launcher without a fallback."""

import re

from native_sandbox_dispatch_preservation import CANONICAL_PIN, PRESERVED_PIN, RESOLVER_PIN, digest, dispatcher
from native_selected_operand_binding import require_selected_identity


INCLUDE = '#include "gameplay/weapons/native_tu15_instant_projectile_launch.hpp"\n'
HEADER = 'static void run_ff100(WorldState &s) {'
BODY = re.compile(r'^' + re.escape(HEADER) + r'.*?^\}', re.M | re.S)
CANONICAL_PINS = {
    '88b8254c6dc0550a549afe2dedb0c7317092007870295e0ae5aa9bd925159391',
    '1e60db32a5d4a01fce299223c9eddab741ce826169fa85eb594919316cd94092',
    '69f51a552ea075809f722f8915d7ffdfcde8b6d5feecfec324da60afc16781cd',
}
SPECIALIZED_PIN = '69f51a552ea075809f722f8915d7ffdfcde8b6d5feecfec324da60afc16781cd'
DISPATCH_PINS = {
    CANONICAL_PIN,
    PRESERVED_PIN,
    'dffd3beb5abbf920720b8ab5d8cb462f41bd953860b2eb02c0d072a28a65f2da',
}
NATIVE_BODY = HEADER + '\n    halo2::native_instant_projectile_launch_tu15::run(s);\n}'


def install(canonical, output):
    original = BODY.findall(canonical)
    prepared = BODY.findall(output)
    if len(original) != 1 or len(prepared) != 1:
        raise ValueError('Expected one TU1.5 Sandbox FF100 launcher')
    require_selected_identity(canonical, original[0], {RESOLVER_PIN})
    if any(digest(dispatcher(source)[0]) not in DISPATCH_PINS for source in (canonical, output)):
        raise ValueError('TU1.5 Sandbox FF15C no longer reaches the required FDEB0 owner')
    if original[0] == prepared[0] == NATIVE_BODY and output.count(INCLUDE) == 1:
        return output, ['ff100']
    if (digest(original[0]) not in CANONICAL_PINS or
            digest(prepared[0]) != SPECIALIZED_PIN or INCLUDE in output):
        raise ValueError('Authenticated TU1.5 Sandbox FF100 launcher changed')
    return INCLUDE + output.replace(prepared[0], NATIVE_BODY, 1), ['ff100']
