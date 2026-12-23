"""Authenticate typed World factory owners and their original child routes."""

import re

from native_frame_world_queries import Owner, SELECTOR, digest
from native_frame_world_update import body as static_body

INCLUDE = '#include "physics/runtime/native_tu15_frame_world_factory.hpp"\n'
OWNERS = {
    '318100': Owner('31bc40', '31bda8', 115, 4, 'rigid_body()', 'construct rigid body and motion',
        'f9d07fbf195b7f06983584d13b9f6db1ac2397b6bd25ed7e6d3a7ebac3205588',
        'a2ef1ad1ab670225f1ba5535a162f24aef2843e0db6f9d3a867f114310c0a47c'),
    '317ea0': Owner('31b9e0', '31bc23', 171, 3, 'choose_motion(canonical_branch)', 'select motion class by code and inertia',
        '6c1917b1f89823fa39da3ede644bd0e2044601f2ab46ee84b5e510160465e031',
        '35047b562a7e13ccce651554137187a6aea0af94ee0a570984638f7132fe9ba8'),
    '317bf0': Owner('31b730', '31b845', 87, 4, 'select_policy()', 'select and release gameplay body policy',
        '66d6d858fce5f67077ac7aba55eed2737b969039985528c3c55cf5d76ddd96a7',
        '5dd3226240c94466eb316c006915517614a0c4e88b2c9e9fa81cdc31d013a09f'),
    '317d10': Owner('31b850', '31b92d', 63, 3, 'bounds()', 'derive motion radius from local bounds',
        'aaa8571ee5958dc9ec0c63ce0f0900dd8bc75f00707490461d97e68bb3ba62e9',
        'b2afad3baf017e593f950772b65eb0db8cb167e882ad53fdf520916577eb35e9'),
    '317e80': Owner('31b9c0', '31b9dd', 12, 3, 'template motion_derived<0x31b9c0>()', 'initialize alternate sphere motion',
        '7b089941baeb3e49bb80ebeb5e4f04e81c490c275602947f3916f396c5a43fa5',
        '02db0257feeca76211265b6fc5cd5e00648ca8b0a3df62ce7d5433ff9aa71c26'),
    '312410': Owner('315f00', '315f9a', 40, 3, 'construct_entity()', 'initialize entity listeners and material',
        '8ffca9672675661f5a29e9e3d8fd53bb161633f126af9d638108aabf1ea089e7',
        'be82006ca28ac41f17d160d444136835025050f78249b447d8f9784a512b66f6'),
    '317890': Owner('31b3e0', '31b464', 27, 4, 'default_body()', 'initialize rigid body descriptor',
        '5d214107fcdc4ab3dc7415243e901420a73a590a8de792ce5d912e984cb59bcd',
        '63c095050ed1654f33aeed2d2c742d857f2564e514003050787ac70a70be0f45'),
    '318900': Owner('31c450', '31c4d7', 56, 6, 'remove_property()', 'remove body property retaining earlier order',
        '9a084414328cc187798af009d8cca3770a992339062da694bbb1e61b12a5931c',
        '9a084414328cc187798af009d8cca3770a992339062da694bbb1e61b12a5931c'),
    '31c110': Owner('31fca0', '31fcba', 9, 4, 'initialize_info()', 'initialize world object descriptor',
        '73aa6dc9199d563f5c46a7486b6aac49933467f57bd4644c96b6042480c54d25',
        '73aa6dc9199d563f5c46a7486b6aac49933467f57bd4644c96b6042480c54d25'),
    '31c1a0': Owner('31fd30', '31fd45', 8, 3, 'template default_info<true>()', 'initialize entity descriptor',
        'd2e22f9e490106d8a7e25d1744c8f56f735ef4a4c2cafb19d2885596ad7c9c2d',
        '3cee9d3461897680edbae62c716134f2392dd313d966c25be2923381b8f99b15'),
    '31c140': Owner('31fcd0', '31fcdb', 6, 3, 'template default_info<false>()', 'initialize extended world object descriptor',
        '294644b5b53795085c0ecbc97bb9bbe76da1b3190deb6b7e02a8ba6cb25c4de4',
        'e6b5ebb65ae152de7bfc7275531b722826a7ded877d35267e6914f182a651602'),
    '31c5a0': Owner('320130', '32013c', 5, 2, 'increase_size()', 'increase constraint size',
        '5979d01a884abee8f79224d9f09586de9056ac03a6da6eea3b600fb37c0ba5d2',
        '5979d01a884abee8f79224d9f09586de9056ac03a6da6eea3b600fb37c0ba5d2'),
    '1d2ca0': Owner('1d7560', '1d75a5', 26, 3, 'set_owner()', 'replace entity owner property',
        'd533672f43be092286bbffe7071e9524b11f330ecb5a4887d54c0c35e423d548',
        'c9cd6252a76c9e4cc712f4592459223db3f34f4a9f7607b1b57592c523396a9a'),
    '318a20': Owner('31c570', '31c5d5', 44, 3, 'copy_properties()', 'copy authored body properties',
        '3f3a77fdbea9fcfa064fd9d40492c95a53da8af380353b27713ecae12b985071',
        'b8b4130b57576621cd690400bed17f6575436af267b4e9828a0620c435e0d941'),
    '318af0': Owner('31c640', '31c6d7', 46, 3, 'collidable()', 'construct world object and retain shape',
        'a8fefd3c043d8fadd370c870a08de28e0ee022929a1b6775cb0ae1f8cdbb5bbf',
        'd2675a13a6cae0974f68f3b020b2c90a6d9e1da7b91d35703416ad8ec5229d30'),
    '321320': Owner('324e90', '324efa', 29, 5, 'dynamic_motion()', 'initialize box motion',
        '564c7c0b9686717cb6fb7daa37453338a980e64cf7ba172d8421b99ef45cc6dc',
        '433c52288ca71d61cff3918876e4f205ebfcd98eca8fb01828d3c271a59a87ed'),
    '378ab0': Owner('37c5d0', '37c6ac', 69, 5, 'rotation(native_single_spill)', 'quaternion to orientation basis',
        '5edb007c13ab17a3fa13ba47751bdb0b1b1b6599e565639a6335027b71b01942',
        '734aa3c6078f2dd1cf452e69778cebea90508d1f5c4a7b5073920d101f1b524b'),
    '317a30': Owner('31b570', '31b60a', 47, 5, 'motion()', 'initialize common body transform',
        '2e4e2731e4c4fc78a4582a9a02ff529b44dbd031f8c1a1e9ea056824a814b1af',
        'd65fc7975256db3673008cd469383c3778bc2a65133050acfc8b042cb0ee1cf2'),
    '31f970': Owner('3234f0', '323553', 30, 4, 'template static_motion<0x3234f0>()', 'initialize keyframed motion',
        'e9ef2edb7475fbd8e6ffaa0cf1e26353256ea5aedee3e13cf53783344eb0f490',
        '15bcf1c20ac7bfc02f79c510fe38fdcf893c028d87827ac4478d337344948fe1'),
    '320cc0': Owner('324810', '32486d', 29, 4, 'template static_motion<0x324810>()', 'initialize fixed motion',
        'e7593de517799ced6b2a283422775f50d04da1438f7487c3c73a58e0992a5039',
        '57024f98b69ffefc32e31df52ed27fbec977bc210c3bca53b5e318064aa9ffbe'),
    '31fd40': Owner('3238a0', '3238a7', 3, 4, 'set_property()', 'store motion field',
        'd9ba907c20140bf0d6194cc501a3a5e69bf11b05893bdba52f0f00186f56e1ce',
        'd9ba907c20140bf0d6194cc501a3a5e69bf11b05893bdba52f0f00186f56e1ce'),
    '320e50': Owner('3249c0', '3249dd', 12, 3, 'template motion_derived<0x3249c0>()', 'initialize alternate box motion',
        '75da4f5c9763fb1ab3df433c91d5fa42f0bf71cdb65d8ad68d5dd09c0f46c57a',
        'a8bf206361905ca34914c87c1ab2296ce3df352759bdb59f955682220fe0f9de'),
    '317df0': Owner('31b930', '31b9af', 29, 5, 'template motion_derived<0x31b930>()', 'initialize sphere motion',
        'bf94704a8caea7a745fad1699d76379ecbd7ad518ab3d59fd8fa35b7e7c17f5b',
        'ddea3312a3b0a7b1911a870bcf1ec9bdcbbdfb261adb46b97842af3006e9f010'),
    '31d730': Owner('3212c0', '32137f', 49, 6, 'initialize_island()', 'initialize island storage and listeners',
        '9146bbc226f47a4ad0e427f63c26354b67e34ed334f9d3b154d7fcd3075c8dd6',
        'c9c6969c330365e8090069c10230f9c2078bdd012a6576f7aee1fc436acb612d'),
    '31d250': Owner('320de0', '320e2e', 34, 4, 'attach_entity()', 'append entity to island',
        '797c78dbdea3bcff5ab213d7580c32b1691a7f1f1b16db01a036ac13c129ef84',
        '6a3b9ef702f848621c6da447c7af691c3a17993dd09a9346e1c33ee48509e04d'),
    '312dd0': Owner('316950', '316a9a', 104, 3, 'assign_island()', 'choose fixed, shared or new island',
        '4b854ad8da70b7a857f80d058df8ac3b639cbd34305ba99f5ca9a53d13266944',
        'f5c47177476c50d981eb395f3adac9ea04f6a985f7ef24d2ad9d063f8693a560'),
    '31e610': Owner('3221a0', '32220a', 46, 3, 'template added<0x3221a0>()', 'deliver entity added callbacks',
        '2a3ec87545e5d6b7f48efdc7e2bfbf7a4de7c2e7472f47ef4913d38227b23c98',
        '6416f3685571e3cab51233935a6aebb9ec693f674fba4abaf59888e1edaaf08b'),
    '31e6f0': Owner('322280', '3222ea', 46, 3, 'template added<0x322280>()', 'deliver phantom added callbacks',
        'f3ca7dfc48532dcdb78cd2f28732372cba24d4709a8d81b34e3a596c053a521e',
        '131447d74d9adfdfa396d385c4a481f41e780bdd8fcc81100c59f0463fa68a45'),
    '3144d0': Owner('318020', '3181d7', 136, 3, 'broadphase_entity()', 'insert entity broadphase records',
        '2f7fa689849589978e6607b6e80ab7c9985efab3d79f13e592d168629115eefe',
        '38249159cd98984a55b7a46f0f86b45cc3dba57f24cf83341963d4404104c393'),
    '314a00': Owner('318550', '31867c', 99, 10, 'broadphase_phantom()', 'insert phantom broadphase records',
        '936c8ff897c43fd54425195f38951e0c04f51835124a478d4bee945793b196a1',
        'e922841a542e1e222df22b68ac4cadcddde33ddbd6f3c82eeee38183f428959c'),
    '312360': Owner('315e50', '315e7e', 18, 3, 'template listener<0x315e50>()', 'append body listener',
        'cab0d8fb030d9cecb25ca1b279e3bb5190e20e0e6b827636ac19630a69f5ebfe',
        'df5210d79acac18ec2da2502041b4e7d48373928d9047da2a2916cc6e54784fd'),
    '315820': Owner('319370', '3193da', 35, 4, 'add_entity()', 'assign world entity indices and publish body',
        '4e32f8cd08983d62e1cc42c60a79f2b05879f2ea7fdf9806145f447aaa5a2caa',
        'f224a508a7faaf0988267334b1325847c742d5e15f0fd9661765c823f5c1596b'),
    '3123a0': Owner('315e90', '315ebe', 18, 4, 'template listener<0x315e90>()', 'append collision listener',
        '9818144ec785e62517c9b1ac4e7307f232c85cc2abdfffb05646de7f274a2192',
        'ff89dc6e9126d377ddb1f4a39cf169bc4460db6d78f83c504cde9995d463ad25'),
    '1d47c0': Owner('1d9080', '1d90fa', 41, 3, 'template velocity<false>()', 'set component linear velocity',
        '1c67cf3e98e57071452423fdad1ccb093acde37e9741154c6e64c41bcb707781',
        '8311c48a4d93acf704a7a8ea35d6199ed7e307897b1f5a13f879df9ee4768f98'),
    '1d4840': Owner('1d9100', '1d9188', 47, 3, 'template velocity<true>()', 'set component angular velocity',
        'f45d2362dafc91353f5b6c72840f98713f34ea7dcd9c1bc0127cf31170291976',
        '0a1843011856db636ac8dda03b169c9e66eab8484f0433b3597acaae00fc0670'),
    '1d5210': Owner('1d9ad0', '1d9b1b', 30, 3, 'policy()', 'initialize gameplay body record',
        '97cf864dc610bad256018e8ae92170c1fe4ccca80f1ac2e72ec1acd2e05f4b16',
        'c86aed32563f033c1b78facba3346eefb4c1aec3bc71415c273695f50929d08c'),
    '1c7320': Owner('1cc560', '1cc5da', 42, 4, 'register_entity()', 'register physics entity and request island activation',
        'cc7aae4937272560795cacd1f5c47473d75a09868ed8fe6a1fc287fbd4c58359',
        '3d5b60902fe04296ba492ef49645f4641e511ceb0bf674cb7beae44896e37042'),
    '1d4f30': Owner('1d97f0', '1d9ac3', 218, 2, 'activate()', 'activate component bodies and constraints',
        'b585e27e9e337ad54d70f52585435ddf0485f2cb2f3c3926e8429ce02ad7af94',
        'f441f99707b706df71388b54cd2fcfa46f9c56de0732127cb20ee0acfda555d8'),
    '1ee380': Owner('1f2c70', '1f31d9', 429, 2, 'shapes()', 'physics model runtime shape binding',
        'dbdb9112be04338d085deacec9f9b6b6e2118de445ad938629a5e43596f86453',
        'b06db709506a5e48ee3d6f497e7a23cb6a8ce8c811c2fb14781a6b0b0dbe2f32'),
}
TAIL = {}


def body(source, name):
    if name != '378ab0':
        return static_body(source, name)
    # The quaternion owner has an internal declaration but its definition
    # follows the status-preserving x87 spill helper without static.
    start = source.index('void run_378ab0(ObservedWorldState &s) {\n')
    close = '\nthrow std::runtime_error("Original solver fell outside authenticated CFG");\n}'
    return source[start:source.index(close, start) + len(close)]


def spill(source):
    helper = re.search(r'^std::uint32_t native_single_spill\([^\n]+\n.*?\n}', source, re.M | re.S)
    if not helper or digest(helper[0]) != 'f8db6ca0d18a4e87f03484625617704e047be6608e68f5bb6ad92dc54a802d6f':
        raise ValueError('TU1.5 World quaternion spill changed')
    return helper[0]


def links(source):
    """Extract canonical direct and virtual edges from a pinned original body."""
    direct, returns = {}, []
    for site, resume, child in re.findall(
        r's\.push\(world_observation_pc\(0x(\w+)u,0x\w+u,s\),selected\(0x(\w+)u,s\.image\)\);'
        r'(?:run_([0-9a-f]+)\(s\)|dispatch\(s,target,0x\w+u,false\))', source
    ):
        if child:
            direct[site] = child
        returns.append(resume)
    return direct, returns


def bridge(name, source, owners=OWNERS, tail=TAIL, scope='factory'):
    owner = owners[name]
    direct, returns = links(source)
    cases = ''.join(f'case 0x{pc}u:goto L{pc};' for pc in returns)
    child = 'nullptr'
    direct_edges = {**direct, **tail.get(name, {})}
    virtual_tails = re.findall(r'dispatch\(s,[^\n]*?,0x([a-f0-9]+)u,true\);return;', source)
    if cases or direct_edges or virtual_tails:
        child = '[](auto &v, std::uint32_t site, std::uint32_t target){'
        for site in virtual_tails:
            child += f'if(site==0x{site}u){{dispatch(v,target,site,true);return;}}'
        if direct_edges:
            child += 'switch(site){'
            child += ''.join(f'case 0x{pc}u:run_{callee}(v);return;'
                             for pc, callee in direct_edges.items())
            child += 'default:break;}'
        if len(direct) == len(returns):
            child += '(void)target;throw std::logic_error("Unknown TU1.5 World factory child");}'
        else:
            child += 'dispatch(v,target,site,false);}'
    table, remap = '', ''
    if name == '317bf0' or scope == 'heap':
        pcs = dict.fromkeys(re.findall(r'world_observation_pc\((0x[0-9a-f]+u),0x[0-9a-f]+u,s\)', source))
        table = f'    static constexpr std::uint32_t remap_{name}[]{{{",".join(pcs)}}};\n'
        remap = f', remap_{name}'
    return (f'{table}    switch (halo2::native_frame_world_{scope}::run<0x{name}u,0x{owner.entry}u,'
            f'0x{owner.last}u>(s, {child}, [](auto &frame){{frame.{owner.method};}}{remap})) {{\n'
            f'    case 0:return;case 0xffffffffu:break;{cases}\n'
            '    default:throw std::logic_error("Unknown TU1.5 World factory continuation");\n'
            '    }\n')


def branch(unit):
    value = re.search(r'^std::uint32_t canonical_branch\([^\n]+', unit, re.M)
    if not value or digest(value[0]) != 'e5779c8ed411532bc15334539a7814df2a584d81946b32d413bb5346d166e5c6':
        raise ValueError('TU1.5 World motion dispatch changed')
    return value[0]


def install(canonical, prepared, *, owners=OWNERS, tail=TAIL, include=INCLUDE, scope='factory'):
    branch(canonical)
    branch(prepared)
    spill(canonical)
    spill(prepared)
    selector = re.search(r'^std::uint32_t selected\([^\n]+', canonical, re.M)
    if not selector or digest(selector[0]) != SELECTOR or include in prepared:
        raise ValueError('TU1.5 World factory selector or installation order changed')
    labels = {}
    replacements = {}
    for name, owner in owners.items():
        source, current = body(canonical, name), body(prepared, name)
        if digest(source) != owner.canonical or digest(current) != owner.prepared:
            raise ValueError(f'TU1.5 World factory {name} preimage changed')
        if (prepared.count(f'run_{name}(s);') != owner.routes or
                prepared.count(f'case 0x{name}u:run_{name}(s);break;') != 1):
            raise ValueError(f'TU1.5 World factory {name} routes changed')
        sites = re.findall(r'\.instruction\(world_observation_pc\(0x([0-9a-f]+)u,0x([0-9a-f]+)u,s\)\)', source)
        delta = int(owner.entry, 16) - int(name, 16)
        if (len(sites) != owner.sites or sites[0][1] != owner.entry or sites[-1][1] != owner.last or
                any(int(b, 16) - int(a, 16) != delta for a, b in sites)):
            raise ValueError(f'TU1.5 World factory {name} observation range changed')
        text = current
        for pc in links(source)[1]:
            marker = f'if(s.services.instruction){{s.services.instruction(world_observation_pc(0x{pc}u,'
            text, count = re.subn(rf'^(?:L{pc}: )?(?={re.escape(marker)})', f'L{pc}: ', text, flags=re.MULTILINE)
            if count != 1:
                raise ValueError(f'TU1.5 World factory {name} return {pc} changed')
        start = prepared.index(current)
        insertion = text.index('{\n') + 2
        if scope == 'heap':
            # Let the existing selected-PC ABI keep its original priority.
            insertion = text.index('if(s.services.instruction)', insertion)
        text = text[:insertion] + bridge(name, source, owners, tail, scope) + text[insertion:]
        replacements[start] = (start + len(current), text)
        labels[owner.entry] = 'Native TU1.5 World ' + owner.description
    pieces = [include]
    position = 0
    for start, (end, replacement) in sorted(replacements.items()):
        pieces.extend((prepared[position:start], replacement))
        position = end
    pieces.append(prepared[position:])
    return ''.join(pieces), labels
