"""Bind the TU1.5 local frame routes reached by the multiplayer map sweep."""

from dataclasses import dataclass
import re

import native_frame_decals as decals
import native_frame_move_contacts as contacts
from native_frame_effect_runtime import literal_operands


@dataclass(frozen=True)
class Route:
    module: str
    description: str
    canonical: str
    prepared: str
    selector: str | None
    sites: int
    last: str
    calls: int
    owner: tuple[str, str]


NOTICE = ('gameplay/multiplayer/native_tu15_notice_queue.hpp', 'native_tu15_notice')
RECORD = ('physics/runtime/native_tu15_frame_records.hpp', 'native_tu15_frame_records')
CONTACT = ('gameplay/units/native_tu15_map_contacts.hpp', 'native_map_contacts')
RADIAL = ('rendering/effects/native_tu15_frame_decals.hpp', 'native_frame_decals')
QUERY = ('physics/runtime/native_tu15_map_body_queries.hpp', 'native_map_body_queries')
EVENT = ('gameplay/units/native_tu15_group_events.hpp', 'native_tu15_group_events')
ROUTES = {
    'b2610': Route('source_combat_action_tu15_generated.cpp', 'object event publication',
        'ef6e43c3934eb3a896e86f5463d31c81683b2ecf84a5ec246bcf6e1ab2efbc8c',
        '6c6791a5772c08641675b27c9ecb5f2b70e8a686777ab643185390b9c813bf6d',
        '7b1e3e35e2876b19b074a87b5235526135a7effaaa31c63b2e86450091613d75', 71, 'b2701', 3, EVENT),
    '10c290': Route('source_scene_device_constructor_tu15_generated.cpp', 'device group value and notifications',
        '1da6cc51992012cebcc3b029187d280025036c32c68d548a4b049759945d3150',
        '5830dc7960d8031b29495df8a811ce7cde8a370f268f18f0ac7728ff58da1783',
        '618bc56800beb42be63e189783dd7cf9a98d7b904e56fa92de6523bf86490d7a', 113, '10c41a', 7, EVENT),
    '2f1cc0': Route('source_combat_action_tu15_generated.cpp', 'reversed pair allocation',
        'fe7a6ade26558ddb7bbdb214e3073c4d3db29c1e22a041510a40ac1101e814e4',
        'df3b6e781f0ac3087ab78986364cd7d8ed171f9219159b188e8057175f4740f9',
        '7b1e3e35e2876b19b074a87b5235526135a7effaaa31c63b2e86450091613d75', 33, '2f1d2c', 2, QUERY),
    '2f6f40': Route('source_map_world_support_tu15_generated.cpp', 'transformed shape query',
        'a94b05c48164406e1cd32557a90f5c652d3f2a4be1cf22e4e5bbc099c32407f2',
        '4c4b279c7e085f193f7f27c6d341fe97ceed263fe5c62a6ecd5ac626f0519a54',
        '6df9d932e8db914ca60dfe34f67353abaca30ba9147ce5ff1ae1c01b3e0cc3b9', 46, '2f6fb4', 2, QUERY),
    '2f9b30': Route('source_map_world_support_tu15_generated.cpp', 'sphere pair closest point',
        '24a7d6a31244fb01bcbf1cf0e3c7613f2568001b2ef0be2eb98d8842b440f57c',
        '5689cb46c9a8991d14ed4feab9a29d4749e4eb42aca972e7f86cf761971628ac',
        '6df9d932e8db914ca60dfe34f67353abaca30ba9147ce5ff1ae1c01b3e0cc3b9', 107, '2f9c91', 2, QUERY),
    '1870c0': Route('source_combat_action_tu15_generated.cpp', 'breakable surface proximity test',
        'daff4e6177e9df91db3ae9d6876a0b8206faf63b311940888058805365cc1a6a',
        '2c1d0205bc754388b2d0d5e070d8d9a191c8487766cd06f1a12d001d7c82d735',
        '7b1e3e35e2876b19b074a87b5235526135a7effaaa31c63b2e86450091613d75', 124, '187261', 2, RADIAL),
    '1454d0': Route('source_combat_action_tu15_generated.cpp', 'contact point transform',
        '15e6a5a73ea6ecec338700380de889a7ce40e5ea73041197228db99467369ee0',
        '9cbfb56b8219ff69b9de3f9bfbee2ca158cbea7c802721f0b5b8a87d13c1ab29',
        '7b1e3e35e2876b19b074a87b5235526135a7effaaa31c63b2e86450091613d75', 41, '145558', 2, CONTACT),
    '17f710': Route('source_combat_action_tu15_generated.cpp', 'four chain cleanup',
        '97669a85e6478f0b1f40fe91a7bb5bcbef18e59002af8c16d034e077cd5ac48f',
        'bb7e644910ae4416a1b0d8f00b4acbd4eb98d08382470729e0df0398e671d9a4',
        '7b1e3e35e2876b19b074a87b5235526135a7effaaa31c63b2e86450091613d75', 38, '17f786', 3, CONTACT),
    '179470': Route('source_combat_action_tu15_generated.cpp', 'projectile contact effect submission',
        'a90ba69ba4fea32dc1fdc9837b21a95cfae0723dfdfcd4308b8ec7eaa9c870f2',
        '6052fd72b16d6b7d720c081ffe3e736d1f41afa209b8568a048d51a14a269fa0',
        '7b1e3e35e2876b19b074a87b5235526135a7effaaa31c63b2e86450091613d75', 47, '179530', 2, CONTACT),
    '2f1a50': Route('source_combat_action_tu15_generated.cpp', 'contact normal reversal',
        '13b22c3323a0d258fac930bee5ddf7651fa7665007f4e145cc44cb80c9f0b48a',
        'e5cf9ea92229358486ef6ca96600036a7757696380aee7ce49d5212b47f9e9a5',
        '7b1e3e35e2876b19b074a87b5235526135a7effaaa31c63b2e86450091613d75', 39, '2f1aac', 2, CONTACT),
    '176a10': Route('death_cycle_runtime_tu15_generated.cpp', 'record address',
        'eb9147bed4869ba8668c06795ffa75a76ed6cf145d5209793d4335e2741f69bc',
        '51c0fe2730518daa4510f1f5db5d07e4f6e2eaa4845c6668111baddd964a9134',
        None, 2, '176a12', 4, RECORD),
    '31e430': Route('death_cycle_runtime_tu15_generated.cpp', 'motion parameter initialization',
        '34537a7e341b4252503910e5c06c240c839dcfeea1fe852adf4c287807b44a57',
        'cf10698a782bbd943c73881fde9840dd970522955ce0ac0035bef756e14e4a8b',
        'cc3118fc8d131fc3d8beb8e314827a9412e84288f99b72509be63ff966688b61', 11, '31e45d', 2, RECORD),
    '31e560': Route('death_cycle_runtime_tu15_generated.cpp', 'motion parameter export',
        '759f7db5cf7dcd5968e5459dedf19b7d94b7ebd2f4e4d2b421e269a9dcf7d45e',
        '9f0d8c6d142a678bf26f7da4209a9326e3e977b6fef7609d2e83ad900efc2ce8',
        'cc3118fc8d131fc3d8beb8e314827a9412e84288f99b72509be63ff966688b61', 12, '31e581', 2, RECORD),
    '31e590': Route('death_cycle_runtime_tu15_generated.cpp', 'motion parameter import',
        '91c5b27c63238456a1613a046888de00253965c3821cb5dda15f04a4a4ad0859',
        'c9439456231bfacaae11015be03b2eadeba21def9b1ad6c99e6b9dfd299e3d20',
        'cc3118fc8d131fc3d8beb8e314827a9412e84288f99b72509be63ff966688b61', 12, '31e5b1', 2, RECORD),
    '325d70': Route('death_cycle_runtime_tu15_generated.cpp', 'record initialization',
        '3ab4c0dded2cd7b47cbedd498aba2454817f4510ea2e425edf5d03b27107151b',
        '68c080b35c6baaac171466e51071bbcc5aa8f82d285df5b6a079c2a31e0d09be',
        'cc3118fc8d131fc3d8beb8e314827a9412e84288f99b72509be63ff966688b61', 6, '325d7b', 3, RECORD),
    '22b720': Route('source_effect_particle_draw_tu15_generated.cpp', 'particle definition lookup',
        'bb497de899fdc9fe0d406cb9f3e720b91a1bd3f38db11207acca5aebeb113599',
        '41b42a069a0d81dd3911959ef3efc51db44aef4e118e73938f62035653ccfd95',
        None, 8, '22b73c', 2, RECORD),
    '31e330': Route('source_map_world_support_tu15_generated.cpp', 'query dimensions',
        '2aa066751f19ec2ddf8a5813271eda55b91e2cf4f58074d7c2474dc33a92496f',
        'a377a9c540f4d3f840dd8781924abc3441309ec99e620265b623485073823b1f',
        '6df9d932e8db914ca60dfe34f67353abaca30ba9147ce5ff1ae1c01b3e0cc3b9', 6, '31e34f', 2, RECORD),
    '25abde': Route('source_combat_action_tu15_generated.cpp', 'notice selection',
        '7f51d79685866af1de72b789eefe4fb54ee1fb3ac9c38562373184b74c7234f3',
        '08a57049db1f640c70736358f48f3f3c17755d0b4de012db3e488822ad9e1f0c',
        '7b1e3e35e2876b19b074a87b5235526135a7effaaa31c63b2e86450091613d75', 56, '25ac7b', 3, NOTICE),
    '25a9af': Route('source_multiplayer_engines_tu15_generated.cpp', 'notice count and publication',
        'caf33ac36e79c2ef0739c8609e8b6d7f54d37913a0f9a028a6d4208c028a77a0',
        'ebbe30adfc9daddf5f1a211a19f81173f367606563654bd6c8ac2927a05aab3f',
        None, 48, '25aa54', 5, NOTICE),
    '1425a0': Route('source_combat_action_tu15_generated.cpp', 'notice text copy',
        'a9a8766f3e35ae8d5d6394cf0272e0a237c9e34362d1e17585693b99b20445c7',
        'c0e676ddd4ff19b1fd54a80400ef8683e88cead21d9d1601078f0d0abbfc7803',
        '7b1e3e35e2876b19b074a87b5235526135a7effaaa31c63b2e86450091613d75', 8, '1425b5', 3, NOTICE),
    '1a9ee0': Route('source_map_world_support_tu15_generated.cpp', 'localized string lookup',
        'ad99629601d4716232e3613f46b0fe2142a57859dd1cbb27688e936af30592ea',
        'bbb2b67f20e2d49cb49644f9bc1f5b7ef7c159631a3ca8771171e7bc325ebec6',
        '6df9d932e8db914ca60dfe34f67353abaca30ba9147ce5ff1ae1c01b3e0cc3b9', 29, '1a9f1b', 3, NOTICE),
    '1a9d90': Route('source_combat_action_tu15_generated.cpp', 'language range lookup',
        '64dc7aaa7ddc844f1711d0798622e09fa9d573f7a7c9efd326b88f5f2b21d861',
        'ea814a202fc7cefc7acc4146e83a167254bf5ba148c2ece8f840b9ebf921e36a',
        '7b1e3e35e2876b19b074a87b5235526135a7effaaa31c63b2e86450091613d75', 25, '1a9de6', 3, NOTICE),
    '1a9f60': Route('source_combat_action_tu15_generated.cpp', 'localized message formatting',
        '521ac82f6fda8df2acd8c7f0984aad406a4ab83c592c9efe4fb8fae87eee45e2',
        'e5d473ba15ca3171868b45ac2991a20f9acd12abd51edc62e0f6ea91fa7cb830',
        '7b1e3e35e2876b19b074a87b5235526135a7effaaa31c63b2e86450091613d75', 20, '1a9fab', 3, NOTICE),
    '142f40': Route('source_map_world_support_tu15_generated.cpp', 'UTF-8 label conversion',
        'f57f02b39699c2c30b3712e76c430c54d7f65949cb7b06640857d6f5a844e505',
        '9ed1de915fbe3c17a260733efd44760d735c1f07c330ae321b5b65ea8fbee301',
        '6df9d932e8db914ca60dfe34f67353abaca30ba9147ce5ff1ae1c01b3e0cc3b9', 106, '143096', 3, NOTICE),
}


def authenticate(canonical, entry):
    route = ROUTES[entry]
    original = contacts.body(canonical, entry)
    if contacts.digest(original) != route.canonical:
        raise ValueError(f'TU1.5 frame route changed at {entry}')
    if route.selector:
        selector = re.search(r'^std::uint32_t selected\([^\n]+', canonical, re.M)
        operands = set(re.findall(r'selected\((0x[a-f0-9]+u),s.image\)', original))
        if (not selector or contacts.digest(selector[0]) != route.selector or not operands
                or any(f'case {value}:return {value};' not in selector[0] for value in operands)):
            raise ValueError(f'TU1.5 address mapping changed at {entry}')
    literal = literal_operands(original)
    sites = re.findall(r'\.instruction\(0x([0-9a-f]+)u\)', literal)
    if ('selected(' in literal or len(sites) != route.sites or sites[0] != entry or sites[-1] != route.last
            or canonical.count(f'case 0x{entry}u:run_{entry}(s);break;') != 1):
        raise ValueError(f'TU1.5 instruction range changed at {entry}')
    return original


def calls(literal):
    if 'const auto target=r(' not in literal:
        return contacts.calls(literal)
    edges = decals.calls(literal)
    direct = sorted({target for _, kind, target in edges.values() if kind == 'direct'})
    dispatch = sorted({target for _, kind, target in edges.values() if kind == 'dispatch' and target})
    required = sorted({target for _, kind, target in edges.values() if kind == 'required'})
    return direct, dispatch, required, [after for after, _, _ in edges.values()]


def continuations(literal):
    labels = calls(literal)[3]
    if literal.startswith('static void run_2f9b30('):
        if literal.count('s.services.timestamp_counter()') != 2:
            raise ValueError('Changed TU1.5 sphere pair clock')
        return [*labels, '2f9b54', '2f9c78']
    return labels


def query_prefix(entry, literal):
    # A virtual slot can hold the same address as a direct call. Select
    # the calling convention by the original call site, not by the value.
    routes = []
    for site, (_, kind, target) in decals.calls(literal).items():
        if kind == 'direct':
            call = f'run_{target}(v)'
        elif kind == 'dispatch':
            address = f'0x{target}u' if target else 'target'
            call = f'dispatch(v,{address},site,false)'
        else:
            raise ValueError('Unexpected query call route ' + site)
        routes.append(f'            case 0x{site}u:{call};return;')
    owner = ROUTES[entry]
    hook = [f'    switch(halo2::{owner.owner[1]}::bridge<0x{entry}u,0x{owner.last}u>(s,',
            '        [](WorldState& v,std::uint32_t site,std::uint32_t target) {',
            '            switch(site) {', *routes,
            '            default:throw std::logic_error("Unexpected query child");',
            '            }', '        })) {', '    case 0u:return;']
    hook.extend(f'    case 0x{pc}u:goto L{pc};' for pc in continuations(literal))
    hook.extend(('    case 0xffffffffu:break;',
                 '    default:throw std::logic_error("Unexpected query continuation");', '    }', ''))
    return '\n'.join(hook)


def labeled(literal, bare):
    return contacts.labeled(literal, bare, continuations(literal))


def prefix(entry, original):
    literal = literal_operands(original)
    if ROUTES[entry].owner == QUERY:
        return query_prefix(entry, literal)
    if ROUTES[entry].owner == RADIAL:
        return decals.bridge(entry, literal)
    direct, external, required, returns = contacts.calls(literal)
    calls = len(re.findall(r'run_[a-f0-9]+\(s\);', original)) + original.count('dispatch(') + original.count('s.required(')
    if calls != len(returns) or len(set(returns)) != calls:
        raise ValueError(f'TU1.5 child return layout changed at {entry}')
    return contacts.prefix(entry, literal).replace('native_move_contacts::', ROUTES[entry].owner[1] + '::')


def bind(original, prepared, entry, installed=False):
    route = ROUTES[entry]
    hook = prefix(entry, original)
    bare = prepared
    if installed:
        bare = prepared.replace(hook, '', 1)
        for pc in continuations(literal_operands(original)):
            if f'\nL{pc}: ' not in original:
                bare = bare.replace(f'\nL{pc}: ', '\n', 1)
    if contacts.digest(bare) not in (route.canonical, route.prepared):
        raise ValueError(f'TU1.5 prepared body changed at {entry}')
    result = labeled(literal_operands(original), bare).replace('{\n', '{\n' + hook, 1)
    if installed and result != prepared:
        raise ValueError(f'TU1.5 bridge changed at {entry}')
    return result


def install(module, canonical, prepared):
    labels = {}
    includes = []
    for entry, route in ROUTES.items():
        if route.module != module:
            continue
        original = authenticate(canonical, entry)
        current = contacts.body(prepared, entry)
        include = f'#include "{route.owner[0]}"\n'
        if (prepared.count(f'run_{entry}(s);') != route.calls or prepared.count(include) > 1 or
                prepared.count(f'case 0x{entry}u:run_{entry}(s);break;') != 1):
            raise ValueError(f'TU1.5 entry set changed at {entry}')
        result = bind(original, current, entry, include in prepared)
        if include not in prepared:
            if include not in includes:
                includes.append(include)
            prepared = prepared.replace(current, result, 1)
        labels[entry] = 'TU1.5 ' + route.description
    return ''.join(includes) + prepared, labels
