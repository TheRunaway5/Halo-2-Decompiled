#!/usr/bin/env python3
"""Qualify the configured heap-pressure owners with both unchanged original images."""

import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import re
import shlex
import struct
import subprocess
import sys

from build_launcher_engine import freeze_source, source_hashes
from collect_native_production_closure import prepare_peer_source
from generate_physics_live_support_tu15 import complete_body
from instrument_native_execution import instrument
from native_model_marker_lookup_replacements import function
from native_object_heap_pressure_replacements import ENTRIES, FIXED, OPERANDS, WORLD
from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import Xbe, _Code
from validate_native_crt_bounded_bytes_production import bodies, compile_input
from validate_native_stack_probe_observed_tu15 import compare, run
from validate_native_tu15_crt_divide import PROFILES, RETURN, fixture


PROVIDERS = {
    'world': ('physics/runtime/physics_world_runtime_generated.cpp', WORLD),
    'scheduler': ('gameplay/units/death_world_scheduler_generated.cpp', FIXED[0]),
    'construction': ('gameplay/units/unit_object_runtime_generated.cpp', FIXED[1]),
}
LISTINGS = {
    'tu15': ('268a3abdd6acc0cb86dd3a39c60c0fe9e3f764b583cfdd15ee9831043a8a4dc7',
             '7e39ca6a3575e2ddd49f2abf8d2b74f7c7df113083a0f89c4a4af875a683332f'),
    'mappack11': ('46db651953d1a5fa5ebec4ad5dff533fc6d08df0cc1836d0ee52b004e14602dd',
                  '6413e32f44a5e467037d6f9bbe09f57a7c1411f03dd0d576c52ac7a0befaebb0'),
}
HEAP, FIRST, SECOND = 0x1100000, 0x1500000, 0x1501000
DRIVER = 'tests/native_object_heap_pressure_frame_tests.cpp'


def configure(owned, source, mode, peer, output):
    owned.mkdir()
    build = owned / 'build'
    command = [sys.executable, '-B', source/'tools/run_tests.py', '--build-worker', '--build-only',
               '--source', source, '--output', output/f'cmake-{mode}', '--target', 'help',
               '--cmake-arg=-G', '--cmake-arg=Ninja', '--cmake-arg=-DCMAKE_EXPORT_COMPILE_COMMANDS=ON',
               '--cmake-arg=-DHALO2_STAGE_CUSTOM_ASSETS=OFF', '--cmake-arg=-DFETCHCONTENT_FULLY_DISCONNECTED=ON',
               f'--cmake-arg=-DFETCHCONTENT_SOURCE_DIR_HALO2_DATACHANNEL={peer}',
               f'--cmake-arg=-DPython3_EXECUTABLE={sys.executable}',
               '--cmake-arg=-DHALO2_SPECIALIZE_NATIVE_OPERANDS=' + ('ON' if mode == 'selected' else 'OFF')]
    subprocess.run(command, check=True, stdout=subprocess.DEVNULL, timeout=240, cwd=source,
                   env={**os.environ, 'HALO2_TEST_SCRATCH': str(owned)})
    ninja = (build/'build.ninja').read_text().splitlines()
    commands = json.loads((build/'compile_commands.json').read_text())
    aliases, reports = {}, {}
    for provider, (relative, _) in PROVIDERS.items():
        target = 'native-operands/' + relative
        first, = [i for i,line in enumerate(ninja) if line.startswith(f'build {target} ') and ': CUSTOM_COMMAND ' in line]
        tokens = shlex.split(next(line.split(' = ', 1)[1] for line in ninja[first+1:] if line.startswith('  COMMAND = ')))
        assert Path(tokens[1]) == build and tokens[2] == '&&'
        run(tokens[3:], timeout=360)
        alias = build / target
        candidate = alias.read_text()
        canonical = (source/'src'/relative).read_text()
        receipt = json.loads(alias.with_suffix('.operands.json').read_text())['native_object_heap_pressure_entries']
        assert receipt.keys() == ENTRIES.keys()
        _, manifest = instrument(candidate, canonical, 'src/' + relative)
        rows = {row['symbol']: row for row in manifest['functions']}
        for entry, (_, _, sites) in ENTRIES.items():
            assert receipt[entry]['observation_sites'] == sites
            assert rows[entry]['literal_sites'] == 0 and not rows[entry]['dynamic_instruction_forwarders']
        configured = next(item for item in commands if Path(item['file']) == alias)
        aliases[provider] = alias
        reports[provider] = dict(alias_sha256=sha256(alias.read_bytes()).hexdigest(), preparation=tokens[3:],
                                 compiler=compile_input(configured, build, None),
                                 remaining_translated_bodies=len(bodies(candidate)), removed=receipt)
    return aliases, reports


def narrow_public(source, function_name):
    value = function(source, function_name)
    return re.sub(r'^case 0x([a-f0-9]+)u:run_([a-f0-9]+)\(s\);break;$',
                  lambda match: match[0] if match[1] in ENTRIES else '', value, flags=re.M)


def scoped_source(text, provider):
    public = PROVIDERS[provider][1]
    if provider == 'world':
        observation = function(text, 'world_observation_pc')
        opening = text[:text.index(observation)] + observation
        functions = ['source_run_physics_world_runtime', 'source_run_physics_world_runtime_selected_observations']
    else:
        opening = text[:text.index('long double original_trigonometric(')]
        functions = []
    return '\n'.join([opening, *(function(text, 'run_'+entry) for entry in reversed(ENTRIES)),
                      *(['using AnimationSelectionState=State;'] if provider != 'world' else []),
                      '} // namespace', narrow_public(text, public), *(function(text, fn) for fn in functions),
                      '} // namespace halo2', ''])


def link(exe, source, aliases, sanitized):
    inputs = []
    for provider, alias in aliases.items():
        adapted = exe.parent / (exe.name+'-'+provider+'.cpp')
        adapted.write_text(scoped_source(alias.read_text(), provider))
        inputs.append(adapted)
    command = ['clang++' if sanitized else 'g++', '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off',
               '-frounding-math', '-I'+str(source/'src'), '-I'+str(source/'include'), '-I'+str(source/'tests'),
               source/DRIVER, *inputs, '-o', exe]
    if sanitized:
        command.extend(('-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-fno-sanitize-recover=all'))
    run(command, timeout=240)
    return dict(scoped_sources={provider: sha256(path.read_bytes()).hexdigest()
                                for provider,path in zip(aliases,inputs,strict=True)}, sanitizer=sanitized)


def cases(label, image):
    mapped = lambda address: int(OPERANDS[address],16) if label == 'tu15' else int(address,16)

    def row(index, *, query=True, main=True, first=None, second=None, usage=0, stats=0,
            zero_slots=True, value_overrides=None, across_pages=False):
        canonical = '148740' if query else '22ecb0'
        item = fixture(index, mapped(canonical), 0, 0)
        heap = HEAP + (0xc60 if across_pages else 0)
        item['canonical_entry'] = int(canonical,16)
        item['entry_abi']['gp'][0] = heap if not query else 0x00002341
        item['entry_abi']['mxcsr'] |= 0x8040 if index & 4 else 0
        # The across-pages fixture keeps the occupied row on the ordered path.
        item['direct_pages'] = sorted({(heap+0xf0340)&~4095, (heap+0x6c)&~4095,
                                       (heap+0xa8)&~4095, (heap+0xf03c8)&~4095})

        def bank(address, payload):
            item['initial_banks'].append(dict(address=address, hex=payload.hex()))

        def words(address, *values):
            bank(address, struct.pack('<'+'I'*len(values), *(value & 0xffffffff for value in values)))

        slots = dict(value_overrides or ())
        for address in ('465094','465098','46509c','4650a0','4650a4','451ff8'):
            actual = mapped(address)
            bank(actual, struct.pack('<I', slots[address]) if address in slots else image.read(actual,4))
        words(mapped('480da0'),heap if main else 0, FIRST if first is not None else 0,
              SECOND if second is not None else 0)
        if first is not None:
            words(FIRST+0x20, first)
        if second is not None:
            words(SECOND+0x20, second)
        rng = random.Random(0xed189be + index)
        slot = lambda: 0 if zero_slots else rng.getrandbits(32)
        words(heap+0x6c, *(slot() for _ in range(15)), 1 if zero_slots else rng.getrandbits(32))
        words(heap+0xf0340, usage)
        words(heap+0xf0348, *(slot() for _ in range(15)), stats)
        words(heap+0xf038c, *(slot() for _ in range(15)), slot())
        return item

    result = [row(i, main=False, first=first, second=second)
              for i,(first,second) in enumerate(((None,None),(1,0),(0,1),(-1,0),(1,1),(0,-2**31)))]
    for count in (0,1,2,3,4,5,8,32,200,2**31-1,-2**31,16777217,-16777217):
        result.append(row(len(result), usage=count, stats=count, first=-1, second=0))
    for occupancy in (500000, 650000, 700000, 750000, 800000, 850000, 900000, 2**30, -2**30):
        result.append(row(len(result), stats=occupancy))
    for usage in (0,2**31-1,-2**31):
        for threshold in (0,0x7fc05555,0x7f800001,0x00000001,0xff800000):
            result.append(row(len(result), usage=usage, stats=2**31-1,
                              value_overrides={'451ff8':threshold}))
    for i in range(12):
        result.append(row(len(result), query=bool(i&1), zero_slots=False, across_pages=bool(i&2), first=i-4, second=2-i,
                          stats=i*0x11335577))
    for level in (0,1,2**31-1,0xffffffee):
        result.append(row(len(result), query=False, stats=level))
    return result


def prove_image(label, directory, executables):
    directory.mkdir()
    path, image_pin, *_ = PROFILES[label]
    assert sha256(path.read_bytes()).hexdigest() == image_pin
    image = Xbe(path)
    code = _Code(image, '.text')
    identity, lower_site, listing = {}, {}, {}
    for (canonical, (tu15, _, count)), pin in zip(ENTRIES.items(),LISTINGS[label],strict=True):
        entry = int(tu15 if label == 'tu15' else canonical,16)
        instructions = [code.at(pc) for pc in sorted(complete_body(code,entry).code)]
        raw = ''.join(f'{i.address:08x} {i.bytes.hex()} {i.mnemonic} {i.op_str}\n' for i in instructions)
        assert len(instructions) == count and sha256(raw.encode()).hexdigest() == pin
        for i in instructions:
            identity[i.address] = int(canonical,16) + i.address-entry
            if i.mnemonic in ('imul','xor','test'):
                lower_site[i.address+i.size] = 0xd4 if i.mnemonic == 'imul' else 0x10
        listing[hex(entry)] = pin

    def hardware(rows, name):
        return execute(dict(image='1.5' if label == 'tu15' else '1.1',cases=rows),
                       dict(entries={f'{row["entry"]:x}':row['entry'] for row in rows}, address_map={},
                            instruction_map={f'{site:x}':site for site in identity}), directory/name)['cases']

    normal = cases(label,image)
    completed = hardware(normal,'complete')
    seen, prefixes = set(), []
    for original in completed:
        counts = Counter(original['instructions'])
        for index, site in enumerate(original['instructions']):
            if site in seen or counts[site] != 1 and original['instructions'].index(site) != index:
                continue
            seen.add(site)
            prefixes.append(dict(original, id=100+len(prefixes), exit={}, exit_entry=site))
    assert seen == identity.keys(), [hex(site) for site in identity.keys()-seen]
    boundary = hardware(prefixes,'prefix')
    queries = {str(level): sum(row['exit']['gp'][0] == level and row['canonical_entry'] == 0x148740 for row in completed)
               for level in range(4)}
    assert all(queries.values()),queries
    compared, rejected_write = {}, 0
    # Every original PUSH preserves the interrupted pre-store state if its
    # destination write fails. Simulate the retained write-owner rejection.
    rejected = [(row, original) for row,original in zip(prefixes,boundary,strict=True)
                if code.at(row['exit_entry']).mnemonic in ('push','call')]

    for mode, exe in executables.items():
        for provider in PROVIDERS if label == 'mappack11' else ['world']:
            namespaces = (False,True) if provider == 'world' and label == 'tu15' else (False,)
            for selected in namespaces:
                key = f'{mode}-{provider}-' + ('selected-pcs' if selected else 'canonical-pcs')
                visible = lambda site: site if selected else identity.get(site,site)
                requests = [dict(row, selected_observations=selected, exit_entry=visible(row['exit_entry']))
                            for row in (*normal,*prefixes)]
                expected = [*completed,*boundary]
                for row, original in rejected:
                    requests.append(dict(row, selected_observations=selected, exit_entry=visible(row['exit_entry']),
                                         blocked_write=(original['exit']['gp'][4]-4)&0xffffffff))
                    expected.append(original)
                    rejected_write += 1
                for callback in ('quiet','cursor'):
                    requests.extend(dict(row, selected_observations=selected, mode=callback) for row in normal)
                    expected.extend(completed)
                batch = directory/f'{key}.json'
                batch.write_text(json.dumps(requests,separators=(',',':')))
                result = json.loads(run([exe,label,provider,batch]))
                for row, native, original in zip(requests,result,expected,strict=True):
                    tag = label,key,original['id'],row.get('mode'),hex(original['exit_entry'])
                    mode_name = row.get('mode','observed')
                    flag_mask = lower_site.get(original['exit_entry'],0)
                    # TEST/XOR leave AF undefined. IMUL defines only CF/OF.
                    native['eflags'] &= ~flag_mask
                    original = dict(original,exit={**original['exit'],'eflags':original['exit']['eflags'] & ~flag_mask},
                                    writes=[dict(write,instruction=visible(write['instruction'])) for write in original['writes']])
                    compare(native,original,'full' if mode_name=='observed' else 'no-store-observer',tag)
                    instructions = [visible(pc) for pc in original['instructions']]
                    if mode_name == 'observed':
                        if 'blocked_write' in row:
                            instructions.append(row['exit_entry'])
                        assert native['instructions'] == instructions,(tag,native['instructions'],instructions)
                    if mode_name != 'quiet':
                        expected_pc = instructions[-1] if original['exit_entry']==RETURN else row['exit_entry']
                        assert native['position'] == expected_pc,(tag,native['position'],expected_pc)
                compared[key] = len(result)
    return dict(image_sha256=image_pin,original_listings=listing,return_cases=len(normal),prefixes=len(prefixes),
                classification_returns=queries,comparisons=compared,write_rejections=rejected_write)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    source = scratch/'source'
    output = args.report.resolve()
    output.parent.mkdir(parents=True,exist_ok=True)
    report = dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[])
    try:
        root = Path.cwd()
        pins = freeze_source(root,source)
        peer_source = root/'build-perf-4k60/_seed/halo2_datachannel-src'
        report['dependencies'] = {}
        peers = {}
        for mode in ('raw','selected'):
            owner = scratch/f'peer-{mode}'
            owner.mkdir()
            peers[mode], report['dependencies'][mode] = prepare_peer_source(peer_source,owner)
        executables, report['configured'], report['link'] = {}, {}, {}
        with ThreadPoolExecutor(2) as pool:
            configs = {mode:pool.submit(configure,scratch/mode,source,mode,peers[mode],output.parent)
                       for mode in ('raw','selected')}
            for mode,future in configs.items():
                aliases, report['configured'][mode] = future.result()
                executable = scratch/f'linked-{mode}'
                executables[mode] = executable
                report['link'][mode] = link(executable,source,aliases,mode=='selected')
            proofs = {label:pool.submit(prove_image,label,scratch/label,executables) for label in PROFILES}
            report['physical'] = {label:future.result() for label,future in proofs.items()}
        assert source_hashes(source) == pins
        report.update(passed=True,removed_translated_bodies=6,removed_literal_sites=228,
                      source_sha256=sha256(json.dumps(pins,sort_keys=True,separators=(',',':')).encode()).hexdigest())
    except BaseException as error:
        report['error'] = repr(error)
        raise
    finally:
        output.write_text(json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    main()
