#!/usr/bin/env python3
"""Qualify the local Live Support impulse scale in its selected native partition."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

import native_biped_impulse_mass_replacements as binding
from split_native_translation_unit import BODY, BODY_START, NATIVE_WRAPPER, split
from validate_native_biped_impulse_mass_tu15 import body, capture_all


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
SPECIALIZER = ROOT / 'tools/specialize_native_operands.py'
OBSERVATION_PREFIX = body.prior.prior.caller.reporting.COMPARE_PREFIX
TRACE_CHECK = body.prior.prior.caller.reporting.COMPARE_TAIL.split('void compare(', 1)[0]
VERIFY = r'''
void apply_scale(LiveState &s) {
@SCALE@
}

void compare(const json &row, bool diagnostic) {
    Memory memory;
    for (const auto &bank : row.at("banks")) memory.banks.emplace(bank[0], unhex(bank[1]));
    const auto abi = load(row.at("before"));
    FpScope fp(*abi.floating_point);
    SourcePhysicsContactRuntimeServices services;
    SourcePhysicsContactRecordObserver observe;
    auto sites = json::array(), stores = json::array();
    std::uint32_t cursor{};
    const bool trace_active = false;
    constexpr std::uint32_t service_sites[] = {0x38846eu, 0x21f590u, 0x33b595u};
    if (diagnostic) {
        observe = [&](const auto &store) {
            const auto old = hex(store.before);
            if (!memory.reads.empty() && memory.reads.back() ==
                json::array({store.instruction, store.address, store.before.size(), old}))
                memory.reads.erase(memory.reads.size() - 1);
            stores.push_back(json::array({store.instruction, store.address, old, hex(store.written)}));
        };
        services.instruction = [&](auto site) { memory.pc = site; sites.push_back(site); };
        for (const auto &read : row.at("reads")) memory.observed_reads.push_back(read[0]);
    } else {
        services.instruction = [&](auto site) { cursor = site; };
        services.instruction_cursor = {&cursor, &trace_active, &trace_active, service_sites,
            std::this_thread::get_id(), &services.instruction.target_type(), true, false};
    }
    LiveState state{memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    apply_scale(state);
    check_frame(state.save(), row.at("after"), 3797);
    for (const auto &bank : row.at("banks"))
        if (memory.banks.at(bank[0]) != unhex(bank[2])) throw std::runtime_error("Impulse final memory differs");
    if (diagnostic) {
        verify_trace(sites, row.at("sites"), "impulse instructions");
        verify_trace(stores, row.at("stores"), "impulse stores");
        verify_trace(memory.reads, row.at("reads"), "impulse reads");
    } else if (cursor != row.at("sites").back()) {
        throw std::runtime_error("Impulse cursor differs");
    }
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream stream(argv[1]);
    const auto rows = json::parse(stream);
    for (const auto &row : rows) try { compare(row, true); compare(row, false); }
    catch (const std::exception &error) {
        std::cerr << row.at("name") << ": " << error.what() << '\n';
        return 1;
    }
    std::cout << rows.size() << " Live Support scaling cases and quiet replays\n";
}
'''


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--selected-source', type=Path)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    paths = (SOURCE, ROOT / binding.HEADER, ROOT / 'tools/native_biped_impulse_mass_replacements.py',
             ROOT / 'tools/native_frame_misc_replacements.py', ROOT / 'tools/split_native_translation_unit.py',
             ROOT / 'tools/native_biped_marker_selection_replacements.py',
             ROOT / 'src/physics/runtime/native_tu15_deae0_final_effect_return.hpp',
             ROOT / 'tools/validate_native_biped_impulse_mass_tu15.py',
             Path(__file__).resolve())
    if not args.selected_source:
        paths += (SPECIALIZER,)
    source_pins = {str(path.relative_to(ROOT)): sha(path) for path in paths}
    selected = scratch / SOURCE.name
    if args.selected_source:
        shutil.copyfile(args.selected_source, selected)
        shutil.copyfile(args.selected_source.with_suffix('.operands.json'), selected.with_suffix('.operands.json'))
    else:
        subprocess.run([sys.executable, '-B', str(SPECIALIZER), '--source', str(SOURCE), '--output', str(selected)],
                       cwd=ROOT, stdout=subprocess.DEVNULL, check=True)
    receipts = json.loads(selected.with_suffix('.operands.json').read_text())
    assert receipts['canonical_sha256'] == source_pins[str(SOURCE.relative_to(ROOT))]
    assert receipts['specialized_sha256'] == sha(selected)
    assert receipts['native_attached_impulse_mass_preimage_sha256']
    assert receipts['native_biped_marker_selection_preimage_sha256']
    chunks = scratch / 'native-partitions'
    try:
        manifest = split(selected, chunks, 32)
    except ValueError as error:
        if str(error) != 'Unsupported native body boundary':
            raise
        source = selected.read_text()
        starts = [match.start() for match in BODY_START.finditer(source)]
        for start, end in zip(starts, starts[1:] + [len(source)]):
            if not BODY.match(source, start, end) and not NATIVE_WRAPPER.match(source, start, end):
                entry = source[start:source.index('\n', start)]
                raise ValueError('Cannot partition selected Live Support body ' + entry) from error
        raise
    parents = {row['entry']: row for row in manifest['entries'] if row['entry'] in ('run_b98b0', 'run_1cd7f0')}
    assert len(parents) == 2
    caller_file = chunks / f"body_{parents['run_b98b0']['chunk']:03d}.cpp"
    child_file = chunks / f"body_{parents['run_1cd7f0']['chunk']:03d}.cpp"
    assert binding.LIVE_CALLER in caller_file.read_text()
    selected_body = child_file.read_text()
    assert selected_body.count(binding.BOUND) == 1 and binding.LIVE_PREFIX not in selected_body
    start = selected_body.rfind('\n', 0, selected_body.index('s.instruction_literal(0x1cd8acu);')) + 1
    end = selected_body.index(binding.CONTINUE, start)

    rows, donors = capture_all(scratch)
    cases = [row for row in rows if row.get('mass_only', False)]
    fixture = scratch / 'scale.json'
    fixture.write_text(json.dumps(cases))
    driver = scratch / 'verify.cpp'
    namespace = 'halo2::native_split_' + SOURCE.stem
    driver.write_text('#include "common.hpp"\n' + OBSERVATION_PREFIX.replace('@OBSERVATIONS@', '').replace('@PROVIDERS@', '') +
                      f'\nusing {namespace}::LiveState;\n' + TRACE_CHECK + VERIFY.replace('@SCALE@', selected_body[start:end]))
    builds = {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                 '-Iinclude', '-Isrc', '-I' + str(chunks), '-isystem', '/usr/include/SDL2']
        subprocess.run([compiler, *flags, str(driver), '-o', str(binary)], cwd=ROOT, check=True)
        builds[compiler] = subprocess.check_output([binary, fixture], text=True).strip()
        print(builds[compiler], flush=True)

    compiled = {}
    for file in dict.fromkeys((child_file, caller_file)):
        result = scratch / (file.stem + '.o')
        command = ['g++', '-std=c++20', '-O1', '-DNDEBUG', '-DHALO2_RELOCATED_TAG_CACHE_REFERENCES=1',
                   '-fno-fast-math', '-ffp-contract=off', '-frounding-math', '-Iinclude', '-Isrc',
                   '-isystem', '/usr/include/SDL2', '-c', str(file), '-o', str(result)]
        subprocess.run(command, cwd=ROOT, check=True)
        compiled[file.name] = dict(sha256=sha(result), command=command)

    current_pins = {str(path.relative_to(ROOT)): sha(path) for path in paths}
    changed = [name for name in source_pins if source_pins[name] != current_pins[name]]
    assert not changed, 'Sources changed during qualification: ' + ', '.join(changed)
    report = dict(passed=True, source_pins=source_pins, selected_sha256=sha(selected), partition_entries=parents,
                  original_definition_donors=donors, compiled_partitions=compiled,
                  scale_preimage_sha256=receipts['native_attached_impulse_mass_preimage_sha256'],
                  compiler_results=builds, cases=len(cases), ordered_reads=sum(len(case['reads']) for case in cases),
                  ordered_stores=sum(len(case['stores']) for case in cases),
                  scope='Actual local Live Support caller, branch comparison through the Phantom call boundary.',
                  owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
