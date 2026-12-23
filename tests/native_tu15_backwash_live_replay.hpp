#pragma once
#include <nlohmann/json.hpp>
#include <iostream>
#include "physics/runtime/native_tu15_node_descriptor_lookup.hpp"
#include "physics/runtime/native_tu15_node_resource_lifecycle.hpp"

// Stop on the actual first child, before supplying any child result.
// Routes with no child return all the way to the caller. Both the raw
// inputs and the independently computed outputs live only in scratch.
namespace {
using Json = nlohmann::json;

namespace animation {
#include "callback_leaves.inc"
}

void invoke_animation(WorldState& state, Word target) {
    switch (target) {
    case 0x111e00:
        if (candidate_111e00(state)) return;
        break;
    case 0x1e3150: return animation::run_1e3150(state);
    case 0x1e5c80: return animation::run_1e5c80(state);
    case 0x1e30d0: return animation::run_1e30d0(state);
    case 0x1e3100: return animation::run_1e3100(state);
    }
    throw std::runtime_error("Unbound animation child " + std::to_string(target));
}

std::string hex_data(std::span<const std::byte> bytes) {
    constexpr char digits[] = "0123456789abcdef";
    std::string text;
    text.reserve(bytes.size() * 2);
    for (const auto b : bytes) {
        const auto v = std::to_integer<unsigned>(b);
        text += digits[v >> 4];
        text += digits[v & 15];
    }
    return text;
}

Json replay(Word entry, unsigned n, unsigned id, bool connect_animation = false) {
    auto c = make_case(entry, n);
    auto& m = c.memory;
    linked_animation = connect_animation;
    if (connect_animation) {
        // Resolve a descriptor from the primary graph, then search the
        // two key frames through the real animation children. This second
        // series runs straight through the shift preceding 1E3150.
        const Word manager = n == 7 ? object - 300 : object + 420;
        m.put(manager + 4, 0xffff, 2);
        if (n != 11) m.put(manager + 6, 0, 2);
        m.put(0x51df20, 0, 1);
        m.put(definition + 48, body);
        m.put(body + 76, n == 3 ? 0 : 2);
        m.put(body + 80, items);
        m.put(items, 0x00020000);
        m.put(items + 4, 0x00030001);
    }
    // A full profiling buffer avoids making cycle counts into inputs.
    // The in-process comparison covers all three insertion paths.
    m.put(0x48c978, profile);
    c.timestamp_counter = {};
    if (entry == 0x313790) c.abi.x87_status &= ~0x200u;
    Bank bank(m, Storage::pages);
    stopped_child = 0;
    const auto result = execute(bank, c, true, [entry](WorldState& state) {
        switch (entry) {
#include "callback_links.inc"
        }
        throw std::logic_error("Unknown LiveSupport replay owner");
    }, [](WorldState&) {});
    if (stopped_child ? result.fault != "First child" : !result.admitted || !result.fault.empty())
        throw std::runtime_error("Replay stopped unexpectedly " + result.fault);
    const auto& in = c.abi;
    const auto& out_abi = result.abi;
    Json before = Json::array(), after = Json::array(), writes = Json::array(), live = Json::array();
    if (in.x87_depth != out_abi.x87_depth) throw std::runtime_error("LiveSupport x87 depth changed");
    for (unsigned i = 0; i < in.x87_depth; ++i) {
        if (std::memcmp(&in.x87[i], &out_abi.x87[i], 10)) throw std::runtime_error("Live x87 value changed");
        live.push_back(hex_data(std::as_bytes(std::span(&in.x87[i], 1)).first(10)));
    }
    for (const auto& event : result.stores) {
        writes.push_back(Json{{"instruction", event.instruction}, {"address", event.address},
                              {"before", hex_data(event.before)}, {"written", hex_data(event.written)}});
    }
    // The bridge provides zero-filled pages. Include each nonzero input
    // block and every designated output range, regardless of the path taken.
    std::set<Word> blocks;
    for (const auto& [number, bytes] : m.pages) {
        for (Word offset = 0; offset < 4096; offset += 64) {
            const auto start = bytes->begin() + offset;
            if (std::any_of(start, start + 64, [](std::byte b) { return b != std::byte{}; }))
                blocks.insert((number << 12) + offset);
        }
    }
    for (Word at = stack - 768; at <= stack; at += 64) blocks.insert(at);
    for (Word at : {out, body, agent, other, items, replacement, list, collector, parent, linked,
                    rows + 72, object + 300, linked + 344, shape + 168, allocator + 168, fs})
        blocks.insert(at & ~63u);
    for (Word at : blocks) {
        std::array<std::byte, 64> buffer{};
        if (m.pages.contains(at >> 12)) m.read(at, buffer);
        before.push_back(Json{{"address", at}, {"before", hex_data(buffer)}});
        if (bank.pages.contains(at >> 12)) bank.read(at, buffer);
        after.push_back(Json{{"address", at}, {"after", hex_data(buffer)}});
    }
    auto fp = [](const auto& abi) {
        return Json::array({abi.floating_point->x87_control_word, abi.x87_status, abi.floating_point->mxcsr});
    };
    Json output{{"boundary_gp", out_abi.gp}, {"boundary_eflags", out_abi.eflags}, {"boundary_xmm", out_abi.xmm},
                {"after_fp", fp(out_abi)}, {"banks", after}, {"writes", writes},
                {"stopped_at", stopped_child ? stopped_child : 0x63000000u}};
    return Json{{"id", id}, {"name", std::to_string(entry) + "_" + std::to_string(n)}, {"entry", entry},
                {"stop_pc", 0x63000000u}, {"strict_writes", true}, {"max_steps", 10000}, {"linked", connect_animation},
                {"gp", in.gp}, {"eflags", in.eflags}, {"xmm", in.xmm},
                {"live_x87", live}, {"before_fp", fp(in)}, {"banks", before}, {"result", output},
                {"matrix", m.get(stack + 4)}, {"source", m.get(stack + 8)}};
}
} // namespace

int main() try {
    unsigned id = 0;
    for (Word entry : {
#include "callback_entries.inc"
    }) {
        for (unsigned n = 0; n < 24; ++n)
            std::cout << replay(entry, n, id++).dump() << '\n';
    }
    for (Word entry : {0x111e00u, 0x116ab0u})
        for (unsigned n = 0; n < 24; ++n)
            std::cout << replay(entry, n, id++, true).dump() << '\n';
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
