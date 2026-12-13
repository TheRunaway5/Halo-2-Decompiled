#!/usr/bin/env python3
"""Validate the configured World constant queries against both original images."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import sys

from build_launcher_engine import freeze_source, source_hashes
from collect_native_production_closure import prepare_peer_source
from instrument_native_execution import instrument
from native_model_marker_lookup_replacements import function
from native_world_constant_query_replacements import QUERIES
from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import Xbe
from validate_native_crt_bounded_bytes_production import bodies, compile_input
from validate_native_stack_probe_observed_tu15 import DRIVER, compare, row, run
from validate_native_tu15_crt_divide import PROFILES, RETURN


PROVIDER = 'physics/runtime/physics_world_runtime_generated.cpp'
TABLE_PINS = {
    'tu15': '0235f042995e94c03d94bfd65b8888c11e80a230f35a2bfb861137c4d84db9f7',
    'mappack11': '9c3c26a180976ddd13a5b62edc314c1fb9694ebea9479549ff01a38b3e19df91',
}


def configure(owned, source, mode, peer, output):
    owned.mkdir()
    build = owned / 'build'
    command = [sys.executable, '-B', source/'tools/run_tests.py', '--build-worker', '--build-only',
               '--source', source, '--output', output / f'cmake-{mode}', '--target', 'help',
               '--cmake-arg=-G', '--cmake-arg=Ninja', '--cmake-arg=-DCMAKE_EXPORT_COMPILE_COMMANDS=ON',
               '--cmake-arg=-DHALO2_STAGE_CUSTOM_ASSETS=OFF', '--cmake-arg=-DFETCHCONTENT_FULLY_DISCONNECTED=ON',
               f'--cmake-arg=-DFETCHCONTENT_SOURCE_DIR_HALO2_DATACHANNEL={peer}',
               f'--cmake-arg=-DPython3_EXECUTABLE={sys.executable}',
               '--cmake-arg=-DHALO2_SPECIALIZE_NATIVE_OPERANDS=' + ('ON' if mode == 'selected' else 'OFF')]
    subprocess.run(command, check=True, stdout=subprocess.DEVNULL, timeout=240, cwd=source,
                   env={**os.environ, 'HALO2_TEST_SCRATCH': str(owned)})
    target = 'native-operands/' + PROVIDER
    ninja = (build/'build.ninja').read_text().splitlines()
    first, = [i for i,line in enumerate(ninja) if line.startswith(f'build {target} ') and ': CUSTOM_COMMAND ' in line]
    tokens = shlex.split(next(line.split(' = ', 1)[1] for line in ninja[first+1:] if line.startswith('  COMMAND = ')))
    assert Path(tokens[1]) == build and tokens[2] == '&&'
    run(tokens[3:], timeout=360)
    alias = build / target
    candidate = alias.read_text()
    canonical = (source/'src'/PROVIDER).read_text()
    receipt = json.loads(alias.with_suffix('.operands.json').read_text())['native_world_constant_queries']
    assert receipt.keys() == QUERIES.keys()
    _, manifest = instrument(candidate, canonical, 'src/' + PROVIDER)
    rows = {row['symbol']: row for row in manifest['functions']}
    for entry, event in receipt.items():
        assert event['observation_sites'] == 2 and rows[entry]['literal_sites'] == 0
        assert not rows[entry]['dynamic_instruction_forwarders']
    configured = next(item for item in json.loads((build/'compile_commands.json').read_text())
                      if Path(item['file']) == alias)
    syntax = compile_input(configured, build, None)
    return alias, dict(alias_sha256=sha256(alias.read_bytes()).hexdigest(), preparation=tokens[3:],
                       compiler=syntax, remaining_translated_bodies=len(bodies(candidate)), replaced=receipt)


def link(exe, source, alias, sanitized):
    text = alias.read_text()
    switches = ('source_run_physics_world_runtime_impl', 'source_run_physics_world_runtime',
                'source_run_physics_world_runtime_selected_observations')
    public = function(text, switches[0])
    # Reuse the public functions, observation policy and tested case labels.
    # Other cases are outside this scoped link and could need the whole engine.
    public = re.sub(r'^case 0x([a-f0-9]+)u:run_([a-f0-9]+)\(s\);break;$',
                    lambda match: match[0] if match[1] in QUERIES else '', public, flags=re.M)
    owner = function(text, 'world_observation_pc')
    opening = text[:text.index(owner)]
    includes = '\n'.join(line for line in opening.splitlines() if line.startswith('#include '))
    state = opening[opening.index('namespace halo2 {'):]
    definitions = [function(text, 'run_' + entry) for entry in QUERIES]
    selected = exe.with_suffix('.cpp')
    selected.write_text(includes + '\n' + state + '\n'.join([owner,*definitions]) + '\n} // namespace\n'
                        + public + '\n' + '\n'.join(function(text, name) for name in switches[1:])
                        + '\n} // namespace halo2\n')
    command = ['clang++' if sanitized else 'g++', '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off',
               '-frounding-math', '-I'+str(source/'src'), '-I'+str(source/'include'), '-I'+str(source/'tests'),
               '-DHALO2_TEST_WORLD_CONSTANT_QUERIES', source/DRIVER, selected, '-o', exe]
    if sanitized:
        command.extend(('-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-fno-sanitize-recover=all'))
    run(command, timeout=240)
    return dict(scoped_link_sha256=sha256(selected.read_bytes()).hexdigest(), sanitizer=sanitized)


def prove_image(label, scratch, executables):
    path, pin, *_ = PROFILES[label]
    assert sha256(path.read_bytes()).hexdigest() == pin
    image = Xbe(path)
    rows, pairs, raw_table = [], {}, bytearray()
    original_sites = set()
    for disc,(tu15,value,_) in QUERIES.items():
        entry = int(tu15 if label=='tu15' else disc,16)
        payload = image.read(entry,6)
        assert payload == b'\xb8' + value.to_bytes(4,'little') + b'\xc3'
        raw_table.extend(entry.to_bytes(4,'little') + payload)
        canonical = int(disc,16)
        original_sites.update((entry,entry+5))
        pairs[entry] = canonical
        pairs[entry+5] = canonical+5
        for i, stop in enumerate((RETURN,entry,entry+5,RETURN,RETURN,RETURN)):
            case = row(len(rows),entry,i*4,stop=stop)
            case['canonical_entry'] = canonical
            rows.append(case)
    table_pin = sha256(raw_table).hexdigest()
    assert table_pin == TABLE_PINS[label]
    original = execute(dict(image='1.5' if label=='tu15' else '1.1',cases=rows),
                       dict(entries={f'{r["entry"]:x}':r['entry'] for r in rows},address_map={},
                            instruction_map={f'{pc:x}':pc for pc in original_sites}), scratch/f'original-{label}')
    counts = {}
    for mode, exe in executables.items():
        count = 0
        for selected in (False, True):
            mapped = selected or label=='mappack11'
            visible = lambda address: address if mapped else pairs.get(address,address)
            case_list = [dict(case,selected_observations=selected,exit_entry=visible(case['exit_entry'])) for case in rows]
            case_file = scratch/f'{label}-{mode}-{selected}.json'
            case_file.write_text(json.dumps(case_list,separators=(',',':')))
            native = json.loads(run([exe,label,'constant-query',case_file]))
            for result, oracle in zip(native,original['cases'],strict=True):
                tag = label, mode, selected, oracle['id']
                compare(result,oracle,'full',tag)
                assert result['instructions'] == [visible(pc) for pc in oracle['instructions']],tag
                count += 1
        counts[mode] = count
    return dict(original_bytes_table_sha256=table_pin,original_image_sha256=pin,original_sites=len(original_sites),
                comparisons=counts,source_cases=len(rows),original_instruction_patches=original['original_instruction_patches'])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    if 'HALO2_TEST_SCRATCH' not in os.environ:
        parser.error('Run through tools/run_test.py')
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    source = scratch/'source'
    output = args.report.resolve()
    output.parent.mkdir(parents=True,exist_ok=True)
    report = dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[])
    try:
        root = Path.cwd()
        pins = freeze_source(root,source)
        peer, report['dependencies'] = prepare_peer_source(root/'build-perf-4k60/_seed/halo2_datachannel-src',scratch)
        executables, report['configured'], report['link'] = {}, {}, {}
        with ThreadPoolExecutor(2) as pool:
            configs = {mode:pool.submit(configure,scratch/mode,source,mode,peer,output.parent)
                       for mode in ('raw','selected')}
            for mode, future in configs.items():
                alias, report['configured'][mode] = future.result()
                executable = scratch/f'linked-{mode}'
                executables[mode] = executable
                report['link'][mode] = link(executable,source,alias,mode=='selected')
            proofs = {label:pool.submit(prove_image,label,scratch,executables) for label in PROFILES}
            report['physical'] = {label:future.result() for label,future in proofs.items()}
        assert source_hashes(source) == pins
        report.update(passed=True,source_sha256=sha256(json.dumps(
            pins,sort_keys=True,separators=(',',':')).encode()).hexdigest(),ledger_provider='src/'+PROVIDER)
    except BaseException as error:
        report['error'] = repr(error)
        raise
    finally:
        output.write_text(json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    main()
