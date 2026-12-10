#!/usr/bin/env python3
"""Compare the native resource pump reached during a checkpoint write wait."""

import argparse
import copy
import json
import os
import struct
from pathlib import Path

from validate_native_campaign_checkpoint_file_publish_tu15 import (
    INPUTS, NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, Xbe, _Code, add_sites, comparisons, complete_body,
    digest, physical, reference as file_reference, run,
)

CALLER, ENTRY, RETURN = 0x21BCC5, 0x128870, 0x21BCCA
READY, AUDIO, AGE, ROLLOVER, TICK_ROUTINE = 0x128570, 0x225610, 0x21F220, 0x13FD10, 0x33B590
RESOURCE, SESSION, CLOCK, TICK_BINDING, SCALE = 0x4F2C50, 0x4F3218, 0x51DF54, 0x41B774, 0x46A1DC
MANAGER, GAME, TIME, SAMPLE = INPUTS + 0x900, INPUTS - 0x1000, INPUTS + 0xc00, INPUTS + 0xe00
TOUCH_STATE, TOUCH_CLOCK = 0x50EBE4, INPUTS + 0xe40
PAGE_ARRAY, PAGE_BITMAP, PAGE_RECORDS = INPUTS + 0xf00, INPUTS + 0x1000, INPUTS + 0x1100


def reference(image, scratch):
    file_reference(image, scratch)
    metadata = scratch / 'metadata.json'
    layout = json.loads(metadata.read_text())
    layout['required_owners'] = {str(AUDIO): 'active audio platform'}
    code = _Code(image, '.text')
    assert code.at(CALLER).op_str == '0x128870'
    sites = {CALLER}
    for owner in (ENTRY, TICK_ROUTINE, READY, AGE, ROLLOVER):
        sites.update(complete_body(code, owner).code)
    add_sites(layout, code, sites)
    metadata.write_text(json.dumps(layout))
    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    link = linker.read_text().rstrip()
    regions = {address & ~4095: 4096 for address in (RESOURCE, SESSION, CLOCK, TICK_BINDING, PAGE_BITMAP)}
    regions[SCALE] = 4
    with assembly.open('a') as output:
        for number, (address, size) in enumerate(sorted(regions.items())):
            if f'0x{address:x}:' in link:
                continue
            name = f'.checkpoint_resource_{number}'
            link = link[:-1] + f' {name} 0x{address:x}:{{*({name})}} }}'
            output.write(f'.section {name},"aw"\n.space {size}\n')
    linker.write_text(link + '\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])


def cases(image):
    profiles = (
        ('no_session', 0, 0, 0, 10, 20, 0x3d088889, 0, 0, 0),
        ('not_running', GAME, 0, 0, 10, 2000, 0x3d088889, 0, 0, 0),
        ('time_not_due', GAME, 1, 0, 10, 10, 0x3d088889, 0, 0, 0),
        ('time_unordered', GAME, 1, 0, 10, 1000, 0x7fc02301, 0, 0, 0),
        ('time_exact_boundary', GAME, 1, 0, 10, 10, 0, 0, 0, 0),
        ('wrapped_host_time', GAME, 1, 0xff, 0xfffffff0, 2000, 0x3d088889, 0, 0, 0),
        ('nested_resource_refresh', GAME, 1, 0x80, 10, 2000, 0x3d088889, 0, 0, 0),
        ('first_audio_flag_clear', GAME, 1, 0, 10, 2000, 0x3d088889, 0, 12, 0),
        ('second_audio_flag_clear', GAME, 1, 0, 10, 2000, 0x3d088889, 1, 13, 0),
        ('third_audio_flag_clear', GAME, 1, 0, 10, 2000, 0x3d088889, 3, 0x7ffffffe, 0),
        ('active_audio', GAME, 1, 0, 10, 2000, 0x3d088889, 7, 0, AUDIO),
        ('cache_age_rollover_empty', GAME, 1, 0, 10, 2000, 0x3d088889, 0, 0x7fffffff, 0),
        ('cache_age_rollover_sparse', GAME, 1, 0, 10, 2000, 0x3d088889, 0, 0x7fffffff, 0),
    )
    rows = []
    scale = image.read(SCALE, 4)
    for index, (name, game, running, busy, last, now, seconds, audio, age, target) in enumerate(profiles):
        resource = bytearray(0x84)
        resource[0x78:0x7b] = bytes((audio >> slot) & 1 for slot in range(3))
        resource[0x7c:0x7e] = bytes([0x92, busy])
        struct.pack_into('<I', resource, 0x80, last)
        touch = bytearray([0xa1]*0x68)
        struct.pack_into('<I', touch, 0x38, age)
        struct.pack_into('<I', touch, 0x64, PAGE_ARRAY)
        stack = bytes((0x52+lane*7+index*3)&255 for lane in range(160))
        banks = {RESOURCE: struct.pack('<I', MANAGER), MANAGER: resource, SESSION: struct.pack('<I', game),
            CLOCK: struct.pack('<I', TIME), TIME: struct.pack('<II', 0x219b8892, seconds),
            TICK_BINDING: struct.pack('<I', SAMPLE), SAMPLE: struct.pack('<I', now), SCALE: scale,
            TOUCH_STATE: struct.pack('<I', TOUCH_CLOCK), TOUCH_CLOCK: touch, SP-128: stack}
        if game:
            banks[game+0x1120] = bytes([running])
        if age == 0x7fffffff:
            page_array = bytearray(0x4c)
            page_count = 35 if name.endswith('_sparse') else 0
            struct.pack_into('<I', page_array, 0x38, page_count)
            banks[PAGE_ARRAY] = page_array
            if page_count:
                stride = 0x20
                struct.pack_into('<I', page_array, 0x24, stride)
                struct.pack_into('<II', page_array, 0x44, PAGE_RECORDS, PAGE_BITMAP)
                banks[PAGE_BITMAP] = struct.pack('<II', 0x9, 0x5)
                records = bytearray([0x72] * (stride * page_count))
                for slot, stamp in ((0, 0x7fffff00), (3, 0x7ffffefe), (32, 0x7ffffffe), (34, 0x80000000)):
                    struct.pack_into('<I', records, slot * stride + 0x14, stamp)
                banks[PAGE_RECORDS] = records
        rows.append(dict(id=index, name=name, phase=0, original_target=target, entry=CALLER,
            gameplay_entry=ENTRY, return_pc=RETURN,
            gp=[0x349a6300+index*37+n*0x1301 for n in range(4)] + [SP, 0xea74d023, 0xcb73acff, 0x84751803],
            eflags=0x202, before_fp=[0x027f, 0, 0x1f80], live_x87=[],
            banks=[dict(address=p, before=data.hex()) for p, data in sorted(banks.items())]))
    return rows


def comparator(checker, scratch):
    code = checker.read_text().replace('native_campaign_save_projectile_tu15.hpp',
        'native_campaign_checkpoint_resource_pump_tu15.hpp')
    start = code.index('        const bool direct =')
    end = code.index('        check(abi.gp', start)
    code = code[:start] + '''        struct Dependency { std::uint32_t target; };
        SourcePhysicsWorldRuntimeServices services;
        services.required_owner=[&](auto &, const auto &call, auto &, const auto &) {
            check(!call.tail && call.instruction==0x1288d1u && call.target==0x225610u,"original resource dependency");
            throw Dependency{call.target};
        };
        std::uint32_t target=0;
        try {
            native_campaign_checkpoint_resource_pump_tu15(memory,abi,controls,services,observe);
        } catch(const Dependency &dependency) {
            target=dependency.target;
        }
        check(target==row.at("target").get<unsigned>(),"resource dependency reached");
''' + code[end:]
    code = code.replace('direct ? ~0u : ~0x10u', '~0x10u')
    code = code.replace('projectile provider/parent comparisons', 'checkpoint resource pump comparisons')
    driver = scratch / 'checkpoint-resource-pump.cpp'
    driver.write_text(code)
    return driver


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    reference(image, scratch)
    original = cases(image)
    callers = [dict(copy.deepcopy(row), return_pc=ENTRY) for row in original]
    observed = physical(scratch, original, 'original-checkpoint-resource-pump')
    rollover = [row for row in observed if row['name'].startswith('cache_age_rollover_')]
    assert all(row['completed'] and ROLLOVER in row['executed_sites'] for row in rollover)
    assert sum(store['instruction'] in (0x13fd73, 0x13fd83) for row in rollover for store in row['writes']) == 4
    prefixes = {row['id']: row for row in physical(scratch, callers, 'original-checkpoint-resource-call')}
    rows = comparisons(observed, prefixes, CALLER)
    fixture = scratch / 'checkpoint-resource-pump.json'
    fixture.write_text(json.dumps(rows))
    checker = ROOT / 'tests/native_campaign_save_projectile_tu15_tests.cpp'
    source = ROOT / 'src/campaign/ai/native_campaign_checkpoint_resource_pump_tu15.cpp'
    epoch = ROOT / 'src/physics/native_tu15_physical_epoch.cpp'
    proof = (source, epoch, checker, OBSERVER, Path(__file__).resolve(),
        ROOT / 'src/physics/runtime/native_tu15_physical_epoch_abi.hpp',
        ROOT / 'include/halo2/native_campaign_checkpoint_resource_pump_tu15.hpp',
        ROOT / 'src/platform/native_tu15_millisecond_clock.hpp',
        ROOT / 'include/halo2/native_tu15_millisecond_clock_kernel.hpp',
        ROOT / 'src/platform/native_tu15_kernel_yield.hpp',
        ROOT / 'include/halo2/native_tu15_kernel_yield_kernel.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'tools/validate_native_campaign_checkpoint_file_publish_tu15.py')
    hashes = {str(p.relative_to(ROOT)): digest(p) for p in proof}
    driver = comparator(checker, scratch)
    results = {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
             '-I', ROOT / 'include', '-I', ROOT / 'src', driver, source, epoch, '-o', binary])
        results[compiler] = run([binary, fixture])
        print(results[compiler], flush=True)
    assert hashes == {str(p.relative_to(ROOT)): digest(p) for p in proof}
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(dict(passed=True, original_image_sha256=NEW_PIN,
        comparisons=len(rows), complete_returns=sum(r['completed'] for r in observed), rollover_returns=len(rollover),
        native_results=results, source_hashes=hashes, owned_scratch=str(scratch), retained_large_artifacts=[]), indent=2) + '\n')


if __name__ == '__main__':
    main()
