"""Complete native TU1.5 B9B70 routing after suballocation."""

from hashlib import sha256

from native_weapon_reload_replacements import function


INCLUDE = '#include "gameplay/objects/native_tu15_factory_completion.hpp"\n'
RAW = 'd9b9b2812e181e5c72c10c633d4bc2b7acc0db8e131ef9c8fb29a25d529a8b63'
PREPARED = 'c1ca67ea774054216d7ed151ea0c507b9c89cd83da315ab2cda69441756a4eaa'
DIRECT = ('1d3270', '1d3380', '10db40', '10dca0', 'bc570', 'bc5c0', 'c0270',
          'd80a0', 'c0910', 'bc400', 'c1540', 'ba630', 'c0200', 'ba8c0', 'c06c0',
          '10dc30', '179610', '2e1c0', '10e440', 'ba850', 'ba570', 'be330')
REPLACEMENT = (
    '    halo2::native_tu15_factory_completion::complete(\n'
    '        s, [](WorldState &active, std::uint32_t target, std::uint32_t site) {\n'
    '            switch (target) {\n'
    + ''.join(f'                case 0x{pc}u: run_{pc}(active); return;\n' for pc in DIRECT)
    + '                case 0xbf050u: active.required(site, target, false); return;\n'
    '                case 0xb9390u: dispatch(active, target, site, false); return;\n'
    '                default: throw std::logic_error("Unavailable factory completion owner");\n'
    '            }\n'
    '        });\n'
    '    return;\n'
    'Lba3c6:\n'
    '    halo2::native_tu15_factory_completion::release_reservation(s, true);\n'
    '    return;\n'
    'Lba3c7:\n'
    '    halo2::native_tu15_factory_completion::release_reservation(s, false);\n'
    '    return;\n'
)


def section(text):
    body = function(text, 'b9b70')
    begin = 'Lba0ef:'
    end = 'throw std::runtime_error("Original solver fell outside authenticated CFG");'
    if body.count(begin) != 1 or body.count(end) != 1:
        raise ValueError('Unexpected TU1.5 factory completion boundary')
    return body[body.index(begin):body.index(end)]


def install(canonical, output):
    original = section(canonical)
    if sha256(original.encode()).hexdigest() != RAW:
        raise ValueError('Canonical TU1.5 factory completion changed')
    if REPLACEMENT in output:
        return output
    prepared = section(output)
    if sha256(prepared.encode()).hexdigest() != PREPARED:
        raise ValueError('Prepared TU1.5 factory completion changed')
    if INCLUDE not in output:
        output = INCLUDE + output
    return output.replace(prepared, REPLACEMENT, 1)
