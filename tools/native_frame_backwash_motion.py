"""Bind TU1.5 MotionState axis extraction and the direct rotation call."""
import hashlib
import re

HEADER = 'physics/vehicles/native_tu15_backwash_motion.hpp'
INCLUDE = f'#include "{HEADER}"\n'
SOURCE = '2aedab2ca8c33ffc6b63e8d2ac11eb2f163f5f36a3b3b2b7d12bc296da0fde8a'
SELECTOR = '771300930484d824648b4efc363e270e680eae6c45ec6ff73b04312731cab022'
DISPATCH = '5d3908806ac086088d2e589bc4bbd1f875524fb8a8f94c40a835b3a645d8615a'
# The rotation hash includes the previously installed vehicle bridge.
# It continues to own the registered entry and validate its own prefix.
PREPARED = {
    '144620': '1e799862c8fe6397c0503354bf11793e2a71be116fcf0e196a1053497b7ad001',
    '11eeb0': 'c41b84ceeb5edfd3d3ebb79ece5246fedaf12253f479fe8660af9694b21c01f6',
    '30bd0': '273d5e4a8458ce943d14ca7d2c7e5a5bd95a464cb58254d2dd3226edf22e2a1d',
}


def digest(text):
    return hashlib.sha256(text.encode()).hexdigest()


def body(text, name):
    matches = re.findall(rf'^static void run_{name}\(MotionState &s\) \{{.*?\n\}}', text, re.M | re.S)
    if len(matches) != 1:
        raise ValueError('Missing or duplicate vehicle motion owner ' + name)
    return matches[0]


def sites(original):
    return list(dict.fromkeys(re.findall(
        r'if\(s.services.instruction\)\{s.services.instruction\((0x[0-9a-f]+u)\);\}', original)))


def axis_prefix(original):
    pcs = sites(original)
    rows = ''.join('        ' + ','.join(pcs[n:n+8]) + ',\n' for n in range(0, len(pcs), 8))
    return (f'    static constexpr std::uint32_t axis_sites[]{{\n{rows}    }};\n'
            '    switch (halo2::native_motion_frame::axis_angle(s, axis_sites, run_30bd0)) {\n'
            '    case halo2::native_motion_frame::Result::complete: return;\n'
            '    case halo2::native_motion_frame::Result::resume: goto L11eed6;\n'
            '    case halo2::native_motion_frame::Result::reference: break;\n'
            '    }\n')


def install(canonical, emitted):
    if digest(canonical) != SOURCE:
        raise ValueError('Changed vehicle motion TU1.5 source')
    for label, pin in (('std::uint32_t selected(', SELECTOR), ('static void dispatch(MotionState', DISPATCH)):
        found, = (line for line in emitted.splitlines() if line.startswith(label) and '{' in line)
        if digest(found) != pin:
            raise ValueError('Changed TU1.5 vehicle motion dispatcher')
    hook = axis_prefix(body(canonical, '11eeb0'))
    anchor = 's.instruction_literal(0x11eed6u);'
    for name, expected in PREPARED.items():
        prepared = body(emitted, name)
        original = prepared
        if name == '11eeb0':
            if INCLUDE in emitted:
                original = original.replace(hook, '', 1).replace('L11eed6: ' + anchor, anchor, 1)
            if original.count(anchor) != 1:
                raise ValueError('Unexpected axis angle continuation')
            bound = original.replace('{\n', '{\n' + hook, 1).replace(anchor, 'L11eed6: ' + anchor, 1)
            if INCLUDE in emitted and bound != prepared:
                raise ValueError('Changed axis angle binding')
            emitted = emitted.replace(prepared, bound, 1)
        if digest(original) != expected:
            raise ValueError('Changed vehicle motion owner ' + name)
    if INCLUDE not in emitted:
        emitted = INCLUDE + emitted
    if emitted.count(INCLUDE) != 1:
        raise ValueError('Duplicate TU1.5 motion extension')
    # 144620 remains part of the existing vehicle-transforms registration.
    return emitted, ['11eeb0']
