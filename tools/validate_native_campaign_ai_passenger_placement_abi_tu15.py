#!/usr/bin/env python3
"""Compare the native passenger placement and cluster return on physical i386."""

import argparse
import json
import os
import struct
from pathlib import Path

import validate_native_campaign_ai_passenger_unlink_abi_tu15 as unlink
from validate_native_campaign_map_player_creation_tu15 import NEW_DEFAULT, NEW_PIN, ROOT, Xbe, abi, digest, run, words

ENTRY, CLUSTER, REBUILD = 0xb9460, 0x1cd620, 0xbf050
HEADER = 'src/campaign/ai/native_campaign_ai_passenger_placement_abi_tu15.hpp'
PINS = {
    ENTRY: '1abbe71958436179b2bb73c9fea9ec392d54d4edd8f3ec782df520ae2ee9fd53',
    CLUSTER: 'd47667d38c6173f889790aa23021701ad8bae5c405ebee97c3254b9bad8b388b',
    REBUILD: '6749a0bfa6c11974b06e80c08b621a834f9154871ee28cc8930ba72934822d3f',
}
CLUSTER_GLOBAL, CLUSTER_POOL, CLUSTERS, CLUSTER_HANDLE = 0x52be5c, 0x105c000, 0x105c100, 0xb0210002


def reference(image, scratch):
    unlink.group.foundation.PINS.update(PINS)
    unlink.reference(image, scratch)
    link, assembly = scratch / 'link.ld', scratch / 'original.s'
    layout = link.read_text().rstrip()[:-1]
    segments = (('.passenger_cluster', CLUSTER_POOL, 0x1000), ('.position_min', 0x46aa04, 4),
        ('.position_max', 0x46a530, 4))
    with assembly.open('a') as output:
        for section, address, size in segments:
            assert f'0x{address:x}:' not in layout
            layout += f' {section} 0x{address:x}:{{*({section})}}'
            output.write(f'.section {section},"aw"\n.space {size}\n')
    link.write_text(layout + '}\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', link, scratch / 'original.o', '-o', scratch / 'reference'])


def inputs(image, authored):
    for row in unlink.inputs(image, authored):
        for branch, name, flags in ((0, 'no_cluster', 0), (1, 'sealed_cluster', 0x100), (2, 'second_held', 0x80)):
            banks = {bank['address']: bytearray.fromhex(bank['before']) for bank in row['banks']}
            banks.update({at: image.read(at, 4) for at in (0x46aa04, 0x46a530)})
            assert [struct.unpack('<f', banks[at])[0] for at in (0x46aa04, 0x46a530)] == [-32768, 32768]
            handle = CLUSTER_HANDLE if flags else 0xffffffff
            struct.pack_into('<I', banks[unlink.actor.UNIT], 0xb4, handle)
            if flags:
                pool, records = bytearray(0x4c), bytearray(3 * 0xa0)
                struct.pack_into('<II', pool, 0x20, 3, 0xa0)
                struct.pack_into('<I', pool, 0x44, CLUSTERS)
                struct.pack_into('<II', records, 0x140, CLUSTER_HANDLE >> 16, flags)
                banks.update({CLUSTER_GLOBAL: words(CLUSTER_POOL), CLUSTER_POOL: pool, CLUSTERS: records})
            yield dict(row, id=row['id'] * 3 + branch, name=f"{row['name']}_{name}", branch=branch,
                banks=[dict(address=at, before=data.hex()) for at, data in sorted(banks.items())])


def comparisons(image, scratch, authored):
    rows = list(inputs(image, authored))
    capture = lambda name, owner: unlink.tracking.capture(scratch, rows, name, lambda _: owner)
    starts = {
        'caller': capture('stock-hs-entry', unlink.group.ENTRY),
        'unlink': capture('stock-passenger-unlink-entry', unlink.ENTRY),
        'motion': capture('stock-placement-entry', ENTRY),
        'cluster': capture('stock-cluster-entry', CLUSTER),
    }
    returned = capture('stock-cluster-return', 0xb958f)
    rebuilding = capture('stock-node-rebuild-frame', REBUILD)
    results = []
    for row in rows:
        idx = row['id']
        motion, cluster = starts['motion'][idx], starts['cluster'][idx]
        end, cluster_end = rebuilding[idx], returned[idx]
        assert all(item['completed'] for item in (motion, cluster, end, cluster_end))
        unit = unlink.vehicle.UNIT
        ret, handle, point, forward, up, *args = unlink.stack_words(motion, 10)
        assert (ret, handle, args) == (0xb9655, unit, [0, 1, 1, 0, 0])
        assert cluster['boundary_gp'][0] == unit
        # B9582 updates AL only, retaining the upper bytes of the absent entity.
        assert unlink.stack_words(cluster, 3) == (0xb958f, 0xffffff00, 0)
        assert unlink.stack_words(end, 2) == (0xb95a1, unit)
        sites = set(end['executed_sites'])
        assert {0xb94f7, 0xb94fc, 0xb9502, 0xb9530, 0xb9535, 0xb953b, 0xb9547, 0xb954c, 0xb9552,
            0xb958a, 0x1cd693, 0xb959c} <= sites
        assert sites.isdisjoint((0xb949c, 0xb951a, 0xb956a, 0x1cd68d, 0xb95bb))
        assert (0x1cd657 in sites) == bool(row['branch'])
        assert (0x1cd678 in sites) == (row['branch'] == 2)
        assert (0x1cd680 in sites) == bool(row['branch'])
        for offset, source in zip((0x64, 0x70, 0x7c), (point, forward, up)):
            assert unlink.payload(end, unlink.actor.UNIT + offset, 12) == unlink.payload(motion, source, 12)
        for kind in starts:
            first, stop = starts[kind][idx], cluster_end if kind == 'cluster' else end
            assert first['completed']
            before = {bank['address']: bank['after'] for bank in first['banks']}
            results.append(dict(name=f"{row['name']}_{kind}", kind=kind, start=abi(first), end=abi(stop),
                boundary=0 if kind == 'cluster' else REBUILD, stores=stop['writes'][len(first['writes']):],
                banks=[dict(bank, before=before[bank['address']]) for bank in stop['banks']]))
    return results


DRIVER = unlink.DRIVER.replace(
    '#include "campaign/ai/native_campaign_ai_passenger_unlink_abi_tu15.hpp"',
    '#include "campaign/ai/native_campaign_ai_passenger_placement_abi_tu15.hpp"',
).replace(
    'int main(int argc',
    'namespace placement = halo2::native_campaign_ai_passenger_placement_abi_tu15;\n\nint main(int argc',
).replace(
    'passenger::try_run_to_placement(owner, call, abi, *abi.floating_point, services, observer))',
    'passenger::try_run_to_placement(owner, call, abi, *abi.floating_point, services, observer) ||\n'
    '                placement::try_run_to_node_rebuild(owner, call, abi, *abi.floating_point, services, observer))',
).replace(
    'call.target == 0xb9460u && call.instruction == 0xb9650u',
    'call.target == placement::rebuild_owner && call.instruction == placement::rebuild_site',
).replace(
    '            } else {\n                auto native = kind',
    '''            } else if (kind == "motion") {
                const SourcePhysicsContactRuntimeCall call{placement::call_site, placement::entry, false};
                check(placement::try_run_to_node_rebuild(memory, call, state, *state.floating_point, services, observe),
                    "qualified passenger placement declined");
            } else if (kind == "cluster") {
                detach::run_original_frame(memory, state, *state.floating_point, services, observe, placement::notify_cluster);
            } else {
                auto native = kind''',
).replace('passenger unlink comparisons passed', 'passenger placement comparisons passed')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    child_sources = [ROOT / 'src/campaign/ai' / f'{name}.cpp' for name in unlink.actor.SOURCES]
    child_sources.extend((ROOT / 'src/core/native_tu15_data_array_delete.cpp',
        ROOT / 'src/campaign/ai/native_campaign_unit_action_support_tu15.cpp',
        ROOT / 'src/campaign/ai/native_campaign_unit_animation_reset_tu15.cpp'))
    data, driver = scratch / 'passenger-placement.json', scratch / 'passenger-placement.cpp'
    driver.write_text(DRIVER)
    dependencies = run(['g++', '-std=c++20', '-I', ROOT / 'include', '-I', ROOT / 'src', '-MM', '-MT', 'native',
        driver, *child_sources]).replace('\\\n', ' ').split()
    headers = {Path(path).resolve() for path in dependencies if path.startswith('/') and Path(path).is_file()}
    proof = (*sorted(headers - {driver}), *(Path(module.__file__).resolve() for module in (unlink, unlink.policy,
        unlink.seated, unlink.tracking, unlink.actor, unlink.vehicle, unlink.group, unlink.group.foundation,
        unlink.group.foundation.participants)), unlink.OBSERVER, Path(__file__).resolve())
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert HEADER in pins and unlink.HEADER in pins
    assert digest(NEW_DEFAULT) == NEW_PIN
    image, authored = Xbe(NEW_DEFAULT), unlink.policy.authored_inputs()
    reference(image, scratch)
    rows = comparisons(image, scratch, authored)
    data.write_text(json.dumps(rows))
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        exe = scratch / f'passenger-placement-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, *child_sources, '-o', exe])
        results[label] = run([exe, data])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN,
        original_owners={hex(key): value for key, value in (unlink.PINS | PINS).items()},
        stock_cairo_sha256=unlink.group.MAPS['01b_spacestation'], prepared_cairo_sha256=unlink.policy.PREPARED_PIN,
        controlled_order_flags='0x180',
        cluster_returns=[row['name'] for row in rows if not row['boundary']],
        node_rebuild_frames={row['name']: '0xb959c -> 0xbf050' for row in rows if row['boundary']},
        ordered_stores=sum(len(row['stores']) for row in rows), source_hashes=pins, native_results=results,
        owned_scratch=str(scratch), retained_large_artifacts=[], world_source_edited=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
