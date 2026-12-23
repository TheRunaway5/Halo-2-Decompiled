"""Replace the four complete, relocated vehicle remainder functions."""

from hashlib import sha256
import re

from native_physics_wake_replacements import body

SOURCE = 'src/physics/vehicles/physics_vehicle_motion_math_generated.cpp'
INCLUDE = '#include "physics/vehicles/native_vehicle_remainder.hpp"\n'
SOURCE_PIN = 'bb316371a85546394319c3eefef2a6713f72416bd04c5ccd8869ab15decd5bb0'
SELECTOR = 'e619fa5505d32593b7c76e8c653ce60b5b044a75ed979d996344a806483f41c2'
PINS = {
    '3799bc': ('946d2027e20302934800563c7ab3f3ef11e4482a5ffd01fe100046a8140bbfb9',
                '049d82421b1f7754dde48439f70541b696c99e94806905cd4a92a3e844aa7f05'),
    '379a86': ('4fc94b55c7d09e804fbca80a2e02c82c8529a312667bb69cdbaa21b526828463',
                '250ec61c157e61ee41b5b314916e6d8b3ea9f28d5749153889a5107cf0621f9e'),
    '37a15a': ('67a8cafda3ab855431e666f41023e969069d1067bfe7e0923fcd2191ef52af4a',
                '5b64acdd16a1e1853b1aabb91b3614a85bff9008943a099c4fe46382325563f4'),
    '37a164': ('39a20f7cd3d4cbf668d192b7a2f4718626c49736fe497ad916e3dba0306673ea',
                'fbf3d931fc7f3ee3d08cd8a57913a3215d3ac2d79cbd803d675b17611da5032b'),
}
CALLS = {
    '3799bc': 'evaluate(run_32e35b, run_379a86)',
    '379a86': 'complete(dispatch)',
    '37a15a': 'start(run_3799bc)',
    '37a164': 'reduce()',
}


def wrapper(entry):
    return (f'static void run_{entry}(MathState &s) {{\n'
            f'    halo2::native_vehicle_remainder::Remainder{{{{s}}}}.{CALLS[entry]};\n}}')


def install(canonical, output):
    if INCLUDE in output or sha256(canonical.encode()).hexdigest() != SOURCE_PIN:
        return output, []
    route = re.search(r'^std::uint32_t selected\([^\n]+', canonical, re.M)
    if (not route or sha256(route[0].encode()).hexdigest() != SELECTOR or
            output.count(route[0] + '\n') != 1):
        return output, []
    replacements = []
    for entry, (original, folded) in PINS.items():
        raw = body(canonical, 'MathState', entry)
        active = body(output, 'MathState', entry)
        if (not raw or not active or output.count(f'static void run_{entry}(MathState &s) {{') != 1 or
                sha256(raw[0].encode()).hexdigest() != original or
                sha256(active[0].encode()).hexdigest() not in (original, folded)):
            return output, []
        replacements.append((active.start(), active.end(), wrapper(entry)))
    for start, end, text in sorted(replacements, reverse=True):
        output = output[:start] + text + output[end:]
    return INCLUDE + output, list(PINS)
