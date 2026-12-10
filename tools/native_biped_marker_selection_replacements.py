"""Bind the authenticated TU1.5 marker selector in its engine callers."""

import hashlib
import re

from native_isotropic_motion_impulse_replacements import INCLUDE as ANCHOR

HEADER = 'src/gameplay/units/native_tu15_biped_marker_selection.hpp'
INCLUDE = '#include "gameplay/units/native_tu15_biped_marker_selection.hpp"\n'
DECLARATION = 'static void run_186ad0(WorldState &s) {\n'
BOUND = '''    if (s.image == SourcePhysicsContactImage::TitleUpdate15) {
        native_tu15_biped_marker_selection::MarkerSelection{s}.select();
        return;
    }
'''
PINS = frozenset(('9e15c325ad39517715e3f73b3cec862bf0f2fcf71c635ce2db3dca7c6a42e13a',
                  'f9fd547b77b824f6b787f765457ca865157b19a1c9af850281387c105e9e8aa5'))
LIVE_ORIGINAL = '61da8655b8922ef524fcc8e7e140b79d9804251f94f7c423289bdf04b37583b0'
LIVE_PREPARED = 'f50341479e58e8ce19cd32b0033f256bc33d84febd3178f4db3e62e43a7580d8'
LIVE_END = r'.*?^throw std::runtime_error\("Original solver fell outside authenticated CFG"\);\n}'
LIVE_BODY = re.compile('^' + re.escape(DECLARATION) + LIVE_END, re.S | re.M)
LIVE_BOUND = DECLARATION + '    halo2::native_tu15_biped_marker_selection::MarkerSelection{s}.select();\n}'
LIVE_CALLS = ('s.push(0x1cd982u,0x1cd987u);run_186ad0(s);', 's.push(0xe3708u,0xe370du);run_186ad0(s);')
LIVE_PARENTS = ('1cd7f0', 'e3440')
LIVE_ENTRY = ('''void source_run_physics_live_support_tu15(M &m,std::uint32_t entry,
    SourcePhysicsContactRuntimeAbi &abi,FP fp,
    const SourcePhysicsContactRuntimeServices &services,const O &observe) {
    constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;
    FpScope scope(fp);LiveState s{m,observe,services,image};s.load(abi);
''')
SETUP_INCLUDE = '#include "physics/runtime/native_tu15_marker_body_setup.hpp"\n'
SETUP_BOUND = '''    if (halo2::native_tu15_marker_body_setup::BodySetup{s}.skip_body_weights(
        [](auto &v) { run_259b0(v); })) goto Le3856;
'''
SETUP_RAW = 'b200c02dc9a6160145ad7bee34f09b8e2c6bf5bdaf9a71dd82a7567a14769675'
SETUP_PREPARED = 'd957715fdff7a7bab0880843151dc8df79373aaecfa0f9817adda7981d2f3956'
SETUP_PARENT = re.compile(r'^static void run_e3440\(WorldState &s\) \{\n' + LIVE_END, re.S | re.M)
SETUP_LOOP = 'Le37e0: '
WEIGHT_INCLUDE = '#include "physics/runtime/native_tu15_marker_weighted_center.hpp"\n'
WEIGHT_ACCUMULATE = '''    if (halo2::native_tu15_marker_weighted_center::WeightedCenter{s}.accumulate_body()) goto Le37e0;
'''
WEIGHT_DIRECTION = '''Le3856:
    halo2::native_tu15_marker_weighted_center::WeightedCenter{s}.normalize_displacement(
        [](auto &v) { run_30bd0(v); });
'''
WEIGHT_RAW = ('7ddaf6bed38719eaceb4ed62f687cfa13a1a469422617b0fe4a652c2e718f786',
              '04a61259aa60e19947b6f10872e50a0a481187211e83d11be8e4478794f522ac')
WEIGHT_PREPARED = ('49cd518deb7fbccea84f6d83bce35f27237808b11fbae09c9a72ac32a376bba4',
                   '30ca04ea3a7c39d11dcfa8732be216e0f71a758d82e01d1c49d785fd4b4b15bc')


def authenticate(source):
    match = re.search('^' + re.escape(DECLARATION) + r'(.*?)^}', source, re.S | re.M)
    if not match or hashlib.sha256(match[1].encode()).hexdigest() not in PINS:
        raise ValueError('Authenticated DeathCycle marker selector changed')


def strip(source):
    if INCLUDE not in source:
        return source
    assert source.count(INCLUDE) == source.count(DECLARATION + BOUND) == 1
    raw = source.replace(INCLUDE, '', 1).replace(DECLARATION + BOUND, DECLARATION, 1)
    authenticate(raw)
    return raw


def install(source):
    if strip(source) != source:
        return source
    assert source.count(ANCHOR) == source.count(DECLARATION) == 1
    authenticate(source)
    return source.replace(ANCHOR, ANCHOR + INCLUDE, 1).replace(DECLARATION, DECLARATION + BOUND, 1)


def install_live_support(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, None
    original = LIVE_BODY.search(canonical)
    if original is None or hashlib.sha256(original[0].encode()).hexdigest() != LIVE_ORIGINAL:
        return prepared, None
    owner = LIVE_BODY.search(prepared)
    selected_sha = hashlib.sha256(owner[0].encode()).hexdigest() if owner else None
    if selected_sha != LIVE_PREPARED or INCLUDE in prepared:
        raise ValueError(f'Authenticated TU1.5 Live Support marker owner changed: {selected_sha}')
    for unit in (canonical, prepared):
        if unit.count(LIVE_ENTRY) != 1:
            raise ValueError('Authenticated TU1.5 Live Support marker entry image changed')
        for parent, call in zip(LIVE_PARENTS, LIVE_CALLS):
            match = re.search(r'^static void run_' + parent + r'\(WorldState &s\) \{\n' + LIVE_END,
                              unit, re.S | re.M)
            if match is None or match[0].count(call) != 1:
                raise ValueError(f'Authenticated TU1.5 Live Support marker caller changed: {parent}')
    return INCLUDE + prepared[:owner.start()] + LIVE_BOUND + prepared[owner.end():], LIVE_PREPARED


def install_live_body_setup(canonical, prepared):
    if LIVE_BOUND not in prepared:
        return prepared, None
    parent = SETUP_PARENT.search(canonical)
    current = SETUP_PARENT.search(prepared)
    if not parent or not current:
        raise ValueError('Authenticated marker body setup caller missing')
    raw_start = 'if(s.services.instruction){s.services.instruction(0xe371cu);}'
    selected_start = 's.instruction_literal(0xe371cu);'
    if any(body.count(anchor) != 1 for body, anchor in (
            (parent[0], raw_start), (current[0], selected_start),
            (parent[0], SETUP_LOOP), (current[0], SETUP_LOOP))):
        raise ValueError('Authenticated marker body setup continuation changed')
    raw = parent[0][parent[0].index(raw_start):parent[0].index(SETUP_LOOP)]
    start = current.start() + current[0].index(selected_start)
    end = current.start() + current[0].index(SETUP_LOOP)
    selected_sha = hashlib.sha256(prepared[start:end].encode()).hexdigest()
    if hashlib.sha256(raw.encode()).hexdigest() != SETUP_RAW or selected_sha != SETUP_PREPARED:
        raise ValueError('Authenticated marker body setup body changed')
    return SETUP_INCLUDE + prepared[:start] + SETUP_BOUND + prepared[end:], selected_sha


def install_live_weighted_center(canonical, prepared):
    if SETUP_BOUND not in prepared:
        return prepared, None
    parent = SETUP_PARENT.search(canonical)
    current = SETUP_PARENT.search(prepared)
    if not parent or not current:
        raise ValueError('Authenticated marker weighted-center caller missing')
    raw_points = ('if(s.services.instruction){s.services.instruction(0xe37e9u);}', 'Le3856: ',
                  'if(s.services.instruction){s.services.instruction(0xe38a7u);}')
    selected_points = ('s.instruction_literal(0xe37e9u);', 'Le3856: ', 's.instruction_literal(0xe38a7u);')
    if any(body.count(point) != 1 for body, points in ((parent[0], raw_points), (current[0], selected_points))
           for point in points):
        raise ValueError('Authenticated marker weighted-center boundary changed')
    raw = [parent[0].index(point) for point in raw_points]
    selected = [current[0].index(point) for point in selected_points]
    raw_sha = tuple(hashlib.sha256(parent[0][begin:end].encode()).hexdigest() for begin, end in zip(raw, raw[1:]))
    selected_sha = tuple(hashlib.sha256(current[0][begin:end].encode()).hexdigest()
                         for begin, end in zip(selected, selected[1:]))
    if raw_sha != WEIGHT_RAW or selected_sha != WEIGHT_PREPARED:
        raise ValueError('Authenticated marker weighted-center body changed')
    start, finish = current.start() + selected[0], current.start() + selected[-1]
    return WEIGHT_INCLUDE + prepared[:start] + WEIGHT_ACCUMULATE + WEIGHT_DIRECTION + prepared[finish:], selected_sha
