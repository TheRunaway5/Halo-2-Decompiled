"""Bind TU1.5 LiveSupport agent, island, listener and mass callbacks."""
import re

from native_frame_scene_callbacks import binding, body, digest
from native_frame_update_callbacks import SOURCE, DISPATCH

PINS = {
    '2f7a20': ('UpdateAgents', 'drop_children',
        '63d9ee2208cd77968df452452ef6cead0fdcb0b4f0b88a37dea26e59572730b6',
        'd6eb62a3cbee76ed2b275c0da7e42679a5409b704689f3c99974b2b02a814dc2'),
    '2f7d20': ('UpdateAgents', 'construct',
        'aa93743be28f53245f5c4cbcf94e6897b0653a811d1e3793cb1d5e369bc2ca9b',
        '7cefef57bdaa5a38949d856e7e0bec514d2ead2352b5f924c7fce877bbd138aa'),
    '2f7e90': ('UpdateAgents', 'destroy_list<0x2f7e90, 12, 0x37e968, 0x45edf0>',
        '0f359b9d933f539cf405889865ccde3fe22b8e709d4863d1f8988acc7c7011a4',
        'b940a4e2c5d37c5b4c68d2619b0538a52b8f2cfb8c4a8583739409a545b3a627'),
    '2f8030': ('UpdateAgents', 'allocate',
        'd88cc3c44fc1639e19f0b6a4e7d9c92142002e4bc248b8ef0dc9abdbecbe0171',
        'a476a000ba2c9c18185efb040fbf25f472d9856638492c100dad9a5e595fe71f'),
    '2f8090': ('UpdateAgents', 'destroy_object<0x2f8090, 0x1a>',
        '3b593f53bfc154f8f03b84b2aada5c67a573e71dd85a965f2b9ecbc61ff4d443',
        '4fa1381f60628d57a498da813e1d045dcdfd118e04cf2b6181525f4232a55b9c'),
    '315570': ('UpdateAgents', 'release_collector',
        'eeaa18c1035a6a741aecea20c775d16c42f79e189fc4934c84a33e7439ed03a0',
        '075fbbf317a3537e26234cc1fbef4875cb96b22e1786d58c3cc5a9e3244e8636'),
    '315620': ('UpdateAgents', 'destroy_object<0x315620, 0x2c>',
        'c0ca8ce34c3c895f5dd5c564969839d19d02fc5970d26d3e4e82dfd3ccdae338',
        'faeff3c0b0179cfef7611c0bcc68fa913dd267c238a34bde2a5df2301de84e80'),
    '317d20': ('UpdateAgents', 'destroy_list<0x317d20, 8, 0x37f428, 0x41d92c>',
        'a46fb28cf67e2149f7ced3dfb1a638a602609e89f6c8f7e3f9a83c0b83919915',
        '43ddb6e170fbe6369a227f0a4054b657fdb340790118c914d541c73bc65160dd'),
    '3181e0': ('UpdateIslands', 'filter_pairs',
        '4c6c320fbcc16d20f6a7ed6f450202e4838ed5e7383548887a7adc3874b07866',
        '35db28ae89f48cd3f037c3cd2c88475caaf70dfad54e57a4ba420da5d87418d6'),
    '318360': ('UpdateIslands', 'remove_body',
        'ad7781107db9a79965502189025ffd6c7bb2b5c33d657fd530d0fc3298db183a',
        '09bdedd1ae4ffabb27d98349b8fa184d1aef845c4fe3b98aca4566f46a6e1093'),
    '318680': ('UpdateIslands', 'remove_phantom',
        'be1a19d32deb9022a8f7a380a39bd2bff52a533ec1d14eb0b54ce9ae9f561316',
        '78fa877ba8bd7c319113b12c391d5ddb78f49985ed871444462a30d695fc79dd'),
    '318de0': ('UpdatePairs', 'merge_pairs',
        '4f6288a4a379f8964cdb3066db5d39b06c4c1e7a741850e08883eba59491ff4d',
        'b8e5c5f7155a1fd4f5917e560c1848b2707f3305547ef20445ddc43256abf2ba'),
    '3190d0': ('UpdatePairs', 'merge_islands',
        'b536f3903e9c24e9a1513736f3491d7a2849bae28095735ef50c349c12ff9d88',
        '908400cc07f9f7c0036845bcc09a7d46eb88826fc6e080c969502bfc6e806956'),
    '31c810': ('UpdateListeners', 'child_callback',
        'f4ae7d863ae98cf69384cb3106b52ed4eae1ddad2705db76438773af99816509',
        '469cb13c304f53995e94dc4f37ba274967a5681e2aa350fd27080476d487391f'),
    '31fde0': ('UpdateListeners', 'detach',
        '9474ad8791063583fe7d74c130ece02e708fbf0c573fc1c132a2698c421fbae9',
        '371fb7e26c0aa1325b2840636f0a84d3558261d5119c0f02f7f90bd23eb877de'),
    '320150': ('UpdateIslands', 'remove_entry',
        '423687f1f43571c0c401a65196e609d5685520025999a49b24cb4113fdb2e9af',
        '542252bd592808ed6566f51dd3ed2636620b50d9d2c56086da53e4f403184d36'),
    '320260': ('UpdatePairs', 'remove_pair',
        '18d9d9df8ecedb1f6e7e11ab2eed4dc831f88772510d17e7f460be71c08aa740',
        '5a4713ac78c01b03f77ed735a8a6345aa49195bf6e0f38582fd47e8caa3f1390'),
    '3213a0': ('UpdateListeners', 'release_arrays',
        '81c3667e39ff1567fedcb417ac09cd8fdf226c67fa5d3bd3bd0f132b2556fdc3',
        'c415c6fc50605e6ed5897bfe65c7b798fab04aae96ddbefb7ada7c12be795b58'),
    '322100': ('UpdateAgents', 'destroy_object<0x322100, 0x2d>',
        'efc2503fbe12256399154129dd32b258350251f1a66b7c99bf57f27ae6a338fb',
        'd6a32b4ea8b7119a26db64be5325fb5e245c476fa59d59862a4b601296e60622'),
    '322210': ('UpdateListeners', 'notify<0x322210, 0x48, 8>',
        '9877760e5f13c6a32beabf094da0663c33e36772e6d586703809977a427b5df5',
        '7006b82a736c08895c142530a8e4dec4109bb500a6a0fda419ec3813dddb23c4'),
    '3222f0': ('UpdateListeners', 'notify<0x3222f0, 0x54, 4>',
        '69c4870eda336da1c73a621c90f90ddbd2dac9460185b06fbfdf3599006f27f4',
        '97ecf86ead3f7431fbc71bc2777556255b1d49060cf3c378a048bcb735f5eea9'),
    '3238b0': ('UpdateMass', 'move_center',
        'ac0781a6a1e16f69c5d269c102becff6420dc3336a4949be2addd3f8bfae60cb',
        'f4f1136998c901d96f661d17fbe910fe9272545764c48c57b23e8a1dfc8c56f9'),
    '324bc0': ('UpdateMass', 'set_mass',
        '4f37446235f5b85ee97684b5ca84c7ed551e1ed8bb5577d891aa011d5a9a12ad',
        'cece94fdb8ac32e12abc6eb66da8599754e31072ebb5883f9be343eafff01e7c'),
    '324d90': ('UpdateMass', 'set_inverse_mass',
        '739c07759ccb68eb0136e995cdc0a69fb173f9fd2289bddbd2dde0e95e26f9a4',
        '827fbcd40baf3e35ea849d0ddaf47546cfca32809103d20d4f0ab684531a9490'),
    '324f00': ('UpdateMass', 'invert_inertia',
        '6afc4e814794fcfe591433b94c9b35d3753d1d7c98b0eb44c9f08d547bcf3374',
        '5cec84461e1cbea70538ba9d0f5a12f55c9ffd5ee5dd74ef9047358343aafb13'),
}

INCLUDES = (
    'physics/runtime/native_tu15_frame_update_agents.hpp',
    'physics/runtime/native_tu15_frame_update_islands.hpp',
    'physics/runtime/native_tu15_frame_update_pairs.hpp',
    'physics/runtime/native_tu15_frame_update_listeners.hpp',
    'physics/runtime/native_tu15_frame_update_mass.hpp',
)


def install(canonical, prepared):
    dispatch, = re.findall(r'^static void dispatch\([^\n]+', prepared, re.M)
    if (digest(canonical), digest(dispatch)) != (SOURCE, DISPATCH):
        raise ValueError('Changed TU1.5 LiveSupport body image or dispatch map')
    entries = {}
    for name, pin in PINS.items():
        original, current = body(canonical, name), body(prepared, name)
        if prepared.count(f'case 0x{name}u:run_{name}(s);break;') != 1:
            raise ValueError(f'Changed LiveSupport body root at {name}')
        prepared = prepared.replace(current, binding(original, current, name, pin), 1)
        entries[name] = 'Native TU1.5 ' + pin[1].split('<')[0].replace('_', ' ')
    return ''.join(f'#include "{header}"\n' for header in INCLUDES) + prepared, entries
