"""Bind TU1.5 vehicle motion only with the authenticated address and child contracts."""
import hashlib
import re

INCLUDE = '#include "physics/vehicles/native_tu15_vehicle_motion.hpp"\n'
ROUTES = '3b2ca19a3bab0089d944532a9bace9f6fd32445f7e364c1e7fafdacb2214cb66'
ENTRIES = {
    'f35c0': ('e0a8deece29af9f464e8ef16414a32776f7d40f70126c961e2e174fddfd712cc', 'update_components()'),
    'f4650': ('868949fa3ecbddef179f7c044307111e711a024917740797ee239f960f7245c1', 'update_motion()'),
}


def body(source, entry):
    return re.search(r'^static void run_' + entry + r'\(MotionState &s\) \{.*?\n\}', source, re.M | re.S)


def routes(source):
    table = re.search(r'^std::uint32_t selected\(.*?^static void dispatch\([^\n]+\n', source, re.M | re.S)
    return table[0] if table else ''


def prefix(entry):
    return ('\n    if(halo2::native_vehicle_motion::admitted(s.image))\n'
            '        return halo2::native_vehicle_motion::Frame<selected,dispatch>{s}.' + ENTRIES[entry][1] + ';')


def install(canonical, emitted):
    if INCLUDE in emitted or hashlib.sha256(routes(canonical).encode()).hexdigest() != ROUTES:
        return emitted, []
    edits = []
    for entry, (digest, _) in ENTRIES.items():
        original, current = body(canonical, entry), body(emitted, entry)
        if not original or not current or hashlib.sha256(original[0].encode()).hexdigest() != digest:
            return emitted, []
        edits.append((emitted.index('{', current.start()) + 1, prefix(entry)))
    for pos, addition in sorted(edits, reverse=True):
        emitted = emitted[:pos] + addition + emitted[pos:]
    return INCLUDE + emitted, list(ENTRIES)
