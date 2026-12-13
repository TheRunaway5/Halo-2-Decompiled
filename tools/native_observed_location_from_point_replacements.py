"""Bind the complete TU1.5 point-location parent to its typed kernel."""

import hashlib
import re

import native_frame_misc_replacements as frame
from native_model_marker_lookup_replacements import function


ENTRY = '11e600'
INCLUDE = '#include "physics/runtime/native_observed_location_from_point.hpp"\n'
LIVE_PIN = 'd858ebbe82775ad8e8fed77aa83bb7790a781a4bef9a0c6dc2a4e2d3d48dc30d'
VEHICLE_PIN = 'ab9043614cb907633de89f2996d72ac409998b52657f9106631b4eae1f056bf9'
PUBLIC = 'case 0x11e600u:run_11e600(s);break;'
CHILD = 's.push(0x11e626u,0x11e62bu);run_14cdb0(s);'


def binding(owner, digest, literal):
    return {ENTRY: dict(owner=owner, original_body_sha256=digest, observation_sites=27,
                        literal_callbacks=literal, reference_body_retained=False)}


def wrapper(original, literal):
    tag = 'true' if literal else 'false'
    return (original.split('\n', 1)[0]+'\n'
            f'    halo2::native_observed_location_from_point::run<{tag}>(s,run_14cdb0);\n}}')


def install_live(canonical, output, *, literal):
    from specialize_native_operands import INSTRUCTION

    owner = 'source_run_physics_live_support_tu15'
    source, compiled = (frame.body(text, ENTRY, complete_cfg=True) for text in (canonical, output))
    if (not source or not compiled or INCLUDE in output or
            hashlib.sha256(source[0].encode()).hexdigest() != LIVE_PIN or
            len(INSTRUCTION.findall(source[0])) != 27 or source[0].count(CHILD) != 1):
        raise ValueError('Canonical TU1.5 LiveSupport point location changed')
    for text in canonical, output:
        if (text.count(f'void {owner}(') != 1 or text.count(PUBLIC) != 1 or
                text.count('case 0x11e600u:run_11e600(s);return;') != 1 or
                text.count('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;') != 1):
            raise ValueError('TU1.5 LiveSupport point location dispatch changed')
    expected = source[0]
    if literal:
        begin, end, _, _ = frame.markers(ENTRY)
        opening = expected.index('{')+1
        expected = expected[:opening]+frame.prefix(ENTRY, source)+expected[opening:]
        expected = INSTRUCTION.sub(r's.instruction_literal(\1);', expected)
        reference = begin+frame.reference(ENTRY, source)+end
        if output.count(reference) != 1:
            raise ValueError('Configured TU1.5 LiveSupport point location reference changed')
        output = output.replace(reference, '', 1)
    if (compiled[0] != expected or compiled[0].count(CHILD) != 1 or
            'case 0x11e600u: run_11e600(active); return;' not in output):
        raise ValueError('Configured TU1.5 LiveSupport point location or light caller changed')
    return INCLUDE+output.replace(compiled[0], wrapper(compiled[0], literal), 1), binding(owner, LIVE_PIN, literal)


def install_vehicle(canonical, output):
    owner = 'source_run_physics_vehicle_environment_state_runtime'
    source, compiled = (function(text, 'run_'+ENTRY) for text in (canonical, output))
    callback = r'if\(s\.services\.instruction\)s\.services\.instruction\(0x[\da-f]+u\);'
    if (INCLUDE in output or hashlib.sha256(source.encode()).hexdigest() != VEHICLE_PIN or
            compiled != source or len(re.findall(callback, source)) != 27 or source.count(CHILD) != 1):
        raise ValueError('Canonical TU1.5 vehicle point location changed')
    for text in canonical, output:
        if function(text, owner).count(PUBLIC) != 1:
            raise ValueError('TU1.5 vehicle point location dispatch changed')
    return INCLUDE+output.replace(compiled, wrapper(compiled, False), 1), binding(owner, VEHICLE_PIN, False)
