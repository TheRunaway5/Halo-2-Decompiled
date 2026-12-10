"""Bind the actual TU1.5 linear body-velocity functions in phantom force."""

from hashlib import sha256
import re


INCLUDE = '#include "physics/runtime/native_tu15_body_velocity_frame.hpp"\n'
OWNERS = {
    '1d92c0': ('7b98101118beccbd417a61e51a75e5a5f61fa52f6ae4642c22e7561734cf9255', 'add_body_linear'),
    '1d9080': ('6012eed866877b0f3783c5da72ddb86b4badb09582e89593a9289047acaa9061', 'set_body_linear'),
    '315c90': ('c5c54076470c425226e286c12459f70e550e2df12274209547d74e1777a16ee1', 'query_island'),
    '315cb0': ('6450fbb4dfc51d8734e53ff93a335b55c718ef8f819e418b9db98614b3a14f48', 'wake_body'),
    '3239f0': ('86fc1561fa09171d7358781c48314467e583af645c32fda47c212c5de11712b2', 'set_motion_linear'),
}


def install(text):
    if '#include "halo2/physics_phantom_force_tu15.hpp"' not in text:
        raise ValueError('Linear body-velocity unit differs')
    for entry, (pin, operation) in OWNERS.items():
        spans = list(re.finditer(rf'^void run_{entry}\(MathState &s\) {{\n(.*?)^}}', text, re.M | re.S))
        dispatch = f'case 0x{entry}u:run_{entry}(s);break;'
        if len(spans) != 1 or text.count(dispatch) != 1:
            raise ValueError(f'Linear body-velocity owner {entry} is unavailable')
        body = spans[0]
        native = f'    halo2::native_body_velocity_frame_detail::{operation}(s);\n'
        if body[1] == native:
            continue
        if sha256(body[1].encode()).hexdigest() != pin or INCLUDE in text:
            raise ValueError(f'Linear body-velocity owner {entry} changed')
        text = text[:body.start(1)] + native + text[body.end(1):]
    if INCLUDE not in text:
        text = INCLUDE + text
    if text.count(INCLUDE) != 1:
        raise ValueError('Linear body-velocity include multiplicity differs')
    return text
