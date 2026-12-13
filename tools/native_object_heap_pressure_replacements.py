"""Authenticate the World and fixed MapPack11 heap-pressure kernels."""

import re

from native_model_marker_lookup_replacements import digest, function


INCLUDE = '#include "physics/runtime/native_object_heap_pressure_frame.hpp"\n'
OBSERVATION_PIN = 'e7737aec3da9bece449c5ed4f579cbf69e01b287bf8aed9058f8ab5782d9362a'
WORLD = 'source_run_physics_world_runtime_impl'
FIXED = ('source_run_death_world_scheduler_bodies_1_1', 'source_run_unit_object_graph_1_1')
ENTRIES = {'148740': ('149ad0', 'native_object_heap_pressure_frame', 60),
           '22ecb0': ('2335b0', 'native_world_pressure_2335b0', 16)}
WORLD_PINS = ('aef50576db8b45f5e3762883b7df494fd594dd47db853d4a6ac76fbf8e91586a',
              '5db7065b56e32ac99698189a6590ecf78c2d987addcbc03c397254a2abc0b4cd')
WORLD_SPECIALIZED_PINS = ('a8068182d1f0797bf42b6e27efbeaafedda9c40602d2a1b72e75002e746fd645',
                          '4062fbadd506a8c0614e2db17eaafdfee5bc4e39c037a4039e38e0fd1abbc463')
FIXED_PINS = ('06e248741fb5352195e62b5b4872b249425fce7e85791c11baae709ef93b505b',
              '5388e69c73178077b5f30973270097dcfbd50e8d598c74b71d009ae7b8eaa1b3')
OPERANDS = {'f0340': 'f0340', 'f0384': 'f0384', '148740': '149ad0',
            '1487a1': '149b31', '22ecb0': '2335b0', '451ff8': '456910',
            '465094': '46a134', '465098': '46a138', '46509c': '46a13c',
            '4650a0': '46a140', '4650a4': '46a144', '480da0': '48606c',
            '480da4': '486070', '480da8': '486074'}


def install(canonical, output, *, specialized):
    owners = [owner for owner in (WORLD, *FIXED) if re.search(r'\bvoid '+owner+r'\(', canonical)]
    if len(owners) != 1 or INCLUDE in output:
        raise ValueError('Expected an unbound heap pressure provider')
    owner, = owners
    world = owner == WORLD
    if world:
        resolver = function(canonical, 'selected')
        if any(resolver.count(f'case 0x{disc}u:return 0x{tu15}u;') != 1
               for disc, tu15 in OPERANDS.items()):
            raise ValueError('World heap pressure operand mapping changed')
        if any(digest(function(text, 'world_observation_pc')) != OBSERVATION_PIN for text in (canonical, output)):
            raise ValueError('World heap pressure observation policy changed')
    elif specialized:
        raise ValueError('Fixed MapPack11 heap pressure requires raw operand bindings')

    raw_pins = WORLD_PINS if world else FIXED_PINS
    emitted_pins = WORLD_SPECIALIZED_PINS if specialized else raw_pins
    raw_dispatch, emitted_dispatch = (function(text, 'dispatch') for text in (canonical, output))
    raw_public, emitted_public = (function(text, owner) for text in (canonical, output))
    literal = 'true' if specialized else 'false'
    selected = 's.selected_observation_pcs && s.image == SourcePhysicsContactImage::TitleUpdate15' if world else 'false'
    replaced = {}
    for (disc, (tu15, kernel, sites)), raw_pin, emitted_pin in zip(ENTRIES.items(), raw_pins, emitted_pins, strict=True):
        symbol = 'run_' + disc
        raw, prepared = (function(text, symbol) for text in (canonical, output))
        public_case = f'case 0x{disc}u:{symbol}(s);break;'
        raw_target = f'selected(0x{disc}u,s.image)' if world else f'0x{disc}u'
        emitted_target = (f'(s.image==SourcePhysicsContactImage::MapPack11?0x{disc}u:0x{tu15}u)'
                          if specialized else raw_target)
        if (digest(raw) != raw_pin or digest(prepared) != emitted_pin or
                raw_dispatch.count(f'if(target=={raw_target}){{{symbol}(s);return;}}') != 1 or
                emitted_dispatch.count(f'if(target=={emitted_target}){{{symbol}(s);return;}}') != 1 or
                raw_public.count(public_case) != 1 or emitted_public.count(public_case) != 1):
            raise ValueError(f'{owner} heap pressure entry {disc} or dispatch route changed')
        signature = prepared.split('\n', 1)[0]
        replacement = (f'{signature}\n'
                       f'    {kernel}::run(s, native_world_pressure_2335b0::Observations<{literal}>{{{selected}}});\n'
                       '}')
        output = output.replace(prepared, replacement, 1)
        replaced[disc] = dict(owner=owner, tu15_entry=tu15 if world else None, canonical_entry=disc,
                              canonical_body_sha256=raw_pin, observation_sites=sites, literal_callbacks=specialized)
    return INCLUDE + output, replaced
