"""Install native TU1.5 lift force and vehicle constraint owners.

The existing vehicle preparation stages own the generated inputs. Bind after
those stages, retaining the sealed idle-lift path and every observed child.
"""
import re
from native_frame_phantom import SITE, body, digest

HEADER = 'physics/runtime/native_tu15_turf_forces.hpp'
IMAGES = {
    '4adc63fbd434ab4ee15b97f6e886b0f7dd3bfd23deb0da85883aa54c822fd666': (
        'd3e29ffb1ef51817d467bbd74953d186f6bd50af7d9028a2fd11d7eda8ccb8aa',
        {'1da750': 'update_lift'}),
    '8ff215b08f47e96a9fcc88663ae9eb9d099b54bc4a1c35367fc09dd8a4197248': (
        'e4e87575b6d5cdaa68d016e2a408dce4526e5d7efe9075e4a1c5921743ed7b82',
        {'1d8b90': 'body_transform', 'de8c0': 'constraint_bodies'}),
}


def children(raw):
    sites = SITE.findall(raw)
    for index, (_, site, statement) in enumerate(sites):
        if not any(marker in statement for marker in ('run_', 's.required(', 'native_lift_')):
            continue
        # The route owns the complete call boundary. The typed marker,
        # velocity and scalar callbacks can consume the call before a
        # return-address push. The two virtual calls are three bytes long.
        width = 3 if site in ('1db6cd', '1db6dd') else 5
        after = f'{int(site, 16) + width:x}'
        if (f'0x{after}u' not in statement or
                not re.search(rf'\b0x{site}u\b', statement) or
                sites[index + 1][1] != after):
            raise ValueError('Changed TU1.5 lift child boundary ' + site)
        yield site, after, statement


def prefix(raw, entry, method):
    sites = SITE.findall(raw)
    if not sites or sites[0][1] != entry:
        raise ValueError('Changed TU1.5 lift entry ' + entry)
    identity = ','.join(f'{{0x{pc}u,0x{pc}u}}' for _, pc, _ in sites)
    routes, labels = [], []
    for pc, after, statement in children(raw):
        routes.append(f'            case 0x{pc}u: {statement} return;')
        labels.append(f'        case 0x{after}u: goto L{after};')
    if len(routes) != {'de8c0': 0, '1d8b90': 1, '1da750': 32}[entry]:
        raise ValueError('Changed TU1.5 child count ' + entry)
    spill = 'integer_spill_observed' if entry == '1da750' else 'nullptr'
    return '\n'.join([
        '    {',
        '        using namespace halo2::native_turf_forces;',
        f'        static constexpr Binding sites[]{{{identity}}};',
        f'        switch (execute(s, sites, &Force::{method}, {spill},',
        '            [](MathState& s, std::uint32_t pc, std::uint32_t) {',
        '            switch (pc) {',
        *routes,
        '            default: throw std::logic_error("Unexpected TU1.5 force child");',
        '            }',
        '        })) {',
        '        case 0u: return;',
        *labels,
        '        case 0xffffffffu: break;',
        '        default: throw std::logic_error("Unexpected TU1.5 force continuation");',
        '        }',
        '    }',
    ]) + '\n'


def bind(raw, prepared, entry, method):
    first = SITE.search(prepared).start()
    tail = prepared[first:]
    if tail != raw[raw.index('\n') + 1:]:
        raise ValueError('Changed TU1.5 force operands ' + entry)
    for _, after, _ in children(raw):
        instruction, = (m for m in SITE.finditer(tail) if m[2] == after)
        if not instruction[1]:
            tail = tail[:instruction.start()] + f'L{after}: ' + tail[instruction.start():]
    return prepared[:first] + prefix(raw, entry, method) + tail


def install(canonical, prepared):
    image = IMAGES.get(digest(canonical))
    if not image or digest(prepared) != image[0]:
        raise ValueError('Changed TU1.5 force source, child route or prepared provider')
    for entry, method in image[1].items():
        original = body(canonical, entry)
        current = body(prepared, entry)
        prepared = prepared.replace(current, bind(original, current, entry, method), 1)
    return f'#include "{HEADER}"\n' + prepared, dict(image[1])
