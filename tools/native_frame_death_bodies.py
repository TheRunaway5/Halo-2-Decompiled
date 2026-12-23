"""Bind the TU1.5 unit, inventory and constraint callbacks in Death Cycle."""
import re

from native_frame_scene_callbacks import binding, body, digest

SOURCE = 'd7539dd9ba2f1f9e13131c1cef6c4779d5e816e416a8029978b84bf74bc4b8fa'
DISPATCH = '03799301083f53afa5eb43c5043509a12d3518626043f8cca11c6ce5e0e68ccc'
INCLUDES = tuple('gameplay/units/native_tu15_frame_death_' + name + '.hpp'
                 for name in ('attachment', 'constraints', 'contributions', 'inventory', 'unit'))
PINS = {
    'ccbe0': ('DeathContributions', 'record',
        'a70ae0d8978bfcf8eba0d7fc9656597674c22f025cfe5b43ded34965e015e32c',
        '3eb3e0268738c37bcf7e49c46460467d6d64ed8e9c8106ad562f832e82612b2d'),
    'ccf40': ('DeathUnit', 'release_unit',
        'dc9e05c0feafe1e7b3b1e41cb7258cb0833492b3dcd6366f204440ffbfda1a5c',
        '3bbb2e3ccb120d2f2d515287a73594a2993b6d32ab4468e3c86aad7068ead22f'),
    'c2380': ('DeathAttachment', 'create',
        '082399dc2cae65bc07db148c46024c15923373b781675b2003003a9395bb36a5',
        '1d2cd02f1cb21cbc10b9633a767366102138422021bf56e11488f0ab99b17870'),
    'c4c80': ('DeathAttachment', 'resolve',
        '92e03cb3de96ebc9163b277a1fe13d27b7176e30e62ce460738af6c5cbbd2edb',
        'e83575309b7adccc4de13419fb463afad17f59313885915551a05eccb8c7a30e'),
    'dcfa0': ('DeathInventory', 'collect_mask',
        '78278332c6640288d706bb32ded316a63b38606df214c00aa6ca10555d5fb5cb',
        '016b37edf882ee0d1e53e9555926f8c03348d605ea689825cc0a0244c6fa3896'),
    'd0e10': ('DeathInventory', 'release_slot',
        '966d589d4648b4fa30ea8515cf69fe99c153bb0b9cc18c5721596aaa5ab5febf',
        'db5ad7d58aae50de27a159aa169ccf3ee5de4be20b26879ef07a426b630173a8'),
    'd1020': ('DeathInventory', 'release_counts',
        '7bd9e54d3bc701457c78dcc609ba5c8cd5b64f9e88f3db8e48b8c6fcfb0a00e7',
        '8b82ae53f43264d9d1138a84a4841b0a1c68d180698074793e83e3d1d6714b27'),
    'd11d0': ('DeathInventory', 'release_unselected',
        '14b0309c8fc2298545c07b6beec2ea0aa0255ee6d90d9292975f328890adde9a',
        'bbebb59359722bf3158bbfef5bf73ebbb513f4c8e1de6f8ce7e2928af3a6a3a1'),
    'd2ad0': ('DeathInventory', 'describe',
        '11db950ae428fe3b6df2b8660c258a9a83c15a63d6eba978d6594ab72bd81cdd',
        'f8d3686c96dd65247915f18fed3aa68b76deea3b3016de30198aef6e6e467fc1'),
    'd3340': ('DeathInventory', 'reset_timer',
        'c53494e610091e124aa23581b2a4fc8698c24d72784fcb65538ee56a96f4e416',
        'eb8a2b2eb155747f452c6ca25640fc6d66fd23379de1d16805f1c5a8f72349df'),
    'ea9b0': ('DeathInventory', 'release_hand',
        '0d0d3ff10ba0cdaad759c622804a274fea801889d35ee04fc721482b87758664',
        'a158c98a739bae3cd0cfb7809a13d90507e9077f6f138f1b478aa90f0c8af8c9'),
    '16b736': ('DeathInventory', 'start_action',
        '917abd5dfb3d574972b0052d71bbba7b7f0c6cf89ae7c3648ca319a27ce533fe',
        'f83141e3d5bb80ad462b13263a54505de23498eb1310c406b28d2fb10527bdad'),
    '31d710': ('DeathConstraints', 'validate_axes',
        'd95c3f1c021ccd134c8ea1b2a09fd71d4bf9a8406d0d19229d8a098ad7e89b86',
        '9197152fa646d2043744baa80290aa38753b51ca6ec44a4ad823dd2e3c65db81'),
    '31d660': ('DeathConstraints', 'initialize_constraint',
        'd4a81c17e7184cddb7792199e22ef54fdd4f1dc7c75cfd3e22ac6362ba223195',
        'fb251a46c709ea868a234922a2dac5d3d471ba307b1303fc8000e6c71e507948'),
    '325ce0': ('DeathConstraints', 'initialize_bodies',
        '9a766677fa59ca44fdedc9985869e1197695e89f8905c04c81e9a749c0f24d9a',
        '1d871bcdda1c82a03050f631ee1d70c8faa8af68f68834b55873d4344cd16eb8'),
    '315c60': ('UpdateAgents', 'destroy_object<0x315c60, 0x2c>',
        '14506aa889fa23485590fb7683f554a6210e963cec82a1d325f8213674041c7b',
        '05ced1954d690ffc04cfe34c46d3479b4f94a498b96ea34e2e6c7604c0a3d162'),
    '31d530': ('DeathConstraints', 'apply_parameters',
        'e5ca12f5e4e59b1d3d26a0ca07985ff1a8d4b03da473a1119929b55d60f4fac2',
        '658dd5094aa635787e8ac442306d2e6b8e5a497259928885ae9a50bc52c24066'),
    '31d420': ('DeathConstraints', 'reset_parameters',
        '96051115bdd741c2808f80ae3982f7f46a8624ec80b01b50012d346041f0f8ca',
        'c9420cd764233fee6379c073d104079e4cace014ca006038010dc32ae5c39d18'),
    '31cea0': ('UpdateAgents', 'destroy_object<0x31cea0, 0x27>',
        '9c71353798ba7a91d55102bf4d08d55b4a92c0fc1635fe7d8eae1b6a82c3b690',
        'a04f10cf5e7161d03712455a923c4b520db590335d7f2c868e925f35a8293dc4'),
    '31d630': ('DeathConstraints', 'describe_solver',
        'b165bee95da279113e82b3f9d99b277df1475934db3b0fe63caae1962dffc463',
        'b1f6219f60c292b92bf31bb05735fca4a35a0b75618bb4cfbf2d8a35dfee59b8'),
    '325aa0': ('DeathConstraints', 'notify_detached',
        'db83289426eb26caab43b3d269198087a64a1d77874246d3a8544851fc9062d2',
        '0fb5d5c1afe1ddac85118a038c11a13912b230b5c61d2a1b022db0e8b0f77a75'),
    '3233a0': ('DeathConstraints', 'reset_storage',
        '5d4d065237e574e729fa1da016b012a8f72c2ae76d4bd8ed7149d4815f64e059',
        '16b3d20337ce48837df2e61b9e4df7e38cf29d5fecce4bc087c09708a73efe9f'),
    '325a60': ('DeathConstraints', 'initialize_storage',
        '36f6928f558f54b33b296034081bed79f3c07c3ef2c4d30446db4a1b776d9f88',
        '8ee70c92c0d256dced2cc9165a9f51ac5ff561768916c45582239c1f01fdb552'),
    '31ec50': ('DeathConstraints', 'release_constraint',
        '7153ad945b55e502ef2f80acdde9767a27983ec20d3c63621fda803f6acfce7f',
        '3f5b11e9425b838cff53430395401b445ca6de44a7d24b2e5c8a31880c0e33e8'),
}


def bind(original, current, name, pin):
    result = binding(original, current, name, pin)
    if name == '16b736':
        # The entry observer runs even before the first instruction. If
        # it activates tracing, rejoin after that observer without replay.
        observer = 'SourceFirstPersonActionObserverTu15::entry(s.memory,s.save(),s.services);\n'
        first = observer + 's.instruction_literal(0x16b736u);'
        if result.count(first) != 1:
            raise ValueError('Changed first-person action observer boundary')
        result = result.replace(first, observer + 'L16b736: s.instruction_literal(0x16b736u);', 1)
        result = result.replace('    case 0: return;\n',
                                '    case 0: return;\n    case 0x16b736u: goto L16b736;\n', 1)
    return result


# The generic unobserved owners remain available behind this narrower
# entry. A borrowed weapon birth has a real observer at every store and
# must be able to resume at each service return without calling it twice.
FIRING = {
    '176a40': ('particle inputs',
        '6834ab2f45d6b2a0f5644e777854c55c2204a4829231aff9bfe03e0f399f7e2a',
        '3f30f562e2a543ff7347f5f493b3b3fd91c45e94698ccc574752adb166b970cb'),
    '252100': ('particle property input',
        '007c125c6b183bd80050d50e1c11314cdcd56dbcc609b85a6ae4f7318f68f738',
        '3cae818e266901e4e1985efcbeef72bb4a2846d815c9b89c95fb52a5accdb3bb'),
    '24ffe0': ('particle curve and modifier',
        'd3cb999c1b4ef8794545abce86c24ac5d4b22e7cbff22dc0af69d44851526a9d',
        '30fc5072caa3517d6db8fb07af678473ec9f3ac916830cf20f9ffa4b12b28d96'),
    '17beb0': ('part filtering and creation',
        '3217a2c70abd035879b9abc2ff9739938c40190d314632a122bfbf8d0e1e7bbe',
        '24132c23481a5310d529a7e85bcd4f26611e754c77fd5c7252bbbd7090d61c14'),
}


def firing_body(original, current, name):
    import native_frame_effect_runtime as effect
    if (digest(original), digest(current)) != FIRING[name][1:]:
        raise ValueError(f'Changed TU1.5 firing body at {name}')
    hook = effect.prefix(name, original).replace('::bridge<', '::firing<')
    return effect.labeled(original, current).replace('{\n', '{\n' + hook, 1)


def install(canonical, prepared):
    dispatch, = re.findall(r'^static void dispatch\([^\n]+', prepared, re.M)
    if (digest(canonical), digest(dispatch)) != (SOURCE, DISPATCH):
        raise ValueError('Changed TU1.5 Death Cycle image or dispatch map')
    entries = {}
    for name, pin in PINS.items():
        original, current = body(canonical, name), body(prepared, name)
        if prepared.count(f'case 0x{name}u:run_{name}(s);break;') != 1:
            raise ValueError(f'Changed Death Cycle root at {name}')
        prepared = prepared.replace(current, bind(original, current, name, pin), 1)
        entries[name] = 'Native TU1.5 Death Cycle ' + pin[1].split('<')[0].replace('_', ' ')
    for name, (desc, _, _) in FIRING.items():
        original, current = body(canonical, name), body(prepared, name)
        prepared = prepared.replace(current, firing_body(original, current, name), 1)
        entries[name] = 'Native TU1.5 observed weapon birth ' + desc
    prepared = '#include "gameplay/units/native_tu15_effect_runtime_firing.hpp"\n' + prepared
    return ''.join(f'#include "{header}"\n' for header in INCLUDES) + prepared, entries
