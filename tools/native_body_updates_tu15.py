"""Guard the SceneDevice and LiveSupport TU1.5 body-update entry points."""

from hashlib import sha256
import re

INCLUDE = '#include "physics/runtime/native_tu15_body_updates.hpp"\n'
CALLS = {
    '1d92c0': 'native_body_velocity_frame_detail::add_body_linear_with(s,run_1d9080)',
    '2e5760': 'native_body_updates::normalize(s,source_estimate)',
    '2e5f00': 'native_body_updates::forward(s,dispatch)',
}
UNITS = {
    '618bc56800beb42be63e189783dd7cf9a98d7b904e56fa92de6523bf86490d7a': {
        '1d92c0': ('44bce348feff85a5e2944faf3b1e0eed3ef05bf6cc10aef9f9f9f13f1df58589',
                   'fcdbfd2fe9a89f3bc68fa3b9f2deba5046790e3a70ce18a4fc2ce8e2f30123e8'),
        '2e5760': ('cbe5a51680d3d7783a59db184e29adb574abb9aca8b026c6d2ce766c20d7fcff',
                   '2355f6201a73979ed2d7c5a6b53cfd32051c60e660a7f3dcb3aadea6f5c42c7c'),
    },
    '1d97a2827ec4426bdd7077b006ea21a2adf19d9020e35fe91ade4be3f357bdb4': {
        '2e5f00': ('ff5d9e7859a50d80c7b4a16b9720e68cf2797bbee80a3d263afb6f7210c655a7',
                   'c921bb2e79eeb626ece1f651bc10ea217263d5c9c7db704cb5ac467c91117d5a'),
    },
}


def body(text, entry):
    return re.search(r'^static void run_' + entry + r'\(WorldState &s\) \{.*?\n\}', text, re.M | re.S)


def prefix(entry):
    return ('\n    if(halo2::native_body_updates::admitted(s.image))\n'
            f'        return halo2::{CALLS[entry]};')


def install(canonical, output):
    if INCLUDE in output:
        return output, []
    route = re.search(r'^std::uint32_t selected\([^\n]+', canonical, re.M)
    unit = route and UNITS.get(sha256(route[0].encode()).hexdigest())
    if not unit:
        return output, []
    changes = []
    for entry, (original, specialized) in unit.items():
        ref, current = body(canonical, entry), body(output, entry)
        if not ref or not current or sha256(ref[0].encode()).hexdigest() != original:
            return output, []
        if sha256(current[0].encode()).hexdigest() not in (original, specialized):
            return output, []
        changes.append((output.index('{', current.start()) + 1, prefix(entry)))
    for pos, addition in sorted(changes, reverse=True):
        output = output[:pos] + addition + output[pos:]
    return INCLUDE + output, list(unit)
