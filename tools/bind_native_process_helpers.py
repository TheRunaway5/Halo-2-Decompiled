"""Install authored Process startup, timer and heap providers."""

from hashlib import sha256
import re


RESOLVE = ' [&](auto address) { return selected(address, s.image); }'
DISPATCH = ' [](auto &state, auto target, auto site) { dispatch(state, target, site, false); }'

BINDINGS = {
    0x2d7f8e: ('cba9ad1791605d1e671c3922180497bc71aa81f079f203bf08b3ba87495a1363',
               f'initialize_process(s,{RESOLVE},{DISPATCH})'),
    0x2dc5d2: ('d244d3adabdf0703fe7898ad14f7c10d0cff4c78f9fb2d8ad5dcff915dce9ebc',
               f'arm_timer(s,{RESOLVE},{DISPATCH})'),
    0x2dc5ff: ('f2cb6743454a9d85447a8cc1eadc04b37808d502f9911ea01369ea3ec47f5709',
               f'initialize_timer(s,{RESOLVE},{DISPATCH})'),
    0x326b74: ('e2a40f3bd57a3bfe8e632a4973d874d8f138ede2313cab009daf89033a378cb8',
               f'enter_exception_frame(s,{RESOLVE})'),
    0x326baf: ('d2cbc8abc9f49a77dcad8ff6994cdbe03d5991403fc6ec59a944141fbe0e58ad',
               'leave_exception_frame(s)'),
    0x2d9803: ('0bed3600644d30b6a84a38a7038bacb8542104658a8169e34cb47174ce3d23a3',
               'release_segment_descriptor(s)'),
}
RANGE_BINDINGS = {
    0x2d96e3: ('003d45f991ed61ed0cc81fea99b0dd6478ca0c42bcc61d600ac845656a52eb5d',
               f'acquire_segment_descriptor(s,{RESOLVE},{DISPATCH})'),
    0x2d9824: ('28dd72e6d0b7fabac14fa10653cd32e4393050e0b6747cfc7819ba4927868df2',
               f'install_uncommitted_range(s,{RESOLVE},{DISPATCH})'),
}
SEGMENT_BINDINGS = {
    0x2d9d19: ('3ebd94ac9c29aebbc8455cd67477199b4d684d476be84e57765d9513ac7f94e4',
               'insert_free_blocks(s)'),
    0x2da2eb: ('dbda6d3471bdebab391634bca17b0a0af3855ccd7fd94196a0dc742ca2fea3e8',
               f'install_segment(s,{RESOLVE},{DISPATCH})'),
}
CONSTRUCTOR_BINDINGS = {
    0x2da83a: ('bb29fee9ab61b2b46a0671cf72d2e79cd6dbc6fe0a86257b2ace86138153523e',
               f'construct_heap(s,{RESOLVE},{DISPATCH})'),
}
GROWTH_OFFSET = 'native_process_heap_segment::title_update_offset'
GROWTH_ADDRESS = ' native_process_heap_segment::title_update_address'
# The checked-in lowering retains identity selectors for both images. The
# current shared generator emits literals for these single-image bodies.
GROWTH_BINDINGS = {
    0x2dd2b3: (('003e4fe03cf3f055c20589ce36ff457898c0ca40a7ca11241b03a8dd4ef1cce0',
                '88b2b9c3478b91b1c0be263d2499056199e000f00ac7e23711368d32947a2ee7'),
               f'native_process_startup::release_segment_descriptor<{GROWTH_OFFSET}>(s)'),
    0x2dd2d4: (('ea0351c4a92a816c4bbb7f9a8317036ff46f264d164ff1d42b6b39c534448e51',
                '244b8dcd14567f59587231657f42d8959f2196a080ac6aaea6cddbd899ae3d0d'),
               f'native_process_heap_ranges::install_uncommitted_range<{GROWTH_OFFSET}>'
               f'(s,{GROWTH_ADDRESS},{DISPATCH})'),
    0x2dd7c9: (('e854809dfbc86ec4d630527442d6aabd181a04e0e1fe145d0a924825c10b0f6e',
                '3c2881bf5acb646e09caffb23850133bd80e5fd12b15f705f8dafe8c01a04b22'),
               f'native_process_heap_segment::insert_free_blocks<{GROWTH_OFFSET}>(s)'),
    0x2ddd9b: (('8ccfa0200c15ca750ab7037f36cd7db11b0747922c3c4845d9710b528ac43c57',
                'e54d9c5bc8af12417819c03fcd3003bd2f2b1252c47537843dcce289b3ba5530'),
               f'native_process_heap_segment::install_segment<{GROWTH_OFFSET}>(s,{GROWTH_ADDRESS},{DISPATCH})'),
}


def install_body(source, entry, pin, invocation):
    signature = f'static void run_{entry:x}(WorldState &s) {{'
    pattern = re.escape(signature) + r'.*?^\}\n'
    bodies = re.findall(pattern, source, re.M | re.S)
    pins = (pin,) if isinstance(pin, str) else pin
    if len(bodies) != 1 or sha256(bodies[0].encode()).hexdigest() not in pins:
        raise ValueError(f'Unexpected Process helper body at {entry:x}')
    return source.replace(bodies[0], f'{signature}\n    {invocation};\n}}\n', 1)


def install_native_process_helpers(source, *, include_startup=True):
    for entry, (pin, invocation) in (BINDINGS | RANGE_BINDINGS | SEGMENT_BINDINGS | CONSTRUCTOR_BINDINGS).items():
        if not include_startup and entry in (0x2d7f8e, 0x2dc5d2, 0x2dc5ff):
            continue
        if entry in CONSTRUCTOR_BINDINGS:
            namespace = 'native_process_heap_constructor'
        elif entry in SEGMENT_BINDINGS:
            namespace = 'native_process_heap_segment'
        elif entry in RANGE_BINDINGS:
            namespace = 'native_process_heap_ranges'
        else:
            namespace = 'native_process_startup'
        source = install_body(source, entry, pin, f'{namespace}::{invocation}')
    marker = '#include "halo2/source_process_heap_runtime.hpp"\n'
    if source.count(marker) != 1:
        raise ValueError('Unexpected Process helper include location')
    headers = ('#include "halo2/detail/native_process_startup.hpp"\n'
               '#include "halo2/detail/native_process_heap_ranges.hpp"\n'
               '#include "halo2/detail/native_process_heap_segment.hpp"\n'
               '#include "halo2/detail/native_process_heap_constructor.hpp"\n')
    return source.replace(marker, marker + headers, 1)


def install_native_heap_growth_aliases(source):
    for entry, (pin, invocation) in GROWTH_BINDINGS.items():
        source = install_body(source, entry, pin, invocation)
    marker = '#include "halo2/source_heap_growth_tu15.hpp"\n'
    if source.count(marker) != 1:
        raise ValueError('Unexpected heap-growth helper include location')
    return source.replace(marker, marker + '#include "halo2/detail/native_process_heap_segment.hpp"\n', 1)
