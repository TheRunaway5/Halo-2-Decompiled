"""Bind TU1.5 LiveSupport spawn, physics and matrix callbacks to native owners."""
import re

from native_frame_scene_callbacks import binding, body, digest

SOURCE = '03215d994704c27fae6d0a4dcae04b5873dec9fd3c600cdca61b79d993e2e022'
DISPATCH = '1ad01ffa1dacb38eeb7ec6f33626a2f2fe79517169bcf9578d0fae502efd29d7'
BRANCH = 'ae5eb187fe637c52b86294e1af52b013ef272673e0acc0e9c668686babe60724'
PINS = {
    'b8e20': ('UpdateGeometry', 'object_membership',
        '438466120f474ebb09aadbab17596411b5b58ca2de9cfb8e0dd8d4e467ec9a39',
        'fad851bfa1a609fb455d5e036db129e46ccfa15956b4ee5dbe149819fb9228a5'),
    '243dc0': ('UpdateGeometry', 'cluster_transitions<native_fcos, native_fsin>',
        '43245aa0d8e5c276affb725c76acaaf2bf414b4b8887f9b090e321c2cda16d87',
        '5290395eb5a5379e65a8b97d4850d789a1d73b7cb2ec315c122186462877f008'),
    '1805a0': ('UpdateGeometry', 'remove_cluster',
        'c6e049942ba3207336803a1652fa3650371fee7f9c72377eb99683119c8f894c',
        '9d9eb1265da9b784a2bf82a3cd13dd35990d42cb6c8ce50ff7ed9da21e771f31'),
    '180470': ('UpdateGeometry', 'change_clusters',
        'a74bc88edfab4c825d12af42307c0f26a2a25ba1a780030db56a32a3869fbb87',
        'f375ca5623ec713f7f40330af53d753c796e3b5094b5c4396c9f9240ffa12810'),
    '1cdbe0': ('UpdateGeometry', 'stamp_components',
        '4a0b8226977762d5cc727a381d07c817583873d0e1276c4ff282d5ede3c907e5',
        '579b9bbccf2d5fb9d09f699c6ab0bb65b1ef39f97021785cb7c86c1b5f779896'),
    '153460': ('UpdateOffer', 'weapon_options',
        '027a4e7ebdc3ab6b50bfd3b7ccb593b59d07f0a42c6e74db404c940f471f87f4',
        '3c306d6fbcedfdf9ed1213acf08a5979ed0d2f1316f855b2e30303ee6a305f62'),
    '2f7a50': ('UpdateChildren', 'visit',
        '00c8a43d50bb50d0e9a29885166b4150b2815c13718db09cd48bca54b1b8a81b',
        '244a32fa762bc8d337f0f5bd774627995df4550d4f1951bda8631927c68b6efe'),
    '25bca0': ('UpdateOffer', 'event_eligible',
        '8fdfe8c359d9f893d27b4500f2bb5053e3faccb72e9d0caae4c915688af15ed0',
        '26ef42906385e5f76814ef51883f8770fc1fa0781df6f4b15e5c67babea4bd22'),
    '1f6790': ('UpdateContact', 'surface_shape',
        'ec43138e14a54bdb5b32467059ca47eb982d58d924e968dacc9d1ff1790b1d8d',
        '01a3d65b866cf34db4b65ed3ec2977d5a7bbba534556e8725f565b221abd45b3'),
    '230e40': ('UpdateContact', 'descriptor_contact',
        '0d07dfd51e0a235fe3af5aad1970775068f32f00c6599fe6b67627e15d55f07f',
        'fbf98a9cb3582a2e938ba7612ab336f525c8566fe16aae064a504afe4de5dbd9'),
    '230eb0': ('UpdateContact', 'object_contact',
        'c3bf82534049d3d1e88bf79795c7075b8e2455b3af2ff2fbad05cb27ff0b0e0e',
        '0174c8a7db364d817f32a99db9c0357901fd99e880cc71e4f8cc57c0209adeb9'),
    '16d740': ('UpdateSphere', 'query',
        '10011a0c6074e7f8ea0041f9dc35f8764dff9653c977f761d843543d2ab435f6',
        '336c4f959e4e3588193780c9005dd3cc6a6bdfc15861b3fde1c05ec3ba31164e'),
    '1cc310': ('Sandbox', 'reset_component',
        '4d93434a95f151f7d8bfab9681c7251fe5a0f08960871cf183a402592002ce98',
        '3343f44bc9a9735931aa362aeffec0cf5faaf1ee1cc1b41fa8ac7292e472bd62'),
    '1cc3f0': ('UpdateComponents', 'reset_suspended',
        'cfde9049e8189245456e1fc90d18393415253d02e52de6b9920f1256271aa68a',
        '2e30886cf5a8a8d102c1c3db98c6496a18727470cc229d04d201b8227166b5b8'),
    '1cc440': ('UpdateComponents', 'reset_active',
        '413c754d96539f5ba0b0aa5a528692cfda8d8e0492bfc11545f15bbb9c6f7f5a',
        'c9e99945de8d7b02eeebb88a2a59e53c70170c4fc504f41dfaf12e29a9ddef0f'),
    '1cc520': ('UpdateComponents', 'mark_updated',
        '9301f9acbca18d402b82d92c607f7054dc635eb9c978b6fa196631e2809944f3',
        '87d4081d2ff842b2cf2fa2f931d637aa9ccd0b2999bdb4ee0c8e9ae2a13b721f'),
    '15cef0': ('UpdateSpawn', 'select_type<canonical_branch>',
        'fa72369c005ab4fe9df05ff67bff93d3c27cac148eab50b987991e6d26186bb3',
        'c37c5a2ef82b06a087123ffea211551d793b98948984d752a3ee7c3e4071e5f8'),
    '15cfd0': ('UpdateSpawn', 'permitted',
        '901d9e17165d57f6a46d94eb23442e4b2877d0cd1b72a5f827c461fbbfe995d0',
        '68d70f0caf6e0267e204bc13a75bb87945a4f2e19a82016a6c67574370674a9c'),
    '15d060': ('UpdateSpawn', 'substitute<canonical_branch>',
        'de007ef05f106c1e3af6b8d0cee022876987c3a33c58654d7f81bc6e75b9df3c',
        '907c9ac7ed74303ca45857d1e912bb022a383f4ccbcea5c280c798c3646613aa'),
    '15d4f0': ('UpdateSpawn', 'instantiate',
        'ed873e00b84bb52b0da39cf13a0e41515592b1ff476aed92b1e7d9d3eb97a4ed',
        '3d77678ea4430001d7836852b8305c58f73d4ff98b4739dc358acdf4a10e3317'),
    '1615c0': ('UpdateSpawn', 'find_kind',
        '1e448188cc6776f0286137a54e59f3511269cdfdd4b5c17f2e57e1b6d87d98a7',
        '27fa31ca8732b02ef273f496b087c8a0ace7d2d1c4af0d2cc0e3fe9f094caac7'),
    '1a8d40': ('UpdateSpawn', 'weight_sum',
        'a85edebb82b98f5f489a01df2fc68b16523e2615bc870ebb464ca54d31582b73',
        '898b414bfc6e9c5547db12d43ae60a7464b46761998825fe7d9337a8b6096fde'),
    '1a8db0': ('UpdateSpawn', 'pick',
        'd585667e36e227153ed73415126161bb091df70c3e1211ce8a1ba29417439ac5',
        '2004713207d0d81d86d867dbc2928b816c9735583926b96344f6e1dc1b440d12'),
    '282bc0': ('UpdateComponents', 'begin_changes',
        '0a5678b0e3de57e9c5ecb0caae9be8a67583a72eee27599a9b8509e76426aa69',
        'e74bca96cd4f5ef445714ebc8fa8f76950e0aeec754246443b1c0d47a2d0b8a1'),
    '282be0': ('UpdateComponents', 'finish_changes',
        '5f9414660a4e6e8c1a33a500766fe389241efd51305398ddba15feabf4c96c26',
        'dee81e62f5700c8814b3a9023366a399acabf8656dae5ff2a4743f11d19b755e'),
    '2e4470': ('UpdateTransform', 'invert',
        'c85348ef7fdc62c8c93e39764d61856f8ea47a9a3fdfad341cd3f47f177ffc7c',
        'be95492fb101db9808522b88389a95e131fb202d8ed04e2ba23d5399008b521f'),
    '2e4900': ('UpdateTransform', 'accumulate',
        '837778b4c33a5fa2a3266fe52b9f613b7f91ff86d4a8df13629b254984648df7',
        'e264679659fc058c391c6bfcbcde6441cb2364fd322a16aacd958a753089db40'),
    '2e4940': ('UpdateTransform', 'multiply',
        'b8d0ebb2acc7961d8bed1e19911d2668e73a674e6c0d0ce4310de947e9c15775',
        'a8dbe3d5256be0c09480129d4c4fbd3eeb4d9c23b6cc0c7a39c71edc50681486'),
    '2e49b0': ('UpdateTransform', 'transpose_multiply',
        '70f490c01cb1651ffe900fb52604ac4c14918d1634a80669e5796a42542887b2',
        '1298ec64802481d1f38cf7f217609928a8f03764bd4907e34a2779d263b0cb93'),
    '2e4a20': ('UpdateTransform', 'transform_tensor',
        '0760e44761aef3045d256c22138937b7621045d6740976b519b03bd4bbc28ffd',
        '7d99a0c09e6232f3c9133348f0c3d013fbb00131fc5b51014bf46c65de31895c'),
}

INCLUDES = (
    'physics/runtime/native_tu15_frame_update_geometry.hpp',
    'gameplay/multiplayer/native_tu15_frame_update_offer.hpp',
    'physics/runtime/native_tu15_frame_update_children.hpp',
    'physics/runtime/native_tu15_frame_update_contact.hpp',
    'gameplay/objects/native_tu15_frame_sandbox_callbacks.hpp',
    'physics/runtime/native_tu15_frame_update_components.hpp',
    'physics/runtime/native_tu15_frame_update_sphere.hpp',
    'gameplay/multiplayer/native_tu15_frame_update_spawn.hpp',
    'physics/runtime/native_tu15_frame_update_transform.hpp',
)


def install(canonical, prepared):
    dispatch, = re.findall(r'^static void dispatch\([^\n]+', prepared, re.M)
    branch, = re.findall(r'^std::uint32_t canonical_branch\([^\n]+', prepared, re.M)
    if (digest(canonical), digest(dispatch), digest(branch)) != (SOURCE, DISPATCH, BRANCH):
        raise ValueError('Changed TU1.5 LiveSupport callback image, dispatch map or branch map')
    entries = {}
    for name, pin in PINS.items():
        original, current = body(canonical, name), body(prepared, name)
        if prepared.count(f'case 0x{name}u:run_{name}(s);break;') != 1:
            raise ValueError(f'Changed LiveSupport root at {name}')
        prepared = prepared.replace(current, binding(original, current, name, pin), 1)
        entries[name] = 'Native TU1.5 ' + pin[1].split('<')[0].replace('_', ' ')
    return ''.join(f'#include "{header}"\n' for header in INCLUDES) + prepared, entries
