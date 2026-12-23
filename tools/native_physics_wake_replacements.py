"""Bind the vehicle and world copies of the TU1.5 object wake hierarchy."""

from hashlib import sha256
import re

INCLUDE = '#include "gameplay/objects/native_tu15_physics_wake.hpp"\n'
FUNCTIONS = {'bd6a0': 'children', 'b8250': 'ancestors'}
# Address resolver, then original and specialized bodies for each entry.
UNITS = {
    'VehicleState': (
        '1ad94227d3a1fefcce67499652d13611b97df348eef749f2bb19c323da59196a',
        {
            'bd6a0': ('4ba4d18206daa11b640c24d2d567c46f2b8daddd08df2e937a10a92fb44e7f08',
                       '5e5667e4e94a5c157b9f3f6d586cfd36bcfefd0f8008fb96f9b137f341036896'),
            'b8250': ('04d52e78364622fb904cb80ef39c81a93a98159443605e3b2f08faf17b6e2705',
                       'cf292c7300ed0707903b2e13866cfdf47ff8f2d65baddad8b263778051a00ab1'),
        }),
    'ObservedWorldState': (
        '20de37b96fc56e19b3ec67f5a2e7aedebe84b001436654380330b4704430f0f2',
        {
            'bd6a0': ('8696be11a72320e426eaa5cfb73cf9810379178b7f557acb4139a84688a4392c',
                       '84bd5c71aaff1f11f4253355ba1f88a0ab67cd2fa37e9af18b1cce047edd7fb8'),
            'b8250': ('83464347bdee39ca4f670cb1e34abc99641d8baf234f57c84dccf6f5efb97d52',
                       '119fd139f918d6901050fbb9d67d6ac77d47fe6e8c1b48bf6423469ba2103532'),
        }),
}


def body(text, state, entry):
    return re.search(r'^static void run_' + entry + r'\(' + state + r' &s\) \{.*?\n\}', text, re.M | re.S)


def prefix(state, entry):
    return ('\n    if(halo2::native_physics_wake::admitted(s.image))\n'
            f'        return halo2::native_physics_wake::Wake<{state}>{{s}}.{FUNCTIONS[entry]}();')


def install(canonical, output):
    return bind_relocated(canonical, output, INCLUDE, UNITS, prefix)


def bind_relocated(canonical, output, include, units, make_prefix):
    """Check both forms and the relocation table before changing either unit."""
    if include in output:
        return output, []
    route = re.search(r'^std::uint32_t selected\([^\n]+', canonical, re.M)
    if not route:
        return output, []
    for state, (selector, hashes) in units.items():
        if sha256(route[0].encode()).hexdigest() != selector:
            continue
        changes = []
        for entry, (original, specialized) in hashes.items():
            ref, current = body(canonical, state, entry), body(output, state, entry)
            if not ref or not current or sha256(ref[0].encode()).hexdigest() != original:
                return output, []
            if sha256(current[0].encode()).hexdigest() not in (original, specialized):
                return output, []
            changes.append((output.index('{', current.start()) + 1, make_prefix(state, entry)))
        for pos, addition in sorted(changes, reverse=True):
            output = output[:pos] + addition + output[pos:]
        return include + output, list(hashes)
    return output, []
