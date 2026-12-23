"""Authenticated TU1.5 movement contact and sound owners."""

import hashlib
import re

HEADER = 'physics/runtime/native_tu15_move_contacts.hpp'
SELECTOR = '6df9d932e8db914ca60dfe34f67353abaca30ba9147ce5ff1ae1c01b3e0cc3b9'
LIVE = ('18af70', '224740', 'e6880', 'e6cc0', 'e72e0', 'e7d30')
MAP = ('18c1f0', '18c3e0', '18cdd0', '223b20')
OWNERS = {
    '18af70': ('material response and spatial dispatch',
               '5ea43f27e58cf8a91f3688c674672bd11ff1db81fcb589e10482b3423b107a15',
               'e86ac2b6ece6699e666a4279a79030a165c2c5fb35fab1d6a734ed0615360f4d'),
    '224740': ('linked sound block query',
               '18b0fa3090fb4e9ad5a7d6ff51a55ffb6e5ee8fd29e4b499e09963ca890b9c62',
               'b089aa77a6cc32c305fec2ff1a5a6dbe9128747b8d68075d5420ebcda18ad9bb'),
    'e6880': ('contact animation duration',
               '50353cd04038a6cd62c43d807281eb70c4088ba82e95a9e391d2a079653949b6',
               '3ac4e1308bfa62dfee2b393ada797c442a4296845202d5fba38fc2c56bbc09bb'),
    'e6cc0': ('unit contact velocity and release',
               '0fa25da1d58eeaf2658b1bb08c84ab8db1a76494a97f5fb33ff8e229c60a3f1b',
               '80e27f6993ca00aed43df626fdbb1d0c39f126e886063a5d7f2d8315d4ea0122'),
    'e72e0': ('unit material sound',
               'adff172596261bc0efc554d6af39962fcdbb07a66196e472959e8110ee94f131',
               'b9c58bce62336f4c2abfb8b64d75d8b0626684081b363ae4576b37147c153fa6'),
    'e7d30': ('contact request and delay',
               'feeed1769d2a0b47d0bae1e0ed109ea5d521c8cfe36a713a456c30687c28905f',
               '606e6a436958731351ecd4846ccd4ef630de10ab4fc74facf16c9d80238dd545'),
    '18c1f0': ('object spatial dispatch',
               'aa32cbfea58d8b3453e256280af822131ebe32231b2a6e8a28076e34efa0862d',
               'a4364dc52706a7162a51710565564dff9a4e7b946863c3375c7a7f00ef90ad80'),
    '18c3e0': ('simple spatial request',
               '5548caecc0208767dbb1c75d04a0646cdbf840f1810904f2ab1dc92b36d51d7a',
               '9977dc683568e326f91d9dd5e7a7927bd03d9905d030be788f4e5ec389c50ab6'),
    '18cdd0': ('sound submission and timing',
               'fb2a6eef00cb57e85cc4f6f4fa88345c27f084c28c25adbc88eb66e8a80a32ee',
               '65a0ca51a439d4b1de5ebcfdb157b91d1521c4a26e1d9588d6d394f6aa3227b0'),
    '223b20': ('sound reservation and start',
               'cb3c2eb7ebc85f9fd6c113b9bd57d27ce4ceefc83601926a157d48bf4ed1c718',
               '686df7e70bc936469efa1433faab244b4cd99b3262050192d894b6b0df8546b4'),
}


def digest(text):
    return hashlib.sha256(text.encode()).hexdigest()


def body(source, entry):
    signature = 'static void run_' + entry + '(WorldState &s) {\n'
    if source.count(signature) != 1:
        raise ValueError('Expected exactly one contact body for ' + entry)
    start = source.index(signature)
    # Grouped literal POPs may have an unindented closing brace before
    # the authenticated body ends. Pin the complete retained CFG.
    close = '\nthrow std::runtime_error("Original solver fell outside authenticated CFG");\n}'
    end = source.index(close, start) + len(close)
    if '\nstatic void run_' in source[start:end]:
        raise ValueError('Missing contact closure for ' + entry)
    return source[start:end]


def group(source):
    if 'void source_run_physics_live_support_tu15(' in source:
        return LIVE
    if 'void source_run_map_world_support_tu15(' in source:
        return MAP
    raise ValueError('Unknown TU1.5 contact source')


def calls(original):
    # Direct children, unit dispatch and explicitly required calls have
    # different behavior, even where a local body exists for the same PC.
    direct = set(re.findall(r'run_([a-f0-9]+)\(s\);', original))
    external = set(re.findall(r'const auto target=(?:selected\()?0x([a-f0-9]+)u', original))
    required = set(re.findall(r's.required\(0x[a-f0-9]+u,0x([a-f0-9]+)u,false\);', original))
    edges = re.findall(r's.push\(0x([a-f0-9]+)u,(?:selected\()?0x([a-f0-9]+)u'
                       r'(?:,s.image\))?\);(?:run_|dispatch\(|s.required\()', original)
    if any(int(site, 16) + 5 != int(after, 16) for site, after in edges):
        raise ValueError('Contact call size changed')
    return sorted(direct), sorted(external), sorted(required), [after for _, after in edges]


def authenticate(source, entry):
    original = body(source, entry)
    if digest(original) != OWNERS[entry][1]:
        raise ValueError('Changed TU1.5 contact source ' + entry)
    if source.count('case 0x' + entry + 'u:run_' + entry + '(s);break;') != 1:
        raise ValueError('Changed TU1.5 contact entry ' + entry)
    route = (f'case 0x{entry}u:run_{entry}(s);return;' if entry in LIVE else
             f'if(target==selected(0x{entry}u,s.image)){{run_{entry}(s);return;}}')
    if source.count(route) != 1:
        raise ValueError('Changed TU1.5 contact dispatcher ' + entry)
    if entry in MAP:
        resolver = re.search(r'^std::uint32_t selected\([^\n]+', source, re.M)
        operands = set(re.findall(r'selected\(0x([a-f0-9]+)u,s.image\)', original))
        if not resolver or digest(resolver[0]) != SELECTOR or any(
                f'case 0x{x}u:return 0x{x}u;' not in resolver[0] for x in operands):
            raise ValueError('Changed TU1.5 contact image mapping ' + entry)
    direct, external, _, _ = calls(original)
    for child in direct:
        body(source, child)
    for child in external:
        if 'static void run_' + child + '(WorldState &s) {' in source:
            raise ValueError('Changed external contact child ' + child)
    return original


def prefix(entry, original):
    direct, external, required, continuations = calls(original)
    last = re.findall(r's.services.instruction\(0x([a-f0-9]+)u\);', original)[-1]
    route = '[](WorldState&,std::uint32_t,std::uint32_t){}'
    if continuations:
        site = 'site' if external or required else ''
        route = ('[](WorldState& v,std::uint32_t target,std::uint32_t ' + site + ') {\n'
                 '            switch(target) {\n')
        for child in direct:
            route += f'            case 0x{child}u:run_{child}(v);return;\n'
        for child in external:
            route += f'            case 0x{child}u:dispatch(v,target,site,false);return;\n'
        for child in required:
            route += f'            case 0x{child}u:v.required(site,target,false);return;\n'
        route += ('            default:throw std::logic_error("Unexpected contact child");\n'
                  '            }\n        }')
    labels = ''.join(f'    case 0x{pc}u:goto L{pc};\n' for pc in continuations)
    return (f'    switch(halo2::native_move_contacts::bridge<0x{entry}u,0x{last}u>(s,\n'
            '        ' + route + ')) {\n    case 0u:return;\n' + labels +
            '    case 0xffffffffu:break;\n'
            '    default:throw std::logic_error("Unexpected contact continuation");\n    }\n')


def labeled(original, prepared, continuations=None):
    for after in calls(original)[3] if continuations is None else continuations:
        if f'\nL{after}: ' in prepared:
            continue
        site = (r'^(?=(?:s\.instruction_literal|if\(s\.services\.instruction\)\{s\.services\.instruction)'
                r'\(0x' + after + r'u\);)')
        prepared, n = re.subn(site, 'L' + after + ': ', prepared, flags=re.M)
        if n != 1:
            raise ValueError('Changed contact continuation ' + after)
    return prepared


def install(canonical, prepared):
    include = f'#include "{HEADER}"\n'
    installed = include in prepared
    entries = {}
    parts = []
    for entry in group(canonical):
        original = authenticate(canonical, entry)
        current = body(prepared, entry)
        if prepared.count('case 0x' + entry + 'u:run_' + entry + '(s);break;') != 1:
            raise ValueError('Changed prepared TU1.5 contact entry ' + entry)
        code = current
        hook = prefix(entry, original)
        if installed:
            if not code.split('\n', 1)[1].startswith(hook):
                raise ValueError('Missing TU1.5 contact bridge ' + entry)
            code = code.replace(hook, '', 1)
            for after in calls(original)[3]:
                if f'\nL{after}: ' not in original:
                    code = code.replace(f'\nL{after}: ', '\n', 1)
        if digest(code) not in OWNERS[entry][1:]:
            raise ValueError('Changed prepared TU1.5 contact body ' + entry)
        patched = labeled(original, code).replace('{\n', '{\n' + hook, 1)
        if installed and current != patched:
            raise ValueError('Inconsistent TU1.5 contact bridge ' + entry)
        start = prepared.index(current)
        parts.append((start, start + len(current), patched))
        entries[entry] = 'TU1.5 ' + OWNERS[entry][0]
    if not installed:
        chunks = [include]
        previous = 0
        for start, end, patched in sorted(parts):
            chunks.extend((prepared[previous:start], patched))
            previous = end
        chunks.append(prepared[previous:])
        prepared = ''.join(chunks)
    return prepared, entries
