"""Bind the World pair reconciliation and MapWorldSupport event call paths."""

import re

from native_frame_world_queries import Owner, SELECTOR, digest


INCLUDE = '#include "physics/runtime/native_tu15_frame_world_update.hpp"\n'
MAP_SELECTOR = '6df9d932e8db914ca60dfe34f67353abaca30ba9147ce5ff1ae1c01b3e0cc3b9'
MAP = ('18c090', '18c130')
OWNERS = {
    '378eb0': Owner('37c960', '37cad7', 148, 5, 'reconcile', 'reconcile sorted broadphase pair sets',
        '8dd0491b32c60026e98cfdf99cd17493d4517ba5499a7d36b8a4168e276b5a28',
        'a572ae0a36586ea13df8db67efa16ebceded204ab4cae0b749a0a0e037a5c16b'),
    '379140': Owner('37cbf0', '37cc3f', 35, 5, 'order', 'canonicalize broadphase pairs and request sorting',
        'e8f1bb99062aa36b73ed7a44144de91287bf312d260cde3ac9db950ed8be6deb',
        '0e944d486ff34157bf53845f3ed4a8af2107d60a6ba169ba720f2434fa32b409'),
    '311810': Owner('315300', '31538f', 54, 2, 'add_listener', 'pending listener registration',
        '4f7a6e4a46e3812e36f3ff9af57a0725f56d0ba88769a04c9a78ee5996b7f99c',
        '424be441945398158bd11c48cdf4887fecc3c0f1816c530a8a65bd84c3c2febe'),
    '311f80': Owner('315a70', '315afc', 54, 2, 'remove_listener', 'listener removal and reverse notification',
        '3e39a2cb99e453d0c95a5aafd7deb94845f6b677d884b5dcfd8ebf14ed25ea13',
        '94eb081126b2e10b3406845162830f7f87f4c1b8f53bd17dc0dec0595c718805'),
    '31c430': Owner('31ffc0', '320037', 54, 2, 'pair_added', 'added pair notification',
        '2f4cd3b68442633084dd5f1e48dd0ca77b2f3d6c7c8693f8ca784e64e21b4546',
        '16112294423c194af11eadef4c6191776231e9d26886ffa8c24479644dd4b8bd'),
    '27f190': Owner('282c10', '282fc9', 276, 7, 'dirty_islands', 'dirty island object update',
        'be8ed4abb618cb9809b00363fc8f3b55533a71a5536ef905c3865fc110ec6f9f',
        '73ad9590a5726692531b775f2dff6be5ac2720cdb35cfacdc00110757d806cb8'),
    '31c4b0': Owner('320040', '32009e', 41, 2, 'pair_removed', 'removed pair notification and tail transfer',
        '8b5292db2e7e0a54f541d60b762da621eb40d69e85f1b3b866a914c151167278',
        '6cf2c0736ecec1874d0c97ed5a28e8074d638017a5e804f4e5187bdb8e09893f'),
    '311490': Owner('314f80', '314fcf', 33, 4, 'allow_listener', 'listener registration callback',
        '2cef3061b3d4929e2c60272e245dea3b56445a70e1f36ea81844550922818c0b',
        '9087a8360d169f41d3e8a97bb7dea4e1cd311565365d6c0ada4152b6ab1d0730'),
    '2e5f50': Owner('2e9a00', '2e9a4c', 27, 2, 'filter', 'collision group filter',
        'b0e79851061b7aeb45b67e0ba93b5b790c048c4cea4b51779a28c53d7061dc4a',
        'b0e79851061b7aeb45b67e0ba93b5b790c048c4cea4b51779a28c53d7061dc4a'),
    '18c130': Owner('18c130', '18c1e0', 57, 3, 'submit', 'map event submission',
        'a38d262e70d0e9fc65701b4ad0da9769b351adbc58ddd2e96ea4299b074f3b6f',
        'cbb63d01067554531007c0574bae4e365c3cbec17ce85c30354739b9c6d806b7'),
    '18c090': Owner('18c090', '18c125', 52, 3, 'initialize', 'map event initialization',
        '0a9d4aea40d63782acd7549c3fbe17811650a6fad1807c14463797fad5509c67',
        '26234436930ffc93e6b92a38450d392d26899aafa19ee38d73ba64a9ed36d755'),
}
DIRECT = {
    '379140': {'379186': '379070'},
    '311810': {'31185c': '311490', '311888': '2df780'},
    '311f80': {'311fe9': '3114f0'},
    '27f190': {'27f3c0': '148360', '27f482': '27f190', '27f487': '148360'},
    '18c090': {'18c0dc': '18be00'},
    '18c130': {'18c14f': '1902e0', '18c1cb': '18cdd0'},
}
RETURNS = {
    '378eb0': ('378f4b', '378f79', '378f95', '378fd1', '378fed', '379017'),
    '379140': ('37918b',),
    '311810': ('311861', '31188d'),
    '311f80': ('311fd5', '311fee'),
    '31c430': ('31c465', '31c491', '31c4a6'),
    '27f190': ('27f3a9', '27f3c5', '27f40b', '27f418', '27f487', '27f48c', '27f496', '27f4f5', '27f502'),
    '31c4b0': ('31c4df',),
    '311490': ('3114d3',),
    '18c090': ('18c0e1',),
    '18c130': ('18c154', '18c1ae', '18c1d0'),
}


def body(source, name):
    state = 'WorldState' if name in MAP or name in ('18be00', '1902e0', '18cdd0') else 'ObservedWorldState'
    start = source.index(f'static void run_{name}({state} &s) {{\n')
    end = '\nthrow std::runtime_error("Original solver fell outside authenticated CFG");\n}'
    return source[start:source.index(end, start) + len(end)]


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
            child += '(void)target;throw std::logic_error("Unknown TU1.5 World update child");}'
        elif name == '31c4b0':
            child += 'dispatch(v,target,site,site==0x31c50au);}'
        else:
            child += 'dispatch(v,target,site,false);}'
    return (f'    switch (halo2::native_frame_world_update::run<0x{name}u,0x{owner.entry}u,'
            f'0x{owner.last}u>(s, {child}, [](auto &frame){{frame.{owner.method}();}})) {{\n'
            f'    case 0:return;case 0xffffffffu:break;{cases}\n'
            '    default:throw std::logic_error("Unknown TU1.5 World update continuation");\n'
            '    }\n')


def install(canonical, prepared):
    is_map = 'void source_run_map_world_support_tu15(' in canonical
    selector = re.search(r'^std::uint32_t selected\([^\n]+', canonical, re.M)
    if not selector or digest(selector[0]) != (MAP_SELECTOR if is_map else SELECTOR) or INCLUDE in prepared:
        raise ValueError('TU1.5 World update selector or installation order changed')
    labels = {}
    for name, owner in OWNERS.items():
        if (name in MAP) != is_map:
            continue
        source = body(canonical, name)
        current = body(prepared, name)
        if digest(source) != owner.canonical or digest(current) != owner.prepared:
            raise ValueError(f'TU1.5 World update {name} preimage changed')
        if (prepared.count(f'run_{name}(s);') != owner.routes or
                prepared.count(f'case 0x{name}u:run_{name}(s);break;') != 1):
            raise ValueError(f'TU1.5 World update {name} routes changed')
        if is_map:
            sites = [(pc, pc) for pc in re.findall(r'\.instruction\(0x([0-9a-f]+)u\)', source)]
        else:
            sites = re.findall(r'\.instruction\(world_observation_pc\(0x([0-9a-f]+)u,0x([0-9a-f]+)u,s\)\)', source)
        delta = int(owner.entry, 16) - int(name, 16)
        if (len(sites) != owner.sites or sites[0][1] != owner.entry or sites[-1][1] != owner.last or
                any(int(b, 16) - int(a, 16) != delta for a, b in sites)):
            raise ValueError(f'TU1.5 World update {name} observation range changed')
        text = current
        for pc in RETURNS.get(name, ()):
            marker = (f's.instruction_literal(0x{pc}u);' if is_map else
                      f'if(s.services.instruction){{s.services.instruction(world_observation_pc(0x{pc}u,')
            text, count = re.subn(rf'^(?:L{pc}: )?(?={re.escape(marker)})', f'L{pc}: ', text, flags=re.MULTILINE)
            if count != 1:
                raise ValueError(f'TU1.5 World update {name} return {pc} changed')
        prepared = prepared.replace(current, text.replace('{\n', '{\n' + bridge(name), 1), 1)
        labels[owner.entry] = 'Native TU1.5 World ' + owner.description
    return INCLUDE + prepared, labels
