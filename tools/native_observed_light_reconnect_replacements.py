"""Replace the complete LiveSupport light reconnect ABI without changing child routes."""

import hashlib

from native_frame_misc_replacements import body


ENTRY = 'c4d30'
OWNER = 'source_run_physics_live_support_tu15'
INCLUDE = '#include "rendering/native_observed_light_reconnect.hpp"\n'
PIN = '6a84e498f59f69dbe90ca4718314b4cf9b42fb8af9e1b3f52b4bab535be5c40d'
CHILDREN = ('c2870', 'bac70', '1692e0', 'bad60', '145070', 'c48e0',
            '16d740', '11e600', 'bc330', '1d2f10')


def install(canonical, output, *, literal):
    from specialize_native_operands import INSTRUCTION, group_literal_stack_pops

    source, compiled = (body(text, ENTRY, complete_cfg=True) for text in (canonical, output))
    if (not source or not compiled or f'void {OWNER}(' not in canonical or INCLUDE in output or
            hashlib.sha256(source[0].encode()).hexdigest() != PIN or
            len(INSTRUCTION.findall(source[0])) != 262):
        raise ValueError('Canonical TU1.5 light reconnect body changed')
    for text in (canonical, output):
        if (text.count('case 0xc4d30u:run_c4d30(s);break;') != 1 or
                text.count('case 0xc4d30u:run_c4d30(s);return;') != 1 or
                text.count('s.push(0xc32c7u,0xc32ccu);run_c4d30(s);') != 1 or
                text.count('run_c4d30(s);') != 3 or
                any(f'static void run_{child}(WorldState &);' not in text for child in CHILDREN)):
            raise ValueError('TU1.5 light reconnect ownership changed')
    expected = source[0]
    if literal:
        expected = INSTRUCTION.sub(r's.instruction_literal(\1);', expected)
        expected, _ = group_literal_stack_pops(expected)
    if compiled[0] != expected:
        raise ValueError('Configured TU1.5 light reconnect body changed')

    tag = 'true' if literal else 'false'
    # Original calls are local, including the two calls to 11E600. Child
    # entry capture uses the original return words pushed by the native frame.
    calls = ''.join(f'        case 0x{child}u: run_{child}(active); return;\n' for child in CHILDREN)
    wrapper = (compiled[0].split('\n',1)[0] + '\n'
               f'    halo2::native_observed_light_reconnect::run<{tag}>(s,\n'
               '        [](auto &active, std::uint32_t target, std::uint32_t) {\n'
               '        switch (target) {\n' + calls +
               '        default: throw std::logic_error("Unexpected TU1.5 light reconnect child");\n'
               '        }\n'
               '    });\n}')
    return INCLUDE + output.replace(compiled[0], wrapper, 1), {
        ENTRY: dict(owner=OWNER, original_body_sha256=PIN, observation_sites=262,
                    literal_callbacks=literal, reference_body_retained=False, children=list(CHILDREN))
    }
