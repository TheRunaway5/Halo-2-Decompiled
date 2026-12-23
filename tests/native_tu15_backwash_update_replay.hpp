// Optional independent replay for the collision feature differential. The
// runner withholds the candidate's entire result from the physical observer.
#pragma once
#include <nlohmann/json.hpp>
#include <iostream>

namespace {
using Json = nlohmann::json;
#include "feature_external.inc"

void linked(WorldState& state, Word entry) {
    switch (entry) {
#include "feature_links.inc"
    case 0x123210: return run_123210(state);
    case 0x14ce30: return run_14ce30(state);
    default: throw std::logic_error("Unexpected collision feature replay entry");
    }
    throw std::runtime_error("Linked collision feature refused");
}

std::string hex_data(std::span<const std::byte> bytes) {
    constexpr char hex[] = "0123456789abcdef";
    std::string text;
    text.reserve(bytes.size() * 2);
    for (auto byte : bytes) {
        const auto v = std::to_integer<unsigned>(byte);
        text += hex[v >> 4];
        text += hex[v & 15];
    }
    return text;
}

Json replay(std::mt19937& rng, unsigned id, unsigned n, Word entry) {
    auto c = fixture(rng, n, entry);
    const Word stack = c.abi.gp[4], queue = base + (n % 5 == 3 ? 0xffd : 0);
    auto& m = c.memory;
    m.put(stack, 0x63000000);
    // The list walker now calls the actual children. Limit its indices
    // to the two adjacent faces in the input mesh.
    for (Word i = 0; i < 3; ++i) {
        const Word at = list + i * 0x404;
        m.put(at, n % 4 == 1 ? 0 : 1 + (n % 2));
        m.put(at + 4, 0);
        m.put(at + 8, 1);
        m.put(queue + i * 2, n % 7 == 2 ? 256 : n % 2, 2);
    }
    if (entry == 0x24edb0 || entry == 0x24eb60) {
        if (n % 3 == 2) m.put(surfaces + 8, 0x8001, 2);
    }

    Bank memory(m, Storage::pages);
    linked_child = linked;
    auto result = execute(memory, c, true,
        [&](WorldState& state) { linked(state, entry); return true; }, [](WorldState&) {});
    if (!result.admitted || !result.fault.empty())
        throw std::runtime_error("Replay " + std::to_string(id) + " interrupted " + result.fault);
    const auto& in = c.abi;
    const auto& out = result.abi;
    if (in.x87_depth != out.x87_depth) throw std::runtime_error("x87 depth changed");
    auto before = Json::array(), after = Json::array(), stores = Json::array(), live = Json::array();
    for (unsigned i = 0; i < in.x87_depth; ++i) {
        if (std::memcmp(&in.x87[i], &out.x87[i], 10)) throw std::runtime_error("x87 value changed");
        live.push_back(hex_data(std::as_bytes(std::span(&in.x87[i], 1)).first(10)));
    }
    for (const auto& e : result.stores) stores.push_back(Json{
        {"instruction", e.instruction}, {"address", e.address},
        {"before", hex_data(e.before)}, {"written", hex_data(e.written)}});
    auto bank = [&](Word at, unsigned count) {
        std::vector<std::byte> buffer(count);
        m.read(at, buffer);
        before.push_back(Json{{"address", at}, {"before", hex_data(buffer)}});
        memory.read(at, buffer);
        after.push_back(Json{{"address", at}, {"after", hex_data(buffer)}});
    };
    bank(0x44ac8c, 36);
    bank(0x46a0d0, 0x240);
    bank(stack - 512, 576);
    bank(bsp, 64);
    bank(planes, 32);
    bank(surfaces, 16);
    bank(edges, 96);
    bank(vertices, 128);
    bank(points, 96);
    bank(matrix, 52);
    if (entry == 0x1e6050) bank(output, 96);
    if (entry == 0x24edb0) for (Word i = 0; i < 3; ++i) bank(list + i * 0x404, 24);
    bank(queue, 8 + 8 * 32);
    bank(queue + 0x2008, 10 * 44);
    bank(queue + 0x4c08, 12 * 108);
    auto fp = [](const auto& abi) {
        return Json::array({abi.floating_point->x87_control_word, abi.x87_status, abi.floating_point->mxcsr});
    };
    Json candidate{{"boundary_gp", out.gp}, {"boundary_eflags", out.eflags}, {"boundary_xmm", out.xmm},
                   {"after_fp", fp(out)}, {"banks", after}, {"writes", stores}};
    return Json{{"id", id}, {"name", std::to_string(entry) + "_" + std::to_string(n)}, {"entry", entry},
                {"stop_pc", 0x63000000u}, {"stop_before_entries", Json::array()}, {"strict_writes", true},
                {"max_steps", 10000}, {"gp", in.gp}, {"eflags", in.eflags}, {"xmm", in.xmm},
                {"live_x87", live}, {"before_fp", fp(in)}, {"banks", before}, {"result", candidate},
                {"matrix", m.get(stack + 4)}, {"source", m.get(stack + 8)}};
}
} // namespace

int main() try {
    std::mt19937 rng(0x24edb0);
    constexpr Word entries[]{
#include "feature_entries.inc"
    };
    unsigned id = 0;
    for (const auto entry : entries)
        for (unsigned n = 0; n < 24; ++n) std::cout << replay(rng, id++, n, entry).dump() << '\n';
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
