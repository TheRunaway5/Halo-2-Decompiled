"""Bind TU1.5 portal traversal and ordered output in the scene unit."""

import hashlib
import re


INCLUDE = '#include "audio/native_tu15_portal_selection_output.hpp"\n'
OWNER = re.compile(r'^static void run_190520\(WorldState &s\) \{\n.*?^\}', re.M | re.S)
PREFIX_SHA256 = '71d65b788627603e9e04a16fb1acd776d250e4b034bba80a2f1cc5b656f4a20c'
WALK_SHA256 = '192601202b19dd5da67abd3622abbe37fb3ddecd749ed3e2356264925226f0f0'
WALK = 'L1905d0: '
OUTPUT = 'L19072f: '
EVALUATE = re.compile(r'^(?=(?:if\(s\.services\.instruction\)\{s\.services\.instruction|s\.instruction_literal)\(0x19062au\))', re.M)
RESUME = re.compile(r'^(?=(?:if\(s\.services\.instruction\)\{s\.services\.instruction|s\.instruction_literal)\(0x190657u\))', re.M)
HOOK = '''    switch (halo2::native_portal_selection_seed::enter(s)) {
    case halo2::native_portal_selection_seed::Next::walk_portals: goto L1905d0;
    case halo2::native_portal_selection_seed::Next::prepare_output: goto L19072f;
    case halo2::native_portal_selection_seed::Next::translated: break;
    }
'''
WALK_HOOK = '''    switch (halo2::native_portal_selection_seed::%s(s)) {
    case halo2::native_portal_selection_seed::WalkNext::evaluate_link: goto native_portal_evaluate_link;
    case halo2::native_portal_selection_seed::WalkNext::prepare_output: goto L19072f;
    case halo2::native_portal_selection_seed::WalkNext::translated: break;
    }
'''
BEFORE = WALK_HOOK % 'walk_before_children'
AFTER = WALK_HOOK % 'walk_after_children'
LABEL = 'native_portal_evaluate_link:\n'
FULL_SHA256 = '2b7a311b33810af4067394e252ac746142f859065cc865e026bc318d297a98b7'
LINK = '''    {
        using namespace halo2::native_portal_selection_seed;
        const auto progress = evaluate_link(s,
            [](auto &v) { dispatch(v, 0x253070u, 0x190638u, false); },
            [](auto &v) { run_14dd70(v); });
        if (progress == Progress::linked) goto native_portal_linked;
        if (progress == Progress::complete) goto native_portal_resolved;
    }
'''
PUBLISH = '''    {
        using namespace halo2::native_portal_selection_seed;
        using Gain = halo2::native_portal_selection_seed::detail::GainMath<native_fldl2e, native_frndint,
            native_f2xm1, native_fscale, native_single_spill>;
        const auto progress = publish<Gain>(s, [](auto &v, auto target, auto pc) {
            if (target == 0x140910u) dispatch(v, 0x140910u, pc, false);
            else run_220200(v);
        });
        if (progress == Progress::complete) return;
        if (progress == Progress::sorted) goto native_portal_sorted;
        if (progress == Progress::converted) goto native_portal_converted;
    }
'''


def continuation(body, site, label):
    start = re.compile(r'^(?=(?:if\(s\.services\.instruction\)\{s\.services\.instruction|s\.instruction_literal)'
                       + rf'\(0x{site}u\))', re.M)
    if len(start.findall(body)) != 1:
        raise ValueError(f'Expected one portal selection return at {site}')
    return start.sub(f'native_portal_{label}:\n', body, count=1)


def install(canonical, prepared):
    if 'void source_run_scene_device_constructor_tu15(' not in canonical:
        return prepared, False
    original, active = OWNER.search(canonical), OWNER.search(prepared)
    if not original or not active:
        raise ValueError('Missing TU1.5 audio portal selection owner')
    if any(body.count(label) != 1 for body in (original[0], active[0]) for label in (WALK, OUTPUT.rstrip())):
        raise ValueError('TU1.5 audio portal seed or continuation changed')
    prefix, _, remainder = original[0].partition(WALK)
    walk, _, _ = remainder.partition(OUTPUT)
    if (hashlib.sha256(prefix.encode()).hexdigest() != PREFIX_SHA256 or
            hashlib.sha256((WALK + walk).encode()).hexdigest() != WALK_SHA256 or
            len(EVALUATE.findall(active[0])) != 1 or len(RESUME.findall(active[0])) != 1):
        raise ValueError('TU1.5 audio portal traversal source changed')
    if hashlib.sha256(original[0].encode()).hexdigest() != FULL_SHA256:
        raise ValueError('TU1.5 portal output source changed')
    markers = (HOOK, BEFORE, AFTER, LABEL, LINK, PUBLISH)
    if prepared.count(INCLUDE) == 1 and all(active[0].count(marker) == 1 for marker in markers):
        return prepared, True
    if OUTPUT not in active[0] or INCLUDE in prepared or any(marker in active[0] for marker in markers):
        raise ValueError('Partially installed TU1.5 audio portal traversal')
    body = active[0].replace(WALK, WALK + '\n' + BEFORE, 1)
    body = EVALUATE.sub(LABEL + LINK, body, count=1)
    body = continuation(body, '19063d', 'linked')
    body = RESUME.sub('native_portal_resolved:\n' + AFTER, body, count=1)
    body = body.replace(OUTPUT, OUTPUT.rstrip() + '\n' + PUBLISH, 1)
    body = continuation(body, '190784', 'sorted')
    body = continuation(body, '1909bd', 'converted')
    position = body.index('\n') + 1
    body = body[:position] + HOOK + body[position:]
    return INCLUDE + prepared[:active.start()] + body + prepared[active.end():], True
