"""Bind original TU1.5 map collision queries, callbacks and ordered matrix copies."""

import re

from native_frame_world_queries import Owner, digest
from native_frame_world_update import MAP_SELECTOR

INCLUDE = '#include "physics/runtime/native_tu15_frame_map_support.hpp"\n'
BRANCH = 'f9dd3148e1655b79fa33954e3ba0c089f6c463e56d41e2cd1642b375efaedbc6'
OWNERS = {
    '50680': Owner('50680', '507cb', 89, 3, 'seed_block()', 'seed effect block',
        '150c0b5e95d62a91ff1a367764e885842b94d454c74d4a6d3c45b60304d79ea7',
        'abc5402b48c43e04f3931399cd277d9ea9c310c2be9a7c675c816b9619d64334'),
    'c5b00': Owner('c5b00', 'c5ced', 150, 2, 'attach_effect()', 'attach or refresh effect',
        'ff09c4a3195d333af9f178379e06d2d7b937f506ed66234de84c7d77b7aba7b6',
        '0f17b46aaefe66e31c9fd8997cb50f7514c72b5cab73f42acef7851e4f25d042'),
    '1f7330': Owner('1f7330', '1f7694', 224, 2, 'object_shape()', 'resolve object shape transform',
        'e71d01bc2e8623680ad1e79bc89b0a5c4ec43c4367fc314814fbe822b2505dae',
        '7c9e4d6cd6634503253422ae98ec0438ce5ba5dea2908b196de18fdf32bf00ce'),
    '2f75f0': Owner('2f75f0', '2f7717', 88, 2, 'transform_agent()', 'create transformed child agent',
        'af30c05b7a302a2223e01ca2f9b2b8afb39b7ddcff2ccbab2ce84164f64e3f86',
        'e2bb9dbc055263bcb62ffb7ff50eee8313d55115fd79f555f5298f428ae29216'),
    '1806f0': Owner('1806f0', '18077f', 47, 4, 'retire_render_row()', 'unlink render row and release datum',
        '642bf955787406d6d38a8cb95b4dc04c7f59a0b7a537681b851b59a2b550fc2a',
        '8f27edcb52cf1731e11dce14dd1799a54427f6b4b813f479f0c57c95528f206e'),
    '2e88b0': Owner('2e88b0', '2e88fc', 23, 4, 'transform_shape()', 'initialize transform shape and retain child',
        'f1b87e5031492f15d9c1ee4644fcd5715ad5938d6f0151493210d2a4f7c055a1',
        '63abf6654c7e977a1fbe3b4e0d4a24c3008f745715fb2cd63b14c423b5f08ac9'),
    '2f5e60': Owner('2f5e60', '2f5f62', 95, 3, 'collection()', 'iterate filtered shape children',
        'ac8024afe139841cb2bb771f572f82b675d67a2be6ac734f68fb2ccabbe0df98',
        'aeaf1cee2b1062a8a0fc3d5f6e23fc8559378718cb43980c49f1f5b975bca07f'),
    '2f2930': Owner('2f2930', '2f298d', 24, 2, 'closest<0x2f2930>()', 'closest point collector',
        '8b5e54f6773f7131a54ee22acc7d283b12160d0df78b198c7825a53607252fa1',
        'd1222e9dd71337fe32e6d5890d01f9cd9b4a5183dc3494b4aa98712065ecb304'),
    '2f6390': Owner('2f6390', '2f63ed', 24, 2, 'closest<0x2f6390>()', 'collection closest point collector',
        '73a3000fb30239c1294d855b971ff0222ce4feb2dd8630d9590ce602275ee3bc',
        '687daea0032982bb97b34ec4e2575c646cd0f16e475682bad8e11ea9a90b6906'),
    '2e4820': Owner('2e4820', '2e4863', 24, 3, 'transpose()', 'ordered rotation transpose',
        'c20ef43ca6c302ccb91eeb07ec7046a44d08fd4d87a6c68a357e8e3000132d8e',
        '7b0cace261b4315812c820b938c73440ab3ee4c89cddb3da7b3c78fc2a3941aa'),
    '30a960': Owner('30a960', '30aa32', 66, 3, 'quantize()', 'quantize collision sphere',
        '2db5ec52f8c40e31f4c7a544d079eadc050b21a9b410582e0bf0881e8df689eb',
        '975e398be0493cc8287d1f21cd1509feb5ae8c3da02215bb5407e91c4499d9d1'),
    '315e10': Owner('315e10', '315e44', 18, 4, 'subscribe()', 'register constraint listener',
        '8ac9c587c9e74e9a23d96ac204b157eea588420cac0e70efe3aa0be985140e77',
        'fc71fe858d429ac73acb56395d3b4d855ca7db69bfc62ebbe1e5156574004454'),
    '30a320': Owner('30a320', '30a86a', 434, 6, 'traverse(canonical_branch)', 'MOPP sphere traversal',
        'f259d25f6660f1beb3a2bcac39608f0c8de8028bc279a02fd42c16a25a6c99fb',
        '3b2a4808dcf6635de5edb2f0cbd7ce4edba1d74e931147a7937199e36788c032'),
    '325bd0': Owner('325bd0', '325c2e', 40, 3, 'replace<0x325bd0>()', 'replace first constraint listener binding',
        'f29c557afd16b72a676a4d1485a317c944269839a990459abca7ba6164f053e0',
        '4a3fbae981e990c9018f3c9ba146dab536bb40e4b75e38ef91937a1432b629bc'),
    '325c40': Owner('325c40', '325c9e', 40, 3, 'replace<0x325c40>()', 'replace second constraint listener binding',
        '3a0d5fdfda7d5235aab8d704aac6dca6dd72c7af227c6bbbbe27ae86d1c12c87',
        '3f94564cb3cf436dce2ae3c2e5630f2fde2b484ee004a651b3812bdd6f0255dc'),
    '2e9610': Owner('2e9610', '2e9631', 15, 2, 'sphere()', 'open MOPP sphere query',
        'a125dab4fd10e3ef0519dd67d8af955fd40837fa4bb28bc26bbc60e37aff354d',
        'c00cb9579672f7b204318a43b5ea228153005d1ae9fa7d78da0afebcb2df4587'),
}
DIRECT = {
    'c5b00': {'c5cd4': '50680'},
    '1f7330': {'1f7409': '2e88b0', '1f752b': '212c70', '1f7570': '2e88b0'},
    '2f75f0': {'2f769d': '2e44d0'},
    '2f2930': {'2f297a': '2f20f0'},
    '2f6390': {'2f63da': '2f5e60'},
    '325bd0': {'325be3': '315e10', '325bf1': '315d10'},
    '325c40': {'325c53': '315e10', '325c61': '315d10'},
    '2e9610': {'2e9629': '30a960'},
    '30a960': {'30aa28': '30a320'},
    '30a320': {'30a487': '30a320', '30a4c4': '30a320', '30a532': '30a320',
               '30a7b2': '2e3080', '30a7c7': '2e30e0'},
}
RETURNS = {
    'c5b00': ('c5bae', 'c5bbb', 'c5bcc', 'c5c2e', 'c5c3f', 'c5c4d', 'c5c6e', 'c5cd9'),
    '1f7330': ('1f740e', '1f7425', '1f743c', '1f7530', '1f7575', '1f758f', '1f75a6'),
    '2f75f0': ('2f7623', '2f76a2', '2f76c9', '2f76d5', '2f76f5'),
    '2f5e60': ('2f5eb3', '2f5ebe', '2f5edf', '2f5ef1', '2f5f00', '2f5f20', '2f5f2b'),
    '2f2930': ('2f297f',), '2f6390': ('2f63df',),
    '315e10': ('315e31',),
    '325bd0': ('325be8', '325bf6', '325c0a', '325c28'),
    '325c40': ('325c58', '325c66', '325c7a', '325c98'),
    '2e9610': ('2e962e',), '30a960': ('30aa2d',),
    '30a320': ('30a48c', '30a4c9', '30a537', '30a7b1', '30a7b7', '30a7c5', '30a7cc', '30a850'),
}
# RDTSC and the last iteration of an inline REP may enable tracing.
OBSERVATIONS = {
    '50680': ('5068d',),
    '2f5e60': ('2f5e85', '2f5f48'),
    '30a320': ('30a6a2', '30a6d2', '30a714', '30a788'),
}


def body(source, name):
    start = source.index(f'static void run_{name}(WorldState &s) {{\n')
    end = '\nthrow std::runtime_error("Original solver fell outside authenticated CFG");\n}'
    return source[start:source.index(end, start) + len(end)]


def continuations(name):
    return RETURNS.get(name, ()) + OBSERVATIONS.get(name, ())


def bridge(name):
    owner = OWNERS[name]
    cases = ''.join(f'case 0x{pc}u:goto L{pc};' for pc in continuations(name))
    child = 'nullptr'
    if name == '1806f0':
        child = '[](auto &v,std::uint32_t site,std::uint32_t target){dispatch(v,target,site,true);}'
    elif name in RETURNS:
        child = '[](auto &v,std::uint32_t site,std::uint32_t target){'
        if name in DIRECT:
            child += 'switch(site){'
            child += ''.join(f'case 0x{pc}u:run_{callee}(v);return;'
                             for pc, callee in DIRECT[name].items())
            child += 'default:break;}'
        if len(DIRECT.get(name, {})) == len(RETURNS[name]):
            child += '(void)target;throw std::logic_error("Unknown TU1.5 map support child");}'
        else:
            child += 'dispatch(v,target,site,false);}'
    method = ('template ' if '<' in owner.method else '') + owner.method
    return (f'    switch (halo2::native_frame_map_support::run<0x{name}u,0x{owner.last}u>'
            f'(s,{child},[](auto &frame){{frame.{method};}})) {{\n'
            f'    case 0:return;case 0xffffffffu:break;{cases}\n'
            '    default:throw std::logic_error("Unknown TU1.5 map support continuation");\n'
            '    }\n')


def install(canonical, prepared):
    if INCLUDE in prepared or 'void source_run_map_world_support_tu15(' not in canonical:
        raise ValueError('TU1.5 MapWorldSupport installation order changed')
    for method, expected in (('selected', MAP_SELECTOR), ('canonical_branch', BRANCH)):
        selector = re.search(rf'^std::uint32_t {method}\([^\n]+', canonical, re.M)
        if not selector or digest(selector[0]) != expected:
            raise ValueError(f'TU1.5 map support {method} changed')
    labels = {}
    for name, owner in OWNERS.items():
        source = body(canonical, name)
        current = body(prepared, name)
        if digest(source) != owner.canonical or digest(current) != owner.prepared:
            raise ValueError(f'TU1.5 map support {name} body changed')
        sites = re.findall(r'\.instruction\(0x([0-9a-f]+)u\)', source)
        if (len(sites) != owner.sites or sites[0] != name or sites[-1] != owner.last or
                prepared.count(f'run_{name}(s);') != owner.routes or
                prepared.count(f'case 0x{name}u:run_{name}(s);break;') != 1):
            raise ValueError(f'TU1.5 map support {name} entry set changed')
        text = current
        for pc in continuations(name):
            pattern = rf'^(?:L{pc}: )?(?=s\.instruction_literal\(0x{pc}u\);)'
            text, count = re.subn(pattern, f'L{pc}: ', text, flags=re.MULTILINE)
            if count != 1:
                raise ValueError(f'TU1.5 map support {name} continuation {pc} changed')
        prepared = prepared.replace(current, text.replace('{\n', '{\n' + bridge(name), 1), 1)
        labels[name] = 'Native TU1.5 MapWorldSupport ' + owner.description
    return INCLUDE + prepared, labels
