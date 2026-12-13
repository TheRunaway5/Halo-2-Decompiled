"""Bind the authenticated two-instruction World vtable queries."""

from native_model_marker_lookup_replacements import digest, function


INCLUDE = '#include "physics/runtime/native_world_constant_queries.hpp"\n'
OBSERVATION_PIN = 'e7737aec3da9bece449c5ed4f579cbf69e01b287bf8aed9058f8ab5782d9362a'
QUERIES = {
    '9b560': ('31dd70', 5, 'a523d4b3f859c316cd8317d2f8c9e06a4ae1e0079758ee23eee78be4ac800bf1'),
    '9d5a0': ('31d520', 2, '9b21897979e5de23225ea002b768bfeb8ca049324a419e66e980f2b84c00f90f'),
    '9d8e0': ('ad390', 8, 'e641b4a6e5514f3ab20a17ac7ba87ebdd9f4920e17ccdbdb8e22d1cd871aa623'),
    '9d900': ('2e8cf0', 4, '5fbe9550d200bc2ddd70a61def27b10dd8c7617b827e71f58f9472053590c838'),
    '9ddc0': ('ab4b0', 24, '9d29f104407ede27c52e0ce2b319eee3fb81b7e3fd6a0d5513de60b3d9640103'),
    'a0120': ('a9520', 23, '1990fa2483f5b6f1b6e2879902c151c324f0f54300d269bacbe9eb0500b49de5'),
    'a47b0': ('adb50', 20, '54df35736b8e3751050623400099f0726b6277dcb82ab453348f33a8c0fcc0c9'),
    '31b250': ('31ede0', 7, '8d21b83215efe650284d0ef7040f6c40a4b2e3b9a0ecc320d38b2b9c327801a4'),
    '31f8a0': ('323420', 128, 'c528bc2b2835a718d448b3df7443bda34ace9e7f4a3b1aac9df3661570450ea9'),
}


def install(canonical, output, *, specialized):
    if INCLUDE in output:
        raise ValueError('World constant queries already bound')
    for text in (canonical, output):
        if digest(function(text, 'world_observation_pc')) != OBSERVATION_PIN:
            raise ValueError('World constant query observation policy changed')

    raw_dispatch, prepared_dispatch = (function(text, 'dispatch') for text in (canonical, output))
    resolver = function(canonical, 'selected')
    entries = {}
    for disc, (tu15, value, pin) in QUERIES.items():
        symbol = f'run_{disc}'
        raw = function(canonical, symbol)
        current = function(output, symbol)
        public = f'case 0x{disc}u:{symbol}(s);break;'
        raw_target = f'selected(0x{disc}u,s.image)'
        prepared_target = (f'(s.image==SourcePhysicsContactImage::MapPack11?0x{disc}u:0x{tu15}u)'
                           if specialized else raw_target)
        if (digest(raw) != pin or current != raw or
                resolver.count(f'case 0x{disc}u:return 0x{tu15}u;') != 1 or
                raw_dispatch.count(f'if(target=={raw_target}){{{symbol}(s);return;}}') != 1 or
                prepared_dispatch.count(f'if(target=={prepared_target}){{{symbol}(s);return;}}') != 1 or
                canonical.count(public) != 1 or output.count(public) != 1):
            raise ValueError(f'World constant query {disc} body or dispatch route changed')
        replacement = (
            f'static void {symbol}(ObservedWorldState &s) {{\n'
            f'    halo2::native_world_constant_queries::return_value<{value}u>(s, [&](std::uint32_t offset) {{\n'
            f'        return world_observation_pc(0x{disc}u + offset, 0x{tu15}u + offset, s);\n'
            '    });\n'
            '}')
        output = output.replace(current, replacement, 1)
        entries[disc] = dict(canonical_entry=disc, tu15_entry=tu15, return_value=value,
                             canonical_body_sha256=pin, observation_sites=2, literal_callbacks=False)
    return INCLUDE + output, entries
