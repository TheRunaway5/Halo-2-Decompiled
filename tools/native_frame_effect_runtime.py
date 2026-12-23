"""TU1.5 effect runtime bindings in the death cycle translation unit."""

import re

import native_frame_move_contacts as contact
from native_frame_move_contacts import body, digest, labeled

HEADER = 'gameplay/units/native_tu15_effect_runtime.hpp'
SELECTOR = 'cc3118fc8d131fc3d8beb8e314827a9412e84288f99b72509be63ff966688b61'
BRANCH = 'd08a432fe31561c0557f7f3b512be667a2787165b6f36e165194b9f05e3caa24'
SPILL = 'e7000a01d437d173c93ab95f59cfe991ba439b4db8cb86f014fc966a2730aad1'
OWNERS = {
    '11e7b0': ('TU1.5 effect position activity bit',
               '5291790246a8e675e3e31cd306af5544e7004ecb640931d44f0a2761dc4ff661',
               'e92addb672213f1cd40355bc4f08d612e71f20b38fda8e5fb8c96ab4f5c71fe5'),
    '17a2f0': ('TU1.5 effect element unlink and slot reset',
               'c40ba0aeb3d42df89db1d8c2a96557d1a3ffb9b1ff5ba9b14d8fbb6bca25f695',
               '5aac4bbd5f04ca09c0e077e5d34f5253a95bd4de26742f1426034ded0e03cf82'),
    '17a380': ('TU1.5 effect release',
               '844dcede4ea69b687e9264f7c5c45e5dbab4d3aaaf7a529b34203d115904436b',
               'b2d7889dd7199431f7c6e941126355bfb67a426b16bca60bc02a86c2c92ac5c3'),
    '250430': ('TU1.5 effect definition bit seven',
               'd9205360b1f6bb007cc6df442cfe874f91e8861038062919784dea383ca793e5',
               '50617b95da9cb67ba9d156e2497319ae8a93f4813987692dfabcd34537eeac69'),
    '17a030': ('TU1.5 effect event attachment reset',
               '3f4fbb543dcdb6f962970f7378bc3e723fcfe8a866432fc7e59cd3ba2956e670',
               '652b95f603bb7097e16dd740bf1deabf0f7469e9770ceb754c6b359daaa45e95'),
    '1e10f0': ('TU1.5 resource release notification',
               '62261beab13597303a5ccc09ebf33a83bfd013ff04371a4eef7deae7b87d86a8',
               'f53db81f6e880a9769a37dc959087ed3d53e838bf0aaab4430b7ad681c0665b1'),
    '10af40': ('TU1.5 transition animation update',
               '289e743b775f984093ee766edbe3ef39f11ba5331207f5e2254f8534f3490b37',
               '6f5c6490ba6397413ac0a49d848013f4f73eecbbf2cde4df7ce5503f041143f7'),
    '10a8d0': ('TU1.5 transition state filter',
               'ee1a7015bcd652f24b95fa1648410c4fc692d270670e6308ba470fc1ac28a798',
               '8e4964774063b3306327b6de6547441c97d655a1cc5172f69101b4e1ae728318'),
    '112a80': ('TU1.5 animation transition compatibility',
               '27f5ce48687bab90ad394821c5e8f5e2833e22639053ec25b778af411ee173d9',
               '039b1283561d6dfda0f9288b5285ae71c903679e89fa0616479cf54f9ced7e2b'),
    'cc1e0': ('TU1.5 hand action notification',
               '873125fe55d02f066e1c81de00b79e47b7a357fd8c354e0715ab9692f29ef385',
               '86a2a1ed7959662eda9e7a6a61a7713a2984f21f6a1332ccca021bfc0a0aac1d'),
    'c0680': ('TU1.5 object link removal',
               'c2faede6d42da8d3b3e7be9e62b5132dcdf7463dab7246b408934a8fa8b485ec',
               'a347149b7a70a84f2a747dafa328384047533a8e755128ccf40cebe816b93ea8'),
    '17d210': ('TU1.5 effect event update and dispatch',
               '39651c4d781aa97da39af1e3311f7ca18d0bf83726632dd602e8ac32fc170c5c',
               'a160d7da9a029d68a5499b4f8fecfb7968389a16117abbc250b82bf498d1ef69'),
    '17d730': ('TU1.5 effect event part dispatch',
               '20e86cf5993e3b2c8e3c8396e821a8fe8cb8f5828e05cddb317497582b5f74ea',
               '73c12e084bb31a4d00c24dcce3665161469b7469f5b41b248cd36439f45cb9f5'),
    '17b1f0': ('TU1.5 effect location initialization',
               '1d37a747704fed9e33229c30dabb35a2f54d7319fea129b1c3622497801973ea',
               'a4022c0167e4174dd631d34b2ea8017de259cf87e2a73ddffe6d4c04566d48fe'),
    '17b580': ('TU1.5 effect marker basis',
               '1e2b03ef53c9d324fb464acf50bc9fee507e4692f760ded0af272ab758869a4c',
               'fc122283fec8942424cdf4af1fed06f5038cd6db69e51c8e156c165378ee98c7'),
    '17b450': ('TU1.5 effect location allocation',
               'c42e2c98768be98e26a4a9aebea43638c5c42a3ce422587056446f66f502a3e6',
               'c061e2092190150259781ef232bbebcef07e68ade77b66c0dd1258eba31ba036'),
    '176e70': ('TU1.5 effect element allocation and random channels',
               '679be4d836e9e2105658090379b4928105f0c45a9cbcc710e818bb7ce834436c',
               'c8284ab1b8aea63d0ee756faceb1252558c08a6975456ae28cf8f9ba7e2d5cc5'),
    '179230': ('TU1.5 contact transform markers and reflected direction',
               '819d9047ccc8c15269d57f5b32df30ebba0f3b4416524a37a83e3462f8a99e95',
               '1c9bdaa03694954d74a79342c15140686fd31e5e246b725e267c5cf16b6e370b'),
    '251930': ('TU1.5 effect part allocation',
               '66e787476334c2d72f7eefd9f79a87dc85e4818b2a6adcb06eb69e8ae29a2e99',
               'c0d048648b58c0c8dff11a76fc579beb23c28223b2a4d04b78518dd9ca6c5579'),
    '177f10': ('TU1.5 effect element list insertion',
               '8698dc423f94c4288a335625939ae78b5bb56db896f0f54ba9892390a5bbb271',
               '9e96083057f1a102dfdea171139468c7b321485cf4a690cb04c9a51382932327'),
    '1798e0': ('TU1.5 effect placement record initialization',
               'e3219a866ce50660ac14c3b7f2a816b4b0a027218188ac23c933156ab661b5a8',
               '9f557229952f020a0bffe79d80332abc5c5397d585a25f762cfcc8bcb7e20d41'),
    '2520a0': ('TU1.5 effect part list insertion',
               '43f0a985ac57cde0d9c87898bb99dd0e9d4d32678c1a9f3f629a6986a24165fa',
               '7bd9b322c57fc6cb82bac2d8545b265477cc7b03ba5f284d07b818e5bc3fd179'),
    '17a230': ('TU1.5 effect location release',
               '8ce70d232d8e21cbd46a5e59395244c4734865915e236332155c33002428e22f',
               '63ac9d027b02a3b984ddc949328d3d1e9ecdc04b17ac33d2be2a1a45bc57c8ca'),
    '17b9c0': ('TU1.5 effect element slot assignment',
               'ba0eaf28db04a772bfa3da91f3e2b9ecd77d80b05ce42319cad0b177d9f1b23b',
               '0e306326d87e2391289169fc70cc4b367b89d05639c14499fa647571bd691a16'),
    '17b980': ('TU1.5 effect element slot availability',
               'd112ad0ff7a7ef75870c9d62ac7454e0eff6b4410ad11d8759813e9034df5ebe',
               '7d605bc952520675b68e28dedfe52d4d12b5ae3a1868e5f802dd0658c34db597'),
    '250410': ('TU1.5 part radius query',
               '8d538908bd16e7fd867ccd7f55f9f310c9f8dd45989b3e889735cb2fdcb2f636',
               'afb2d047d4af4fe60e27c48d9576a718917224d04742d532722df351f4aaa5fb'),
    '17a420': ('TU1.5 clear object effect attachment',
               '25db1b2bdc6e49dd4fde201a7bc5665f68c99ef6f977de62f4cd4c2b7789c799',
               '6f580d2af5da0ce2a6d6f32bf03d4191956a09aead2c55d947340bac41158d13'),
    '1c180': ('TU1.5 extended absolute value',
               'cff27284ab6ddd9a9969ac91987771cfde94a67efd8a22924cf2368c6b18dacf',
               '5b53f45888fce60f432e2ddcb7797c92fbe3a471bcec930a1168f0957bd0d8b1'),
    '17c6e0': ('TU1.5 effect termination checks',
               '5439a1915077e9a5382c35829bed66ade2bd1286b73a93268e33e663d716c3b2',
               'b25a5a4e42857ed327a0f7a8f8ec02f5a49a63a6fa642fc7a09fc784def605a9'),
    '176a30': ('TU1.5 effect element state bit',
               'c25872ebb77b77465bd913317faed13154299f93cb52c2e03e40d3ab70e17c8d',
               '1c16fa5ab665b315304538a2aa73635e64b3287e2be63c7ec64d8a7ae9bf88eb'),
    '176a20': ('TU1.5 effect definition state bit',
               '93472acedd613273cb26f9c9e4ad60fdbcc9444b02b4ea183637e51915094afa',
               '4d089915fe44329bdc2cfc864097b9ba2de5c326883c2a0acebd04d7d795fe29'),
    '17c6a0': ('TU1.5 effect termination flag',
               '1c073c909497c010e90579823d21c9a9d6ce9e7c06e10c36c610c6d862795f69',
               '85a5a19aa134e15e632968867d6ad36de2fbd8df2d0b625003926b07bde1f35d'),
    '17aeb0': ('TU1.5 effect environment gate',
               'e409f893bcf5afdcee0145f2ff435b1ccc87c1937f919e12626d28de0ad68102',
               '41fd1369dd8a32479053453ebe526975805a67218b46369ea5c4f4a0b00e7eba'),
    '250170': ('TU1.5 effect reference dispatch',
               '5279b829b43ea8b10f54f31185543482f68cbfb6df01ecd940633d86d30ee861',
               '578324013f1a75b8b796add3549e21777c05f0fbbb18ba902b97e2c7fb68d042'),
    '250400': ('TU1.5 part end transform',
               '40c9f8f3bad3de223bdb66e10a57bfa5f696397d47b30d515677c4cf91cef198',
               '7ecad31e70d5587f382921a23fc9c0b0876a934502f7abd3c7b504622a911601'),
    '2503f0': ('TU1.5 part start transform',
               '95e35434f24d623880aac11e0bde10ec6ff3e1f25af3f50255844484c2204b25',
               '6cc0892380df179e92d6fb9fc66b350b1f053299e972986f21ee0b09b4c1f4a6'),
    '250440': ('TU1.5 part state bit',
               'a91a0fd16d40493a8731964e4eec4bc171ce59281e54ece808fd66bd11cc20de',
               'bf2f2fbd2c7f73779a1c4f0ca8c598d084e75377596f356a6bdbf5443cffdafa'),
}


def helper(source, name):
    pin = {'selected': SELECTOR, 'native_single_spill': SPILL, 'canonical_branch': BRANCH}[name]
    tail = r'\(.*?\n\}' if name == 'native_single_spill' else r'\([^\n]+'
    found = re.search(r'^std::uint32_t ' + name + tail, source, re.M | re.S)
    if not found or digest(found[0]) != pin:
        raise ValueError('Changed TU1.5 effect helper ' + name)
    return found[0]


def literal_operands(original):
    # Every literal selector in these bodies is authenticated as an
    # identity. Dynamic environment jump targets still use canonical_branch.
    return re.sub(r'selected\((0x[0-9a-f]+u),s.image\)', r'\1', original)


def calls(original):
    if original.startswith('static void run_1e10f0('):
        # Two direct dispatches and a three-byte indirect call. Every
        # resolved target, including a known local one, goes via dispatch.
        edges = re.findall(r's\.push\(0x([a-f0-9]+)u,0x([a-f0-9]+)u\);dispatch\(',
                           literal_operands(original))
        if edges != [('1e10f9', '1e10fe'), ('1e110c', '1e1111'), ('1e111b', '1e111e')]:
            raise ValueError('Changed TU1.5 indirect call sites')
        return [], ['315c90', '315cb0'], [], [after for _, after in edges]
    return contact.calls(literal_operands(original))


def authenticate(source, entry, selector=None):
    original = body(source, entry)
    if digest(original) != OWNERS[entry][1]:
        raise ValueError('Changed TU1.5 effect owner ' + entry)
    if source.count(f'case 0x{entry}u:run_{entry}(s);break;') != 1 or source.count(
            f'if(target==selected(0x{entry}u,s.image)){{run_{entry}(s);return;}}') != 1:
        raise ValueError('Changed TU1.5 effect dispatcher ' + entry)
    if selector is None:
        selector = helper(source, 'selected')
    values = set(re.findall(r'selected\((0x[0-9a-f]+u),s.image\)', original))
    if any(f'case {value}:return {value};' not in selector for value in values):
        raise ValueError('Changed TU1.5 effect operand ' + entry)
    direct, external, required, returns = calls(original)
    tail = int(entry == '17a380')
    if tail and 'dispatch(s,selected(0x16e8a0u,s.image),0x17a408u,true);return;' not in original:
        raise ValueError('Changed TU1.5 effect release tail')
    if len(returns) + tail != original.count('dispatch(') + original.count('s.required(') + len(
            re.findall(r'run_[a-f0-9]+\(s\);', original)):
        raise ValueError('Changed TU1.5 effect return sites ' + entry)
    if required != (['c2380'] if entry == '17d730' else []):
        raise ValueError('Changed TU1.5 effect service ' + entry)
    for child in direct:
        body(source, child)
    for child in external:
        if 'static void run_' + child + '(WorldState &s) {' in source:
            raise ValueError('Changed TU1.5 effect dispatch ' + child)
    return original


def prefix(entry, original):
    if entry == '1e10f0':
        labels = ''.join(f'    case 0x{pc}u:goto L{pc};\n' for pc in calls(original)[3])
        return ('    switch(halo2::native_effect_runtime::bridge<0x1e10f0u,0x1e1120u>(s,'
                'native_single_spill,canonical_branch,\n'
                '        [](WorldState& v,std::uint32_t target,std::uint32_t site) {'
                'dispatch(v,target,site,false);})) {\n    case 0u:return;\n' + labels +
                '    case 0xffffffffu:break;\n'
                '    default:throw std::logic_error("Unexpected TU1.5 release continuation");\n    }\n')
    hook = contact.prefix(entry, literal_operands(original))
    if entry == '17a380':
        hook = hook.replace('std::uint32_t ) {', 'std::uint32_t site) {')
        hook = hook.replace('            switch(target) {',
                            '            if(site==0x17a408u&&target==0x16e8a0u)'
                            '{dispatch(v,target,site,true);return;}\n'
                            '            switch(target) {')
    hook = hook.replace('native_move_contacts::', 'native_effect_runtime::')
    return hook.replace('>(s,\n', '>(s,native_single_spill,canonical_branch,\n')


def bind(source, current, entry, installed, selector):
    original = authenticate(source, entry, selector)
    hook = prefix(entry, original)
    unbound = current
    if installed:
        if not current.split('\n', 1)[1].startswith(hook):
            raise ValueError('Missing TU1.5 effect bridge ' + entry)
        unbound = current.replace(hook, '', 1)
        for pc in calls(original)[3]:
            if f'\nL{pc}: ' not in original:
                unbound = unbound.replace(f'\nL{pc}: ', '\n', 1)
    if digest(unbound) not in OWNERS[entry][1:]:
        raise ValueError('Changed prepared TU1.5 effect owner ' + entry)
    if entry == '1e10f0':
        # L1e1111 already exists in the original branch.
        bound = unbound
        for pc in ('1e10fe', '1e111e'):
            marker = (f's.instruction_literal(0x{pc}u);' if 's.instruction_literal(' in unbound else
                      f'if(s.services.instruction){{s.services.instruction(0x{pc}u);}}')
            if bound.count(marker) != 1:
                raise ValueError('Changed TU1.5 release continuation ' + pc)
            bound = bound.replace(marker, f'L{pc}: ' + marker)
    else:
        bound = labeled(original, unbound)
    bound = bound.replace('{\n', '{\n' + hook, 1)
    if installed and bound != current:
        raise ValueError('Inconsistent TU1.5 effect bridge ' + entry)
    return bound


def install(canonical, prepared):
    if 'void source_run_death_cycle_runtime_tu15(' not in canonical:
        raise ValueError('Expected the TU1.5 death cycle source')
    include = f'#include "{HEADER}"\n'
    installed = include in prepared
    selector = helper(canonical, 'selected')
    for name in ('native_single_spill', 'canonical_branch'):
        if helper(canonical, name) not in prepared:
            raise ValueError('Changed prepared TU1.5 effect helper ' + name)
    names, edits = {}, []
    for entry, (desc, _, _) in OWNERS.items():
        current = body(prepared, entry)
        result = bind(canonical, current, entry, installed, selector)
        position = prepared.index(current)
        edits.append((position, position + len(current), result))
        names[entry] = desc
    if not installed:
        chunks, offset = [include], 0
        for start, end, text in sorted(edits):
            chunks.extend((prepared[offset:start], text))
            offset = end
        chunks.append(prepared[offset:])
        prepared = ''.join(chunks)
    return prepared, names
