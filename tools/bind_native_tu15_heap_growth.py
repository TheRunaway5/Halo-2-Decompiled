"""Bind the shared native TU1.5 heap growth routines in each provider."""

from hashlib import sha256
import re


BINDINGS = {
    0x2dd367: ({'6db8e158bfe2fe327c81800131b76f76806e700304b6e82cff4b839c64e0aa57',
                'aebb2bbad4288130e5af2d72ee813fa489f57d38b3ed1dfb175b5b67970061dc'}, 'commit_range'),
    0x2dd524: ({'b462dc01e5881d3ca76952c935178b43a4ac2a8763c2e35b3f642acd28a889e9'}, 'coalesce_free_blocks'),
    0x2ddeb9: ({'09b9683eee1c581792cabee9068097928861f59adb092bf8fb9fdadec63b44ff',
                '2ae09c0f5fd2261b82323ae73ac487bfa7f4393a5f761a5fe6fc51ac7c7ab976'}, 'extend_heap'),
    0x2de040: ({'106e67966a91359f7703e588c6aecf0ec99b1cf281a0c53d977d8fd14d2c4cb4'}, 'decommit_free_pages'),
    0x2dee89: ({'f4cc960c1feaaecd8b5a9216a0da07755d5be8d158bc58325ad414328a0a6584'}, 'free_heap_block'),
    0x2df06a: ({'3b63ba600d64a3130448968a0145a2c04876ad213c6edaae3c0c5bb16f75ec89'}, 'leave_free_heap_lock'),
    0x2e0c80: ({'8d81fa21e70ed6ef6b9f993d7d2a9183c6d39d38ffe510cf556f84c54887429b'}, 'first_set_bucket_bit'),
}


def install_native_tu15_heap_growth(source, entries=(0x2dd367, 0x2dd524, 0x2ddeb9)):
    selector, = re.findall(r'^std::uint32_t selected\([^\n]+', source, re.M)
    identities = {key for key, value in re.findall(r'case (0x[\da-f]+u):return (0x[\da-f]+u);', selector) if key == value}
    for entry in entries:
        pins, operation = BINDINGS[entry]
        signature = f'static void run_{entry:x}(WorldState &s) {{'
        bodies = re.findall(re.escape(signature) + r'.*?^\}\n', source, re.M | re.S)
        if len(bodies) != 1:
            raise ValueError(f'Expected one TU1.5 heap growth body at {entry:x}')
        body, = bodies
        normalized = re.sub(r'selected\((0x[\da-f]+u),s.image\)',
            lambda match: match[1] if match[1] in identities else match[0], body)
        if sha256(normalized.encode()).hexdigest() not in pins:
            raise ValueError(f'Unexpected TU1.5 heap growth body at {entry:x}')
        arguments = 's'
        if entry != 0x2e0c80:
            arguments += ', [](auto &state, auto target, auto site) { dispatch(state, target, site, false); }'
        invocation = f'    halo2::native_tu15_heap_growth::{operation}({arguments});\n'
        source = source.replace(body, f'{signature}\n{invocation}}}\n', 1)

    marker = 'namespace halo2 {\nnamespace {\nusing namespace physics_world_runtime_detail;\n'
    if source.count(marker) != 1:
        raise ValueError('Unexpected TU1.5 heap growth include location')
    include = '#include "halo2/detail/native_tu15_heap_{}.hpp"\n'
    if 0x2dee89 in entries:
        header = include.format('free')
    elif any(entry in (0x2de040, 0x2df06a) for entry in entries):
        header = include.format('decommit')
    else:
        header = include.format('growth')
    for lower_layer in ('growth','decommit'):
        previous = include.format(lower_layer) + marker
        if previous in source:
            return source.replace(previous, header + marker, 1)
    return source.replace(marker, header + marker, 1)
