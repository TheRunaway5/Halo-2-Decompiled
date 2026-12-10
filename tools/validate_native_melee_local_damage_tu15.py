#!/usr/bin/env python3
"""Compare native D2180 delivery against the unchanged physical TU1.5 caller."""

import argparse
from dataclasses import dataclass
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

from inspect_multiplayer import Cache
from native_frame_misc_replacements import body, digest
import validate_native_melee_damage_routing_tu15 as routing


hit = routing.hit
contact, impact, action, reference = hit.contact, hit.impact, hit.action, hit.reference
HEADER = 'src/gameplay/units/native_tu15_melee_local_damage.hpp'
ENTRY, END, RETURN = 0xd2180, 0xd2330, 0xd1f60
BODY_PIN = 'db33deaa48942c5f7f9a873afb826545b60e5f6a247bba1a584c20972fd62e4f'
CANONICAL_PIN = '8ad7563b6d3bd72b8779fb2525919b90c51f6ce74d7eae19d8f4241e79576025'
NONE = 0xffffffff
EDGES = {
    0xd21c5: (0xd8bb0, 0xd21ca, 2),
    0xd21f7: (0xd8c20, 0xd21fc, 3),
    0xd220d: (0xbad60, 0xd2212, 4),
    0xd22dc: (0x10c420, 0xd22e1, 1),
    0xd22f9: (0xda0d0, 0xd22fe, 7),
    0xd2315: (0x186ed0, 0xd231a, 4),
    0xd231e: (0xc7c20, 0xd2323, 2),
}
SOURCE_PINS = (
    HEADER, 'tools/validate_native_melee_local_damage_tu15.py', 'tools/original_audio_cpu.py',
    'tools/validate_native_melee_action_tu15.py', 'tools/validate_native_melee_impact_tu15.py',
    'tools/validate_native_melee_contact_tu15.py', 'tools/validate_native_melee_hit_record_tu15.py',
    'tools/validate_native_melee_damage_routing_tu15.py', 'tools/validate_native_melee_damage_reference_tu15.py',
    'tools/validate_native_bsp_surface_query_tu15.py', 'tools/validate_native_camera_collision_ray_tu15.py',
    'tools/validate_native_campaign_game_exit_tu15.py', 'tools/validate_native_campaign_menu_local_users_tu15.py',
    'tools/validate_native_campaign_cache_header_validation_tu15.py',
    'src/physics/runtime/physics_world_runtime_internal.hpp', 'src/physics/runtime/physics_contact_runtime_internal.hpp',
    'src/physics/runtime/physics_step_internal.hpp',
)
STANDALONE_OWNER = '''
static void run_d2180(WorldState &s) {
    halo2::native_tu15_melee_local_damage::MeleeLocalDamage{s, [](auto &v, auto target, auto site) {
        if (target == 0x10c420u) run_10c420(v);
        else if (target == 0x186ed0u) run_186ed0(v);
        else dispatch(v, target, site, false);
    }}.execute();
}
'''


@dataclass(frozen=True)
class Case:
    name: str
    geometry: str
    strength: int = 127
    type_7: bool = False
    notify: bool = False
    include_owner: bool = False
    empty_hit: bool = False
    no_model_damage: bool = False


CASES = (
    Case('promoted_object_zero_strength', 'promoted', 0),
    Case('direct_object_full_strength', 'direct', 255),
    Case('equipment_without_notification', 'promoted', type_7=True),
    Case('equipment_notifies_before_damage', 'promoted', type_7=True, notify=True),
    Case('authored_no_model_object_complete_return', 'promoted', no_model_damage=True),
    Case('surface_descriptor_complete_return', 'surface'),
    Case('surface_descriptor_with_attacker_attribution', 'surface', 255, include_owner=True),
    Case('declared_empty_hit_reaches_bookkeeping', 'surface', empty_hit=True),
)


@dataclass(frozen=True)
class StockDamage:
    weapon: dict
    record: bytes
    datum: int
    damage: bytes
    target: dict
    target_definition: bytes


def stock_damage_reference():
    cache = Cache(contact.ROOT / 'assets/disc/maps/lockout.map')
    try:
        assert contact.sha(cache.data) == reference.CACHE_PIN
        weapon = next(tag for tag in cache.tags.values() if tag['group'] == 'weap' and tag['name'].endswith('\\smg\\smg'))
        record = bytes(cache.data[weapon['offset'] + 0x1bc:weapon['offset'] + 0x1cc])
        datum = struct.unpack_from('<I', record, 4)[0]
        assert datum == 0xe28c0117 and cache.tags[datum]['group'] == 'jpt!'
        damage_start = cache.tags[datum]['offset']
        damage = bytes(cache.data[damage_start:damage_start + 0xc0])
        assert struct.unpack_from('<2I', damage, 0x20) == (0x42700000, 0x42700000)
        target = cache.tags[0xe74305ce]
        assert target['group'] == 'weap' and target['name'].endswith('\\weapon\\h_turret_ap')
        target_start = target['offset']
        target_definition = bytes(cache.data[target_start:target_start + 0x210])
        assert struct.unpack_from('<I', target_definition, 0x38)[0] == NONE
        return StockDamage(weapon, record, datum, damage, target, target_definition)
    finally:
        cache.data.close()
        cache.stream.close()


def prepare(cpu, image, code, stock, seed, case):
    sizes, _ = impact.setup(cpu, image, code, seed, forward=(1, 0, 0), dims=(0, 0, 2.0))
    cpu.write(contact.PARENT + 0x64, struct.pack('<3f', -1, 0.25, 0.25))
    contact.static_geometry(cpu, image)
    if case.geometry != 'surface':
        contact.dynamic_geometry(cpu, image, sizes, case.geometry)
    hit.prepare_game(cpu, hit.Case(case.name))
    cpu.write(impact.WEAPON_TAG + 0x1bc, stock.record)
    cpu.write(impact.UNIT + 0x440 + 0x30, bytes([0, case.strength]))
    cpu.prepare(action.ACTIONS, action.STACK - seed % 4 * 4, {})
    registers = impact.run_until(cpu, ENTRY)
    ret, attacker, datum, hit_record = struct.unpack('<4I', cpu.read(registers.rsp, 16))
    assert (ret, attacker, datum) == (RETURN, impact.UNIT_DATUM, stock.datum)
    target = contact.word(cpu, hit_record)
    assert target == {'surface': NONE, 'direct': contact.TARGET_DATUM, 'promoted': impact.PARENT_DATUM}[case.geometry]
    if target == NONE:
        assert contact.word(cpu, hit_record + 4) == 35
    if case.empty_hit:
        # The action caller rejects empty collisions. Exercise the leaf's
        # independently declared empty-record branch on its genuine ABI.
        cpu.write(hit_record + 4, impact.words(NONE))

    # Admit the original no-model marker route using the attacker's real root
    # matrix and a stock object-definition sentinel. The request origin must
    # come from that provider, rather than the ray impact point.
    marker_root = struct.pack('<13f', 1, 1, 0, 0, 0, 1, 0, 0, 0, 1, 1.25, -2.5, 0.75)
    cpu.write(impact.UNIT_TAG + 0x38, impact.words(NONE))
    cpu.write(impact.UNIT + 0x116, struct.pack('<h', 0x350))
    cpu.write(impact.UNIT + 0x350, marker_root)
    cpu.write(impact.UNIT + 0x248, impact.words(NONE))
    cpu.write(impact.UNIT + 0x12c, impact.words(0x33000007 if case.include_owner else NONE))
    cpu.write(impact.UNIT + 0xc2, struct.pack('<H', 0x3739))
    cpu.write(impact.UNIT + 0xc4, impact.words(0xca380001, 0x54000006))
    cpu.write(impact.UNIT + 0x138, struct.pack('<H', 0x193b))
    cpu.write(impact.UNIT + 0x13c, impact.words(NONE))
    if case.type_7:
        # The contact target is unchanged. Declare its receiving object type
        # and notification flag independently of the selected collision.
        parent_header = impact.OBJECT_ROWS + (impact.PARENT_DATUM & 0xffff) * 12
        cpu.write(parent_header + 2, b'\x02')
        cpu.write(contact.PARENT + 0xaa, b'\x07')
        cpu.write(contact.PARENT + 0x1cc, bytes([0x20 if case.notify else 0]))
        cpu.write(contact.PARENT + 0x13c, impact.words(NONE))
        sizes[contact.PARENT] = 0x1d0
    if case.no_model_damage:
        target = int(stock.target['datum'], 16)
        damage_data = contact.DYNAMIC + 0x28000
        target_data = contact.DYNAMIC + 0x29000
        engine_globals = contact.DYNAMIC + 0x2a000
        layout = {
            impact.TAGS + (stock.datum & 0xffff) * 16 + 8: impact.words(damage_data),
            impact.TAGS + (target & 0xffff) * 16 + 8: impact.words(target_data),
            damage_data: stock.damage,
            target_data: stock.target_definition,
            0x4f63b8: impact.words(engine_globals),
            0x56dfa0: impact.words(0),
            engine_globals + 0xc14: impact.words(0),
        }
        for address, data in layout.items():
            cpu.write(address, data)
            sizes[address] = len(data)
        cpu.write(impact.UNIT + 0xc2, b'\xff\xff' + impact.words(NONE, NONE))
        cpu.write(contact.PARENT, impact.words(target))
        cpu.write(contact.PARENT + 0xaa, b'\x02')
        cpu.write(contact.PARENT + 0x14, impact.words(NONE))
        cpu.write(contact.PARENT + 0xb4, impact.words(NONE))
        sizes[contact.PARENT] = 0x1d0
    return sizes, registers, hit_record, marker_root[-12:]


def capture(cpu, image, code, stock, seed, case):
    sizes, registers, hit_record, origin = prepare(cpu, image, code, stock, seed, case)
    before = contact.frame(cpu, registers)
    initial = {at: cpu.read(at, size) for at, size in sizes.items()}
    record_bytes = cpu.read(hit_record, 0x1c)
    request = registers.rsp - 0xf8
    sites, stores, edges = [], [], []
    while registers.rip != RETURN:
        pc = registers.rip
        assert ENTRY <= pc < END and len(sites) < 120, (case.name, hex(pc))
        sites.append(pc)
        operation = code.at(pc)
        assert cpu.read(pc, operation.size) == operation.bytes
        pending = [(at, size, cpu.read(at, size).hex()) for at, size in contact.destinations(operation, registers)]
        registers = impact.step(cpu, registers, code)
        stores.extend([pc, at, old, cpu.read(at, size).hex()] for at, size, old in pending)
        if pc not in EDGES:
            continue
        provider, resume, count = EDGES[pc]
        args = cpu.read(registers.rsp, count * 4)
        assert registers.rip == provider and struct.unpack_from('<I', args)[0] == resume
        layout = cpu.read(request, 0x88)
        edge = dict(site=pc, provider=provider, args=args.hex(), before=contact.frame(cpu, registers),
                    request=layout.hex())
        edges.append(edge)
        if provider in (0xda0d0, 0x186ed0, 0xc7c20):
            assert layout[0x24:0x30] == origin
            assert layout[0x54:0x58] == record_bytes[0x14:0x18]
            assert layout[0x7c:0x7e] == record_bytes[0x10:0x12]
            assert layout[0x84] == record_bytes[0x18]
        if provider == 0xda0d0:
            assert args[4:] == impact.words(request, contact.word(cpu, hit_record), NONE, NONE, NONE, 0)
            if not case.no_model_damage:
                break
        if provider == 0x186ed0:
            _, descriptor, collision, region = struct.unpack('<4I', args)
            assert descriptor == 35 and collision == request and region == contact.word(cpu, hit_record + 0xc)
        starts = {at: cpu.read(at, size) for at, size in sizes.items()}
        try:
            registers = impact.run_until(cpu, resume)
        except (RuntimeError, AssertionError) as error:
            raise RuntimeError(f'{case.name}: original provider {provider:#x} at {cpu.registers().rip:#x}') from error
        edge['returned'] = contact.frame(cpu, registers)
        edge['memory_after'] = [[at, current.hex()] for at, size in sizes.items()
                                if (current := cpu.read(at, size)) != starts[at]]
        if provider == 0xda0d0:
            changed = [address for address, _ in edge['memory_after']]
            assert all(address <= request < address + sizes[address] for address in changed), list(map(hex, changed))

    assert registers.rip == (RETURN if case.geometry == 'surface' or case.no_model_damage else 0xda0d0)
    provider_order = [edge['provider'] for edge in edges]
    assert (0x10c420 in provider_order) == case.notify
    assert (0x186ed0 in provider_order) == (case.geometry == 'surface' and not case.empty_hit)
    return dict(name=case.name, before=before, after=contact.frame(cpu, registers), sites=sites, stores=stores,
                edges=edges, submitted_record=record_bytes.hex(), request=request, exit=registers.rip,
                actual_action_record=not case.empty_hit,
                banks=[[at, raw.hex(), cpu.read(at, len(raw)).hex()] for at, raw in initial.items()])


COMPARE = impact.COMPARE.split('void dispatch(', 1)[0].replace(
    'gameplay/units/native_tu15_melee_impact.hpp', 'gameplay/units/native_tu15_melee_local_damage.hpp') + r'''
void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    s.required(site, target, tail);
}
void run_10c420(WorldState &s) { s.required(0xd22dcu, 0x10c420u, false); }
void run_186ed0(WorldState &s) { s.required(0xd2315u, 0x186ed0u, false); }
@OWNER@

void compare_trace(const json &actual, const json &expected, const char *label) {
    if (actual == expected) return;
    std::size_t index = 0;
    while (index < actual.size() && index < expected.size() && actual[index] == expected[index]) ++index;
    throw std::runtime_error(std::string(label) + " differs at " + std::to_string(index) +
        " expected " + (index < expected.size() ? expected[index].dump() : "end") +
        " actual " + (index < actual.size() ? actual[index].dump() : "end"));
}

std::size_t compare(const json &fixture) {
    Memory memory;
    for (const auto &bank : fixture.at("banks")) memory.banks.emplace(bank.at(0), unhex(bank.at(1)));
    auto stores = json::array(), sites = json::array();
    SourcePhysicsContactRecordObserver observe = [&](const auto &store) {
        stores.push_back(json::array({store.instruction, store.address, hex(store.before), hex(store.written)}));
    };
    SourcePhysicsContactRuntimeServices services;
    services.instruction = [&](auto pc) { sites.push_back(pc); };
    const auto &edges = fixture.at("edges");
    std::size_t edge_index = 0;
    services.required_owner = [&](auto &, const auto &call, auto &child, const auto &) {
        const auto &edge = edges.at(edge_index++);
        if (call.instruction != edge.at("site") || call.target != edge.at("provider") || call.tail)
            throw std::runtime_error("Unexpected local melee provider");
        check_frame(child, edge.at("before"), 0xed5u);
        const auto args = edge.at("args").get<std::string>();
        std::vector<std::byte> frame(args.size() / 2);
        memory.read(child.gp[4], frame);
        if (hex(frame) != args) throw std::runtime_error("Melee local provider arguments differ");
        std::array<std::byte, 0x88> request;
        memory.read(fixture.at("request"), request);
        if (hex(request) != edge.at("request").get<std::string>())
            throw std::runtime_error("Melee local damage request differs");
        if (!edge.contains("returned")) throw ChildBoundary{call.target};
        // Only the comparison consumes the original physical provider result.
        for (const auto &bank : edge.at("memory_after")) memory.banks.at(bank.at(0)) = unhex(bank.at(1));
        child = load(edge.at("returned"));
    };
    const auto abi = load(fixture.at("before"));
    FpScope fp(*abi.floating_point);
    WorldState state{memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    std::uint32_t outcome = 0xd1f60u;
    try {
        run_d2180(state);
    } catch (const ChildBoundary &edge) {
        outcome = edge.owner;
    }
    if (outcome != fixture.at("exit") || edge_index != edges.size())
        throw std::runtime_error("Local melee exit differs");
    compare_trace(sites, fixture.at("sites"), "D2180 instruction trace");
    compare_trace(stores, fixture.at("stores"), "D2180 ordered store trace");
    check_frame(state.save(), fixture.at("after"), 0xed5u);
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(2))) throw std::runtime_error("Local melee memory differs");
    return stores.size();
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream stream(argv[1]);
    const auto rows = json::parse(stream);
    std::size_t stores = 0;
    for (const auto &row : rows) try {
        stores += compare(row);
    } catch (const std::exception &error) {
        std::cerr << row.at("name") << ": " << error.what() << '\n';
        return 1;
    }
    std::cout << rows.size() << " physical D2180 cases and " << stores << " ordered native stores match\n";
}
'''


def installed_source(scratch):
    output = scratch / 'combat-production.cpp'
    command = [sys.executable, impact.SPECIALIZER, '--source', impact.CANONICAL, '--output', str(output)]
    subprocess.run(command, cwd=contact.ROOT, check=True, stdout=subprocess.DEVNULL)
    original = body((contact.ROOT / impact.CANONICAL).read_text(), 'd2180')
    assert original and digest(original) == CANONICAL_PIN
    text = output.read_text()
    receipt = json.loads(output.with_suffix('.operands.json').read_text())
    assert 'd2180' in receipt['native_spatial_owners']
    assert text.count('case 0xd2180u:run_d2180(s);break;') == 1
    assert text.count(f'#include "{HEADER.removeprefix("src/")}"') == 1
    owner = body(text, 'd2180')[0]
    assert 'MeleeLocalDamage{s,' in owner and '0xd2180u' not in owner
    actual = contact.sha(output.read_bytes())
    assert actual == receipt['specialized_sha256']
    return owner, dict(specialized_sha256=actual, installed_owner_sha256=contact.sha(owner.encode()),
                       normalized_canonical_owner_sha256=CANONICAL_PIN, command=command)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    tested = SOURCE_PINS
    if args.production:
        tested += (impact.CANONICAL, impact.SPECIALIZER, 'tools/native_frame_misc_replacements.py')
    pins = {name: contact.sha((contact.ROOT / name).read_bytes()) for name in tested}
    image = contact.Xbe(contact.NEW_DEFAULT)
    assert contact.sha(image.data) == contact.NEW_PIN and contact.sha(image.read(ENTRY, END - ENTRY)) == BODY_PIN
    code = contact._Code(image, '.text')
    for site, (target, resume, _) in EDGES.items():
        operation = code.at(site)
        assert operation.mnemonic == 'call' and operation.operands[0].imm == target and site + operation.size == resume
    assert code.at(0xd1f5b).operands[0].imm == ENTRY and code.at(0xd232d).bytes.hex() == 'c20c00'
    stock = stock_damage_reference()
    with contact.OriginalAudioCpu(image, scratch / 'original-local-melee.elf', 0x27f, 0x1f80,
                                  [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000)]) as cpu:
        cases = [capture(cpu, image, code, stock, seed, case) for seed, case in enumerate(CASES)]
    fixture = scratch / 'd2180-fixture.json'
    fixture.write_text(json.dumps(cases))
    owner, production = installed_source(scratch) if args.production else (STANDALONE_OWNER, None)
    driver = scratch / 'compare-d2180.cpp'
    driver.write_text(COMPARE.replace('@OWNER@', owner))
    commands, compilers = [], {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / ('compare-' + compiler)
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-Iinclude', '-Isrc', str(driver), '-o', str(binary)]
        subprocess.run(command, cwd=contact.ROOT, check=True)
        compilers[compiler] = subprocess.check_output([binary, fixture], text=True).strip()
        commands.append(command)
        print(compilers[compiler], flush=True)
    assert all(contact.sha((contact.ROOT / name).read_bytes()) == pin for name, pin in pins.items())
    cases_report = [dict(name=case['name'], sites=len(case['sites']), ordered_stores=len(case['stores']),
                         hardware_provider_returns=[edge['provider'] for edge in case['edges'] if 'returned' in edge],
                         provider_frames=[{k: v for k, v in edge.items() if k in ('site', 'provider', 'args', 'request')}
                                          for edge in case['edges']],
                         exit=case['exit'], actual_action_record=case['actual_action_record'],
                         submitted_record=case['submitted_record']) for case in cases]
    report = dict(passed=True, original_sha256=contact.NEW_PIN, original_range=[ENTRY, END, BODY_PIN],
                  cache_sha256=reference.CACHE_PIN, stock_weapon=stock.weapon, stock_damage_datum=stock.datum,
                  stock_no_model_target=stock.target,
                  reference_cpu='hardware Linux IA-32', compilers=compilers, commands=commands,
                  original_action_root=action.ACTIONS, cases=cases_report, source_pins=pins, production=production,
                  scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
