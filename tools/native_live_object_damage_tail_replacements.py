"""Bind the TU1.5 LiveSupport damage tail using the paired native damage phases."""

from hashlib import sha256

from native_frame_misc_replacements import OBJECT_DAMAGE_BODY, object_damage_setup_bound


INCLUDE = '#include "gameplay/units/native_tu15_damage_tail_observation.hpp"\n'
ORIGINAL = 'adaab51d9e602ec74f1d9be522a80d254945ec680a367613bbeef5c599981c94'
PREPARED = 'e036d53e069ac8abe3016037faf2044fa7c1cb3940b7183a464ec357a6551474'
FIRST = 'Lda538:'
END = 'throw std::runtime_error("Original solver fell outside authenticated CFG");'
OBSERVE = 'halo2::native_tu15_damage_tail_observation::LivePc{}'
CONTINUATION = '\n' + object_damage_setup_bound('da180', 'after_model')

PHASES = {
    'da538': ('ancestor_amount', 'DamageAncestorAmount'),
    'da55e': ('shield', 'DamageShield'),
    'da5d7': ('vitality_dispatch', 'DamageVitalityDispatch'),
    'da681': ('body_dispatch', 'DamageBodyDispatch'),
    'da6dd': ('reporting_setup', 'DamageReportingSetup'),
    'da777': ('reporting_aftermath', 'DamageReportingAftermath'),
    'da7ab': ('report_dispatch', 'DamageReportDispatch'),
    'da7c6': ('report_delivery', 'DamageReportDelivery'),
    'da7e7': ('iteration_finish', 'DamageIterationFinish'),
    'da81c': ('epilogue', 'DamageEpilogue'),
}


def initialize(entry, extra=''):
    namespace, name = PHASES[entry]
    return f'halo2::native_tu15_damage_{namespace}::{name}{{s, {OBSERVE}{extra}}}'


BOUND = f'''Lda538:
    {initialize('da538', ', halo2::native_tu15_leaves::ordered_mul_ss')}.apply(
        [](auto &v) {{ dispatch(v, 0xde780u, 0xda54du, false); }});
    {initialize('da55e')}.apply(
        [](auto &v) {{ dispatch(v, 0xd8fc0u, 0xda59eu, false); }},
        [](auto &v) {{ dispatch(v, 0xd8d50u, 0xda5c3u, false); }});
    {initialize('da5d7')}.apply(
        [](auto &v) {{ dispatch(v, 0xdb660u, 0xda62eu, false); }},
        [](auto &v) {{ dispatch(v, 0xdd760u, 0xda67cu, false); }});
    {initialize('da681')}.apply(
        [](auto &v) {{ dispatch(v, 0xda830u, 0xda6bcu, false); }},
        [](auto &v) {{ dispatch(v, 0xdb200u, 0xda6d4u, false); }});
    {initialize('da6dd')}.apply(
        [](auto &v) {{ dispatch(v, 0xb9390u, 0xda76du, false); }});
Lda777:
    {initialize('da777')}.apply(
        [](auto &v) {{ dispatch(v, 0xde1d0u, 0xda7a6u, false); }});
    {initialize('da7ab')}.apply(
        [](auto &v) {{ dispatch(v, 0xdb9e0u, 0xda7c1u, false); }});
    {initialize('da7c6')}.apply(
        [](auto &v) {{ dispatch(v, 0xdbb90u, 0xda7e2u, false); }});
    if ({initialize('da7e7')}.advance([](auto &v) {{ run_ba570(v); }})) goto Lda1b2;
Lda81c:
    {initialize('da81c')}.finish();
    return;
'''


def tail(owner):
    first, last = owner.index(FIRST), owner.index(END)
    return first, last, owner[first:last]


def install(canonical, prepared):
    original, owner = OBJECT_DAMAGE_BODY.search(canonical), OBJECT_DAMAGE_BODY.search(prepared)
    assert original and owner and owner[0].count(CONTINUATION) == 1
    _, _, raw = tail(original[0])
    if sha256(raw.encode()).hexdigest() != ORIGINAL:
        raise ValueError('Authenticated LiveSupport damage tail changed')
    first, last, current = tail(owner[0])
    if prepared.count(INCLUDE) == 1 and current == BOUND:
        return prepared, sha256(owner[0][owner[0].index(CONTINUATION):].encode()).hexdigest()
    if INCLUDE in prepared or sha256(current.encode()).hexdigest() != PREPARED:
        raise ValueError('Prepared LiveSupport damage tail changed')
    body = owner[0][:first] + BOUND + owner[0][last:]
    headers = ''.join(f'#include "gameplay/units/native_tu15_damage_{name}.hpp"\n' for name, _ in PHASES.values())
    headers += '#include "physics/runtime/native_tu15_matrix_leaves.hpp"\n'
    output = INCLUDE + headers + prepared[:owner.start()] + body + prepared[owner.end():]
    return output, sha256(body[body.index(CONTINUATION):].encode()).hexdigest()
