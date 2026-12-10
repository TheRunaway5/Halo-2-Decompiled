"""Install the shared native memory move over authenticated lowerings."""

from hashlib import sha256
import re


PINS = {
    0x326e20: '2e18ce559b257eccc789d2d0ad9f14f9b246fa70d7d4f90f92ade37c39b9a4fb',
    0x32a990: 'd633405ec6d05742f79b58b07f063615badb5dc708b1d364e9068700d1186ca9',
}


def install_native_crt_memmove(source, entry):
    signature = f'static void run_{entry:x}(WorldState &s) {{'
    pattern = re.escape(signature) + r'.*?^\}\n'
    bodies = re.findall(pattern, source, re.M | re.S)
    if len(bodies) != 1 or sha256(bodies[0].encode()).hexdigest() != PINS[entry]:
        raise ValueError(f'Unexpected CRT memory move body at {entry:x}')

    offset = 'native_crt_memmove::title_update_offset'
    if entry == 0x326e20:
        # The Process boundary reports canonical sites for both image variants.
        table_offset = f's.image == SourcePhysicsContactImage::TitleUpdate15 ? {offset} : 0u'
        addresses = f'{table_offset}, 0u'
    else:
        addresses = f'{offset}, {offset}'
    replacement = (f'{signature}\n'
                   f'    native_crt_memmove::run(s, {{{addresses}}});\n'
                   '}\n')
    source = source.replace(bodies[0], replacement, 1)
    if source.count('canonical_branch(') == 1:
        source = re.sub(r'^std::uint32_t canonical_branch\([^\n]*\n', '', source, flags=re.M)
    include = '#include "physics/runtime/physics_world_runtime_internal.hpp"\n'
    if source.count(include) != 1:
        raise ValueError('Unexpected CRT memory move include location')
    return source.replace(include, include + '#include "halo2/detail/native_crt_memmove.hpp"\n', 1)
