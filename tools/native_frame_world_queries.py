"""Install the authenticated TU1.5 contact and constraint calls in World."""

import hashlib
import re
from dataclasses import dataclass

from native_frame_world_command import SELECTOR


INCLUDE = '#include "physics/runtime/native_tu15_frame_world_queries.hpp"\n'


@dataclass(frozen=True)
class Owner:
    entry: str
    last: str
    sites: int
    routes: int
    method: str
    description: str
    canonical: str
    prepared: str


# Disc function name, TU1.5 address range and the two authenticated bodies.
OWNERS = {
    '1d32a0': Owner('1d7b60', '1d7bf6', 42, 3, 'material', 'contact material response',
        'd003c5e9fbd67f2c9a0c0923bd42458d1ca62126784ec6f36a5ef5a1f9e2a86a',
        'c08b7cebb965d20d82f8fb27174a6e1598aab2ed8ad2cf19165dea10711356eb'),
    '1c8f10': Owner('1ce1e0', '1ce20f', 19, 3, 'owner_handle', 'shape owner handle lookup',
        'b3b50d6d36f01fe70e056c0024a3e48ca3173556ed0faff901469ac0abe11842',
        'b3b50d6d36f01fe70e056c0024a3e48ca3173556ed0faff901469ac0abe11842'),
    '27da90': Owner('281530', '28154a', 11, 2, 'shape_query', 'shape result forwarding',
        '21fffb2115bd3fb5039790cbf3479b2e9074f3daeca62391b95f34616b337452',
        '6d38f541ddd810d4b3b44305adc2ef3fabdcf679a328a0927e8c688fa033d211'),
    '1d3700': Owner('1d7fc0', '1d808e', 73, 3, 'impact', 'pair impact threshold and timer',
        'e5abeceae2d3a8cdfc01694f3a9d49eebd62b8fbcda31ee7c2974e500a3a6af1',
        '5881f2033fb745fc9330870ddb207181a31ce88cb4dc9b179f9dfa5cdf827f60'),
    '31c570': Owner('320100', '320122', 14, 2, 'subtract_size', 'constraint size subtraction',
        'f36efb4a23828b7c3ac355c543a8202e7bdd25070d84b83254f3268d4bfe14d0',
        'f36efb4a23828b7c3ac355c543a8202e7bdd25070d84b83254f3268d4bfe14d0'),
    '312a00': Owner('316510', '316532', 10, 2, 'invalidate', 'contact separation flag',
        '3704d2778cc87f2a503b5b0445b6c58f3e8c2c703092857a943fa987e711170a',
        '3704d2778cc87f2a503b5b0445b6c58f3e8c2c703092857a943fa987e711170a'),
    '31d2b0': Owner('320e40', '320e9e', 40, 4, 'attach', 'constraint attachment',
        'e97edb0900d3e61ab04f0472065234e3ad2aa7086f45e2fdef7f8464840c5c71',
        'd30d6a952943d9d0dce00b19ec73788dcab9872704b6d7a805bcade8587c1af7'),
    '31f4d0': Owner('323040', '323057', 7, 2, 'property', 'contact property lookup',
        'baabdbc1b86df5993865f1b4b57f0944ba9af61c875a29c8f937918582111bfb',
        'baabdbc1b86df5993865f1b4b57f0944ba9af61c875a29c8f937918582111bfb'),
    '31f4b0': Owner('323020', '323034', 7, 2, 'point', 'contact point lookup',
        '51b16907b906dd14612079a4fd8b0a15000a8f5855572f9233546a2325d7238f',
        '51b16907b906dd14612079a4fd8b0a15000a8f5855572f9233546a2325d7238f'),
    '322320': Owner('325e90', '325eeb', 31, 2, 'storage', 'constraint storage requirements',
        '1e736e1b5b1960280f0cc5aca4d948fe104ba35dd300ec7f1daed5af2eb2265c',
        '1e736e1b5b1960280f0cc5aca4d948fe104ba35dd300ec7f1daed5af2eb2265c'),
    '313800': Owner('317350', '3173b7', 48, 4, 'new_contact', 'contact creation and activation',
        '4f981902956b3c2d8289bce793720cd0f0034409a7a432d3572dcb2cae9241e8',
        '3dcfb67432335263e552acab0c77f0aa7c1574f418856810d07603f22c1c6a55'),
    '31c620': Owner('3201b0', '320251', 68, 2, 'detach', 'constraint removal',
        '5421fedd46470b15af47d62760a8fffeac6cf117232b471622d5b68ec3fa8090',
        '2b72dd069f2f5f7ba218b0755f9ea7a5b128bd34fe8703941eb2847b33a02b09'),
    '2f4870': Owner('2f82d0', '2f82f0', 16, 2, 'dispose', 'contact collection disposal',
        '0b303d9e8bb713feea7e0e9cdf77e46c7d19baad084a0ea5dcaf1580e0101a1d',
        '8b758444ad4a48bb94640471027b6ffde662c36944e335569596bab635c55f4d'),
    '2f3700': Owner('2fc540', '2fc565', 15, 2, 'deallocate', 'allocator release',
        '34600e250f8bca9b8b125b9d40ef5d7622e70dcd68bae83d5abcaaed083cc2af',
        '423f41e847ebb76cf7ff9d017c7a2697edb9b42441ec01d71a6dbff93c3670d9'),
    '312f20': Owner('316aa0', '316b1d', 44, 5, 'queue', 'contact event queue',
        'ab12ed9bce3ea8048e8d8fd7aed1a93b69a684ad6629879bbac9061170903298',
        '00f5fb79f2a9c135186016d4dfd97f46f61faca07e29ec2d1488a131811f4701'),
    '31e840': Owner('3223d0', '32243a', 46, 3, 'notify', 'reverse contact listener delivery and compaction',
        '8dfa053f7c05120e87a216a682b6ebbcb9ccd765c55f1c3e9234730109479ced',
        '86806ea490f5a89ffa8bf97ec9fa8673f1ba4414b1c4f4b1ea587c7f9b691e44'),
    '308f70': Owner('30ca60', '30ca98', 26, 3, 'drain', 'reverse contact key release',
        '5472ce3384e6e2b53d143bc26051db4f1b240d59b41d567c4d848a9340f2c6a6',
        '0e175a85c3faf4e5c429fb9dc15dc739e00e1913cf1969e4450cb119bcbfaa2a'),
    '2e00f0': Owner('2f7a10', '2f7a16', 2, 5, 'base_vtable', 'base callback table reset',
        '85115c8512a1a59bb468225421fb882d317d508602fd7b1f4298d0088a22b896',
        '403dbd8dd22c6955922f5139ef2c9a98df195120be6477201e0101f2a61fa21c'),
}
RETURNS = {
    '27da90': ('27daa2',),
    '1d3700': ('1d3750',),
    '31d2b0': ('31d2d2', '31d2f4', '31d301'),
    '313800': ('313825', '313840', '313848', '313857', '31385e'),
    '31c620': ('31c674', '31c681', '31c69d', '31c6bb'),
    '2f4870': ('2f4884', '2f488f'),
    '2f3700': ('2f3708', '2f3722'),
    '312f20': ('312f4a', '312f89', '312f94'),
    '31e840': ('31e861',),
    '308f70': ('308fa0',),
}
# Direct bindings use the call site. A virtual dispatch with the same numeric
# target must still pass the original World dispatcher and its observer.
DIRECT = {
    '1d3700': {'1d374b': '184600'},
    '31d2b0': {'31d2cd': '2df780'},
    '313800': {'313820': '31d2b0', '31383b': '3136b0', '313843': '31d2b0',
               '313852': '3131c0', '313859': '31e7d0'},
    '31c620': {'31c698': '27f9f0'},
    '2f4870': {'2f487f': '308f70'},
    '2f3700': {'2f3703': '2e00f0'},
    '312f20': {'312f45': '2df780', '312f84': '31e840'},
}


def digest(text):
    return hashlib.sha256(text.encode()).hexdigest()


def body(source, name):
    start = source.index(f'static void run_{name}(ObservedWorldState &s) {{\n')
    end = source.index('\nthrow std::runtime_error("Original solver fell outside authenticated CFG");\n}', start)
    return source[start:source.index('\n}', end) + 2]


def bridge(name):
    owner = OWNERS[name]
    cases = ''.join(f'case 0x{pc}u:goto L{pc};' for pc in RETURNS.get(name, ()))
    child = 'nullptr'
    if cases:
        child = '[](auto &v, std::uint32_t site, std::uint32_t target){'
        if name in DIRECT:
            child += 'switch(site){'
            child += ''.join(f'case 0x{pc}u:run_{callee}(v);return;'
                             for pc, callee in DIRECT[name].items())
            child += 'default:break;}'
        if len(DIRECT.get(name, {})) == len(RETURNS[name]):
            child += '(void)target;throw std::logic_error("Unknown TU1.5 World query child");}'
        else:
            child += 'dispatch(v,target,site,false);}'
    return (f'    switch (halo2::native_frame_world_queries::run<0x{name}u,0x{owner.entry}u,'
            f'0x{owner.last}u>(s, {child}, [](auto &frame){{frame.{owner.method}();}})) {{\n'
            f'    case 0:return;case 0xffffffffu:break;{cases}\n'
            '    default:throw std::logic_error("Unknown TU1.5 World query continuation");\n'
            '    }\n')


def install(canonical, prepared):
    selector = re.search(r'^std::uint32_t selected\([^\n]+', canonical, re.M)
    if not selector or digest(selector[0]) != SELECTOR or INCLUDE in prepared:
        raise ValueError('TU1.5 World selector or query installation order changed')
    labels = {}
    for name, owner in OWNERS.items():
        source = body(canonical, name)
        current = body(prepared, name)
        if digest(source) != owner.canonical or digest(current) != owner.prepared:
            raise ValueError(f'TU1.5 World query {name} preimage changed')
        if (prepared.count(f'run_{name}(s);') != owner.routes or
                prepared.count(f'case 0x{name}u:run_{name}(s);break;') != 1 or
                prepared.count(f'if(target==(s.image==SourcePhysicsContactImage::MapPack11?0x{name}u:'
                               f'0x{owner.entry}u)){{run_{name}(s);return;}}') != 1):
            raise ValueError(f'TU1.5 World query {name} routes changed')
        sites = re.findall(r'\.instruction\(world_observation_pc\(0x([0-9a-f]+)u,0x([0-9a-f]+)u,s\)\)', source)
        delta = int(owner.entry, 16) - int(name, 16)
        if (len(sites) != owner.sites or sites[0][1] != owner.entry or sites[-1][1] != owner.last or
                any(int(b, 16) - int(a, 16) != delta for a, b in sites)):
            raise ValueError(f'TU1.5 World query {name} observation range changed')
        text = current
        for pc in RETURNS.get(name, ()):
            text, count = re.subn(rf'^(?:L{pc}: )?(?=if\(s\.services\.instruction\)\{{s\.services\.'
                                  rf'instruction\(world_observation_pc\(0x{pc}u,)',
                                  f'L{pc}: ', text, flags=re.MULTILINE)
            if count != 1:
                raise ValueError(f'TU1.5 World query {name} return {pc} changed')
        prepared = prepared.replace(current, text.replace('{\n', '{\n' + bridge(name), 1), 1)
        labels[owner.entry] = 'Native TU1.5 World ' + owner.description
    return INCLUDE + prepared, labels
