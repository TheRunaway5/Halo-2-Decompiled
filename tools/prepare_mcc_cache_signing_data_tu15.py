#!/usr/bin/env python3
"""Publish exact TU1.5 signing operands in a local prepared MCC cache."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import tempfile

from build_launcher_engine import ROOT, tu15_gameplay_reference
from disc import inspect_xbe
from donor_tree import DonorTree, private_output
from mcc_onboarding import private_cache


RELATIVE = Path('native-operands/tu15-cache-signing.bin')
ARCHIVE_SHA256 = '3abe186145cb64ffc9564b5f4480f10c5e91806ef0832940838778765f5e5598'
ARCHIVE_SIZE = 4399
BUILTINS = (0x453c28, 0xe38)
EXCEPTIONS = (0x47c730, 0x3c)


def extract(reference):
    source = Path(reference['path'])
    image = inspect_xbe(source)
    if image['sha256'] != reference['sha256']:
        raise ValueError('Selected TU1.5 source image changed during inspection')
    with DonorTree(source.parent) as donor:
        with donor.open_file(Path(source.name), source.lstat()) as stream:
            raw = stream.read(reference['bytes'] + 1)
    if len(raw) != reference['bytes'] or hashlib.sha256(raw).hexdigest() != reference['sha256']:
        raise ValueError('Selected TU1.5 source image changed during extraction')

    def read(section_name, address, size):
        ranges = [section for section in image['sections'] if section['name'] == section_name
                  and section['address'] <= address
                  and address + size <= section['address'] + section['file_size']]
        if len(ranges) != 1:
            raise ValueError('Signing operands escaped their original XBE section')
        section = ranges[0]
        offset = section['file_offset'] + address - section['address']
        return raw[offset:offset + size]

    pointers = read('.data', *EXCEPTIONS)
    addresses = sorted(set(struct.unpack('<15I', pointers)))
    if len(addresses) != 15:
        raise ValueError('Unexpected original signing exception pointer table')
    targets = []
    for address in addresses:
        data = read('.rdata', address, 0x104)
        end = data.find(b'\0')
        if end < 0:
            raise ValueError('Unterminated original signing exception target')
        targets.append(data[:end + 1])
    archive = read('.rdata', *BUILTINS) + pointers + b''.join(targets)
    if len(archive) != ARCHIVE_SIZE or hashlib.sha256(archive).hexdigest() != ARCHIVE_SHA256:
        raise ValueError('Original TU1.5 signing data archive fingerprint differs')
    return archive


def publish(root, prepared_cache, reference):
    cache, _ = private_cache(root, prepared_cache)
    archive = extract(reference)
    output = cache / RELATIVE
    output.parent.mkdir(mode=0o700, exist_ok=True)
    if output.parent.is_symlink() or output.parent.resolve(strict=True) != output.parent:
        raise ValueError('Signing data needs its private prepared-cache directory')

    def check_existing():
        with DonorTree(output.parent) as donor:
            with donor.open_file(Path(output.name), output.lstat()) as stream:
                if stream.read(ARCHIVE_SIZE + 1) != archive:
                    raise ValueError('Existing signing data differs from the authenticated input')

    if output.exists() or output.is_symlink():
        check_existing()
        return output
    with tempfile.TemporaryDirectory(prefix='.tu15-signing-', dir=output.parent) as stage:
        pending = Path(stage) / output.name
        with private_output(pending) as stream:
            stream.write(archive)
            stream.flush()
            os.fsync(stream.fileno())
        try:
            os.link(pending, output, follow_symlinks=False)
        except FileExistsError:
            check_existing()
    return output


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, default=ROOT,
                        help='Installation data root containing assets/imported')
    parser.add_argument('--prepared-cache', type=Path, required=True)
    parser.add_argument('--xbe', type=Path, help='Owned English TU1.5 reference image')
    args = parser.parse_args()
    try:
        reference = tu15_gameplay_reference(args.xbe)
        if reference is None:
            raise ValueError('No authenticated local English TU1.5 reference image is configured')
        output = publish(args.root, args.prepared_cache, reference)
        print(json.dumps(dict(path=str(output), bytes=ARCHIVE_SIZE, sha256=ARCHIVE_SHA256,
                              reference_xbe_sha256=reference['sha256'])))
    except (OSError, ValueError, RuntimeError) as error:
        parser.exit(1, f'Cache signing preparation failed. {error}\n')


if __name__ == '__main__':
    main()
