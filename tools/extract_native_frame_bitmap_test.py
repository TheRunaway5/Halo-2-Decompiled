#!/usr/bin/env python3
"""Pin the TU1.5 bitmap caller, query, selector, software check and miss path."""
import argparse
import hashlib
from pathlib import Path
import tempfile


def extract(source: Path, target: Path):
    data = source.read_bytes()
    if hashlib.sha256(data).hexdigest() != '03215d994704c27fae6d0a4dcae04b5873dec9fd3c600cdca61b79d993e2e022':
        raise ValueError('Recheck the TU1.5 LiveSupport bitmap caller and its child boundaries.')
    start = data.index(b'std::uint32_t canonical_branch(')
    bodies = [data[start:data.index(b'\n', start)]]
    start = data.index(b'std::uint32_t sign_extend(')
    bodies.append(data[start:data.index(b'\n}', start)+2])
    for address in ('12f470', '12f7c0', '12f800', '12f910', '171980'):
        start = data.index(f'static void run_{address}(WorldState &s) {{'.encode())
        body = data[start:data.index(b'\n}', start)+2]
        # Preserve the authenticated SSE destination for distinct NaN payloads.
        # Either compiler may commute the two inputs to plain intrinsics.
        for op in (b'add', b'mul'):
            body = body.replace(b'_mm_' + op + b'_ss(', b'ordered_' + op + b'(')
        bodies.append(body)
    with tempfile.TemporaryDirectory(dir=target.parent) as work:
        path = Path(work) / target.name
        path.write_bytes(b'\n'.join(bodies) + b'\n')
        path.replace(target)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', required=True, type=Path)
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    extract(args.source, args.output)
