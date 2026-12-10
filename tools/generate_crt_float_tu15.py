#!/usr/bin/env python3
"""Lower complete original TU1.5 CRT floating formatter and its registration."""
import argparse,hashlib,json,os,re
from pathlib import Path
from types import SimpleNamespace
from oracle_smg_firing_1_1 import Xbe,_Code,_trace
from research_mp_sandbox_update_functions import NEW_DEFAULT,NEW_PIN
from generate_physics_live_support_tu15 import generate,sha

ENTRIES=(0x32cbc0,0x331e10,0x331abd,0x331b22,0x331a65,0x331b08,
    0x331d31,0x331d83,0x331c2c,0x332e2b,0x332e58,0x333482,0x333349,
    0x331c8a,0x331b83,0x332e85,0x332dff,0x332e15,0x3333c8,0x333b30,
    0x331b60,0x3337ca,0x333aba,0x332ca7,0x333898,0x33376f,0x33379d,
    0x333711,0x332c13,0x332bf8,0x332b86,0x332c2c,0x3336f0,0x332b07,0x332b39)
CHARACTER_ENTRIES = {0x32b98d: 'lowercase', 0x32f05c: 'classify'}

CRT_INCLUDE='#include "halo2/source_crt_float_tu15.hpp"\n'
REGISTRATION_PINS={
    # The checked-in older lowering selects identity-mapped TU1.5 operands.
    'bf8d37c47bc71e6a96fcf45eb502cc1883295bbc95f4f6a71157fd103a4312b8',
    # Current generation emits those operands directly.
    '6fe4cfa57c0fc4581202ad0889b1267ae48e0d18bb377636b7782decd409bdef',
}
NATIVE_REGISTRATION='''static void run_32cbc0(WorldState &s) {
    native_tu15_crt_float::register_formatters(s.memory, s.observe, s.services.instruction, s.gp[0], s.gp[4]);
}
'''

FORMATTER_BINDINGS={
    '331a65': (
        '8c06911e3a60478e4cec5de078eae8f005ea93ce080e3ce064e99ceae4f651f3',
        'ensure_decimal_point(s, [](auto &v, auto target, auto site) { dispatch(v, target, site, false); })'),
    '331abd': (
        'b72b20df10b09f2d3a34ed45969078b1902560d73922449189eb8a7ba57ab7a1',
        'trim_fraction(s)'),
    '331b08': (
        'ae2e2ace1af1abe7708cb59696cc146f8fb983ce7f5253b9c84d2b0dc293435c',
        'nonnegative_float(s, native_read64)'),
    '331b22': (
        'b27bfa0e53504ba02a14b88d6ba1dcd8935f6a6363d7278f1848a1bcb68770f7',
        'parse_float_result(s, run_332e2b, run_332e58)'),
    '331e10': (
        '1ef353b15661f2ce5a880db705d9ae2c062cc8efbb7aff270f863fa5d279751c',
        'format_float(s, run_331c2c, run_331d31, run_331d83)'),
    '332dff': (
        '2fd454d998a89e0986005a73cb6b0b963b720c5b69646d91158c197fc34fa2b8',
        'convert_float_width<native_tu15_crt_float::FloatWidth::binary64>(s, run_332ca7)'),
    '332e15': (
        '9e45f90f6e9a9912629b9a3b73d8918e92afb4ff53d4ca45ea0aa74874b4822e',
        'convert_float_width<native_tu15_crt_float::FloatWidth::binary32>(s, run_332ca7)'),
}

PARSE_SETUP_BINDINGS = {
    '332e2b': (
        '4426a48b6bc91dfec5f9010e5b6e3f66261626fac38b63dc6c82a052853c0db7',
        'parse_then_convert<native_tu15_crt_float::FloatWidth::binary64>(s, run_332e85, run_332dff)'),
    '332e58': (
        '4297dee669fa7350ea281a6146365d85c042252490da3d13275f734cf778013a',
        'parse_then_convert<native_tu15_crt_float::FloatWidth::binary32>(s, run_332e85, run_332e15)'),
}

MANTISSA_BINDINGS = {
    '332b07': ('7141d3a0f8c98ad52630de6d8d7b75b8fe62a56210480a19b0ed19bdc6c0abd5', 'discarded_bits_are_zero(s)'),
    '332b39': ('420a796ece1e6170e16424d3c1d803c8d59a48867d1092eced6c67de36203e92', 'increment_mantissa_bit(s)'),
    '332b86': ('8aecf4379ee7014d0d9234fb70b6a8227409d9fac1e398c5420873629f61f76f', 'round_mantissa(s)'),
    '332bf8': ('8aca29a6017a6974616e9d5b2947c6965e718309b44d23bda8a08d939a013da4', 'copy_mantissa(s)'),
    '332c13': ('088c2487e611b0737c812ce7f0858d6fe73c577139151fbcb6be60b11f0459c6', 'mantissa_is_zero(s)'),
    '332c2c': ('bb54c7b8079c47153cbca0cf877ab63cd1dd5245428c6640f372e18a3a0e781c', 'shift_mantissa_right(s)'),
    '332ca7': ('8d0634099cee25b4be3864156d79afec6c5ec78e23d59ba4d01593b07ae51c22', 'encode_binary_float(s)'),
    '3336f0': ('693e3efcf4dacf9da45c91d9fc1e69358bfecd23cfb43e4aa4cf9db459aaac07', 'add_word_with_carry(s)'),
}

DECIMAL_BINDINGS = {
    '333711': ('6f5e65520b5b56750dccf7a653da48e66f56c10b54d2c5b8667dc2fa528111a4', 'add_significands(s)'),
    '33376f': ('968122ca0d70d205bdd1e9f3af35d35f253ab9095b40a5171a45d07b1dea4f6a', 'shift_significand_left(s)'),
    '33379d': ('4fd14749c385123285659ce6122d581ecee25fa379eb5eab813cec95d7c5c049', 'shift_significand_right(s)'),
    '3337ca': ('0512d88f024f6dcb9cf15775143708f13b095cb2e4855e8802cb8a19d2997d26', 'digits_to_extended(s)'),
    '333898': ('c349223451fa7350719bcf46b98369732c14ec1ea9c6f77f3feb4449fcd396d0', 'multiply_extended(s)'),
    '333aba': ('21f7d8354976a36af914e542d84a04a1e9feaffaed540c702c31f6c7ed7f4be1', 'scale_power_of_ten(s)'),
}

SCANNER_BINDINGS = {
    '332e85': (
        '0c50442b62a97807a0f7795c382f0915f145a8ff834a7dcc4e4601bfe16473a6',
        'scan_decimal(s, [](auto &v, auto target, auto site) { dispatch(v, target, site, false); }, '
        '[](const auto &v, auto target) { return canonical_branch(target, v.image); })'),
}

DIGIT_OUTPUT_BINDINGS = {
    '3333c8': (
        '0b31a2225924c09114b7a3d0848fbf3997a6416cd7e51667738e4d224d90e267', 'unpack_binary64(s)'),
    '333b30': (
        '22a41afe263f425a14610379c46801ff5ec55308a4e0aba141dec5056f2abeae', 'print_extended_digits(s)'),
    '333482': (
        '56ec366539f0a2d8da289f49effe7f7d7241211642283c4a1166f4c4e1249c86', 'print_binary64_digits(s)'),
}

CRT_REQUIRED_OWNER = '[](auto &v, auto target, auto site) { dispatch(v, target, site, false); }'
TEXT_OUTPUT_BINDINGS = {
    entry: (pin, f'{implementation}(s, {CRT_REQUIRED_OWNER})')
    for entry, pin, implementation in (
        ('331b60', '540a8e9d70e60dd521de0fe0480c74753ae03f38aea465e4573b53909917d15b', 'shift_string'),
        ('333349', 'd4727251a21ecc3083100a15cb8702f407c7e6b44ff1c23270f142e643a7a3b1', 'copy_rounded_digits'),
        ('331b83', '3e2f5c6fc32978021903944dd1851a70fa7915f53e2fbea98efca356d51dd86c', 'insert_scientific_punctuation'),
        ('331c8a', '985f980bd6f9ccb4491c6bcca66dafcb51ffd6d92c4a2bde3b3666db14ee7688', 'insert_fixed_punctuation'),
        ('331c2c', 'ec636c414079b9aed5b969e3107f78553ebb8884e726a87d8ec3f10545960579', 'print_scientific'),
        ('331d31', '7dcc69d062a40c223a8c6b02a71119b0c738e5c8fef22a92b8fd307d9a026d53', 'print_fixed'),
        ('331d83', 'fc73f30fef7d9c2f3ee644e67595f6fd9b0acf49150c6c209a4bf43413636272', 'print_general'),
    )
}

def lowering_body(source, entry):
    bodies=re.findall(rf'^static void run_{entry}\(WorldState &s\) \{{.*?^\}}\n',source,re.M|re.S)
    if len(bodies)!=1:
        raise ValueError(f'Unexpected TU1.5 CRT owner {entry}')
    return bodies[0]

def identity_operands(source, body):
    selection=r'selected\(0x([\da-f]+)u,s\.image\)'
    operands=re.findall(selection,body)
    if operands:
        selector=re.search(r'^std::uint32_t selected\([^\n]+$',source,re.M)
        if not selector:
            raise ValueError('Missing TU1.5 CRT operand selector')
        for operand in set(operands):
            cases=re.findall(r'case 0x'+operand+r'u:return 0x([\da-f]+)u;',selector[0])
            if cases!=[operand]:
                raise ValueError('CRT native binding requires identity-mapped operands')
    return re.sub(selection,r'0x\1u',body)

def install_native_registration(source):
    body=lowering_body(source,'32cbc0')
    if hashlib.sha256(body.encode()).hexdigest() not in REGISTRATION_PINS:
        raise ValueError('Unexpected TU1.5 CRT formatter registration body')
    identity_operands(source,body)
    if source.count(CRT_INCLUDE)!=1:
        raise ValueError('Unexpected TU1.5 CRT formatter include')
    source=source.replace(CRT_INCLUDE,CRT_INCLUDE+'#include "platform/native_tu15_crt_float_registration.hpp"\n',1)
    return source.replace(body,NATIVE_REGISTRATION,1)

def install_entries(source, bindings):
    for entry, (pin, implementation) in bindings.items():
        body=lowering_body(source,entry)
        if hashlib.sha256(identity_operands(source,body).encode()).hexdigest()!=pin:
            raise ValueError(f'Unexpected TU1.5 CRT formatter body {entry}')
        replacement=(f'static void run_{entry}(WorldState &s) {{\n'
                     f'    native_tu15_crt_float::{implementation};\n}}\n')
        source=source.replace(body,replacement,1)
    return source

def install_with_header(source, bindings, header):
    if source.count(CRT_INCLUDE) != 1:
        raise ValueError('Unexpected TU1.5 CRT formatter include')
    source = install_entries(source, bindings)
    return source.replace(CRT_INCLUDE, CRT_INCLUDE + f'#include "platform/{header}"\n', 1)

def install_native_formatters(source):
    return install_with_header(source, FORMATTER_BINDINGS | PARSE_SETUP_BINDINGS,
                               'native_tu15_crt_float_formatters.hpp')

def install_native_mantissa(source):
    return install_with_header(source, MANTISSA_BINDINGS, 'native_tu15_crt_float_mantissa.hpp')

def install_native_decimal(source):
    return install_with_header(source, DECIMAL_BINDINGS, 'native_tu15_crt_float_decimal.hpp')

def install_native_character_dispatch(source):
    entry_switch = '        switch(entry) {\n'
    ownership_switch = 'bool source_crt_float_tu15_owns_entry(std::uint32_t p) {switch(p){'
    if any(source.count(marker) != 1 for marker in (CRT_INCLUDE, entry_switch, ownership_switch)):
        raise ValueError('Unexpected TU1.5 CRT entry dispatcher')
    # Keep the required-owner callback in the float routines. The world
    # dispatcher resolves the callback to these public character entries.
    calls = ''.join(f'case 0x{entry:x}u:native_tu15_crt_character::{function}(s);break;\n'
                    for entry, function in CHARACTER_ENTRIES.items())
    owners = ''.join(f'case 0x{entry:x}u:' for entry in CHARACTER_ENTRIES)
    source = source.replace(entry_switch, entry_switch + calls, 1)
    source = source.replace(ownership_switch, ownership_switch + owners, 1)
    return source.replace(CRT_INCLUDE, CRT_INCLUDE + '#include "platform/native_tu15_crt_character.hpp"\n', 1)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--output',type=Path,default=Path('src/platform/source_crt_float_tu15_generated.cpp'))
    p.add_argument('--directory',type=Path,required=True)
    p.add_argument('--translated-registration',action='store_true',
        help='keep the translated startup registration in an offline comparison source')
    p.add_argument('--reference',action='store_true',help='emit the translated comparison source')
    p.add_argument('--character-reference', action='store_true',
        help='emit the original classification and lowercase routines for offline comparisons')
    a=p.parse_args();assert sha(NEW_DEFAULT)==NEW_PIN
    image=Xbe(NEW_DEFAULT);code=_Code(image,'.text')
    assert code.at(0x32cbf8).bytes.hex()=='e8c3ffffff'
    sites,instructions,addresses,routines={},{},{},[]
    entries = CHARACTER_ENTRIES if a.character_reference else ENTRIES
    for entry in entries:
        body=_trace(code,entry,set(entries));assert body.code
        assert all(width in (1,4)for _,width,_ in body.tables)
        sites[f'{entry:08x}']=sorted(body.code)
        a.directory.mkdir(parents=True,exist_ok=True)
        (a.directory/f'{entry:08x}.asm').write_text(''.join(
            f'{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n'
            for pc in sorted(body.code)))
        routines.append(dict(entry=entry,tables=[dict(disc=q,count=n)for q,w,n in body.tables if w==4],
            byte_tables=[dict(address=q,width=w,count=n,raw_hex=image.read(q,w*n).hex())for q,w,n in body.tables if w==1]))
        for pc in sorted(body.code):
            i=code.at(pc);assert image.read(pc,i.size)==bytes(i.bytes)
            instructions[f'{pc:08x}']=pc;addresses[pc]=pc;addresses[pc+i.size]=pc+i.size
            for op in i.operands:
                if op.type==2:addresses[op.imm&0xffffffff]=op.imm&0xffffffff
                elif op.type==3:addresses[op.mem.disp&0xffffffff]=op.mem.disp&0xffffffff
    paired=dict(image='English TU1.5',original_sha256=NEW_PIN,entries={f'{q:08x}':q for q in entries},
        body_sites=sites,instruction_map=instructions,address_map={f'{q:08x}':v for q,v in addresses.items()},routines=routines)
    a.directory.mkdir(parents=True,exist_ok=True);correspondence=a.directory/'bodies.json'
    correspondence.write_text(json.dumps(paired,indent=2,sort_keys=True)+'\n')
    generate(SimpleNamespace(output=a.output,manifest=a.directory/'generation.json',correspondence=correspondence,
        additional_entries=Path(__file__)),paired)
    source=a.output.read_text().replace('tools/generate_physics_live_support_tu15.py','tools/generate_crt_float_tu15.py')
    source=source.replace('halo2/physics_live_support_tu15.hpp','halo2/source_crt_float_tu15.hpp')
    source=source.replace('source_run_physics_live_support_tu15','source_run_crt_float_tu15')
    source=source.replace('source_physics_live_support_tu15_owns_entry','source_crt_float_tu15_owns_entry')
    if not a.reference and not a.character_reference:
        if not a.translated_registration:
            source=install_native_registration(source)
        source=install_native_formatters(source)
        source=install_native_mantissa(source)
        source=install_native_decimal(source)
        source=install_with_header(source, SCANNER_BINDINGS, 'native_tu15_crt_float_scan.hpp')
        source=install_with_header(source, DIGIT_OUTPUT_BINDINGS, 'native_tu15_crt_float_print.hpp')
        source=install_with_header(source, TEXT_OUTPUT_BINDINGS, 'native_tu15_crt_float_text.hpp')
        source=install_native_character_dispatch(source)
    temporary=a.output.with_name(a.output.name+'.tmp');temporary.write_text(source);os.replace(temporary,a.output)
    report=json.loads((a.directory/'generation.json').read_text());report['generated_cpp_sha256']=sha(a.output)
    (a.directory/'generation.json').write_text(json.dumps(report,indent=2,sort_keys=True)+'\n')
if __name__=='__main__':main()
