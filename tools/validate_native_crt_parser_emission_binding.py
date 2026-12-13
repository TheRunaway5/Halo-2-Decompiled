#!/usr/bin/env python3
"""Check the installed CRT parser stages and their production partitions."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys

from generate_physics_live_support_tu15 import complete_body
from instrument_native_execution import instrument
from native_crt_parser_emission_replacements import (BODY_PINS, CHARACTER, CHILDREN, COUNT_PINS, FRAME_HANDLERS,
    DIVIDER, FLOAT_CALLS, FLOAT_PINS, FRAME_PINS, GRAMMAR_HANDLERS, GRAMMAR_PINS, INTEGER_PINS, SLICE_PINS,
    CONVERSION_EXITS, CONVERSION_PINS, RADIX_ENTRIES, RADIX_PINS, TEXT_ENTRIES, TEXT_PINS, install)
from native_model_marker_lookup_replacements import function
from oracle_smg_firing_1_1 import Xbe, _Code, _trace
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN
from split_native_translation_unit import split
from validate_native_crt_formatter_output import COUNTS, ENTRIES, PROVIDER, compare, original_bounded
from validate_native_crt_parser_emission import BUFFER, DRIVER, HEADER, INPUT, RETURN, STREAM
from validate_native_tu15_crt_divide import ABI_KEYS, fixture


ROOT_ENTRY, ENTRY, CLEANUP, RESUME = 0x32d258, 0x32d8a8, 0x32d997, 0x32d9aa
FRAME_OPEN_END, FRAME_CLOSE_END = 0x32d2cc, 0x32d9bf
GRAMMAR_END = 0x32d483
COUNT_ENTRY, COUNT_END = 0x32d7a6, 0x32d7d0
INTEGER_NORMALIZE, INTEGER_END = 0x32d7f8, 0x32d8a5
FLOAT_START, FLOAT_BASIC, FLOAT_HEAD_END, FLOAT_TAIL, FLOAT_END = 0x32d509,0x32d513,0x32d536,0x32d623,0x32d6d9
FRAME_HEADER = 'src/physics/runtime/native_tu15_crt_parser_frame.hpp'
GRAMMAR_HEADER = 'src/physics/runtime/native_tu15_crt_parser_grammar.hpp'
COUNT_HEADER = 'src/physics/runtime/native_tu15_crt_parser_count.hpp'
INTEGER_HEADER = 'src/physics/runtime/native_tu15_crt_parser_integer.hpp'
FLOAT_HEADER = 'src/physics/runtime/native_tu15_crt_parser_float.hpp'
TEXT_HEADER = 'src/physics/runtime/native_tu15_crt_parser_text_finalize.hpp'
RADIX_HEADER = 'src/physics/runtime/native_tu15_crt_parser_radix.hpp'
CONVERSION_HEADER = 'src/physics/runtime/native_tu15_crt_parser_conversion.hpp'
PARSER_HEADER = 'src/physics/runtime/native_tu15_crt_formatter_parser.hpp'
PUBLIC_ALLOCATOR_HEADER = 'src/physics/runtime/native_tu15_allocator_owner_dispatch.hpp'
PUBLIC_ALLOCATOR_OWNERS = tuple('src/physics/native_tu15_'+name+'.cpp' for name in
    ('array_allocator','physical_epoch','main_heap_allocate','main_heap_release'))
CALLBACK = re.compile(r'\binstruction(?:_literal)?\(0x([a-f0-9]+)u\)')
INCOMING = {(0x32d4b7, ENTRY), (0x32d57f, ENTRY), (0x32d5cc, ENTRY), (0x32d710, ENTRY),
            (0x32d7cb, CLEANUP), (0x32d88e, ENTRY), (0x32d899, ENTRY), (0x32d8a5, ENTRY)}
OUTGOING = {(0x32d99b, RESUME), (0x32d9a9, RESUME)}
CALLS = [(0x32d8f7, 0x32d1fd), (0x32d90b, 0x32d221), (0x32d922, 0x32d1fd), (0x32d94c, 0x3305b9),
         (0x32d963, 0x32d221), (0x32d97a, 0x32d221), (0x32d98f, 0x32d1fd), (0x32d9a0, 0x32ed91)]


def is_frame(pc):
    return ROOT_ENTRY <= pc < FRAME_OPEN_END or RESUME <= pc < FRAME_CLOSE_END


def is_grammar(pc):
    return FRAME_OPEN_END <= pc < GRAMMAR_END


def is_count(pc):
    return COUNT_ENTRY <= pc < COUNT_END


def is_integer(pc):
    return COUNT_END <= pc < INTEGER_END


def is_float(pc):
    return FLOAT_START <= pc < FLOAT_HEAD_END or FLOAT_TAIL <= pc < FLOAT_END


def is_text(pc):
    return 0x32d5b3 <= pc < FLOAT_TAIL or FLOAT_END <= pc < 0x32d6e0 or pc == INTEGER_END


def is_radix(pc):
    return 0x32d585 <= pc < 0x32d5b3 or 0x32d760 <= pc < COUNT_ENTRY


def is_conversion(pc):
    return GRAMMAR_END <= pc < FLOAT_START or FLOAT_HEAD_END <= pc < 0x32d585 or 0x32d6e0 <= pc < 0x32d760


def sha(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def run(command, timeout=240):
    result = subprocess.run(command, text=True, capture_output=True, timeout=timeout)
    if result.returncode:
        print(result.stderr[-5000:], file=sys.stderr)
        result.check_returncode()
    return result.stdout


def cfg():
    assert sha(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    code = _Code(image, '.text')
    sites = set(complete_body(code, ROOT_ENTRY).code)
    assert len(sites) == 607
    inside = {p for p in sites if ENTRY <= p < RESUME}
    frame = {p for p in sites if is_frame(p)}
    grammar = {p for p in sites if is_grammar(p)}
    count = {p for p in sites if is_count(p)}
    integer = {p for p in sites if is_integer(p)}
    floating = {p for p in sites if is_float(p)}
    text = {p for p in sites if is_text(p)}
    radix = {p for p in sites if is_radix(p)}
    conversion = {p for p in sites if is_conversion(p)}
    stages = (inside,frame,grammar,count,integer,floating,text,radix,conversion)
    assert tuple(map(len,stages)) == (92,48,129,12,85,75,36,27,103)
    assert sum(map(len,stages)) == len(sites) and set.union(*stages) == sites
    incoming, outgoing, calls = set(), set(), []
    frame_incoming = set()
    grammar_outgoing, grammar_calls = set(), []
    count_incoming, count_outgoing = set(), set()
    integer_incoming, integer_outgoing, integer_calls = set(), set(), []
    float_incoming, float_outgoing, float_calls = set(), set(), []
    text_incoming, text_outgoing = set(), set()
    radix_incoming, radix_outgoing = set(), set()
    conversion_incoming, conversion_outgoing, conversion_calls = set(), set(), []
    for pc in sorted(sites):
        ins = code.at(pc)
        targets = []
        if ins.mnemonic not in ('jmp', 'ret'):
            targets.append(pc+ins.size)
        if ins.mnemonic.startswith('j') and ins.operands[0].type == 2:
            targets.append(ins.operands[0].imm)
        if ins.mnemonic == 'call' and pc in inside:
            assert ins.operands[0].type == 2
            calls.append((pc, ins.operands[0].imm))
        if ins.mnemonic == 'call' and pc in grammar:
            assert ins.operands[0].type == 2
            grammar_calls.append((pc, ins.operands[0].imm))
        assert ins.mnemonic != 'call' or pc not in count
        assert ins.mnemonic != 'call' or pc not in text
        assert ins.mnemonic != 'call' or pc not in radix
        if ins.mnemonic == 'call' and pc in integer:
            assert ins.operands[0].type == 2
            integer_calls.append((pc,ins.operands[0].imm))
        if ins.mnemonic == 'call' and pc in floating:
            target=ins.operands[0]
            float_calls.append((pc,target.imm if target.type==2 else target.mem.disp))
        if ins.mnemonic == 'call' and pc in conversion:
            assert ins.operands[0].type == 2
            conversion_calls.append((pc,ins.operands[0].imm))
        for target in targets:
            if pc not in inside and target in inside:
                incoming.add((pc,target))
            if pc in inside and target not in inside:
                outgoing.add((pc,target))
            if pc not in frame and target in frame:
                frame_incoming.add(target)
            assert pc not in frame or target in frame
            assert pc in grammar or target not in grammar
            if pc in grammar and target not in grammar:
                grammar_outgoing.add(target)
            if pc not in count and target in count:
                count_incoming.add((pc,target))
            if pc in count and target not in count:
                count_outgoing.add((pc,target))
            if pc not in integer and target in integer:
                integer_incoming.add((pc,target))
            if pc in integer and target not in integer:
                integer_outgoing.add((pc,target))
            if pc not in floating and target in floating:
                float_incoming.add((pc,target))
            if pc in floating and target not in floating:
                float_outgoing.add((pc,target))
            if pc not in text and target in text:
                text_incoming.add(target)
            if pc in text and target not in text:
                text_outgoing.add(target)
            if pc not in radix and target in radix:
                radix_incoming.add(target)
            if pc in radix and target not in radix:
                radix_outgoing.add(target)
            if pc not in conversion and target in conversion:
                conversion_incoming.add(target)
            if pc in conversion and target not in conversion:
                conversion_outgoing.add(target)
    table = struct.unpack('<8I', image.read(FRAME_CLOSE_END,32))
    assert frame_incoming == {RESUME}
    assert table == tuple(int(handler,16) for handler in FRAME_HANDLERS)
    assert not (inside | frame).intersection(table)
    assert set(table).intersection(grammar) == {int(handler,16) for handler in GRAMMAR_HANDLERS}
    assert grammar_outgoing == {RESUME}
    assert grammar_calls == [(0x32d466,0x32d1ca),(0x32d479,0x32d1ca)]
    assert count_incoming == {(0x32d6ec,COUNT_ENTRY)} and count_outgoing == {(0x32d7cb,CLEANUP)}
    assert not count.intersection(table)
    assert integer_incoming == {(0x32d59a,COUNT_END),(0x32d5ae,INTEGER_NORMALIZE)}
    assert integer_outgoing == {(0x32d88e,ENTRY),(0x32d899,ENTRY),(0x32d8a4,INTEGER_END)}
    assert integer_calls == [(0x32d862,int(DIVIDER,16))] and not integer.intersection(table)
    assert float_incoming == {(0x32d492,FLOAT_BASIC),(0x32d4ae,FLOAT_START),(0x32d4b2,FLOAT_START)}
    assert float_outgoing == {(0x32d6d7,FLOAT_END)} and not floating.intersection(table)
    assert float_calls==list(zip((0x32d653,0x32d68d,0x32d6a8,0x32d6b9),map(lambda n:int(n,16),FLOAT_CALLS),strict=True))
    assert text_incoming == {int(label[1:],16) for label in TEXT_ENTRIES}
    assert text_outgoing == {ENTRY} and not text.intersection(table)
    assert radix_incoming == {int(label[1:],16) for label in RADIX_ENTRIES if label!='L32d590'}
    assert radix_outgoing == {COUNT_END,INTEGER_NORMALIZE} and not radix.intersection(table)
    assert not conversion_incoming and conversion.intersection(table) == {GRAMMAR_END}
    assert conversion_outgoing == {int(label[1:],16) for label in CONVERSION_EXITS}
    assert conversion_calls == [(0x32d55d,0x3305b9)]
    assert incoming == INCOMING and outgoing == OUTGOING and calls == CALLS
    return image,code,sites,dict(image_sha256=NEW_PIN, incoming=[list(map(hex,e)) for e in sorted(incoming)],
        outgoing=[list(map(hex,e)) for e in sorted(outgoing)], direct_calls=[list(map(hex,e)) for e in calls],
        indirect_state_destinations=list(map(hex,table)), frame_callable_entry=hex(ROOT_ENTRY),
        frame_incoming_from_parser=list(map(hex,sorted(frame_incoming))), frame_sites=len(frame),
        grammar_sites=len(grammar), grammar_exit=hex(RESUME), grammar_direct_calls=[list(map(hex,e)) for e in grammar_calls],
        count_sites=len(count), count_incoming=[list(map(hex,e)) for e in sorted(count_incoming)],
        count_outgoing=[list(map(hex,e)) for e in sorted(count_outgoing)],
        integer_sites=len(integer),integer_incoming=[list(map(hex,e)) for e in sorted(integer_incoming)],
        integer_outgoing=[list(map(hex,e)) for e in sorted(integer_outgoing)],integer_call=list(map(hex,integer_calls[0])),
        float_sites=len(floating), float_incoming=[list(map(hex,e)) for e in sorted(float_incoming)],
        float_outgoing=[list(map(hex,e)) for e in sorted(float_outgoing)], float_calls=[list(map(hex,e)) for e in float_calls],
        text_sites=len(text), text_incoming=list(map(hex,sorted(text_incoming))), text_outgoing=list(map(hex,sorted(text_outgoing))),
        radix_sites=len(radix),radix_incoming=list(map(hex,sorted(radix_incoming))),radix_outgoing=list(map(hex,sorted(radix_outgoing))),
        conversion_sites=len(conversion),conversion_table_entry=hex(GRAMMAR_END),
        conversion_outgoing=list(map(hex,sorted(conversion_outgoing))),conversion_calls=[list(map(hex,e)) for e in conversion_calls])


def extract_owner(output, literal):
    # Copy the actual production compiler input bodies unchanged. Only the
    # separate file-service and float/allocator owners are absent from this
    # fixture. Any route to them fails closed.
    prefix = 'prepared' if literal else 'raw'
    children = ('32d0b1','332274','3305e4','330ac1','331900', '32d1ca', *CHILDREN, '3322a0','32d258')
    values = ['using namespace halo2;', 'using namespace halo2::physics_world_runtime_detail;',
              'using frame_misc_harness::sign_extend;']
    values.extend(function(output, name) for name in ('selected','canonical_branch'))
    values.extend(f'static void run_{entry}(WorldState&);' for entry in children)
    values.append('''static void dispatch(WorldState &owner, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target == 0x32ed91u) { run_32ed91(owner); return; }
    owner.required(site,target,tail);
}''')
    values.extend(function(output, f'run_{entry}') for entry in children)
    return 'namespace bound_parser_'+prefix+' {\n'+'\n'.join(values)+'\n}\n'


def extract_public_owner(output, literal):
    prefix = 'prepared' if literal else 'raw'
    children = ('32d0b1','332274','3305e4','330ac1','331900','32d1ca',*CHILDREN,'3322a0','32d258','32ba80')
    entries = set(children)
    admitted = {'32d258','32ba80'}
    public = function(output,'source_run_physics_live_support_tu15')
    public_pattern = r'^case 0x([0-9a-f]+)u:run_\1\(s\);break;\n'
    assert all(public.count(f'case 0x{entry}u:run_{entry}(s);break;')==1 for entry in admitted)
    public = re.sub(public_pattern,lambda m:m[0] if m[1] in admitted else '',public,flags=re.M)
    assert set(re.findall(r'\brun_([0-9a-f]+)\(s\);',public))==admitted
    dispatch = function(output,'dispatch')
    route_pattern = r'case 0x([0-9a-f]+)u:run_\1\(s\);return;'
    assert all(len(re.findall(f'case 0x{entry}u:run_{entry}\\(s\\);return;',dispatch))==1 for entry in children)
    dispatch = re.sub(route_pattern,lambda m:m[0] if m[1] in entries else '',dispatch)
    # The provider admits unrelated private call sites before its switch.
    # They cannot overlap the formatter's exact call instruction addresses.
    route_start = dispatch.index('switch(target){')
    private_routes = dispatch[dispatch.index('{')+1:route_start]
    assert set(re.findall(r'site==0x([0-9a-f]+)u',private_routes)).isdisjoint(
        {f'{site:x}' for site in (0x32d653,0x32d68d,0x32d6a8,0x32d6b9)})
    dispatch = dispatch[:dispatch.index('{')+1]+dispatch[route_start:]
    state_begin = output.index('struct LiveState : physics_world_runtime_detail::WorldState {')
    state_end = output.index('using WorldState=LiveState;',state_begin)+len('using WorldState=LiveState;')
    state = output[state_begin:state_end]
    values = ['using namespace halo2;', 'using namespace halo2::physics_world_runtime_detail;',
              'using frame_misc_harness::sign_extend;', state]
    values.extend(function(output,name) for name in ('selected','canonical_branch'))
    values.extend(f'static void run_{entry}(WorldState&);' for entry in children)
    values.append(dispatch)
    values.extend(function(output,f'run_{entry}') for entry in children)
    values.append(public)
    return 'namespace bound_parser_'+prefix+' {\n'+'\n'.join(values)+'\n}\n'


def prepare(canonical, directory, literal, compiler, public_fixture):
    directory.mkdir()
    alias = directory/PROVIDER.name
    command = [sys.executable,'-B','tools/specialize_native_operands.py','--source',PROVIDER,'--output',alias,
               '--bind-live-support-native-entries']
    if not literal:
        command.append('--without-operand-specialization')
    run(command, timeout=900)
    text = alias.read_text()
    receipt = json.loads(alias.with_suffix('.operands.json').read_text())
    entry = receipt['native_live_support_entries']['32d258']
    assert entry['replaced_instruction_sites'] == 92 and entry['literal_callbacks'] == literal
    assert entry['original_body_sha256'] == BODY_PINS[0] and entry['replaced_range_sha256'] == SLICE_PINS[literal]
    assert entry['frame']['replaced_instruction_sites'] == 48 and entry['replaced_total_instruction_sites'] == 607
    assert entry['frame']['replaced_range_sha256'] == list(FRAME_PINS[literal])
    assert entry['frame']['continuations'] == list(FRAME_HANDLERS)
    assert entry['grammar']['replaced_instruction_sites'] == 129
    assert entry['grammar']['replaced_range_sha256'] == GRAMMAR_PINS[literal]
    assert entry['grammar']['entries'] == list(GRAMMAR_HANDLERS) and entry['grammar']['direct_child'] == CHARACTER
    assert entry['count']['replaced_instruction_sites'] == 12 and entry['count']['replaced_range_sha256'] == COUNT_PINS[literal]
    assert entry['count']['entries'] == ['32d7a6'] and entry['count']['continuation'] == '32d997'
    assert entry['integer']['replaced_instruction_sites'] == 85 and entry['integer']['replaced_range_sha256'] == INTEGER_PINS[literal]
    assert entry['integer']['entries'] == ['32d7d0','32d7f8'] and entry['integer']['continuations'] == ['32d8a5','32d8a8']
    assert entry['integer']['direct_child'] == DIVIDER
    assert entry['floating']['replaced_instruction_sites']==75 and entry['floating']['replaced_range_sha256']==list(FLOAT_PINS[literal])
    assert entry['floating']['dispatch_operands']==list(FLOAT_CALLS) and entry['floating']['continuation']=='32d6d9'
    assert entry['text']['replaced_instruction_sites']==36 and entry['text']['replaced_range_sha256']==list(TEXT_PINS[literal])
    assert entry['text']['entries']==[label[1:] for label in TEXT_ENTRIES] and entry['text']['continuation']=='32d8a8'
    assert entry['radix']['replaced_instruction_sites']==27 and entry['radix']['replaced_range_sha256']==list(RADIX_PINS[literal])
    assert entry['radix']['entries']==[label[1:] for label in RADIX_ENTRIES if label!='L32d590']
    assert entry['radix']['continuations']==['32d7d0','32d7f8']
    assert entry['conversion']['replaced_instruction_sites']==103
    assert entry['conversion']['entries']==['32d483'] and entry['conversion']['direct_child']=='3305b9'
    assert entry['conversion']['continuations']==[label[1:] for label in CONVERSION_EXITS]
    assert entry['conversion']['replaced_range_sha256']==CONVERSION_PINS[literal]
    assert '32d258' not in receipt.get('native_partial_frame_owners',{})
    original, final = (function(layer,'run_32d258') for layer in (canonical,text))
    callbacks = lambda value: [int(v,16) for v in CALLBACK.findall(value)]
    assert len(callbacks(original)) == 607
    assert not callbacks(final)
    assert final.count('run_formatter_parser<' + ('true' if literal else 'false') + '>') == 1
    assert final.count('s, run_32d1ca, run_32d1fd, run_32d221, run_3305b9, run_32ed91, run_3322a0') == 1
    assert final.count('dispatch(owner, target, site, false);') == 1

    for old, new in (('goto L32d8a8;', 'goto L32d8b2;'), ('goto L32d9aa;', 'goto L32d9b7;'),
                     ('goto L32d7a6;', 'goto L32d7b4;'), ('goto L32d7d0;', 'goto L32d7d4;'),
                     ('goto L32d509;', 'goto L32d510;'), ('goto L32d5b3;', 'goto L32d5b6;'),
                     ('goto L32d585;', 'goto L32d593;')):
        malformed = canonical.replace(original,original.replace(old,new,1),1)
        try:
            install(malformed,text,literal=literal,native_entries=receipt['native_live_support_entries'])
        except ValueError:
            pass
        else:
            raise AssertionError('Unproved parser-side branch was admitted')

    # Account for the actual paired parser bodies. Unrelated newly generated
    # wrappers would require replaying the whole unit's operand preparation.
    _, accounting = instrument(final,original,str(PROVIDER.relative_to(Path.cwd())))
    owner, = [r for r in accounting['functions'] if r['symbol']=='32d258']
    assert owner['literal_sites'] == 0 and not owner['dynamic_instruction_forwarders']
    assert owner['source_body_semantics']=='retained_generated_body_sites'

    partition_dir = directory/'partition'
    manifest = split(alias,partition_dir,32)
    parser, = [r for r in manifest['entries'] if r['entry']=='run_32d258']
    partition = partition_dir/f"body_{parser['chunk']:03}.cpp"
    compile = [compiler,'-std=c++20','-O2','-fno-fast-math','-ffp-contract=off','-frounding-math',
               '-Iinclude','-Isrc','-c',partition,'-o',directory/'parser.o']
    run(compile,timeout=420)
    extract = extract_public_owner if public_fixture else extract_owner
    return extract(text,literal),dict(entry=entry, literal_sites=owner['literal_sites'],
        alias_sha256=sha(alias), compiled_partition=partition.name, object_sha256=sha(directory/'parser.o'),
        canonical_parser_body_sha256=owner['canonical_body_sha256'], parser_retained=False,
        direct_native_children=[CHARACTER,DIVIDER,*CHILDREN],
        compile_command=list(map(str,compile)))


def linked_transition(binary, directory, image,code,sites,public_fixture):
    from validate_native_crt_parser_float import child_instructions, rows as float_rows
    from oracle_sandbox_first_person_hardware_tu15 import execute
    from validate_native_tu15_crt_divide import PROFILES

    sp = 0x61218000
    fmt,args,count = 0x61310000,0x61310100,0x61310200
    for entry,n in zip(ENTRIES,COUNTS,strict=True):
        child = _trace(code,entry,set(ENTRIES)|{ROOT_ENTRY}).code
        assert len(child)==n
        sites.update(child)
    sites.update(complete_body(code,0x3305b9).code)
    sites.update(complete_body(code,0x3322a0).code)
    sites.update(complete_body(code,0x32ed91).code)
    sites.update(complete_body(code,0x32a6e4).code)
    sites.update(complete_body(code,0x32a71f).code)
    float_sites,copy_sites=child_instructions('tu15',image,code,0)
    sites.update(float_sites)
    data = ((0x41f7c8,89),(0x32d9bf,32),(0x41f824,22))
    word = lambda value: struct.pack('<I',value & 0xffffffff)
    text = b'abcd\0'
    wide = 0x61310300
    locale = 0x61310400
    layout = [
        (b'',(),32), (b'plain',(0,),32), (b'left %-6s right',(INPUT,),32),
        (b'%6s',(INPUT,),32), (b'%-6s',(INPUT,),32), (b'%4S',(wide,),32),
        (b'%s / %S',(0,0),32), (b'%05d',(17,),32), (b'%#08x',(42,),32),
        (b'abc%n then %hn',(count,count+4),32), (b'%c%% %C',(ord('a'),ord('b')),32),
        (b'%.*s|%*s',(2,INPUT,-7,INPUT),32), (b'before%08d-after',(600,),8),
        (b'%Z and %s',(count+8,INPUT),32),
        (b'%I64d / %I32u',(0xffffffff,0xffffffff,123),48),
        (b'%I! %ld %hu',(123,31),32), (b'abc \x82\xa1 trail',(0,),32),
        (b'%#o / %#.3o',(5,7),32),
        (b'%Z / %wZ / %c / %C',(count+8,count+16,ord('y'),ord('z')),32),
        (b'%Z / %wZ',(0,count+24),32),
        (b'%u / %#X / %p',(31,0x6b,0x12345),64),
        (b'[%.*s][%.*S][%.0s]',(2,INPUT,2,wide,0),32),
    ]
    rows=[]
    for n,(expression,arguments,capacity) in enumerate(layout):
        row=fixture(n,ROOT_ENTRY,0,0)
        row['entry_abi']['gp'][4]=sp
        row['initial_banks']=[dict(address=p,hex=image.read(p,nbytes).hex()) for p,nbytes in data]
        locale_table=bytearray(image.read(0x41fa48,512))
        if 0x82 in expression:
            locale_table[0x82*2+1] |= 0x80
        row['initial_banks'].extend(dict(address=address,hex=value.hex()) for address,value in (
            (sp-0x400, bytes(0x400)+word(RETURN)+word(STREAM)+word(fmt)+word(args)+bytes(16)),
            (STREAM, b''.join(map(word,(BUFFER,capacity,BUFFER,0x42,7,0,0,0)))), (BUFFER,bytes(64)),
            (INPUT,text), (wide,'xyz'.encode('utf-16-le')+bytes(2)), (fmt,expression+b'\0'),
            (args,b''.join(map(word,arguments))+bytes(12)),
            (count,bytes(8)+word(3)+word(INPUT)+word(6)+word(wide)+word(4)+word(0)),
            (0x46e8e0,word(locale)), (locale,locale_table)))
        rows.append(row)
    selected_float_methods = {10:b'%f',11:b'%.2E',13:b'%.4g',14:b'%#.0f',15:b'%.164e'}
    for source in float_rows(PROFILES['tu15'],image):
        expression=selected_float_methods.get(source['id'])
        if expression is None:
            continue
        row=dict(source,id=len(rows),entry=ROOT_ENTRY,exit_entry=RETURN)
        row['entry_abi']=dict(source['entry_abi'],gp=source['entry_abi']['gp'].copy())
        row['entry_abi']['gp'][4]=sp
        row['initial_banks']=[dict(bank) for bank in source['initial_banks'] if bank['address']!=0x46e8e0]
        stack=row['initial_banks'][0]
        initial=bytearray.fromhex(stack['hex'])
        index=sp-stack['address']
        initial[index:index+16]=word(RETURN)+word(STREAM)+word(fmt+0x200)+word(fmt)
        stack['hex']=initial.hex()
        row['initial_banks'].extend(dict(address=p,hex=image.read(p,nbytes).hex()) for p,nbytes in data)
        # The floating argument bank already occupies the usual format
        # address, so these cases use the separate retained format string.
        row['initial_banks'].extend(dict(address=address,hex=value.hex()) for address,value in (
            (STREAM,b''.join(map(word,(BUFFER,256,BUFFER,0x42,7,0,0,0)))),(BUFFER,bytes(256)),
            (fmt+0x200,expression+b'\0'),(0x46e8e0,image.read(0x46e8e0,16))))
        rows.append(row)
    paired = dict(address_map={},entries={f'{ROOT_ENTRY:x}':ROOT_ENTRY},instruction_map={f'{p:x}':p for p in sites})
    reference = execute(dict(image='1.5',cases=rows),paired,directory/'original')
    observed = {p for row in reference['cases'] for p in row['instructions']}
    assert {ROOT_ENTRY,COUNT_ENTRY,ENTRY,CLEANUP,RESUME,0x32d2c5,0x32d446,0x32d466,0x32d479,
            0x32d7ba,0x32d7c2,0x32d9be,COUNT_END,INTEGER_NORMALIZE,INTEGER_END,0x32d862,int(DIVIDER,16)}.issubset(observed)
    assert {int(handler,16) for handler in GRAMMAR_HANDLERS}.issubset(observed)
    float_obligations={FLOAT_START,FLOAT_BASIC,FLOAT_END,0x32d653,0x32d667,0x331e10,0x331a65,0x331abd}
    assert float_obligations.issubset(observed), sorted(map(hex,float_obligations-observed))
    text_obligations={int(label[1:],16) for label in TEXT_ENTRIES}|{0x32d5f5,0x32d603,0x32d617}
    assert text_obligations.issubset(observed), sorted(map(hex,text_obligations-observed))
    radix_obligations={int(label[1:],16) for label in RADIX_ENTRIES}|{0x32d5a5,0x32d77d,0x32d79d}
    assert radix_obligations.issubset(observed), sorted(map(hex,radix_obligations-observed))
    conversion_obligations={GRAMMAR_END,0x32d4f3,0x32d55d,0x32d720,0x32d73a,0x32d747,0x32d759}
    assert conversion_obligations.issubset(observed), sorted(map(hex,conversion_obligations-observed))
    requests=directory/'requests.json'
    requests.write_text(json.dumps(rows,separators=(',',':')))
    actual = json.loads(run([binary,'tu15',requests]))
    for expected,(raw,literal) in zip(reference['cases'],actual,strict=True):
        assert raw==literal,expected['id']
        for key in ABI_KEYS:
            if key != 'x87_tag':
                assert raw[key]==expected['exit'][key],(expected['id'],key,raw[key],expected['exit'][key])
        expected['instructions']=[pc-0x3b70 if pc in copy_sites else pc for pc in expected['instructions']]
        for store in expected['writes']:
            if store['instruction'] in copy_sites:
                store['instruction']-=0x3b70
        for key in ('instructions','writes','final_banks'):
            assert raw[key]==expected[key],(expected['id'],key)
    return dict(cases=len(rows),comparisons=len(rows)*2, original_steps=reference['single_stepped_original_instructions'],
        original_instruction_patches=reference['original_instruction_patches'], original_image_sha256=NEW_PIN,
        original_entry=hex(ROOT_ENTRY), crossed_every_installed_stage=True, actual_registered_float_returns=len(selected_float_methods),
        original_return_site='0x32d9be', selected_live_support_public_arms_exercised=public_fixture,
        whole_world_runtime_public_linkage_exercised=False)


def main():
    from validate_native_crt_parser_float import FLOAT_OWNER, HEAP_FIXTURE, heap_driver
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler',default='clang++')
    parser.add_argument('--report',type=Path,required=True)
    parser.add_argument('--public-fixture',action='store_true')
    args=parser.parse_args()
    if 'HALO2_TEST_SCRATCH' not in os.environ:
        parser.error('Run through tools/run_test.py')
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    outcome=dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    sources=(PROVIDER, HEADER, FRAME_HEADER, GRAMMAR_HEADER, COUNT_HEADER, INTEGER_HEADER, FLOAT_HEADER,TEXT_HEADER,
             RADIX_HEADER,CONVERSION_HEADER,PARSER_HEADER,DRIVER,__file__,
             FLOAT_OWNER,HEAP_FIXTURE,'tools/validate_native_crt_parser_float.py',
             'tools/native_crt_parser_emission_replacements.py',
             'tools/specialize_native_operands.py','tools/native_frame_misc_replacements.py',
             'tools/instrument_native_execution.py','tools/split_native_translation_unit.py',
             'cmake/NativeOperandSpecialization.cmake','cmake/PhysicsLiveWorldTu15.cmake')
    if args.public_fixture:
        sources += (PUBLIC_ALLOCATOR_HEADER,*PUBLIC_ALLOCATOR_OWNERS)
    outcome['source_sha256']={str(p):sha(p) for p in sources}
    try:
        canonical=PROVIDER.read_text()
        image,code,sites,outcome['original_cfg']=cfg()
        with ThreadPoolExecutor(2) as pool:
            jobs={mode:pool.submit(prepare,canonical,scratch/mode,mode=='prepared',args.compiler,args.public_fixture)
                  for mode in ('raw','prepared')}
            results={name:job.result() for name,job in jobs.items()}
        outcome['aliases']={mode:report for mode,(_,report) in results.items()}
        (scratch/'crt_parser_bound_owner.inc').write_text('\n'.join(value for value,_ in results.values()))
        (scratch/'crt_parser_float_heap.inc').write_text(heap_driver())
        binary=scratch/'parser'
        driver_mode='HALO2_TEST_CRT_PARSER_PUBLIC_PROVIDER' if args.public_fixture else 'HALO2_TEST_CRT_PARSER_BOUND_OWNER'
        command=[args.compiler,'-std=c++20','-O2','-fno-fast-math','-Isrc','-Iinclude','-Itests','-I'+str(scratch),
                 '-D'+driver_mode,'-DHALO2_TEST_NATIVE_FORMATTER_FLUSH','-include',HEADER,
                 '-DHALO2_TEST_CRT_PARSER_BOUND_FLOAT','-include',FRAME_HEADER,'-include',GRAMMAR_HEADER,
                 '-include',COUNT_HEADER,'-include',INTEGER_HEADER,'-include',FLOAT_HEADER,'-include',TEXT_HEADER,
                 '-include',PARSER_HEADER,
                 '-include','physics/runtime/native_tu15_crt_character_conversion.hpp','-include','physics/runtime/native_tu15_crt_divide.hpp',
                 '-include','physics/runtime/native_tu15_crt_exit.hpp','-include','physics/runtime/native_tu15_crt_stream_io.hpp',
                 '-include','physics/runtime/native_tu15_crt_stream_buffer.hpp','-include','physics/runtime/native_tu15_crt_descriptor_seek.hpp',
                 '-include','physics/runtime/native_tu15_crt_descriptor_write.hpp',
                 *(['-include',PUBLIC_ALLOCATOR_HEADER] if args.public_fixture else []),
                 DRIVER,FLOAT_OWNER,*(PUBLIC_ALLOCATOR_OWNERS if args.public_fixture else ()),'-o',binary]
        outcome['transition_compile_command']=list(map(str,command))
        run(command,420)
        outcome['native_parser_transition']=linked_transition(binary,scratch,image,code,sites,args.public_fixture)
        if args.public_fixture:
            bounded = scratch/'public-bounded'
            bounded.mkdir()
            requests,cases,summary = original_bounded('tu15',bounded)
            outcome['native_bounded_formatter_public_transition'] = summary | compare(binary,'tu15',requests,cases)
            outcome['native_bounded_formatter_public_transition']['scope'] = (
                'Exact public LiveSupport switch arm, native formatter parser and native emitter/flush routes. '
                'Cold float cases stop before the method call. Whole World routing remains separate.')
        assert all(sha(p)==digest for p,digest in outcome['source_sha256'].items()),'Source cohort changed during verification'
        outcome['passed']=True
    except BaseException as error:
        outcome['error']=repr(error)
        raise
    finally:
        args.report.write_text(json.dumps(outcome,indent=2,sort_keys=True)+'\n')


if __name__=='__main__':
    main()
