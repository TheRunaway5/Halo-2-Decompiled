"""Authenticate TU1.5 LiveSupport and MapWorldSupport decal and effect entries."""

from dataclasses import dataclass
import re

from native_frame_move_contacts import SELECTOR, body, digest

HEADER = 'rendering/effects/native_tu15_frame_decals.hpp'
TRIG = {'native_fcos': 'cf89f62db28bc71dd32f516c2c4f9cfaa508914770c6b8b8101b6869383cfb9c',
        'native_fsin': '610539eda393c4b305d8f76738a9ddd0408a21ede2fd054fdb1c7d8f4c05fe42'}


@dataclass(frozen=True)
class Owner:
    method: str
    description: str
    live: tuple
    map: tuple = ()


OWNERS = {
    '183c10': Owner('publish_geometry', 'decal geometry publication',
                    ('d13f8d7a45f1888d2dd75a2a2ef7ef9ec21caa16a6889dd3494f4d4dcba90f92',
                     '95e5fa8b0b541899d8502d550c9d0c3173ac8c4dbc5c39002057bda0b978f4b6'),
                    ('6627894560cb71aa198b8dab61eba4202c7066de0a92d148252607cc804bac52',
                     '9d83cc105266966dbb1992897e10f3312c528b4fa639ca05e2abd65f2acbc5d6')),
    '182bb0': Owner('clip', 'decal surface and polygon selection',
                    ('2390bd141a9be85c2b55606e57fe13a5cd0877767954e15f575b124379c8cb51',
                     'e086010380d287f02525a69c27aa057bcf4f6a53f395e1003a29717b39830d9d'),
                    ('51c7c9418746fc93dbadc3cee147895cff2e12750bf0bd1d4d6d01c1691e761f',
                     '290690c449a1054ace916a29c35018c0d7ac0de6881a227088202961b82bfc99')),
    '181da0': Owner('placement', 'decal placement and bitmap residency',
                    ('1e94118dd96ec4a4dcfb78b1f1d7ab4ac6f1803c7b4a37276950812c61d7b7ea',
                     'e6dc1fd42bff2c76c06cde15cb08de94aebdb08cbcfaa9359bbd7a57c7e47dba'),
                    ('684a9f966cc0e99b3ae772ab8add9c687a495ea1c64cf1a0854a26c819be0d9d',
                     '6c9327216f6351b0b1e91348bff98061798908a94a838c72580f0104bc09ac8b')),
    '181500': Owner('request', 'decal application and admission',
                    ('84e52dd9fc2f6ae26468b5e78a63fd415eff70ae8ae48d6d882e345d2bbc58c5',
                     '9b9201d2f99d2d30a6c8af76c55b5dc600d38047e50cfe42362af14c61fb05e1')),
    '185c00': Owner('traverse', 'shape traversal and bounds',
                    ('d966a94464fdc913ce48812fdefadedae15bb465c5ea011e16b54dda2639d2a8',
                     'b28e338ce86fc05e5db9a2a1257a172a48043da8461d279deff1dd070b4af141')),
    '181320': Owner('collect', 'instance sphere query',
                    ('e891dcbf569a1d826fc003bd1b0a26ad33ad5968727c3eeca36b23386d82a256',
                     '3f222ff8f6e874245d66ab54585dde64bf65f9aabacf81dc3929b43880ca83e0')),
    '181cb0': Owner('project', 'authored decal chain',
                    ('1980419f15a0e64670b239902a8d652393e28ae74e3b91393e8d60af917d89e1',
                     '8a4e132f5388621a34be1fa8ec72a312fd6775199ad812bef3e13646892514fb'),
                    ('02c07328c1b7e4668c42ad39778235c0e549994990fb9c68f68519a62c7ae502',
                     '8a4e132f5388621a34be1fa8ec72a312fd6775199ad812bef3e13646892514fb')),
    '185910': Owner('shape_bounds', 'world shape bounds',
                    ('b5af8b65a3e4c671539d3de05e95bda9e3108c4061c161d2dcdf43d7b55c75b8',
                     'e8f88ca6304bcd10d8094b03b1c74c558b90df44a230e2c6a2f3ae6edca6f95c')),
    '1870c0': Owner('radial', 'radial breakable surface query',
                    ('e37ed4dec8f4b147bb23fa1a0864f77eb6608ebf0dc6ad0950a6831bbd2150c8',
                     'eea0686f03ac0a2d6b42f8bb358492a606f6dbddc8635d5244707dcf5f97a382')),
    '18a850': Owner('clear_object', 'object slot release',
                    ('97bd33a029d5efc794d5b4d96d47b77df7f859c7ee74ad9406cb437b8c583a4f',
                     '55e89923fdc8e4c5d6703ed30b6ff1a2eec30b53dceb80f71c4fa10e6a4a8c9a')),
    '18d540': Owner('create_event', 'effect event allocation',
                    ('9e51883a02b8f61ae6bb1ad71756a19bdae5c6d782d63967287eea929622327a',
                     '966909893b3d8a941f9e32cdad558de407b12e6166f8008970b9f01502bd5c3c')),
}


def group(source):
    if 'void source_run_physics_live_support_tu15(' in source:
        return 'live'
    if 'void source_run_map_world_support_tu15(' in source:
        return 'map'
    raise ValueError('Expected TU1.5 decal unit')


def calls(original):
    # Use the actual site for routing. A virtual call can name a function
    # that is also reached directly from this owner. 181DA0's pager calls
    # are required services in LiveSupport and dispatched in MapWorldSupport.
    edges = {}
    for line in original.splitlines():
        edge = re.search(r's\.push\(0x(\w+)u,(?:selected\()?0x(\w+)u(?:,s\.image\))?\);'
                         r'(run_|dispatch\(|s.required\()', line)
        if not edge:
            continue
        site, after, kind = edge.groups()
        if kind == 'run_':
            target = re.search(r'run_(\w+)\(s\);', line)[1]
            kind = 'direct'
        elif kind == 's.required(':
            target = re.search(r's\.required\(0x' + site +
                               r'u,(?:selected\()?0x(\w+)u(?:,s\.image\))?,false\);', line)[1]
            kind = 'required'
        else:
            immediate = re.search(r'const auto target=(?:selected\()?0x(\w+)u', line)
            target = immediate[1] if immediate else None
            kind = 'dispatch'
        if site in edges or int(after, 16) - int(site, 16) != (5 if target else 3):
            raise ValueError('Changed decal call ' + site)
        edges[site] = (after, kind, target)
    required_calls = len(re.findall(r's\.required\([^\n;]+,false\);', original))
    if len(edges) != original.count('(s);') + original.count('dispatch(s,') + required_calls:
        raise ValueError('Incomplete decal call inventory')
    return edges


def bridge(entry, original):
    arguments = 'native_fcos,native_fsin' if entry in ('181da0', '182bb0') else ''
    last = re.findall(r's\.services\.instruction\(0x(\w+)u\);', original)[-1]
    edges = calls(original)
    route = '[](WorldState&,std::uint32_t,std::uint32_t){}'
    if edges:
        parameter = 'target' if any(not edge[2] for edge in edges.values()) else ''
        route = ('[](WorldState& v,std::uint32_t site,std::uint32_t ' + parameter + ') {\n'
                 '            switch(site) {\n')
        for site, (_, kind, target) in edges.items():
            if kind == 'direct':
                child = f'run_{target}(v)'
            elif kind == 'required':
                child = f'v.required(site,0x{target}u,false)'
            else:
                address = f'0x{target}u' if target else 'target'
                child = f'dispatch(v,{address},site,false)'
            route += f'            case 0x{site}u:{child};return;\n'
        if entry == '185c00':
            route += ('            case 0x185f02u:\n'
                      '                if(!canonical_branch(target,v.image))return v.required(site,0,true);\n'
                      '                throw std::runtime_error("Required original solver dispatch target unavailable");\n')
        route += ('            default:throw std::logic_error("Unexpected TU1.5 decal child");\n'
                  '            }\n        }')
    labels = ''.join(f'    case 0x{pc}u:goto L{pc};\n' for pc, _, _ in edges.values())
    return (f'    switch(halo2::native_frame_decals::run<0x{entry}u,0x{last}u>(s,\n'
            '        ' + route + ',\n'
            '        [](auto& frame) {frame.' + OWNERS[entry].method + '(' + arguments + ');})) {\n'
            '    case 0u:return;\n' + labels + '    case 0xffffffffu:break;\n'
            '    default:throw std::logic_error("Unexpected TU1.5 decal continuation");\n    }\n')


def trigonometry(source):
    for name, expected in TRIG.items():
        helper = re.search(r'^long double ' + name + r'\([^\n]*\n.*?\n}', source, re.M | re.S)[0]
        if digest(helper) != expected:
            raise ValueError('Changed TU1.5 trigonometry ' + name)
        yield helper


def install(canonical, prepared):
    unit = group(canonical)
    if tuple(trigonometry(canonical)) != tuple(trigonometry(prepared)):
        raise ValueError('Changed prepared decal trigonometry')
    if unit == 'live':
        resolver = re.search(r'^std::uint32_t canonical_branch\([^\n]+', canonical, re.M)[0]
        if digest(resolver) != 'ae5eb187fe637c52b86294e1af52b013ef272673e0acc0e9c668686babe60724':
            raise ValueError('Changed TU1.5 shape branch mapping')
    include = f'#include "{HEADER}"\n'
    installed = include in prepared
    if unit == 'map':
        resolver = re.search(r'^std::uint32_t selected\([^\n]+', canonical, re.M)[0]
        if digest(resolver) != SELECTOR:
            raise ValueError('Changed TU1.5 decal selector')
    parts = []
    entries = {}
    for entry, owner in OWNERS.items():
        pins = getattr(owner, unit)
        if not pins:
            continue
        original = body(canonical, entry)
        route = (f'case 0x{entry}u:run_{entry}(s);return;' if unit == 'live' else
                 f'if(target==selected(0x{entry}u,s.image)){{run_{entry}(s);return;}}')
        if (digest(original) != pins[0] or canonical.count(route) != 1 or
                canonical.count(f'case 0x{entry}u:run_{entry}(s);break;') != 1):
            raise ValueError('Changed TU1.5 decal body or dispatch ' + entry)
        if unit == 'map':
            operands = set(re.findall(r'selected\(0x([a-f0-9]+)u,s.image\)', original))
            if any(f'case 0x{x}u:return 0x{x}u;' not in resolver for x in operands):
                raise ValueError('Changed TU1.5 decal image mapping ' + entry)
        hook = bridge(entry, original)
        current = body(prepared, entry)
        code = current.replace(hook, '', 1) if installed else current
        labels = [after for after, _, _ in calls(original).values() if f'\nL{after}: ' not in original]
        if installed:
            for after in labels:
                code = code.replace(f'\nL{after}: ', '\n', 1)
        if digest(code) not in pins:
            raise ValueError('Changed prepared TU1.5 decal ' + entry + ' ' + digest(code))
        for after in labels:
            site = (r'^(?=(?:s\.instruction_literal|if\(s\.services\.instruction\)\{s\.services\.instruction)'
                    r'\(0x' + after + r'u\);)')
            code, n = re.subn(site, 'L' + after + ': ', code, flags=re.M)
            if n != 1:
                raise ValueError('Changed decal continuation ' + after)
        bound = code.replace('{\n', '{\n' + hook, 1)
        if installed and current != bound:
            raise ValueError('Inconsistent decal bridge ' + entry)
        start = prepared.index(current)
        parts.append((start, start + len(current), bound))
        entries[entry] = 'Native TU1.5 ' + owner.description
    if not installed:
        chunks = [include]
        previous = 0
        for start, end, bound in sorted(parts):
            chunks.extend((prepared[previous:start], bound))
            previous = end
        chunks.append(prepared[previous:])
        prepared = ''.join(chunks)
    return prepared, entries
