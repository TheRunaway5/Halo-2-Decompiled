#!/usr/bin/env python3
"""Check native BSP point reconstruction against unchanged TU1.5 i386."""

import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import struct
import subprocess

from generate_physics_live_support_tu15 import complete_body
from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import Xbe, _Code
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN
from native_model_marker_lookup_replacements import function
from validate_native_bsp_surface_scan_tu15 import DRIVER
from validate_native_tu15_crt_divide import ABI_KEYS, fixture as initial_abi


ENTRY = 0x123150
ORIGINAL = 'ecd9ba507fbc9407be58129b21b9cf84577c8e34f5731055515adbe23cc46f92'
HEADER = Path('src/physics/runtime/native_bsp_surface_unproject.hpp')
AXES, NORMAL, SOURCE, DESTINATION = 0x44ac8c, 0x1100100, 0x1100200, 0x1100300
EPSILON = 0x46a0ec


def fixture(image, index, axis, order, normal, *, signed_axis=False, alias=False):
    request = initial_abi(index, ENTRY, 0, 0)
    abi = request['entry_abi']
    rng = random.Random(ENTRY + index)
    abi['x87_control_word'] = (0x27f, 0x37f, 0x77f, 0xb7f)[index % 4]
    if index & 4:
        abi['mxcsr'] |= 0x8040
    destination = SOURCE if alias else DESTINATION
    abi['gp'][0], abi['gp'][3], abi['gp'][6], abi['gp'][7] = (
        destination, NORMAL, (rng.getrandbits(16) << 16) | (axis & 0xffff), SOURCE)
    stack = abi['gp'][4]
    geometry = bytearray(rng.randbytes(0x400))
    coefficients = [0x3f99999a, 0xc0123456, 0x40800001]
    base = NORMAL - 0x100
    struct.pack_into('<4I', geometry, NORMAL-base, *coefficients, 0xc0876543)
    struct.pack_into('<I', geometry, NORMAL-base + 4*axis, normal)
    struct.pack_into('<2I', geometry, SOURCE-base, (0x7fc11234 if index%13==0 else 0x80000000),
                     (0x7f801234 if index%17==0 else 0xc20a1234))
    table_start = AXES - 18
    axes = bytearray(image.read(table_start, 54))
    if signed_axis:
        # Retain the preceding row and negative component offsets so the
        # original signed axis/table contract can complete on physical i386.
        struct.pack_into('<2h', axes, 18 + (axis * 2 + order) * 6, -2, 2)
    slot = rng.getrandbits(24) << 8 | order
    request['initial_banks'] = [
        dict(address=stack-32, hex=(rng.randbytes(32) + struct.pack('<II', request['return_address'], slot)).hex()),
        dict(address=base, hex=geometry.hex()), dict(address=table_start, hex=axes.hex()),
        dict(address=EPSILON, hex=image.read(EPSILON,4).hex()),
    ]
    return request


def original(scratch):
    image = Xbe(NEW_DEFAULT)
    assert sha256(image.data).hexdigest() == NEW_PIN
    code = _Code(image,'.text')
    sites = sorted(complete_body(code, ENTRY).code)
    assert len(sites) == 36
    assert sha256(b''.join(code.at(pc).bytes for pc in sites)).hexdigest() == ORIGINAL
    cases = []
    normal_bits = (0, 0x80000000, 1, 0x80000001, 0x38d1b716, 0x38d1b717,
                   0x38d1b718, 0xb8d1b717, 0x3f800000, 0xbf800000,
                   0x7f800000, 0xff800000, 0x7fc00123, 0x7f800123)
    for axis in range(3):
        for order in range(2):
            for normal in normal_bits:
                cases.append(fixture(image, len(cases), axis, order, normal))
    for i, normal in enumerate(normal_bits):
        cases.append(fixture(image, len(cases), -1, i%2, normal, signed_axis=True))
        cases.append(fixture(image, len(cases), i%3, i%2, normal, alias=True))
    paired = dict(address_map={}, entries={f'{ENTRY:x}':ENTRY}, instruction_map={f'{pc:x}':pc for pc in sites})
    result = execute(dict(image='1.5', cases=cases), paired, scratch/'physical')
    reached = {pc for case in result['cases'] for pc in case['instructions']}
    assert reached == set(sites)
    for case in result['cases']:
        case['children'] = []
    return result, sites


def compare(scratch, result, compiler):
    text = DRIVER.read_text()
    text = text.replace('native_tu15_vehicle_component_shapes::run<Literal>(state, child_route);',
                        'native_bsp_surface_unproject::run<Literal>(state);')
    text = text.replace('native_tu15_vehicle_component_shapes.hpp', 'native_bsp_surface_unproject.hpp')
    driver = scratch/'projection.cpp'
    driver.write_text(text)
    binary = scratch/f'{compiler}-projection'
    command = [compiler, '-std=c++20', '-O1', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
               '-Isrc','-Iinclude','-Itests',str(driver),'-o',str(binary)]
    subprocess.run(command, check=True, timeout=180)
    inputs=scratch/'projection-cases.json'
    inputs.write_text(json.dumps(result['cases'], separators=(',',':')))
    actual=json.loads(subprocess.check_output([binary,inputs],timeout=120))
    for case, modes in zip(result['cases'],actual,strict=True):
        for mode, output in zip(('raw','selected'),modes,strict=True):
            label=compiler,mode,case['id']
            for key in ABI_KEYS:
                if key == 'eflags':
                    assert (case['exit'][key] ^ output[key]) & ~0x10 == 0, (label,key)
                else:
                    assert case['exit'][key] == output[key], (label,key,output[key],case['exit'][key])
            for key in ('instructions','writes','final_banks'):
                assert case[key] == output[key], (label,key)
    return command


def compare_public(scratch, result, aliases):
    modes = tuple((item['path'], item['function']) for item in aliases)
    report = {}
    cases = scratch/'public-cases.json'
    cases.write_text(json.dumps(result['cases'],separators=(',',':')))
    for n,(path, entry) in enumerate(modes):
        provider = path.read_text()
        opening = provider[:provider.index('using WorldState=LiveState;')+len('using WorldState=LiveState;')]
        original = function(provider,'run_123150')
        exported = function(provider,entry)
        import re
        exported = re.sub(r'^case 0x([a-f0-9]+)u:run_([a-f0-9]+)\(s\);break;$',
                          lambda match: match[0] if match[1]=='123150' else '',exported,flags=re.M)
        public=scratch/f'provider-{n}.cpp'
        public.write_text('\n'.join([opening,original,'}',exported,'}']))
        driver=DRIVER.read_text().replace(
            '#include "physics/runtime/native_tu15_vehicle_component_shapes.hpp"',
            '#include "halo2/physics_live_support_tu15.hpp"\n#include "halo2/source_map_world_support_tu15.hpp"')
        driver=driver.replace('        native_tu15_vehicle_component_shapes::run<Literal>(state, child_route);',
                              f'        auto packet = abi; halo2::{entry}(memory, 0x123150u, packet, '
                              '*abi.floating_point, services, stores); state.load(packet);')
        driver_path=scratch/f'public-{n}.cpp'
        driver_path.write_text(driver)
        binary=scratch/f'public-{n}'
        command=['clang++','-std=c++20','-O1','-fno-fast-math','-ffp-contract=off','-frounding-math',
                 '-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer',
                 '-Isrc','-Iinclude','-Itests',str(driver_path),str(public),'-o',str(binary)]
        subprocess.run(command,check=True,timeout=180)
        checked=json.loads(subprocess.check_output([binary,cases],timeout=140))
        for case,outputs in zip(result['cases'],checked,strict=True):
            for output in outputs:
                for key in ABI_KEYS:
                    if key=='eflags':
                        assert (output[key]^case['exit'][key])&~0x10==0,(entry,n,case['id'],key)
                    else:
                        assert output[key]==case['exit'][key],(entry,n,case['id'],key)
                for key in ('instructions','writes','final_banks'):
                    assert output[key]==case[key],(entry,n,case['id'],key)
        report[str(path)]=dict(function=entry,alias_sha256=sha256(path.read_bytes()).hexdigest(),command=command,
                               comparisons=len(result['cases']))
    return report


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    parser.add_argument('--alias',action='append',nargs=2,default=[],metavar=('PATH','PUBLIC_FUNCTION'))
    args=parser.parse_args()
    if 'HALO2_TEST_SCRATCH' not in os.environ:
        parser.error('Run through tools/run_test.py')
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    result, sites=original(scratch)
    commands=[compare(scratch,result,compiler) for compiler in ('g++','clang++')]
    aliases=[dict(path=Path(path),function=entry) for path,entry in args.alias]
    report=dict(scratch=str(scratch),source_sites=len(sites),original_body_sha256=ORIGINAL,
                original_sha256=NEW_PIN,native_sha256=sha256(HEADER.read_bytes()).hexdigest(),
                original_patches=result['original_instruction_patches'],all_sites_compared=True,
                original_steps=result['single_stepped_original_instructions'],
                original_invocations=len(result['cases']),comparisons=len(result['cases'])*2*len(commands),
                compared_outputs=list(ABI_KEYS)+['instructions','writes','whole retained banks'],
                commands=commands,public=compare_public(scratch,result,aliases) if aliases else {})
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')
    print(f'BSP surface projection: {len(sites)}/{len(sites)} original sites, {report["comparisons"]} comparisons')


if __name__ == '__main__':
    main()
