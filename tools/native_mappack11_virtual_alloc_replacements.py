"""Bind the mixed-image PoolStartup virtual allocation frame."""

import re

from native_frame_misc_replacements import markers
from native_model_marker_lookup_replacements import digest, function


NAME = 'run_33785c'
PUBLIC = 'source_run_physics_pool_startup_runtime'
PUBLIC_PIN = '6552fbd53efe2113975f5b564d8bccf2148169576408b1eef743cf67b883b4c3'
SELECTED_PIN = 'be2c1863908128002b1b89cb7fae12467fde560f5f6c6416afd378731054b640'
BODY_PINS = ('7e92b1daf329b19fa155b0c6fedd86257b2176e66a0325e7d81d0e32385bf133',
             'f9152bb3231c5d49c40d16a73bafa00ed75556ed38296fd04b6e0a4e5d6d2fcb')
DISPATCH_PINS = ('78ec415f4ac450c37063e687b68c3697c824d25e915933b774c4567136f0425f',
                 '3ac456eb16dba94d02f70f10a45546963105d6eb36dbbf84a28ff6b698453c9d')
REFERENCE_PIN = '6b7ffaa00a5ab9c63c5cf8bf7b63a122e2bd5346ad9ee2aa42290e2d5f82ceb5'
REFERENCE_INCLUDE = '#include "physics/native_tu15_win32_virtual_alloc_thunk.hpp"\n'
INCLUDE = '#include "physics/runtime/native_legacy_virtual_alloc_wrapper.hpp"\n'


def install_pool(canonical, output, *, specialized):
    original = function(canonical, NAME)
    current = function(output, NAME)
    if (digest(original) != BODY_PINS[0] or digest(current) != BODY_PINS[specialized] or
            digest(function(canonical, 'dispatch')) != DISPATCH_PINS[0] or
            digest(function(output, 'dispatch')) != DISPATCH_PINS[specialized] or
            digest(function(canonical, PUBLIC)) != PUBLIC_PIN or
            function(output, PUBLIC) != function(canonical, PUBLIC) or
            digest(function(canonical, 'selected')) != SELECTED_PIN or
            function(output, 'selected') != function(canonical, 'selected')):
        raise ValueError('PoolStartup mixed virtual allocation frame or route drifted')
    replacement = '''static void run_33785c(WorldState &s) {
    halo2::native_legacy_virtual_alloc_wrapper::run(s, s.image,
        [](auto &child, auto target, auto site) { dispatch(child, target, site, false); });
}'''
    output = output.replace(current, replacement, 1)
    if specialized:
        begin, end, *_ = markers('33785c')
        references = re.compile(re.escape(begin) + r'.*?' + re.escape(end), re.S)
        copies = references.findall(output)
        if (len(copies) != 1 or digest(copies[0]) != REFERENCE_PIN or output.count(REFERENCE_INCLUDE) != 1):
            raise ValueError('PoolStartup mixed virtual allocation reference drifted')
        output = references.sub('', output, count=1)
        output = output.replace(REFERENCE_INCLUDE, '', 1)
    return INCLUDE + output, dict(
        entry='33785c', image='MapPack11/TitleUpdate15', provider='pool',
        canonical_sha256=BODY_PINS[0], compiler_input_sha256=BODY_PINS[specialized],
        observation_sites=19, literal_callbacks=False,
        observation_policy='selected instruction/return/operand addresses and canonical store/child call sites')
