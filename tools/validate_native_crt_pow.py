#!/usr/bin/env python3
"""Verify native CRT power leaves through configured TU1.5 public providers."""

import argparse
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
from instrument_native_execution import instrument
from native_crt_pow_replacements import CALLS, PROVIDERS
from native_model_marker_lookup_replacements import function
from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import Xbe, _Code, _trace
from split_native_translation_unit import split
from validate_native_crt_bounded_bytes_production import compile_input
from validate_native_crt_descriptor_mode import PROFILES
from validate_native_stack_probe_observed_tu15 import DRIVER, row, run
from validate_native_tu15_crt_divide import ABI_KEYS, RETURN, category_inputs


PATHS = {
    'physics_live_support': 'physics/physics_live_support_tu15_generated.cpp',
    'ai_frame': 'campaign/ai/source_ai_frame_tu15_generated.cpp',
    'campaign_dof_recipe': 'campaign/source_campaign_dof_recipe_tu15_generated.cpp',
}
MATHERR_POLICY = {0: 0x46ecd0, 0x3b70: 0x469c10}
POW_COEFFICIENT = {0: 0x473360, 0x3b70: 0x46e2a0}
DEFAULT_MATHERR = {0: 0x33d1e8, 0x3b70: 0x148b19}
EXPONENT_CLASSIFIER = 0x37cfd1
EXPONENT_CLASSIFIER_ENTRY = {0: EXPONENT_CLASSIFIER, 0x3b70: 0x379521}


def entry_address(symbol, delta):
    return EXPONENT_CLASSIFIER_ENTRY[delta] if symbol == EXPONENT_CLASSIFIER else symbol - delta


def provider_address(address, delta, entry):
    if address == RETURN:
        return address
    if entry == 0x332030 and address in (DEFAULT_MATHERR[delta], DEFAULT_MATHERR[delta]+2):
        return address + DEFAULT_MATHERR[0] - DEFAULT_MATHERR[delta]
    return address + entry - entry_address(entry, delta)
LISTINGS = {
    'tu15': (
        '30ce128cd714c80f92fa69dc00788367bb044b6fb6036c5b2a7e8ae6583573b4',
        'b35d7d8ac266b9e98e894d90fe6cb686c2b1f2c8e044882212beb3404b641642',
        'd23cabb214946157ab770bb2a58f298b2685480d9fd202bc75ac25a6a3ef56f9',
        '3bdd5a5e952b71233529d729d69f226087941291e7ce73900d4c0d0baec7ca9f',
        'bbc6544a2e92268ace447a0b1b9566cab8f7e560ded68f59f9c2ddcdc5298e76',
        '7ab537875cf78bf126560a6c164210527e576fe892dbf24deb84f4d804b5c372',
    ),
    'mappack11': (
        '334b40f96c7b1f8b41e82d75239834de4022f68777872fe659a6409e176aec6f',
        'f65d882803f7d1e8ba47e57e5abee45ae61f872f684578a773c7db3102c07aee',
        'ee1b793a07dfc2575ffbe52b0074ce61ff5d5d744893d4fef8ec916ca9e1b179',
        'dbd84b98743b29f4f0d3abaef14c71bb4b2a10f2b09fcd2d404656c17f038661',
        '2cf8ffc8a1b9192fd87891749fbb3dc30ae073ebb56fc6bca67c5921be9f4c1d',
        '95d5364edd00458622c586f5037e95f1c6997f07e91cab9cd22639e2ec74ffb6',
    ),
}


def extended(value):
    if not value:
        return bytes(10).hex()
    numerator, denominator = abs(float(value)).as_integer_ratio()
    exponent = numerator.bit_length() - denominator.bit_length()
    mantissa = numerator << (64 - numerator.bit_length())
    sign = (value < 0) << 15
    return struct.pack('<QH', mantissa, sign | (0x3fff + exponent)).hex()


def extended_bits(mantissa, exponent):
    return struct.pack('<QH', mantissa, exponent).hex()


def requests(delta):
    rng = random.Random(0x332084)
    controls = (0x7f, 0x27f, 0x37f, 0x77f, 0xb7f, 0xf7f)
    arguments = (0, 0.25, -0.25, 1, -1, 1.5, -1.5, 9.75, -30.25,
                 0.0000001, -0.0000001, 16383.25, -16445.25, 16400)
    power_inputs = [extended(value) for value in arguments]
    power_inputs += [extended_bits(mantissa, exponent | sign)
                     for sign in (0, 0x8000)
                     for mantissa, exponent in ((0, 0), (1, 0), (0x8000000000000000, 0x7fff),
                         (0xc000000000000053, 0x7fff), (0x8000000000000053, 0x7fff))]
    cases = []
    reporter_values = [extended(value) for value in (0.0, -8.125, 3.0, 9.87654321, 0.25, -1e-300)]
    reporter_values += [extended_bits(0x8000000000000600, exponent) for exponent in (0x3fff,0xbfff)]
    reporter_inputs = [(control, value) for control in controls for value in reporter_values]
    for i, (control, value) in enumerate(reporter_inputs + reporter_inputs):
        request = row(i, 0x332030 - delta, 0, stack=0x61218000 + i % 13)
        request['canonical_entry'] = 0x332030
        abi = request['entry_abi']
        if i < len(reporter_inputs):
            request['exit_entry'] = 0x3334f0 - delta
        else:
            # Code zero is the real report path with no exception-mask child
            # or errno access. ActorBehavior still calls its native control
            # word owner, optional matherr and math-error classification.
            abi['gp'][0] = 0
        abi['x87_values'] = [value, extended(3.5)]
        top = i % 8
        abi['x87_tag'] = 0xffff & ~(3 << (top * 2)) & ~(3 << (((top + 1) & 7) * 2))
        abi['x87_status'] = (top << 11) | ((i & 1) << 9)
        abi['x87_control_word'] = control
        sp = abi['gp'][4]
        stack = rng.randbytes(0x140) + struct.pack('<IIIQQ',RETURN,control,0,0x4008000000000000,
                                                   0xfff0000000000011)
        request['initial_banks'] = [dict(address=sp-0x140,hex=stack.hex()),
                                    dict(address=MATHERR_POLICY[delta],hex=struct.pack('<I',i % 2).hex())]
        cases.append(request)
    for name, data in (
        ('332084', [(control, value) for control in controls for value in power_inputs]),
        ('332099', [(control, operand) for control in controls for operand in (0, 0x1234027f, 0xff00ffff)]),
        ('3320c9', [(controls[index % len(controls)], bits) for index, bits in enumerate(category_inputs())]),
        ('332122', [(control, operand) for control in controls for operand in (0x27f, 0x127f, 0xf7f)]),
        ('37cfd1', [(control, value) for control in controls for value in power_inputs]),
    ):
        for control, operand in data:
            i = len(cases)
            entry = int(name, 16)
            request = row(i, entry_address(entry,delta), 0, stack=0x61218000 + i % 13)
            request['canonical_entry'] = entry
            abi = request['entry_abi']
            sp = abi['gp'][4]
            top = (i + 3) & 7
            values = [operand] if name in ('332084','37cfd1') else []
            values += [extended(3.5)] * (i % 4)
            tags = 0xffff
            for lane in range(len(values)):
                tags &= ~(3 << (((top + lane) & 7) * 2))
            abi.update(x87_values=values, x87_tag=tags, x87_control_word=control,
                       x87_status=(top << 11) | (rng.getrandbits(16) & 0x471f))
            stack_words = (RETURN, 0xdeeddead, 0xcaceface)
            banks = []
            if name == '332122':
                stack_words = (0x84fe0000 | operand, RETURN, 0xcaceface)
            elif name == '332099':
                stack_words = (RETURN, operand, 0xcaceface)
            elif name == '3320c9':
                abi['gp'][2] = 0x6121a010 + i % 4
                banks.append(dict(address=abi['gp'][2], hex=struct.pack('<Q', operand).hex()))
            elif name == '37cfd1':
                banks.append(dict(address=POW_COEFFICIENT[delta],hex=struct.pack('<d',0.5).hex()))
            payload = rng.randbytes(16) + struct.pack('<III', *stack_words) + rng.randbytes(4)
            request['initial_banks'] = [dict(address=sp - 16, hex=payload.hex()), *banks]
            cases.append(request)
    return cases


def original(label, directory):
    path, pin, delta, *_ = PROFILES[label]
    assert sha256(path.read_bytes()).hexdigest() == pin
    code = _Code(Xbe(path), '.text')
    children = {pc-delta for pc in (0x3334f0,0x32ece9,0x32e9a2)} | {DEFAULT_MATHERR[delta]}
    entries = {entry_address(int(name, 16),delta) for name in CALLS} | children
    all_sites = set()
    for (name, (_, _, count)), original_pin in zip(CALLS.items(), LISTINGS[label], strict=True):
        sites = sorted(_trace(code, entry_address(int(name,16),delta), entries).code)
        listing = ''.join(f'{pc:x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n'
                          for pc in sites)
        assert len(sites) == count and sha256(listing.encode()).hexdigest() == original_pin, name
        all_sites.update(sites)
    child_sites = set().union(*(_trace(code, child, entries).code for child in children))
    mapping = dict(address_map={}, entries={f'{entry:x}': entry for entry in entries},
                   instruction_map={f'{pc:x}': pc for pc in all_sites | child_sites})
    image = '1.5' if label == 'tu15' else '1.1'
    rows = requests(delta)
    returned = execute(dict(image=image, cases=rows), mapping, directory/'returns')
    prefixes = {}
    for request, result in zip(rows, returned['cases'], strict=True):
        for pc in result['instructions']:
            key = pc, request['entry_abi']['x87_control_word']
            if key not in prefixes:
                prefixes[key] = dict(request, exit_entry=pc, id=len(rows) + len(prefixes))
    assert all_sites <= {pc for pc, _ in prefixes}
    interrupted = execute(dict(image=image, cases=list(prefixes.values())), mapping, directory/'prefixes')
    return rows + list(prefixes.values()), returned['cases'] + interrupted['cases'], dict(
        original_image_sha256=pin, original_listing_sha256=list(LISTINGS[label]), original_sites=len(all_sites),
        returns=len(rows), observer_prefixes=len(prefixes), original_instruction_patches=[],
        binary_reporter_returns=sum(row['canonical_entry']==0x332030 and row['exit_entry']==RETURN for row in rows),
        binary_reporter_child_entries=sum(row['canonical_entry']==0x332030 and row['exit_entry']!=RETURN
                                          for row in rows),
        binary_reporter_prefixes=sum(row['canonical_entry']==0x332030 for row in prefixes.values()),
        exponent_classifier_returns=sum(row['canonical_entry']==EXPONENT_CLASSIFIER for row in rows),
        exponent_classifier_prefixes=sum(row['canonical_entry']==EXPONENT_CLASSIFIER for row in prefixes.values()),
        single_stepped_original_instructions=sum(summary['single_stepped_original_instructions']
                                                 for summary in (returned, interrupted)))


def extract_link(source, mode_dir, aliases, sanitized):
    compiler = 'clang++' if sanitized else 'g++'
    inputs = []
    for provider, alias in aliases.items():
        text = alias.read_text()
        names = set(PROVIDERS[provider])
        if provider == 'physics_live_support':
            names.add('32ece9')
        owner = function(text, f'source_run_{provider}_tu15')
        # Preserve the production entry, State and helpers. The scoped public
        # link does not exercise cases that would require the whole engine.
        owner = re.sub(r'^case 0x([a-f0-9]+)u:run_[a-f0-9]+\(s\);break;$',
                       lambda match: match[0] if match[1] in names else '', owner, flags=re.M)
        state_end = text.index('using WorldState=LiveState;') + len('using WorldState=LiveState;')
        helpers = ('native_frndint', 'native_f2xm1', 'native_fscale', 'native_read64',
                   'native_extended_load', 'native_load_control_word', 'native_double_spill')
        used = set().union(*(CALLS[entry][1].split(', ') for entry in PROVIDERS[provider]))
        if provider == 'physics_live_support':
            helpers += ('native_control_word',)
            used.add('native_control_word')
        bodies = [function(text, helper) for helper in helpers if helper in used]
        if 'dispatch' in used:
            route = function(text, 'dispatch')
            # Retain the actual default only. Selected LiveSupport has extra
            # early routes and switch targets outside the reporter fixture.
            assert 'case 0x3334f0u:' not in route and 'target==0x3334f0u' not in route
            default = route[route.rindex('default:'):-1]
            assert default.endswith('s.required(site,target,tail);return;}')
            bodies.append(route[:route.index('{')+1] + 'switch(target){' + default + '}')
        bodies += [function(text, 'run_' + entry) for entry in sorted(names)]
        link_input = mode_dir / (provider + '.cpp')
        link_input.write_text(text[:state_end] + '\n' + '\n'.join(bodies) + '\n}\n' + owner + '\n}\n')
        inputs.append(link_input)
    actor = mode_dir/'actor_reporter.cpp'
    actor_source = source/'src/campaign/ai/source_campaign_ai_actor_behavior_tu15_generated.cpp'
    run([sys.executable,'-B',source/'tools/specialize_native_operands.py','--source',actor_source,
         '--output',actor,'--bind-actor-behavior-crt-entries',
         *(() if sanitized else ('--without-operand-specialization',))],timeout=180)
    inputs.extend((actor, source/'src/physics/native_tu15_array_allocator.cpp'))
    binary = mode_dir/'pow-probe'
    command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
               '-I'+str(source/'src'), '-I'+str(source/'include'), '-I'+str(source/'tests'),
               '-DHALO2_TEST_CRT_POW_PUBLIC', source/DRIVER, *inputs, '-o', binary]
    if sanitized:
        command.extend(('-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-fno-sanitize-recover=all'))
    run(command, timeout=180)
    return binary, {item.stem: sha256(item.read_bytes()).hexdigest() for item in inputs}


def configure(owned, source, mode, peer, out):
    owned.mkdir()
    selected = mode == 'selected'
    build = owned/'build'
    command = [sys.executable,'-B',source/'tools/run_tests.py','--build-worker','--build-only',
               '--source',source,'--output',out/f'cmake-{mode}','--target','help',
               '--cmake-arg=-G','--cmake-arg=Ninja','--cmake-arg=-DCMAKE_EXPORT_COMPILE_COMMANDS=ON',
               '--cmake-arg=-DHALO2_STAGE_CUSTOM_ASSETS=OFF','--cmake-arg=-DFETCHCONTENT_FULLY_DISCONNECTED=ON',
               f'--cmake-arg=-DFETCHCONTENT_SOURCE_DIR_HALO2_DATACHANNEL={peer}',
               f'--cmake-arg=-DPython3_EXECUTABLE={sys.executable}',
               '--cmake-arg=-DHALO2_SPECIALIZE_NATIVE_OPERANDS=' + ('ON' if selected else 'OFF')]
    subprocess.run(command, check=True, stdout=subprocess.DEVNULL, timeout=240, cwd=source,
                   env={**os.environ,'HALO2_TEST_SCRATCH':str(owned)})
    ninja = (build/'build.ninja').read_text().splitlines()
    compdb = {Path(item['file']): item for item in json.loads((build/'compile_commands.json').read_text())}
    aliases, proof = {}, {}
    for provider, relative in PATHS.items():
        target = 'native-operands/' + relative
        first, = [i for i,line in enumerate(ninja) if line.startswith(f'build {target} ') and ': CUSTOM_COMMAND ' in line]
        recipe = shlex.split(next(line.split(' = ', 1)[1] for line in ninja[first+1:] if line.startswith('  COMMAND = ')))
        assert recipe[:3] == ['cd',str(build),'&&']
        alias = build/target
        assert Path(recipe[recipe.index('--output')+1]) == alias
        run(recipe[3:], timeout=360)
        text = alias.read_text()
        canonical = (source/'src'/relative).read_text()
        receipt = json.loads(alias.with_suffix('.operands.json').read_text())['native_crt_pow_entries']
        assert receipt.keys() == PROVIDERS[provider].keys()
        _, before = instrument(canonical, canonical, 'src/' + relative)
        _, after = instrument(text, canonical, 'src/' + relative)
        before = {f['symbol']: f for f in before['functions']}
        after = {f['symbol']: f for f in after['functions']}
        for entry,event in receipt.items():
            assert event['observation_sites'] == before[entry]['literal_sites']
            assert after[entry]['literal_sites'] == 0 and not after[entry]['dynamic_instruction_forwarders']
        if provider == 'campaign_dof_recipe':
            compiler_paths = (alias,)
        else:
            directory = build/'native-translations'/alias.stem
            manifest = split(alias, directory, 12 if provider == 'ai_frame' else 32)
            wanted = {'run_' + entry for entry in receipt}
            chunks = sorted({event['chunk'] for event in manifest['entries'] if event['entry'] in wanted})
            compiler_paths = [directory/f'body_{chunk:03d}.cpp' for chunk in chunks] + [directory/'router.cpp']
        proof[provider] = dict(alias_sha256=sha256(alias.read_bytes()).hexdigest(), preparation=recipe[3:],
                               replaced=receipt, compiler_inputs=[compile_input(compdb[p],build,None)
                                                                 for p in compiler_paths])
        aliases[provider] = alias
    return aliases, proof


def verify(root, binary, mode, label, corpus):
    rows, expected, _ = corpus
    delta = PROFILES[label][2]
    comparisons = {}
    mapped_banks = {MATHERR_POLICY[delta]: MATHERR_POLICY[0], POW_COEFFICIENT[delta]: POW_COEFFICIENT[0]}
    def provider_banks(banks):
        return [dict(bank,address=mapped_banks.get(bank['address'],bank['address'])) for bank in banks]

    def compare_reporter_stores(actual, oracle, row, tag):
        # Cross-image stack banks contain saved return PCs. Authenticate and
        # project only the bytes of actual CALL stores. Project an earlier
        # return PC in a write's preimage only when a later store overlaps it.
        banks = [dict(bank) for bank in row['initial_banks']]
        original_banks = [bytearray.fromhex(bank['hex']) for bank in banks]
        actual_banks = [bytearray(data) for data in original_banks]
        call_returns = {
            0x33206b: 0x332070, 0x33359e: 0x3335a3, 0x3335b4: 0x3335b9, 0x3335c0: 0x3335c5,
        }
        for source, written in zip(oracle['writes'],actual['writes'],strict=True):
            site = provider_address(source['instruction'],delta,row['canonical_entry'])
            assert written['instruction']==site and written['address']==source['address'], (tag,site,written,source)
            payload = bytes.fromhex(source['written'])
            address = written['address']
            i, = (i for i, bank in enumerate(banks)
                  if bank['address'] <= address and address + len(payload) <= bank['address'] + len(actual_banks[i]))
            offset = address-banks[i]['address']
            end = offset+len(payload)
            assert original_banks[i][offset:end]==bytes.fromhex(source['before']), (tag,site,'original store preimage')
            assert actual_banks[i][offset:end]==bytes.fromhex(written['before']), (tag,site,'native store preimage')
            original_banks[i][offset:end]=payload
            if site in call_returns:
                assert payload==struct.pack('<I',call_returns[site]-delta), (tag,site,'original return address')
                payload=struct.pack('<I',call_returns[site])
            assert payload==bytes.fromhex(written['written']), (tag,site,'native store payload')
            actual_banks[i][offset:end]=payload
        assert [dict(bank,hex=data.hex()) for bank,data in zip(banks,actual_banks,strict=True)]==actual['final_banks'], tag
        projected = provider_banks(oracle['final_banks'])
        assert [dict(bank,hex=data.hex()) for bank,data in zip(banks,original_banks,strict=True)]==projected, tag

    for provider, names in PROVIDERS.items():
        pairs = []
        for row, ref in zip(rows,expected,strict=True):
            if f'{row["canonical_entry"]:x}' not in names:
                continue
            mapped = provider_address(row['exit_entry'],delta,row['canonical_entry'])
            pairs.append((dict(row,exit_entry=mapped,initial_banks=provider_banks(row['initial_banks'])),ref))
        request = root/f'{label}-{provider}-{mode}.json'
        request.write_text(json.dumps([row for row,_ in pairs],separators=(',',':')))
        after = json.loads(run([binary,'tu15',provider,request], timeout=120))
        for (row, oracle), actual in zip(pairs,after,strict=True):
            tag = label,provider,mode,hex(row['canonical_entry']),row['id'],hex(row['exit_entry'])
            assert actual['instructions'] == [provider_address(pc,delta,row['canonical_entry'])
                                              for pc in oracle['instructions']], tag
            for field in ABI_KEYS:
                if field == 'x87_tag':
                    # The provider's ABI exposes the logical x87 values and
                    # TOP. It has no independent physical x87 tag bits.
                    continue
                if field == 'eflags' and row['exit_entry'] in (0x3320f3,0x3320f6,0x3320fa,0x3320fd,0x332100):
                    # AF and OF are undefined by the two multi-bit shifts.
                    assert (actual[field] ^ oracle['exit'][field]) & ~0x810 == 0, (tag, field)
                else:
                    assert actual[field] == oracle['exit'][field], (tag,field,actual[field],oracle['exit'][field])
            if row['canonical_entry'] == 0x332030:
                compare_reporter_stores(actual,oracle,row,tag)
            else:
                assert actual['final_banks'] == provider_banks(oracle['final_banks']), (tag,'final banks')
                assert actual['writes'] == [dict(event,instruction=event['instruction'] + delta)
                                            for event in oracle['writes']], (tag,'ordered writes')
        comparisons[provider] = len(pairs)
    return comparisons


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--quick', action='store_true', help='Compare the raw providers with the TU1.5 executable')
    args = parser.parse_args()
    if 'HALO2_TEST_SCRATCH' not in os.environ:
        parser.error('Run through tools/run_test.py')
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    source = scratch/'source'
    report_path = args.report.resolve()
    report_path.parent.mkdir(parents=True,exist_ok=True)
    report = dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[])
    try:
        root = Path.cwd()
        if args.quick:
            configure_quick(root, scratch, report)
            return
        pins = freeze_source(root,source)
        peer,report['dependencies'] = prepare_peer_source(root/'build-perf-4k60/_seed/halo2_datachannel-src',scratch)
        report['configured'],report['links'],report['original'],report['comparisons'] = {},{},{},{}
        with ThreadPoolExecutor(3) as pool:
            original_proofs = {label:pool.submit(original,label,scratch/f'original-{label}') for label in PROFILES}
            configs = {mode:pool.submit(configure,scratch/mode,source,mode,peer,report_path.parent)
                       for mode in ('raw','selected')}
            binaries = {}
            for mode, future in configs.items():
                aliases,report['configured'][mode] = future.result()
                binaries[mode],report['links'][mode] = extract_link(source,scratch/mode,aliases,mode=='selected')
            for label,future in original_proofs.items():
                corpus = future.result()
                report['original'][label] = corpus[2]
                report['comparisons'][label] = {mode:verify(scratch,binary,mode,label,corpus)
                                                 for mode,binary in binaries.items()}
        assert source_hashes(source) == pins
        report.update(passed=True,source_sha256=sha256(json.dumps(
            pins,sort_keys=True,separators=(',',':')).encode()).hexdigest())
    except BaseException as error:
        report['error'] = repr(error)
        raise
    finally:
        report_path.write_text(json.dumps(report,indent=2)+'\n')


def configure_quick(root, scratch, report):
    # Keep all three actual public entries in the harness. The quick pass
    # prepares just raw aliases without waiting for configured partition checks.
    from native_crt_pow_replacements import install
    aliases = {}
    for provider, relative in PATHS.items():
        text = (root/'src'/relative).read_text()
        alias = scratch/Path(relative).name
        if provider == 'physics_live_support':
            from native_crt_floor_replacements import install as install_crt_floor
            text_prepared, _ = install_crt_floor(text,text,lens_query=False,literal=False)
        else:
            text_prepared = text
        alias.write_text(install(text,text_prepared,literal=False)[0])
        aliases[provider] = alias
    binary,report['links'] = extract_link(root,scratch,aliases,False)
    corpus = original('tu15',scratch/'original-tu15')
    report['original'] = corpus[2]
    report['comparisons'] = verify(scratch,binary,'raw','tu15',corpus)
    report['passed'] = True


if __name__ == '__main__':
    main()
