#!/usr/bin/env python3
"""Extract the TU1.5 model gather, marker callers and their arithmetic for differential tests."""
import argparse
import hashlib
from pathlib import Path
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SANDBOX = ROOT / 'src/gameplay/objects/source_sandbox_special_tu15_generated.cpp'
DEVICE = ROOT / 'src/rendering/renderer/source_scene_device_constructor_tu15_generated.cpp'
PINS = {
    'bad60': '7c3a685d54eaf886dfbcacdcafa56efd058cc9bbeb575443e4167879d87249a8',
    '1e11b0': '0f00bfdb35b652bdceba4cd6c756c76dffe571377e96c4f18239e11e319ea324',
    '144910': '5096f893f3b7786ed96ff56d1c08046e41956b4c133b735c5a83ddeefd10c06c',
    '16b240': '891c3d2a1789d449c035411398f7e02747fb936058fce726c4af93d6cd9e037f',
    '1e1200': '7da22c320113d4c239a55624a3c99fc9c341ad754f09c3a49a16998b0fcddac4',
    '145560': '3ce39c1046f43fec27fe7f65c35755ca56024dcdae65bdebd4ec4e2377171b62',
}


def body(source, address):
    start = source.index(f'static void run_{address}(WorldState &s) {{')
    result = source[start:source.index('\n}', start) + 2]
    if hashlib.sha256(result.replace('WorldState &s', 'STATE &s').encode()).hexdigest() != PINS[address]:
        raise ValueError(f'Recheck the complete retained TU1.5 {address} body and child boundaries')
    return result


def extract(support, output, xbe=None):
    sandbox = SANDBOX.read_text()
    gather = body(sandbox, '16b240')
    emission = body(sandbox, '1e1200')
    # Omit the current native forwards and execute the preserved original instead.
    emission = emission[:emission.index('\n')] + '\n' + emission[emission.index('if(s.services.instruction)'):]
    live = support.read_text()
    product = body(live, '145560')
    matrix = body(live, 'bad60')
    lookup = body(live, '1e11b0')
    matrix = matrix[:matrix.index('\n')] + '\n' + matrix[matrix.index('if(s.services.instruction)'):]
    lookup = lookup[:lookup.index('\n')] + '\n' + lookup[lookup.index('if(s.services.instruction)'):]
    # Keep each CALL's literal push and visit the same child boundary as
    # the dispatcher. The fixture can change the policy or a slot there.
    for site, target in [('bad73', 'bacd0'), ('badff', '1e11b0'), ('bae18', '1e1200')]:
        matrix = matrix.replace(f'run_{target}(s);', f'dispatch(s,0x{target}u,0x{site}u,false);')
    rotation = body(DEVICE.read_text(), '144910')
    if xbe:
        from native_tu15_sse_test_oracle import authenticated_image, original_arithmetic
        original = authenticated_image(xbe)
        product = original_arithmetic(product, original, {}, 23)
        rotation = original_arithmetic(rotation, original, {}, 18)
    # Preserve operand order for memory operands and in an ordinary CMake build.
    for op in ('mul_ss', 'mul_ps', 'add_ps', 'add_ss'):
        product = product.replace('_mm_' + op + '(', 'oracle_' + op + '(')
        rotation = rotation.replace('_mm_' + op + '(', 'oracle_' + op + '(')
    with tempfile.TemporaryDirectory(dir=output.parent) as work:
        path = Path(work) / output.name
        path.write_text('\n'.join((product, rotation, gather, emission, lookup, matrix, '')))
        path.replace(output)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('support', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--xbe', type=Path)
    args = parser.parse_args()
    extract(args.support, args.output, args.xbe)
