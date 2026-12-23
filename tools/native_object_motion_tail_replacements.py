"""Bind TU1.5 motion, component and late object updates.

Authenticate the whole function before installing a bridge. Direct children
keep their direct call sites, including recursion and BB2B5's tail jump.
Only the verification copy replaces child calls with captured child results.
"""
import hashlib
import re

PINS = {
    '2e5810': '556fffbc38235f4ad3e083fa2980b109ae27f5aa06bac5978b68be0445972d8f',
    '306bc0': '78b99967104dcd0f939ca9b3be9784ace9f259fabae4383390fd048f679e7ac4',
    'e24f0': 'd1056f54fae0afcd3909b5b7309c8a0a8ca69a7ffe6038896b769b680ac91be6',
    '1d8ed0': '39450f645c6e75ac2a1556d87f1986209b899b8867c722ab1f2936c6245e153f',
    '1d8fa0': '8c30c66733cf58a819dd8eafa165b17d8ebbac2eeb26f5c6017c07a0477d0a5b',
    '1dc270': '7b6072723319ce3e685a373fa0767bd3a4c2e09027dc82dd2b23c22292c2b68b',
    '323b20': '3d93ea581d7c74618ef7a75820479515935df5ec9430b561648120a5e96860e9',
    '2f4990': 'fb2829df7d191d9ee8122ec7fa57688edb5ad8e2e86a53b526d06a614bced8eb',
    '2f20f0': '0ad6cb9cea40543134f9a2037a7fbdba06bb3a970b07da4c570a522d3d1f1e3d',
    'd3260': '848b7cd57dd1330391a715f9df81f9619661704df3c2b8301d716f9490eca9e0',
    '155820': '391bfa9c62067b71a25d42fa9c0882ff5d7e5b24015f2207a4b43f07ad213dc9',
    'b9330': 'd4d743c45d75013fb40ea50c25036457d75e1634e6fd3156efbba71cc72aae40',
    'ba570': 'ae410841c2e6ff6b2a5b2c1bd59e340a643744732a68dae6f25d2494e6f282cf',
    'be330': 'e5bf2378a51ff483a3a76b882bdefd2852a4e7830187739fd9c9b28bc01f113b',
    'c0e90': '5d02e8a8cbd3a208465c3b59f363d678ef2bda0845aaaf279d11f387038a9a67',
    'c36a0': '146db1d1ea4b9221358576cfa06d29867e31749a89ecf2ab4898a6d720b0873b',
    'd6fa0': 'e960d6776d4e3821d03db538fa243d6ba5a4609f754753a91f044bb4d3fa697c',
    '10dca0': '79aa8a41ed0047129efa4dba62670b3302b8fd8d76a74c9505a27130762a5b5c',
    '1611e0': '34a77fd826b23dd282ecc4f48210731d20be76fb850e659a1f7209f4efe294e4',
    '1693ed': '7cbf204a16d02c3a36e7dcad5ea8f8dee476307b2bac3585081e4972416128e6',
    '1cc390': 'b30343eb1e66d672196afbedc90cb2703195a3ca3076c6c6b3004b6e754a6fb0',
    '1d21e0': 'e93b4a8324d66f782b262506047d1435d29a26eb95c024fde3264f90bc7cfc7a',
    '2118a0': 'a33c6f0533bbc28173bcc26f6731277ae229c207b05f55a459fd822880ec23f6',
    'e2720': 'f49a428dcd8d3e42a12338a0d4d7344cf812d9ad5f470b57d4438205b1616c88',
    'e6620': '478ef0ad6940c334758d3e6136f010d9cc688f179a53f6a3c7f94dbc46ea3e1c',
    'c6e90': '7ba653da29294394c96f5523ccb3afdb280f3d087f31db107be9361129ddb108',
    '117340': '0c94566d9be2f79c0c3e70791d5510bc934ca5a7d1e2ffd113eae03904e09c08',
    'c7580': '7855cd4968f9ee60cb1481198fd6047d023c32a88bdaa3d3461d048deea2be01',
    '1d80a0': '4d83e9d7d22533719d0064b911a83e6263cc799e5bde227c111832a4d6b6defb',
    '1e1980': '15f27c09b0be6adb882e7a342e7642c77ee82671af5489f63be61fb3811cf7c0',
    'dfee0': '7e451982a3b8138b3ab0afba91f41ee7683684b18db60a3d1ed159cef49ca063',
    'df5f0': 'f8d2bafdbbd6bf7e2239706a7d9de785309459fcdc05e4e7b8c34d370d88893e',
    'faa30': '7d7cb53e0b41c624eccc78c6663dab4ba4a20d7a0994bcf1986e77a13d86d530',
    '11e410': 'beb3ea3d69c9063f2d233276d03bf86b7ae01942606f3c126e9d097cffd02cbb',
    '10f3a0': '6604d41f60e5251c22c3d914ef901f853c7967ed7c627f2bc968110fbb7c8f01',
    'fdde0': 'aed5da66199b46b34c73f7137a671fec57c2853ef766b9e35953b453133760f3',
    'bb200': '65bdf88c8c1ddcee615f2c80883672e8d67b9469f83b05701296b0755093f5c7',
    '1f67c0': '58898cb10e6f1bff30f7f72fceed515c543cd5ed060c716ae2825f82737baa2b',
    'c13b0': '43425890838514d5fad6d62b9c262e48e3bfe5df5a994237cc98c50586cf7fc4',
    'ba3e0': '1f70f4818b062461fe0673d8600739d107265dae6abe7f163fdbd7a105f4cc7a',
    'ba490': 'c102c0b66c5e632e11ad7d28d36e4b1e9293d194af6f25395aacbe3aba92bc93',
    'fa430': 'ed7e94172ab141e5394bc3ce9641c62f935f31baf1dacba05e2af0c1a857dade',
}
INCLUDE = '#include "physics/runtime/native_tu15_object_motion_tail.hpp"\n'
ORIGINAL = 'native_motion_reference_'
DETAIL = 'halo2::native_object_motion_tail'
REPLAY = 'halo2::native_object_tick_detail::replay'
OPENING = re.compile(r'^static void run_([0-9a-f]+)\(WorldState &s\) \{$', re.M)
DIRECT = re.compile(r'instruction\(0x([0-9a-f]+)u\);\} (?:s.push\([^;]*\);)?run_([0-9a-f]+)\(s\);')
RECORD_VIEW = '4669062829124c52757493a3fc5353c394d1031f7bc1d65fc61835a18c0172f8'
LIVE_DISPATCH = '5901d2c9c67421f4dabe988f833de38ce4a22dd4cb0778fbf19eb0fd0cb55ce0'


def body(text, name):
    return re.search(r'^static void run_' + name + r'\(WorldState &s\) \{.*?\n\}', text, re.M | re.S)


def reference(text, name):
    if name == '1dc270':
        text = text.replace('_mm_mul_ss(', DETAIL + '::transform::mul_scalar(')
    if name in ('1dc270', '306bc0', '2e5810'):
        text = text.replace('_mm_add_ss(', DETAIL + '::transform::add_scalar(')
    # Preserve the TU1.5 destination's NaN payload at 2F21BA..2F21E3.
    # The optimizer can commute a pair of packed SSE intrinsic operands.
    if name in ('2f20f0', '306bc0', '2e5810'):
        text = text.replace('_mm_mul_ps(', 'halo2::native_packed_sse::multiply(')
        text = text.replace('_mm_add_ps(', 'halo2::native_packed_sse::add(')
    text = text.replace('static void run_' + name + '(', 'void ' + ORIGINAL + name + '(', 1)
    text = re.sub(r'\brun_([0-9a-f]+)\(s\)', REPLAY + r'(s,0x\1u)', text)
    text = re.sub(r'\bdispatch\(s,target,0x[0-9a-f]+u,false\)', REPLAY + '(s,target)', text)
    text = re.sub(r'\bs\.required\(0x[0-9a-f]+u,(0x[0-9a-f]+u),false\)', REPLAY + r'(s,\1)', text)
    if re.search(r'\brun_[0-9a-f]+\(|\bdispatch\(|required\(', text):
        raise ValueError(f'Unrouted call in motion reference {name}')
    return text + '\n'


def prefix(text, name):
    # Never decide whether to dispatch by target alone. An indirect call
    # can name a direct child and must still pass through dispatch.
    routes = DIRECT.findall(text)
    if len(routes) != len(re.findall(r'\brun_[0-9a-f]+\(s\)', text)):
        raise ValueError(f'Unknown direct call in motion owner {name}')
    cases = ''.join(f'case 0x{pc}u:run_{child}(v);return;' for pc, child in routes)
    required = re.findall(r'\bs\.required\((0x[0-9a-f]+u),(0x[0-9a-f]+u),false\)', text)
    cases += ''.join(f'case {site}:v.required(site,{target},false);return;' for site, target in required)
    direct = ('switch(site){' + cases + '}') if cases else ''
    branch = ',canonical_branch' if 'canonical_branch(' in text else ''
    return (f'\n    if({DETAIL}::bridge<0x{name}u>(s,'
            f'[](auto &v){{{ORIGINAL}{name}(v);}},\n'
            '        [](auto &v,std::uint32_t target,std::uint32_t site){'
            + direct + 'dispatch(v,target,site,false);}' + branch + '))return;')


# These two units carry copies with image-dependent operands. Each selected
# constant in these bodies maps to itself under the bridge's TU1.5 gate.
# Authenticate both the unmodified body and the complete selector, then
# require byte equality with the live support owner after normalization.
VARIANTS = {
    'void source_run_death_cycle_runtime_tu15(': (
        'e24f0', '29aafab5740266cdc72ff48e92b33604345cbdd3115164bdc508c4955905860d',
        'cc3118fc8d131fc3d8beb8e314827a9412e84288f99b72509be63ff966688b61'),
    'void source_run_map_world_support_tu15(': (
        '2e5810', '939f63d7c2a85fa5d64091be857ca4000f46d4878806bfa0086839dd796f2760',
        '6df9d932e8db914ca60dfe34f67353abaca30ba9147ce5ff1ae1c01b3e0cc3b9'),
}


def variant_body(canonical, raw, variant):
    if hashlib.sha256(raw.encode()).hexdigest() != variant[1]:
        return ''
    selector = re.search(r'^std::uint32_t selected\([^\n]+', canonical, re.M)
    if not selector or hashlib.sha256(selector[0].encode()).hexdigest() != variant[2]:
        return ''
    return re.sub(r'selected\((0x[0-9a-f]+u),s.image\)', r'\1', raw)


def install(canonical, output):
    if INCLUDE in output:
        return output, []
    # This unit is tens of megabytes. Resolve every owner and direct edge
    # against one index per input, then insert prefixes in a single pass.
    def index(unit):
        return {m[1]: m for m in OPENING.finditer(unit) if unit.find('\n}', m.end()) >= 0}

    source = index(canonical)
    dest = source if canonical is output else index(output)

    def record_inputs():
        # The typed 2F222A path bypasses this exact switch entry, 304C50
        # and the opening of 2F4990. A change to any of them must retain
        # the ordinary dynamic call. Only LiveSupport owns this route.
        if 'void source_run_physics_live_support_tu15(' not in canonical:
            return False
        for child, pin in (('304c50', RECORD_VIEW), ('2f4990', PINS['2f4990'])):
            fn = source.get(child)
            if not fn or child not in dest:
                return False
            body = canonical[fn.start():canonical.index('\n}', fn.end()) + 2]
            if hashlib.sha256(body.encode()).hexdigest() != pin:
                return False
        route = re.search(r'^static void dispatch\(WorldState &s,[^\n]+', canonical, re.M)
        return route and hashlib.sha256(route[0].encode()).hexdigest() == LIVE_DISPATCH

    variant = next((v for marker, v in VARIANTS.items() if marker in canonical), None)
    entries, references, changes = [], [], []
    for name, pin in PINS.items():
        if variant and name != variant[0]:
            continue
        owner = source.get(name)
        current = dest.get(name)
        if not owner or not current:
            continue
        raw = canonical[owner.start():canonical.index('\n}', owner.end()) + 2]
        if variant:
            raw = variant_body(canonical, raw, variant)
        if hashlib.sha256(raw.encode()).hexdigest() != pin:
            continue
        if name == '2f20f0' and not record_inputs():
            continue
        if any(child not in dest for _, child in DIRECT.findall(raw)):
            continue
        changes.append((current.end(), prefix(raw, name)))
        references.append(reference(raw, name))
        entries.append(name)
    if entries:
        first = next(iter(dest.values())).start()
        parts, last = [INCLUDE, output[:first], *references], first
        for address, addition in sorted(changes):
            parts.extend((output[last:address], addition))
            last = address
        parts.append(output[last:])
        output = ''.join(parts)
    return output, entries
