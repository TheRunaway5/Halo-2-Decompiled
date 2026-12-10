"""Bind the original TU1.5 deferred-body and island-activation owners."""

from hashlib import sha256
import re


INCLUDE = '#include "physics/runtime/native_tu15_wake_world_frame.hpp"\n'
OWNERS = {
    '312a90': ('3165d0', '04e96c33a81ad74bbcb2ff082c756fa841b57e6bf80ea2cf1b57afb26e5f458b', 'remove_deferred_body()'),
    '3131c0': ('316d40', '40cad6ad8713c916b03159253f0c6eb3254d4dae2ed82e188d2e855728992391', 'activate_island()'),
    '31ead0': ('322660', '1854ad704bf59cfe233e487350e685dcefb502c504c625457f2fbdb9fc0e3c71', 'notify_island()'),
    '27f9f0': ('283450', '456e682dc9c8bcc670a06783156db6438500e422201ad8a7d7b6d8764246985f', 'reserved_body_reference()'),
    '27e760': ('2e4d60', '9e0e83ef3478e5de6d35622d55e9c63c19ef2f624063cae4aadc767382f8164a', 'ret(0x2e4d60u, 1)'),
}


def declaration(entry):
    return f'static void run_{entry}(ObservedWorldState &s) {{\n'


def branch(entry):
    actual, _, method = OWNERS[entry]
    delta = int(actual, 16) - int(entry, 16)
    return ('    if (s.image == SourcePhysicsContactImage::TitleUpdate15) {\n'
            f'        constexpr auto owner_delta = 0x{delta:x}u;\n'
            '        const auto route = [](auto &v, auto target, auto site, bool tail) {\n'
            '            dispatch(v, target, v.selected_observation_pcs ? site - owner_delta : site, tail);\n'
            '        };\n'
            '        halo2::native_tu15_wake_world_frame::Frame{s, route,\n'
            f'            s.selected_observation_pcs ? 0u : owner_delta}}.{method};\n'
            '        return;\n'
            '    }\n')


def install(canonical, output):
    entries = []
    for entry, (actual, pin, _) in OWNERS.items():
        start = declaration(entry)
        original = re.search(re.escape(start) + r'(.*?)^}', canonical, re.S | re.M)
        if (original is None or sha256(original[1].encode()).hexdigest() != pin or output.count(start) != 1 or
                canonical.count(f'case 0x{entry}u:return 0x{actual}u;') != 1 or
                canonical.count(f'case 0x{entry}u:run_{entry}(s);break;') != 1):
            raise ValueError(f'TU1.5 wake world correspondence for {actual} changed')
        body = start + branch(entry)
        if body not in output:
            output = output.replace(start, body, 1)
        entries.append(actual)
    if INCLUDE not in output:
        output = INCLUDE + output
    if output.count(INCLUDE) != 1:
        raise ValueError('TU1.5 wake world include appears more than once')
    return output, entries


RANGE_HEADER = '#include "halo2/detail/native_tu15_cache_reference_range.hpp"\n'
RANGE_OWNER = 'halo2::native_tu15_cache_reference_range'
RANGE_READERS = {
    '1d8470': ('d198277e1d71e816a0778c4460c263ae4756717e70155e96afa307b7cc8c0dbc',
               '1d859c', '1d85aa', '1d85ba', '1d85c3', 6, '0x80061000u'),
    '1dcba0': ('e68c8fd1699718dd3b66d368e5ad2e8357035d95ecf8b1b75c8a3327126d8bb7',
               '1dd31d', '1dd32b', '1dd33b', '1dd344', 7, '0x80061000u'),
    '283450': ('a0925f6c19278a26b8405eb9ed79ff5841a8d195cb7a96e8ffddbc7bd0b6e615',
               '283472', '283480', '283490', '2834a0', 6, 'selected(0x80061000u,s.image)'),
}


def install_relocated_cache_ranges(canonical, output):
    """Adapt the two inline checks and the actual-address 283450 duplicates."""
    entries = []
    for entry, (pin, extent, upper, clamp, protected, body_reg, literal) in RANGE_READERS.items():
        start = f'static void run_{entry}(WorldState &s) {{\n'
        pattern = re.escape(start) + r'(.*?)^}'
        original = re.search(pattern, canonical, re.S | re.M)
        if original is None:
            continue
        if sha256(original[1].encode()).hexdigest() != pin:
            raise ValueError(f'Original TU1.5 cache reference range changed in {entry}')
        current = re.search(pattern, output, re.S | re.M)
        if current is None:
            raise ValueError(f'Required TU1.5 cache reference owner disappeared in {entry}')
        body = current[1]
        if 'cache_reference_first' not in body:
            lines = body.splitlines(keepends=True)
            def at(site):
                return [i for i, line in enumerate(lines)
                        if re.search(rf'instruction(?:_literal)?\(0x{site}u\)', line)]

            current_literal = literal
            for site in (upper, clamp):
                matching = at(site)
                if len(matching) != 1:
                    raise ValueError(f'TU1.5 cache extent calculation differs at {site}')
                i = matching[0]
                current_literal = literal if literal in lines[i] else '0x80061000u'
                if lines[i].count(current_literal) != 1:
                    raise ValueError(f'TU1.5 cache extent base differs at {site}')
                lines[i] = lines[i].replace(current_literal, 'cache_reference_first', 1)
            read = at(extent)
            if len(read) != 1 or '5565ac' not in lines[read[0]]:
                raise ValueError(f'TU1.5 cache extent read differs at {extent}')
            lines[read[0]] += (
                'if(s.image == SourcePhysicsContactImage::TitleUpdate15)\n'
                f'    cache_reference_first = {RANGE_OWNER}::base(s.memory, s.reg(0,1,0)!=0, s.gp[1]);\n')
            branch = f'if(s.flags.zf||(s.flags.sf!=s.flags.of))goto L{protected};'
            changed = ''.join(lines)
            if changed.count(branch) != 1:
                raise ValueError(f'TU1.5 cache protection branch changed in {entry}')
            changed = changed.replace(branch,
                f'if((s.flags.zf||(s.flags.sf!=s.flags.of)) && '
                f'{RANGE_OWNER}::at_or_after_prepared_base(s.gp[{body_reg}], cache_reference_first))'
                f'goto L{protected};', 1)
            output = (output[:current.start(1)] + f'auto cache_reference_first = {current_literal};\n' +
                      changed + output[current.end(1):])
        entries.append(entry)
    if entries and RANGE_HEADER not in output:
        output = RANGE_HEADER + output
    return output, entries
