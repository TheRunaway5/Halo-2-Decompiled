#!/usr/bin/env python3
"""Compare native save notice lookup against the original pending and deferred callers."""

import argparse
import copy
import hashlib
import json
import os
import struct
from pathlib import Path

from mcc_content import MccCache
from validate_native_campaign_save_pending_tu15 import (
    CPP, LANGUAGE, LOCALE, LOCALE_RETURN, LOCALS, MORE_OWNERS, OBSERVER, ROOT,
    REFERENCES, SOUND_STATE, STRING_DEF, TAG_TABLE, TEXT as PENDING_TEXT, NEW_DEFAULT, NEW_PIN, Xbe,
    _Code, abi, authored_notice, cases as pending_cases, digest, file_sha, physical, run, Cache,
)
from validate_native_campaign_save_consume_pending_tu15 import (
    CALLER as DEFERRED_CALLER, reference as deferred_reference,
)

MCC_ROOT = ROOT / 'assets/imported/mcc-7fde0eefc11d4530beed3cb109781361/halo2/h2_maps_win64_dx11'
MAPS = {
    '07b_forerunnership': (
        '90453a9e631875d271c67b60f96bd02a96b5b0e80fa74f295fff35576ab7de8a',
        '96fda820e61091c1dca5a0d85b234becfb7b618b25977f33ce683f0f15ad5495',
        235, 0xf74b1501, 0xfbcf1985),
    '01b_spacestation': (
        '5f79832ce3ae8035e547c5c673008802a4971fbf60551755fcc0553482843ae0',
        'e2140fd3d5e27e46d693f82824e1d1e881f7bec30e1b76f7a17fceb2b130c8c2',
        295, 0x82371fe8, 0x86e62495),
}
KEYS = {
    0x120006a0: (0x120006ac, 'hud_autosave_begin'),
    0x100006a1: (0x100006ad, 'hud_autosave_end'),
}
LANGUAGE_CACHE = 0x48c750
SELECT_LANGUAGE, LANGUAGE_TABLE = 0x11f440, 0x11f47c
PLATFORM_LANGUAGE, PLATFORM_RETURN = 0x33a4a6, 0x1a9da7
FALLBACK = 0x4486a1
DEFERRED_RETURN = 0x12e6ad
NONE = 0xffffffff
TEXT = PENDING_TEXT + 0x1000


def word(value):
    return struct.pack('<I', value)


def locale_owner(name, prepared):
    original_pin, mcc_pin, expected_row, original_datum, mcc_datum = MAPS[name]
    path = (MCC_ROOT if prepared else ROOT / 'assets/disc/maps') / (name + '.map')
    pin, datum = (mcc_pin, mcc_datum) if prepared else (original_pin, original_datum)
    assert file_sha(path) == pin
    cache = MccCache(path) if prepared else Cache(path)
    try:
        tag = cache.tags[datum]
        assert (tag['group'], tag['name']) == ('unic', 'ui\\hud\\hud_messages')
        globals_tag = next(row for row in cache.tags.values() if row['group'] == 'matg' and row['address'])
        definition = tag['offset'] if prepared else cache.tag(datum, 'unic')[1]
        globals_offset = globals_tag['offset'] if prepared else cache.tag(globals_tag['datum'], 'matg')[1]
        _, _, count, size, refs, text = struct.unpack_from('<6I', cache.data, globals_offset + 0x188)
        first, length = struct.unpack_from('<HH', cache.data, definition + 0x10)
        _, string_size, string_index, string_data = [
            cache.u32(at) for at in ((48, 56, 60, 52) if prepared else (356, 360, 364, 368))]
        strings = {}
        for index, (source_key, (mcc_key, token)) in enumerate(KEYS.items()):
            key = mcc_key if prepared else source_key
            token_offset = cache.u32(string_index + (key & 0xffff) * 4)
            assert cache.string(string_data + token_offset, min(96, string_size - token_offset)) == token
            row = expected_row + index
            assert first <= row < first + length <= count
            actual_key, offset = struct.unpack_from('<II', cache.data, refs + row * 8)
            assert actual_key == key
            strings[source_key] = dict(resident_key=key, row=row, token=token,
                text=cache.string(text + offset, min(size - offset, 128)))
        # Mount the authenticated serialized locale records as the original
        # loader does, with the two relocated pointers and readiness byte.
        descriptor = bytearray(cache.data[globals_offset + 0x188:globals_offset + 0x1a4])
        struct.pack_into('<II', descriptor, 0, REFERENCES, TEXT)
        descriptor[0x18] = 1
        banks = {STRING_DEF: cache.data[definition:definition + 0x34],
            LANGUAGE: descriptor, REFERENCES: cache.data[refs:refs + count * 8],
            TEXT: cache.data[text:text + size], TAG_TABLE + (datum & 0xffff) * 16 + 8: word(STRING_DEF),
            LANGUAGE_CACHE: word(0)}
        return datum, banks, dict(path=str(path.relative_to(ROOT)), sha256=pin, datum=hex(datum),
            file_offsets=[refs, text], strings={hex(key): value for key, value in strings.items()}), strings
    finally:
        if not prepared:
            cache.close()


def reference(image, scratch):
    deferred_reference(image, scratch)
    code = _Code(image, '.text')
    metadata = scratch / 'metadata.json'
    layout = json.loads(metadata.read_text())
    # Authenticated independent source branches for the one indirect jump.
    owners = image.read(SELECT_LANGUAGE, 0x11f4a0 - SELECT_LANGUAGE)
    assert hashlib.sha256(owners).hexdigest() == 'a0a5287689a425b564ccb4c7fd561a8e982849440bae4df855e90b0c28f4d8af'
    targets = struct.unpack('<9I', image.read(LANGUAGE_TABLE, 36))
    sites = (SELECT_LANGUAGE, 0x11f441, 0x11f444, 0x11f446, *sorted(set(targets)),
        *(target + (2 if target == 0x11f477 else 5) for target in sorted(set(targets))))
    for pc in sites:
        ins = code.at(pc)
        operands = []
        if pc == 0x11f446:
            operands = [dict(base=-1, index=0, scale=4, displacement=LANGUAGE_TABLE, bytes=4, read=True, write=False)]
        if ins.mnemonic == 'ret':
            operands = [dict(base=4, index=-1, scale=1, displacement=0, bytes=4, read=True, write=False)]
        layout['sites'].append(dict(instruction=pc, bytes=ins.bytes.hex(), operands=operands))
    assert code.at(0x1a9da2).operands[0].imm == PLATFORM_LANGUAGE
    assert code.at(0x12e6a8).operands[0].imm == LOCALE and code.at(0x12e6a3).operands[1].imm == 0x100006a1
    metadata.write_text(json.dumps(layout))
    value = image.read(FALLBACK, 1)
    assert value == b'\0'
    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    linker.write_text(linker.read_text().rstrip()[:-1] + ' .locale_fallback 0x4486a1:{*(.locale_fallback)} '
        f'.locale_tag_tail 0x{TAG_TABLE + 0x20000:x}:{{*(.locale_tag_tail)}} }}\n')
    with assembly.open('a') as output:
        output.write('.section .locale_fallback,"a"\n.byte 0\n.section .locale_tag_tail,"aw"\n.space 0x6000\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])
    # The raw physical program runs its own 11F440. The only external input
    # is the native host platform language at the genuine SDK call boundary.
    observer = scratch / 'pending-observer.cpp'
    source = observer.read_text()
    anchor = 'if(metadata.at("required_owners").contains(std::to_string(pc)))'
    assert source.count(anchor) == 1
    translate = f'''
    if(pc=={PLATFORM_LANGUAGE}u&&c.contains("platform_language")) {{
     check(hex(memory(child.pid,std::uint32_t(regs.rsp),4))=="a79d1a00","Different original XGetLanguage frame");
     executed.insert(pc);regs.rax=c["platform_language"].get<std::uint32_t>();
     regs.rip={PLATFORM_RETURN}u;regs.rsp+=4u;request(PTRACE_SETREGS,child.pid,nullptr,&regs);continue;
    }}
    '''
    observer.write_text(source.replace(anchor, translate + anchor))
    run(['c++', '-std=c++20', '-O2', observer, '-o', scratch / 'observer'])


def cases(stock, prepared):
    pending = pending_cases(authored_notice())
    ordinary = next(row for row in pending if row['name'] == 'ordinary_authored_checkpoint_notice')
    cinematic = next(row for row in pending if row['name'] == 'cinematic_authored_checkpoint_notice')
    rows = []

    def append(name, phase, asset, *, cold=None, override=None, custom=None, ready=True,
            allowed_language=None):
        datum, shipped, _, strings = asset
        base = cinematic if phase == 'cinematic' else ordinary
        row = dict(base)
        stores = {bank['address']: bytearray.fromhex(bank['before']) for bank in base['banks']}
        for address in (STRING_DEF, LANGUAGE, REFERENCES, PENDING_TEXT, LANGUAGE_CACHE,
                TAG_TABLE + (0xf74b1501 & 0xffff) * 16 + 8):
            stores.pop(address)
        stores.update({address: bytearray(data) for address, data in shipped.items()})
        struct.pack_into('<I', stores[SOUND_STATE], 0x3fc, datum)
        if cold is not None:
            stores[LANGUAGE_CACHE] = word(NONE)
            row['platform_language'] = cold
        key = 0x100006a1 if phase == 'deferred' else 0x120006a0
        expected = strings[key]['text'].encode('utf-16le') + b'\0\0'
        if override is not None:
            expected = override
        if not ready:
            stores[LANGUAGE][0x18] = 0
        if custom:
            custom(stores, strings[key]['row'])
        if allowed_language is not None and allowed_language != 0:
            stores[LANGUAGE] += bytes(allowed_language * 0x1c)
        if phase == 'deferred':
            row['entry'] = DEFERRED_CALLER
        row.update(id=len(rows), name=name, gameplay_entry=LOCALE, return_pc=LOCALE,
            join=DEFERRED_RETURN if phase == 'deferred' else LOCALE_RETURN, key=key,
            resident_key=strings[key]['resident_key'], expected_utf16=expected.hex(),
            expected_language=allowed_language if allowed_language is not None else 0,
            expected_ready=ready, phase=phase,
            banks=[dict(address=address, before=data.hex()) for address, data in sorted(stores.items())])
        rows.append(row)

    for name, asset in stock.items():
        for phase in ('ordinary', 'cinematic', 'deferred'):
            append(f'{name}_{phase}_cached', phase, asset)
            append(f'{name}_{phase}_first_platform_english', phase, asset, cold=1)
    for name, asset in prepared.items():
        for phase in ('ordinary', 'cinematic', 'deferred'):
            append(f'{name}_{phase}_prepared_resident', phase, asset)
    base = stock['07b_forerunnership']
    append('unloaded_locale', 'ordinary', base, ready=False, override=b'\0\0')
    append('no_match_uses_source_empty_literal', 'ordinary', base, override=b'\0\0',
        custom=lambda banks, row: struct.pack_into('<I', banks[REFERENCES], row * 8, 0))
    append('mixed_valid_and_invalid_utf8', 'ordinary', base,
        override='AèΩ\uf600!Z\0'.encode('utf-16le'),
        custom=lambda banks, row: replace_text(banks, row, b'A\xc3\xa8\xce\xa9\xf0\x9f\x98\x80\xff\xe2!Z\0'))
    append('exact_capacity_utf8', 'ordinary', base, override=('a' * 255 + '\0').encode('utf-16le'),
        custom=lambda banks, row: replace_text(banks, row, b'a' * 256 + b'\0'))
    append('beyond_capacity_utf8', 'ordinary', base, override=('z' * 255 + '\0').encode('utf-16le'),
        custom=lambda banks, row: replace_text(banks, row, b'z' * 268 + b'\0'))
    for platform, language in [(0, 0), *[(n + 1, n) for n in range(1, 8)], (9, 0), (10, 0), (NONE, 0)]:
        # Other game-language descriptors are intentionally unloaded controls.
        append(f'platform_language_{platform}_maps_to_{language}', 'ordinary', base, cold=platform,
            override=b'\0\0' if language else None, ready=not language, allowed_language=language)
    return rows


def replace_text(banks, row, text):
    offset = struct.unpack_from('<I', banks[REFERENCES], row * 8 + 4)[0]
    banks[TEXT][offset:offset + len(text)] = text


def result_rows(image, scratch, inputs):
    stock = [row for row in inputs if row['key'] == row['resident_key']]
    starts = {row['id']: row for row in physical(scratch, copy.deepcopy(inputs), 'actual-save-locale-frames')}
    completed = {
        row['id']: row for row in physical(scratch, [dict(row, return_pc=row['join']) for row in copy.deepcopy(stock)],
            'original-save-locale-returns')
    }
    fixed = {LANGUAGE_TABLE: image.read(LANGUAGE_TABLE, 36).hex(), FALLBACK: image.read(FALLBACK, 1).hex()}
    results = []
    for row in inputs:
        first = starts[row['id']]
        last = completed.get(row['id'])
        assert first['completed']
        assert first['boundary_gp'][7] == row['key']
        continuation, output = struct.unpack('<II', bytes.fromhex(first['callee_entry']['stack_hex'])
            if first['callee_entry'] is not None else at_stack(first, first['boundary_gp'][4], 8))
        assert continuation == row['join']
        banks = {bank['address']: dict(address=bank['address'], before=bank['after']) for bank in first['banks']}
        writes = []
        if last:
            assert last['completed'] and LOCALE in last['executed_sites']
            assert at_stack(last, output, len(row['expected_utf16']) // 2).hex() == row['expected_utf16']
            assert (PLATFORM_LANGUAGE in last['executed_sites']) == ('platform_language' in row)
            writes = last['writes'][len(first['writes']):]
            for bank in last['banks']:
                banks[bank['address']]['after'] = bank['after']
        banks.update({address: dict(address=address, before=value, after=value) for address, value in fixed.items()})
        result = dict(name=row['name'], start=abi(first), end=abi(last) if last else None,
            output=output, expected_utf16=row['expected_utf16'], banks=list(banks.values()),
            writes=writes, resident_key=None if last else row['resident_key'],
            platform_language=row.get('platform_language'), expected_language=row['expected_language'])
        results.append(result)
    return results


def at_stack(result, address, count):
    for bank in result['banks']:
        offset = address - bank['address']
        data = bytes.fromhex(bank['after'])
        if 0 <= offset and offset + count <= len(data):
            return data[offset:offset + count]
    raise ValueError(f'Missing original locale stack range {address:#x}+{count}')


DRIVER = CPP[:CPP.index('int main(')].replace(
    'native_campaign_save_pending_tu15.hpp', 'native_campaign_save_notice_locale_tu15.hpp') + r'''
int main(int argc,char **argv) try {
    if (argc!=2) return 2;
    std::ifstream input(argv[1]);
    const auto rows=Json::parse(input);
    for (const auto &row:rows) try {
        Memory memory;
        for(const auto &bank:row.at("banks"))
            memory.banks.emplace(bank.at("address"),bytes(bank.at("before")));
        SourcePhysicsWorldRuntimeAbi state{};
        load(state,row.at("start"));
        const auto start=state;
        std::vector<SourcePhysicsContactRecordStore> stores;
        const SourcePhysicsContactRecordObserver observe=[&](const auto &store){stores.push_back(store);};
        unsigned calls=0;
        SourcePhysicsWorldRuntimeServices services;
        services.required_owner=[&](auto &bank,auto call,auto &child,const auto &){
            check(++calls==1 && !row.at("platform_language").is_null(),"unexpected platform query");
            check(call.instruction==0x1a9da2u && call.target==0x33a4a6u && !call.tail,"platform query ABI");
            std::array<std::byte,4> continuation{};
            bank.read(child.gp[4],continuation);
            const auto encoded=bytes("a79d1a00");
            check(std::ranges::equal(continuation,encoded),"platform query return word");
            child.gp[0]=row.at("platform_language").get<unsigned>();
            child.gp[4]+=4u;
        };
        const auto residency=row.at("resident_key");
        const auto key=residency.is_null()?std::nullopt:std::optional{residency.get<std::uint32_t>()};
        native_campaign_save_notice_locale_tu15(memory,state,*state.floating_point,services,observe,key);
        check(calls==unsigned(!row.at("platform_language").is_null()),"platform query count");
        const auto expected=bytes(row.at("expected_utf16"));
        std::vector<std::byte> actual(expected.size());
        memory.read(row.at("output"),actual);
        check(actual==expected,"authored UTF-16 output");
        const auto language=memory.banks.at(0x48c750u);
        check(language[0]==std::byte(row.at("expected_language").get<unsigned>()),"cached language");
        if (row.at("end").is_null()) {
            check(state.gp[7]==start.gp[7] && state.gp[4]==start.gp[4]+8u,"prepared source key and stack");
            check(stores.back().instruction==0x1a9f9cu,"prepared authored string completion");
            continue;
        }
        compare(state,row.at("end"));
        const auto &written=row.at("writes");
        check(stores.size()==written.size(),"store count " + std::to_string(stores.size()) +
            " expected " + std::to_string(written.size()));
        for(std::size_t i=0;i<stores.size();++i) {
            const auto wanted=decode(written[i]);
            if (!equal(stores[i],wanted)) {
                std::string error="ordered store " + std::to_string(i) + " expected " + written[i].dump();
                error+=" actual PC " + std::to_string(stores[i].instruction);
                error+=" address " + std::to_string(stores[i].address);
                for (auto byte:stores[i].before) error+=" "+std::to_string(std::to_integer<unsigned>(byte));
                error+=" ->";
                for (auto byte:stores[i].written) error+=" "+std::to_string(std::to_integer<unsigned>(byte));
                throw std::runtime_error(error);
            }
        }
        for(const auto &bank:row.at("banks"))
            check(memory.banks.at(bank.at("address"))==bytes(bank.at("after")),"retained bank");
    } catch(const std::exception &error) {
        throw std::runtime_error(row.at("name").get<std::string>()+": "+error.what());
    }
    std::cout << rows.size() << " native save notice locale paths matched.\n";
    return 0;
} catch(const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    source = ROOT / 'src/campaign/ai/native_campaign_save_notice_locale_tu15.cpp'
    proof = (source, OBSERVER, Path(__file__).resolve(),
        ROOT / 'include/halo2/native_campaign_save_notice_locale_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'tools/validate_native_campaign_save_pending_tu15.py',
        ROOT / 'tools/validate_native_campaign_save_timestamp_tu15.py',
        ROOT / 'tools/validate_native_campaign_save_consume_pending_tu15.py')
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    reference(image, scratch)
    stock = {name: locale_owner(name, False) for name in MAPS}
    prepared = {name: locale_owner(name, True) for name in MAPS}
    rows = result_rows(image, scratch, cases(stock, prepared))
    fixture, driver = scratch / 'notice-locale.json', scratch / 'notice-locale.cpp'
    fixture.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        executable = scratch / f'locale-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, source, '-o', executable])
        results[label] = run([executable, fixture])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN,
        original_owners={hex(key): MORE_OWNERS[key] for key in (LOCALE, 0x1a9ee0, 0x1a9f60, 0x142f40, 0x32a8ed)},
        original_returns=sum(row['end'] is not None for row in rows),
        ordered_stores=sum(len(row['writes']) for row in rows),
        prepared_alias_returns=sum(row['end'] is None for row in rows),
        external_original_platform_boundary='33A4A6 with declared platform language input',
        native_results=results, source_hashes=pins, owned_scratch=str(scratch),
        assets=[asset[2] for asset in [*stock.values(), *prepared.values()]],
        production_binding=False, retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
