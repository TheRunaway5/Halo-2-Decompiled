"""Pin the World pair sort, contact filters and listener paths to the TU1.5 image."""

import re

from native_frame_world_queries import Owner, SELECTOR, digest
from native_frame_world_update import body

INCLUDE = '#include "physics/runtime/native_tu15_frame_world_contacts.hpp"\n'
OWNERS = {
    '31d360': Owner('320ef0', '321171', 227, 2, 'add_pair()', 'append island pair and create collision agent',
        'cf709fbf30d833aad4048026dbd5a8c64e22f35df8474b01224a3946cee54b9a',
        '38fc95c86398373347fc5fb962c1f4a6154387b04e2bfa183825d4881fa8617a'),
    '3136b0': Owner('317200', '31724c', 33, 4, 'queue_merge()', 'queue body islands for merging',
        'c718308c2360ac3961bae1074655fd90fa6a68d8a14fca285e628f263e3c949b',
        'e961f6d7c46f05048787929da2176275962a6a299ac0276f5387d4883b1f7f4e'),
    '31d210': Owner('320da0', '320ddd', 25, 3, 'queue_pair()', 'queue deferred broadphase pair',
        '58d00ca8fca6516e0fb532dfedf65558cb5bcafa49c6a1fac058b82d3c1bf4a2',
        '0b8b8270c4937ae77e71fd56687eb990e7003a88b5ae644e6e276a038c0e214a'),
    '31d980': Owner('321510', '3216f4', 150, 5, 'reconcile_island()', 'update island broadphase records',
        '29d1a8b6515c28764a4c2bd6bd1a1ed6aa984c7f969063c66051bddf7d4b6a2a',
        '2fa01576e1f9c2739499d3c85c5a014032ae2481c0bac0c9f4f90ffa0296b760'),
    '313ef0': Owner('317a40', '317acd', 51, 3, 'allocate_pairs()', 'allocate temporary pair records',
        '97c6dee735bd1f749619633c007a43fddf7713f650d0267ce812a163df2c380f',
        '8607f7d4784b108ba08f42aa969bb84baaabaa0073e19b01f27e19e8054dbc16'),
    '313f80': Owner('317ad0', '317b69', 53, 3, 'release_pairs()', 'release temporary pair records',
        '175797cb2026655520d3346e013a44844c73e4cb22a1b6104424bdefea3a440f',
        '5ccbd0d76573e8b4288bdf2a83a7b86350119bec6667c00bbc39137bc454161e'),
    '312320': Owner('315e10', '315e44', 18, 4, 'subscribe()', 'register constraint listener',
        'a93bc10256b0fc8370da6f04c184a4806663fdd0186de66a113737c60295d8d2',
        'ce5869f64b53d1006f09c130414a81fcd65d9167bf45f4be3f00ace087869e29'),
    '322060': Owner('325bd0', '325c2e', 40, 3, 'template replace<0x325bd0>()', 'bind first constraint listener',
        'a3e3f984214198a531adea1efd418e4925c65a02c03b891c8ccba6c5d1b04a47',
        '228e10be0428733129a80b8bc30d0deffd60a4dd61fb247358f6a257118ff8b1'),
    '3220d0': Owner('325c40', '325c9e', 40, 3, 'template replace<0x325c40>()', 'bind second constraint listener',
        '84cd7a30d7f7645b781087b730a15fb3536fa38db0fd58f19c5f02ff5edef7a7',
        '25c8c64c1ec9780d5fd12f12529eca13c0c0cadec995b1b3137123e3086646cb'),
    '31f770': Owner('3232e0', '32334a', 34, 2, 'allocate_contact()', 'allocate contact constraint',
        '045756396ed19f61acc2555c347383e456222cc298ae8eb1e2a2e36fb730549e',
        'c18888a418f9778cbad85818a8d2de10369e1ee788dcd14d7f452925834ade90'),
    '31f6c0': Owner('323230', '3232a3', 34, 3, 'bind_contact()', 'initialize contact constraint',
        '3a623ad32cf473c489d150c625543d4773a23427f5998c018d07921c92d6286c',
        '3d20e48630edb280ab12b0e22a79427708a33a3d69be9ff533f3e200dc561ed5'),
    '322590': Owner('326100', '3261b1', 46, 3, 'initialize_constraint()', 'initialize constraint arrays and coefficients',
        '3d05976f1c1250f046bca5e760e8e40b65b09fba4f029df7d47925921eb5e62b',
        '06818cfb7c28e78efecb0438352df6e503f65dd5e1a32395a8e7194eb411fc6c'),
    '312220': Owner('315d10', '315d58', 26, 6, 'unsubscribe()', 'remove constraint listener',
        'cf0556035179206dcc1b00e7169e34d9b64059062ef24c3d7a1df65ee632247d',
        'cf0556035179206dcc1b00e7169e34d9b64059062ef24c3d7a1df65ee632247d'),
    '313240': Owner('316dc0', '316dfe', 23, 3, 'queue_release()', 'queue deferred listener release',
        '0404e077cedd629a8bdf6d0d8025a299b0115e65650cce7c8129037911b4caa9',
        'd988fafd55ed34259810fcd1aa829d4a2e82e7628583496bb55c08b6f676c3e6'),
    '379070': Owner('37cb20', '37cbee', 84, 4, 'sort_pairs()', 'recursive broadphase pair sort',
        'bf1470e2b6db6cb997de8c6ee43eaf43b3456a44bcaec6be9ac4186369ac1202',
        '6581d8aef39a2fc03191004f8e07a85e42390a044504a679993ae60d94e8760b'),
    '183910': Owner('184d30', '184d71', 21, 3, 'ratio_allowed()', 'contact ratio bounds',
        '8c336c2d76dd0b88601ced17f4f77ae48a77ec24f261699e7b463ba04061ded3',
        '9113fb2a4999d87da902d8ea7843a9cf4c01da95ddb06cb4dfde9fbc34b3a295'),
    '183960': Owner('184d80', '184e1a', 45, 3, 'ratio_scale()', 'contact pair scaling',
        '19c90acf40fecbec376aa2ea7323a82ae30dee84b9e18d1c46a22c55d182a43a',
        '15f011779f73dbec65fdc7b3329562f5013e561b5fa66d395231a5dc14ac43d9'),
    '31b8d0': Owner('31f460', '31f4db', 39, 3, 'contact_material()', 'ordered contact material binding',
        '7798c82b824a4fabe495f544b42818ba0e98d5029ef91171c3182667debc827f',
        'f663c6bddcf70901146b61b706a99a6a974358258ac528ea8028b3697faf6e4f'),
    '2295f0': Owner('22def0', '22dff9', 86, 3, 'match_contact()', 'contact group and distance match',
        '0b4bd9c4574741b462aaac20bd593f01bfc500b63c050bafaac2c1d9b726259b',
        '3a7935220d7910af9833dd8d679e16c523bd0b3d416ab872779d60a0079cfe96'),
}
TAIL = {'312220': {'312263': '313240'}}
DIRECT = {
    '31d360': {'31d4a5': '3131c0', '31d4be': '31d210', '31d4e0': '3136b0'},
    '3136b0': {'3136d4': '2df710'},
    '31d210': {'31d227': '2df780'},
    '31d980': {'31d9b8': '379140', '31d9c3': '379140', '31d9d5': '313ef0', '31da43': '378eb0', '31db4d': '313f80'},
    '312320': {'31233c': '2df780'},
    '322060': {'322073': '312320', '322081': '312220', '322095': '27f9f0'},
    '3220d0': {'322105': '27f9f0', '3220e3': '312320', '3220f1': '312220'},
    '31f770': {'31f7c4': '31f6c0'},
    '31f6c0': {'31f6f1': '322590', '31f709': '322060', '31f715': '3220d0'},
    '313240': {'313265': '2df780'},
    '379070': {'379121': '379070'},
    '2295f0': {'2296e3': '2297d0'},
}
RETURNS = {
    '31d360': ('31d4aa', '31d4c3', '31d4e5', '31d505', '31d51e', '31d527', '31d545', '31d56c', '31d584', '31d5a5', '31d5d3'),
    '3136b0': ('3136d9',),
    '31d210': ('31d22c',),
    '31d980': ('31d9bd', '31d9c8', '31d9da', '31da48', '31daf1', '31db06', '31db52'),
    '313ef0': ('313f42',),
    '313f80': ('313fcf', '314009'),
    '312320': ('312341',),
    '322060': ('322078', '322086', '32209a', '3220b8'),
    '3220d0': ('3220e8', '3220f6', '32210a', '322128'),
    '31f770': ('31f7aa', '31f7c9'),
    '31f6c0': ('31f6f6', '31f70e', '31f71a'),
    '313240': ('31326a',),
    '379070': ('379126',),
    '31b8d0': ('31b93f',),
    '2295f0': ('229649', '2296e8'),
}


def bridge(name):
    owner = OWNERS[name]
    cases = ''.join(f'case 0x{pc}u:goto L{pc};' for pc in RETURNS.get(name, ()))
    child = 'nullptr'
    links = {**DIRECT.get(name, {}), **TAIL.get(name, {})}
    if cases or links:
        child = '[](auto &v, std::uint32_t site, std::uint32_t target){'
        if links:
            child += 'switch(site){'
            child += ''.join(f'case 0x{pc}u:run_{callee}(v);return;'
                             for pc, callee in links.items())
            child += 'default:break;}'
        if len(DIRECT.get(name, {})) == len(RETURNS.get(name, ())):
            child += '(void)target;throw std::logic_error("Unknown TU1.5 World contact child");}'
        else:
            child += 'dispatch(v,target,site,false);}'
    return (f'    switch (halo2::native_frame_world_contacts::run<0x{name}u,0x{owner.entry}u,'
            f'0x{owner.last}u>(s, {child}, [](auto &frame){{frame.{owner.method};}})) {{\n'
            f'    case 0:return;case 0xffffffffu:break;{cases}\n'
            '    default:throw std::logic_error("Unknown TU1.5 World contact continuation");\n'
            '    }\n')


def install(canonical, prepared):
    selector = re.search(r'^std::uint32_t selected\([^\n]+', canonical, re.M)
    if not selector or digest(selector[0]) != SELECTOR or INCLUDE in prepared:
        raise ValueError('TU1.5 World contact selector or installation order changed')
    labels = {}
    for name, owner in OWNERS.items():
        source = body(canonical, name)
        current = body(prepared, name)
        if digest(source) != owner.canonical or digest(current) != owner.prepared:
            raise ValueError(f'TU1.5 World contact {name} preimage changed')
        if (prepared.count(f'run_{name}(s);') != owner.routes or
                prepared.count(f'case 0x{name}u:run_{name}(s);break;') != 1):
            raise ValueError(f'TU1.5 World contact {name} routes changed')
        sites = re.findall(r'\.instruction\(world_observation_pc\(0x([0-9a-f]+)u,0x([0-9a-f]+)u,s\)\)', source)
        delta = int(owner.entry, 16) - int(name, 16)
        if (len(sites) != owner.sites or sites[0][1] != owner.entry or sites[-1][1] != owner.last or
                any(int(b, 16) - int(a, 16) != delta for a, b in sites)):
            raise ValueError(f'TU1.5 World contact {name} observation range changed')
        text = current
        for pc in RETURNS.get(name, ()):
            marker = (f'if(s.services.instruction){{s.services.instruction(world_observation_pc(0x{pc}u,')
            text, count = re.subn(rf'^(?:L{pc}: )?(?={re.escape(marker)})', f'L{pc}: ', text, flags=re.MULTILINE)
            if count != 1:
                raise ValueError(f'TU1.5 World contact {name} return {pc} changed')
        prepared = prepared.replace(current, text.replace('{\n', '{\n' + bridge(name), 1), 1)
        labels[owner.entry] = 'Native TU1.5 World ' + owner.description
    return INCLUDE + prepared, labels
