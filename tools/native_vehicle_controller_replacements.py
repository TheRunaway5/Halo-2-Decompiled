"""Bind TU1.5 vehicle controls only with the authenticated address and child contracts."""
import hashlib
import re

INCLUDE = '#include "physics/vehicles/native_tu15_vehicle_controller.hpp"\n'
ROUTES = '5fc6841ec8bc7f26bc33a542e468f4e68a406766e12165c82631340e5b299807'
ENTRIES = {
    '379338': ('cca5944171ecdaef465721f40bc865f9649ef14c79d54f2191f3996c2b2534cb', 'power(true)'),
    '37933a': ('1a65f1e8a9f04b7a6b080aef9bcb56a6c04b1c6a11c3e4fb8d65eca4fb50e0f6', 'power(false)'),
    'f02d0': ('323ccf405bd768424927b51df75f08cc6fda1ea2fa17477f7e86e1beb965ee7b', 'steer()'),
    'f06b0': ('2b7b560e3672bdd18dd2235c5cc7d5c411f4a407cca74cdb06bb2f38bcbbb653', 'alternate_steering()'),
    'f0b30': ('704e28a2eff74057fcc97904950d9f7515c536a4f9af641bbe6f55dca8288283', 'controls()'),
    'f1420': ('184e751478db2ee88503ab41e184f420a6dab589af356f0d45ff181f323be394', 'update()'),
    'f5930': ('f98d0dff092db14d87d60d7038acd1d63b396f8de372ca2b44791ee8e6b38a4f', 'control_timeout()'),
}


def body(source, entry):
    return re.search(r'^static void run_' + entry + r'\(VehicleState &s\) \{.*?\n\}', source, re.M | re.S)


def routes(source):
    flip = re.search(r'^static bool handoff_native_vehicle_flip\(.*?\n\}\n', source, re.M | re.S)
    table = re.search(r'^std::uint32_t selected\(.*?^static void dispatch\([^\n]+\n', source, re.M | re.S)
    return (flip[0] + table[0]) if flip and table else ''


def prefix(entry):
    return ('\n    if(halo2::native_vehicle_controller::admitted(s.image))\n'
            '        return halo2::native_vehicle_controller::Frame<selected,canonical_branch,dispatch,'
            'handoff_native_vehicle_flip>{s}.' + ENTRIES[entry][1] + ';')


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
