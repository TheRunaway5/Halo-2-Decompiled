#!/usr/bin/env python3
"""Compare the CTF and Assault ally waypoint call at the actual original 24B20D."""

import argparse
from collections import Counter
import gzip
import hashlib
import itertools
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

from original_audio_cpu import OriginalAudioCpu


ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools/reference/halo2-decompiled/tools"))
from xbe import Xbe

NEW_DEFAULT = Path.home() / (
    ".local/share/halo2-native/imports/halo2-dlc-927a4b262a57/"
    "Halo 2 DLC/content/u5English/default.xbe"
)
NEW_PIN = "21b207e7efdacaf6124a0822837f8be570766a42505057f7fd2d2ba8f409c4fd"
MARKERS = ROOT / "tests/fixtures/native_campaign_object_marker_request_tu15.json.gz"
MARKER_NAMES = ("marker_controls_2_0", "marker_controls_23_7", "request_gate_83", "inherited_owner_108")
CALL, RETURN, CHILD = 0x24B20D, 0x24B212, 0x164FD0
BANK, STACK, RECORD = 0x4000000, 0x401E000, 0x401E054
GAME, PLAYER_POOL, PLAYER_ROWS, LOCAL_VIEWS = BANK, BANK + 0x2000, BANK + 0x3000, BANK + 0x6000
FONT_HEADERS = [0x4EF1F0 + font * 0x1D0 for font in (5, 6)]
ONLINE_A, ONLINE_B, VOICE_ENGINE, REMOTE_ROSTER = (BANK + offset for offset in (0x7000, 0xF000, 0x17000, 0x17100))
CHILD_VOICE, CHILD_VOICE_RETURN, REMOTE_ACTIVITY = 0x53780, 0x1651B0, 0x33DBC3
REMOTE_COMPONENT, REMOTE_VTABLE = 0x46F388, 0x421510
COMPILER_SOURCES = ["src/gameplay/multiplayer/source_player_waypoint_tu15.cpp", *(
    f"src/campaign/ai/native_campaign_object_{name}_tu15.cpp"
    for name in ("marker_request", "markers", "motion_refs")
)]
PINS = [*COMPILER_SOURCES,
        "src/gameplay/multiplayer/source_objective_presentation_tu15.cpp",
        "src/gameplay/multiplayer/source_objective_voice_tu15_internal.hpp",
        "src/gameplay/multiplayer/source_objective_output_tu15_internal.hpp",
        "src/gameplay/multiplayer/source_objective_waypoint_record_tu15_internal.hpp",
        "src/gameplay/multiplayer/objective_native/indicators.hpp"]


COMPARE = r"""
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "gameplay/multiplayer/source_objective_output_tu15_internal.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>

using nlohmann::json;
using Word = std::uint32_t;
using namespace halo2;
namespace caller = source_objective_output_tu15_detail;

std::vector<std::byte> decode(const std::string &text) {
    std::vector<std::byte> out;
    for (std::size_t i = 0; i < text.size(); i += 2)
        out.push_back(std::byte(std::stoul(text.substr(i, 2), nullptr, 16)));
    return out;
}

class Bank final : public SourcePhysicsContactMemory {
    std::map<Word, std::vector<std::byte>> regions_;

    auto location(Word at, std::size_t bytes) const {
        auto region = regions_.upper_bound(at);
        if (region == regions_.begin())
            throw std::out_of_range("read before the first test bank");
        --region;
        if (std::uint64_t(at - region->first) + bytes > region->second.size()) {
            std::ostringstream why;
            why << "unowned test bank address " << std::hex << at;
            throw std::out_of_range(why.str());
        }
        return region->first;
    }

public:
    void mount(Word base, std::vector<std::byte> bytes) { regions_.emplace(base, std::move(bytes)); }
    void read(Word at, std::span<std::byte> bytes) const override {
        const auto base = location(at, bytes.size());
        std::ranges::copy(std::span(regions_.at(base)).subspan(at - base, bytes.size()), bytes.begin());
    }
    void write(Word at, std::span<const std::byte> bytes) override {
        const auto base = location(at, bytes.size());
        std::ranges::copy(bytes, regions_.at(base).begin() + (at - base));
    }
};

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    const auto fixture = json::parse(std::ifstream(argv[1]));
    for (auto &test : fixture["cases"]) {
        Bank memory;
        for (const auto &row : fixture["banks"].at(test["bank"].get<unsigned>()).items())
            memory.mount(Word(std::stoul(row.key())), decode(row.value().get<std::string>()));
        memory.mount(0x4000000u, std::vector<std::byte>(0x20000u));
        for (const auto &row : test["patches"])
            memory.write(row[0].get<Word>(), decode(row[1].get<std::string>()));
        const auto dest = test["dest"].get<Word>();
        const auto fonts = test["fonts"].get<std::array<Word,2>>();
        const auto rounding = test["mxcsr"].get<Word>();
        const auto registers = test["gp"].get<std::array<Word,8>>();
        const auto saved_mx = _mm_getcsr();
        _mm_setcsr(rounding);
        const SourcePhysicsWorldRuntimeServices services;
        const SourcePhysicsContactRecordObserver observer;
        physics_world_runtime_detail::WorldState state{memory,observer,services,SourcePhysicsContactImage::TitleUpdate15};
        state.gp = registers;
        SourceObjectivePresentationTu15 presentation;
        bool used;
        if (fonts[0] && fonts[1]) {
            caller::Scope scope(presentation, fonts, source_waypoint_record_tu15_detail::write_ctf_ally_waypoint);
            used = caller::ctf_ally_waypoint(state);
        } else {
            const bool published = source_waypoint_record_tu15_detail::write_ctf_ally_waypoint(
                memory,dest,test["target"].get<Word>(),fonts,{0x37f,rounding});
            used = true;
            state.set(0,published,1,0);
            state.gp[4] += 4;
        }
        _mm_setcsr(saved_mx);
        auto expected = test["gp"].get<std::array<Word,8>>();
        expected[4] += used ? 4 : 0;
        if (used)
            expected[0] = (expected[0] & ~255u) | test["admitted"].get<unsigned>();
        const auto expected_bank = decode(test["record"].get<std::string>());
        std::vector<std::byte> bytes(expected_bank.size());
        memory.read(dest - 8, bytes);
        if (used != test["bound"].get<bool>() || state.gp != expected || bytes != expected_bank) {
            std::cerr << test["name"] << " bound=" << used << " return=" << (state.gp[0] & 255u) << '\n';
            for (std::size_t i=0;i<bytes.size();++i)
                if (bytes[i] != expected_bank[i])
                    std::cerr << std::hex << i-8 << " observed " << unsigned(bytes[i])
                              << " expected " << unsigned(expected_bank[i]) << '\n';
            return 1;
        }
    }
    std::cout << "Passed " << fixture["cases"].size() << " CTF/Assault caller checks\n";
}
"""


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


def pack(value, width=4):
    return (value & ((1 << (width * 8)) - 1)).to_bytes(width, "little")


def body_hashes(image):
    assert sha(image.data) == NEW_PIN
    assert image.read(CALL, 5) == b"\xe8" + pack(CHILD - RETURN)
    assert image.read(RETURN, 2) == b"\x84\xc0"
    assert image.read(0x1651AB, 5) == b"\xe8" + pack(CHILD_VOICE - CHILD_VOICE_RETURN)
    assert image.read(0x42150C, 4) == pack(REMOTE_COMPONENT)
    assert image.read(REMOTE_COMPONENT, 4) == pack(REMOTE_VTABLE)
    assert image.read(REMOTE_VTABLE + 0x48, 4) == pack(REMOTE_ACTIVITY)
    assert image.read(0x33CA9C, 3) == bytes.fromhex("ff5048")
    assert image.read(0x33DBD4, 5) == b"\xe8" + pack(0x33D73F - 0x33DBD9)
    return {
        f"{start:X}": sha(image.read(start, end - start))
        for start, end in ((CALL, RETURN + 2), (CHILD, 0x165368), (0x124EB0, 0x124F23),
                           (0x165350, 0x165368), (0x24ACB0, 0x24B2B0), (CHILD_VOICE, 0x537DA),
                           (0x53C60, 0x53C9C), (0x53E10, 0x53E5C), (0x54A10, 0x54A5F),
                           (0x54B00, 0x54B59), (0x54C10, 0x54C56), (0x54D10, 0x54DDE),
                           (0x55DE0, 0x55E28), (0x380A90, 0x380ABD), (0x56430, 0x5653E),
                           (0x33CA7E, 0x33CAA4), (0x33CEF8, 0x33CF14),
                           (0x33D73F, 0x33D782), (REMOTE_ACTIVITY, 0x33DBE8))
    }


def marker_inputs():
    fixture = json.loads(gzip.decompress(MARKERS.read_bytes()))
    assert fixture["image_sha256"] == NEW_PIN and not fixture["instruction_patches"]
    by_name = {row["name"]: row for row in fixture["cases"]}
    for name in MARKER_NAMES:
        row = by_name[name]
        assert row["physical_verified"] and row["marker"] == 0x4000095 and not row["direct"]
        banks = {item["address"]: fixture["bank_data"][item["before_ref"]] for item in row["banks"]}
        yield row["object"], banks


def case_inputs(obj, engine, status, mode, ordinal, dword, player_slot=None):
    appearance, views, current, font, remainder, voice, mxcsr = mode
    index = (1 if ordinal % 2 else 5) if player_slot is None else player_slot
    target = 0x9A470000 | index
    player = PLAYER_ROWS + index * 0x21C
    waypoint = GAME + 0x558 + index * 24
    player_unit = obj if status is not None else 0xFFFFFFFF
    respawn_ticks = remainder if status is None else 0
    # Keep the exact source-defined words separated from unused stack fields.
    before = bytes((i * 37 + ordinal * 23 + (i >> 2)) & 255 for i in range(0xA0))
    patches = {
        0x4F63B8: pack(GAME),
        0x4F54F4: pack(PLAYER_POOL),
        0x4F54F0: pack(LOCAL_VIEWS),
        0x4C66F8: pack(current),
        0x4C686C: pack(views),
        0x4D61D8: pack(voice[0], 1),
        0x48377C: pack(voice[1], 1),
        0x4D60A8: pack(voice[2]),
        GAME + 0xC14: pack(engine),
        PLAYER_POOL + 0x44: pack(PLAYER_ROWS),
        PLAYER_ROWS + 0x88: pack(appearance, 1),
        player + 0x2C: pack(player_unit),
        waypoint: pack(ordinal & 1, 1),
        waypoint + 4: struct.pack("<3f", 1.25 * ordinal, -32.8, 12.5),
        waypoint + 0x10: pack(respawn_ticks, 2),
        waypoint + 0x12: pack(dword, 2),
        waypoint + 0x14: pack(status or 0, 1),
        STACK: pack(target),
        RECORD - 8: before,
    }
    for slot in range(4):
        patches[LOCAL_VIEWS + 0xC + slot * 4] = pack(0x8A830000 if current == slot else -1)
    if current == 2 and ordinal % 3 == 0:
        patches[LOCAL_VIEWS + 0xC + current * 4] = pack(-1)
    fonts = []
    for i, address in enumerate(FONT_HEADERS):
        patches[0x4EF1C4 + (5 + i) * 4] = pack(5 + i)
        loaded = font != i
        patches[address + 0x1C8] = bytes([int(loaded), 0])
        patches[address + 4] = struct.pack("<3h", 8 + i, 1 - i, 3 if i == 0 else -3)
        fonts.append(address if loaded else 0)
    gp = [0x59718834 + ordinal * 79 + i * 45 for i in range(8)]
    gp[0], gp[4] = RECORD, STACK
    return target, before, patches, fonts, gp, mxcsr


VOICE_CASES = (
    # name, changes to authentic retained state, expected 53780 AL, remote method
    ("local-speaking", {}, 0x80, False),
    ("local-quiet", {"local_activity": 0, "records": (("same", 0, 1),)}, 0, False),
    ("local-seat-none", {"seat": -1, "records": (("same", 0, 1),)}, 0, False),
    ("remote-speaking", {"peer": 9, "records": (("other", 0, 7), ("same", 0, 0x100))}, 1, True),
    ("remote-quiet", {"peer": 9, "records": (("same", 0, 0),)}, 0, True),
    ("remote-first-match", {"peer": 9, "records": (("same", 0, 0), ("same", 0, 1))}, 0, True),
    ("remote-full-identity", {"peer": 9, "records": (("same", 1, 1), ("same", 0, 1))}, 1, True),
    ("remote-wrong-high-word", {"peer": 9, "records": (("same", 1, 1),)}, 0, True),
    ("remote-absent-slot", {"peer": 9, "records": (("other", 0, 1),)}, 0, True),
    ("remote-empty-roster", {"peer": 9}, 0, True),
    ("remote-sdk-absent", {"peer": 9, "component": False}, 0, False),
    ("remote-mode-disabled", {"peer": 9, "sdk_flags": 2}, 0, False),
    ("remote-without-registration", {"member": False, "records": (("same", 0, 1),)}, 1, True),
    ("remote-unready-session", {"session_ready": False, "records": (("same", 0, 1),)}, 1, True),
    ("remote-missing-session-identity", {"session_id": -1, "records": (("same", 0, 1),)}, 1, True),
    ("remote-network-not-started", {"network_ready": False, "records": (("same", 0, 1),)}, 1, True),
    ("remote-without-session-owner", {"selector": 0, "records": (("same", 0, 1),)}, 1, True),
)


def voice_banks(slot, owner_id, *, local_activity=0x80, seat=2, peer=7, member=True,
                session_id=3, session_ready=True, network_ready=True, selector=None,
                records=(), component=True, sdk_flags=4):
    selected = owner_id if selector is None else selector
    patches = {
        0x4D60AC: pack(selected),
        0x535F00: pack(network_ready, 1),
        0x535F34: pack(ONLINE_A),
        0x535F3C: pack(ONLINE_B),
        0x483784: pack(sdk_flags, 1),
        0x483788: pack(VOICE_ENGINE),
        0x483804: bytes(local_activity if index == seat else 0x55 for index in range(4)),
        VOICE_ENGINE + 0x48: pack(REMOTE_COMPONENT if component else 0),
        REMOTE_COMPONENT + 0x14: pack(len(records)),
        REMOTE_COMPONENT + 0x20: pack(REMOTE_ROSTER),
    }
    for i, session in enumerate((ONLINE_A, ONLINE_B), 1):
        active = i == owner_id
        slot_row = session + 0x1120 + slot * 0x13C
        registrations = 1 << slot if member and active else 0
        patches.update({
            session + 0x741C: pack(session_ready if active else True),
            session + 0x4C: pack(session_id if active else 4),
            session + 0x72D8: pack(7),
            session + 0x111C: pack(registrations),
            slot_row + 0xC: pack(peer if active else 8),
            slot_row + 0x14: pack(seat),
        })
    for i, (identity, high, activity) in enumerate(records):
        row = REMOTE_ROSTER + 0x80 + i * 0x80
        patches[REMOTE_ROSTER + 4 * i] = pack(row)
        patches[row] = pack(slot if identity == "same" else slot ^ 1) + pack(high)
        patches[row + 0x4C] = pack(activity)
    return patches


def reference_voice_component(cpu):
    # Run the original startup publisher that feeds 5649A's component registration.
    cpu.trace(6, cpu.debug_offset, 0x3000000)
    cpu.trace(6, cpu.debug_offset + 7 * 8, 1)
    cpu.write(STACK, pack(0x3000000))
    cpu.prepare(0x380A90, STACK, {})
    cpu.trace(7)
    resumed = cpu.wait_stop()
    assert resumed.rip == 0x3000000
    component, = struct.unpack("<I", cpu.read(0x535EF4, 4))
    assert component == REMOTE_COMPONENT
    table, = struct.unpack("<I", cpu.read(component, 4))
    assert table == REMOTE_VTABLE and cpu.read(table, 4) == pack(0x2D01C6)
    cpu.prepare(0x2D01C6, STACK, {"rcx": component})
    cpu.trace(7)
    resumed = cpu.wait_stop()
    assert resumed.rip == 0x3000000 and resumed.rax == 2


def original_case(cpu, raw_banks, patches, gp, mxcsr, profile):
    names = ("rax", "rcx", "rdx", "rbx", "rsp", "rbp", "rsi", "rdi")
    for address, raw in raw_banks.items():
        cpu.write(address, bytes.fromhex(raw))
    for address, raw in patches.items():
        cpu.write(address, raw)
    cpu.mxcsr = mxcsr
    cpu.prepare(CALL, STACK, dict(zip(names, gp)))
    reached = []
    while True:
        cpu.trace(7)
        resumed = cpu.wait_stop()
        if resumed.rip == RETURN:
            break
        assert resumed.rip in (CHILD_VOICE_RETURN, REMOTE_ACTIVITY), hex(resumed.rip)
        reached.append([resumed.rip, resumed.rax & 255])
        assert len(reached) <= 2
    assert resumed.rsp == STACK + 4
    assert [getattr(resumed, names[i]) for i in (3, 5, 6, 7)] == [gp[i] for i in (3, 5, 6, 7)]
    expected, remote = profile
    assert [value for addr, value in reached if addr == CHILD_VOICE_RETURN] == ([] if expected is None else [expected])
    assert any(addr == REMOTE_ACTIVITY for addr, _ in reached) == remote
    admitted = resumed.rax & 255
    assert admitted in (0, 1)
    before = patches[RECORD - 8]
    raw = cpu.read(RECORD - 8, len(before))
    assert raw[:8] == before[:8] and raw[10:12] == before[10:12] and raw[0x74:] == before[0x74:]
    if expected:
        assert raw[9] == 1 and raw[8 + 0x30:8 + 0x3C] == struct.pack("<3f", 1., 1., 1.)
    return admitted, raw if admitted else before


def capture(image, scratch):
    modes = (
        (0, 1, 0, -1, 31, (0, 1, 1), 0x1F80),
        (1, 2, 0, -1, 1, (1, 0, 1), 0x1F80),
        (3, 4, 2, -1, -128, (1, 1, 4), 0x3F80),
        (2, -1, 2, 0, 77, (0, 0, 0), 0x5F80),
        (1, 0, -1, 1, 77, (0, 0, 0), 0x7F80),
        (3, 1, 3, -1, 0, (0, 0, 0), 0x1F80),
    )
    rows, banks, counts, voice_counts = [], [], Counter(), Counter()
    with OriginalAudioCpu(image, scratch / "original", 0x37F, 0x1F80, ((BANK, 0x20000),)) as cpu:
        reference_voice_component(cpu)
        for i, at in enumerate((RETURN, CHILD_VOICE_RETURN, REMOTE_ACTIVITY)):
            cpu.trace(6, cpu.debug_offset + i * 8, at)
        cpu.trace(6, cpu.debug_offset + 7 * 8, 0x15)
        _, _, example, _, _, _ = case_inputs(0, 1, 0, modes[0], 0, 0)
        source_pages = {address & ~0xFFF for address in example | voice_banks(0, 1) if address < BANK}
        source_pages.add(REMOTE_VTABLE & ~0xFFF)
        source_banks = {address: cpu.read(address, 0x1000).hex() for address in source_pages}
        for bank_index, (obj, regions) in enumerate(marker_inputs()):
            banks.append(source_banks | regions)

            def add(name, target, patches, fonts, gp, mxcsr, profile=(None, False)):
                admitted, record = original_case(cpu, regions, patches, gp, mxcsr, profile)
                rows.append(dict(bank=bank_index, name=name, target=target, gp=gp, fonts=fonts,
                                 mxcsr=mxcsr, dest=RECORD, admitted=admitted, bound=True, record=record.hex(),
                                 patches=[(address, raw.hex()) for address, raw in patches.items()]))
                return admitted

            for engine, status, mode in itertools.product((1, 9), (0, 1, 2, 3, 4, 5, -1, -128, None), modes):
                ordinal = len(rows)
                target, _, patches, fonts, gp, mxcsr = case_inputs(
                    obj, engine, status, mode, ordinal, (-37, 0, 25, 77, 200)[ordinal % 5])
                admitted = add(f"{engine}/{status}/{ordinal}", target, patches, fonts, gp, mxcsr)
                kind = "respawn" if status is None and admitted else "suppressed" if not admitted else "living"
                counts[kind] += 1
            for engine, owner, seed, (name, edits, active, remote) in itertools.product(
                    (1, 9), (1, 2), (0, 7, 15), VOICE_CASES):
                slot = (seed + bank_index * 3) & 15
                mode = (owner, owner, 0, -1, 1, (1, 1, 1), 0x1F80)
                target, _, patches, fonts, gp, mxcsr = case_inputs(
                    obj, engine, 0, mode, len(rows), 0, player_slot=slot)
                patches.update(voice_banks(slot, owner, **edits))
                assert add(f"{engine}/{owner}/{slot}/{name}", target, patches, fonts, gp, mxcsr, (active, remote))
                voice_counts[name] += 1
                if remote:
                    voice_counts["original_remote_method"] += 1
                if active:
                    voice_counts["white_accent"] += 1
    return dict(cases=rows, banks=banks), counts, voice_counts


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--xbe", type=Path, default=Path(NEW_DEFAULT))
    parser.add_argument("--report", type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"])
    image = Xbe(args.xbe)
    originals = body_hashes(image)
    fixture, counts, voice_counts = capture(image, scratch)
    assert counts["living"] and counts["respawn"] and counts["suppressed"]
    compare = scratch / "compare.cpp"
    compare.write_text(COMPARE)
    fixture_path = scratch / "cases.json"
    fixture_path.write_text(json.dumps(fixture, separators=(",", ":")))
    results = {}
    for compiler in ("g++", "clang++"):
        binary = scratch / compiler
        command = [compiler, "-std=c++20", "-O2", "-ffp-contract=off", "-frounding-math", "-fno-fast-math",
                   "-ffunction-sections", "-fdata-sections", "-Wl,--gc-sections", "-Isrc", "-Iinclude",
                   str(compare), *COMPILER_SOURCES, "-o", str(binary)]
        subprocess.run(command, cwd=ROOT, check=True)
        results[compiler] = subprocess.check_output([binary, fixture_path], text=True).strip()
        print(compiler, results[compiler], flush=True)
    report = {
        "status": "passed",
        "comparison": "Unchanged physical i386 CALL at 24B20D through 164FD0 to 24B212 versus the native CTF/Assault call hook, including the actual 53780 and registered SDK method",
        "original_sha256": NEW_PIN, "original_regions_sha256": originals,
        "source_sha256": {name: sha((ROOT / name).read_bytes()) for name in PINS},
        "validator_sha256": sha(Path(__file__).read_bytes()),
        "marker_fixture_sha256": sha(MARKERS.read_bytes()),
        "marker_inputs": MARKER_NAMES,
        "physical_calls": len(fixture["cases"]),
        "physical_production_hook_calls": sum(bool(all(row["fonts"])) and row["bound"]
                                               for row in fixture["cases"]),
        "physical_results": counts,
        "retained_voice_results": voice_counts,
        "remote_method": "380A90 → 535EF4 → 46F388 → 421510, with true index 2 and method 33DBC3 → 33D73F. The reference reaches the unchanged original SDK method and no provider result is supplied.",
        "compared": ["caller-consumed AL", "ESP cleanup", "callee-preserved GP registers",
                     "all published descriptor bytes and adjacent guards"],
        "suppressed": "The original caller skips the descriptor after AL=0. The native hook leaves that private storage untouched.",
        "results": results,
        "scratch": str(scratch),
    }
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + "\n")


if __name__ == "__main__":
    main()
