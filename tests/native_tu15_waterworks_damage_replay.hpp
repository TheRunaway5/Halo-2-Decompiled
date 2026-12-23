// Optional independent replay for the area damage differential. The
// runner withholds the candidate's entire result from the physical observer.
#pragma once
#include <nlohmann/json.hpp>
#include <iostream>

namespace {
using Json = nlohmann::json;
struct ExternalEntry : std::exception {
    const char* what() const noexcept override { return "external area damage child"; }
};
Word stopped = 0;
using combat::native_single_spill;
#include "damage_external.inc"

void linked(WorldState& state, Word entry) {
    switch (entry) {
#include "damage_links.inc"
    default:
        stopped = entry;
        throw ExternalEntry{};
    }
    throw std::runtime_error("Linked damage owner refused");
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
    const Word stack = c.abi.gp[4];
    auto& m = c.memory;
    m.put(stack, 0x63000000);
    m.put(tags, 0);
    m.put(blocks, 0);
    m.put(players, 0);
    m.put(object_pool + 36, 12);
    m.put(object_pool + 56, 3);
    m.put(headers, unit >> 16, 2);
    m.put(headers + 3, 0, 1);
    m.put(0x4eabc8, 0);
    m.put(0x4eabcc, n);
    m.put(data + 16, 0xffff, 2);
    m.put(data + 32, 0xffff, 2);
    if (entry == 0xd91d0) {
        m.put(game + 12, 4, 1);
        m.put(definition + 100, 0);
    }
    // The physical executable already contains this table in .text.
    m.put(0xd981c, 0xd9619);
    m.put(0xd9820, 0xd964a);
    m.put(0xd9824, 0xd967e);
    m.put(0xd9828, 0xd9689);
    if (entry == 0xd9a30) {
        m.put(data, tag);
        m.put(definition + 0x400 + 56, none);
        m.put(definition + 44, 0);
        m.put(game + 12, 4, 1);
        m.put(object + 180, none);
        if (n % 4 == 0) m.put(headers + 2, 16, 1);
        if (n % 4 == 1) m.put(definition + 4, half);
        if (n % 4 == 2) m.put(definition + 4, two);
        if (n % 7 == 2) m.put(object + 170, 5, 1);
    }
    Bank memory(m, Storage::pages);
    stopped = 0;
    linked_child = linked;
    auto result = execute(memory, c, true,
        [&](WorldState& state) { linked(state, entry); return true; }, [](WorldState&) {});
    if (stopped ? result.fault != ExternalEntry{}.what() : !result.admitted || !result.fault.empty())
        throw std::runtime_error("Damage replay " + std::to_string(id) + " interrupted " + result.fault);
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
    bank(0x46a0cc, 0x628);
    bank(0x474d10, 4);
    bank(0x4eabc8, 8);
    bank(0x4ecbd0, 4);
    bank(0x4f0414, 4);
    bank(0x4f3218, 4);
    bank(0x4f3cd8, 4);
    bank(0x4f54f4, 4);
    bank(0x52be5c, 4);
    bank(stack - 1792, 1856);
    bank(object_pool, 76);
    bank(headers, 36);
    for (Word i = 0; i < 3; ++i) bank(object + i * 0x400, 0x180);
    bank(tags, 32);
    bank(definition, 144);
    bank(definition + 0x400, 192);
    bank(data, 136);
    bank(point, 12);
    bank(direction, 16);
    bank(axis, 12);
    bank(flag, 1);
    bank(game, 20);
    bank(physics, 76);
    bank(response, 120);
    bank(blocks, 4 * 96);
    bank(state, 4 * 128);
    bank(position + 112, 12);
    bank(player_pool, 76);
    bank(players, 0x460);
    bank(mask, 4);
    auto fp = [](const auto& abi) {
        return Json::array({abi.floating_point->x87_control_word, abi.x87_status, abi.floating_point->mxcsr});
    };
    Json candidate{{"stopped_at", stopped ? stopped : 0x63000000u}, {"boundary_gp", out.gp}, {"boundary_eflags", out.eflags}, {"boundary_xmm", out.xmm},
                   {"after_fp", fp(out)}, {"banks", after}, {"writes", stores}};
    return Json{{"id", id}, {"name", std::to_string(entry) + "_" + std::to_string(n)}, {"entry", entry},
                {"stop_pc", 0x63000000u}, {"stop_before_entries", Json::array({
#include "damage_stops.inc"
                })}, {"strict_writes", true},
                {"max_steps", 10000}, {"gp", in.gp}, {"eflags", in.eflags}, {"xmm", in.xmm},
                {"live_x87", live}, {"before_fp", fp(in)}, {"banks", before}, {"result", candidate},
                {"matrix", m.get(stack + 4)}, {"source", m.get(stack + 8)}};
}
} // namespace

int main() try {
    std::mt19937 rng(0xd91d0);
    constexpr Word entries[]{
#include "damage_entries.inc"
    };
    unsigned id = 0;
    for (const auto entry : entries)
        for (unsigned n = 0; n < 24; ++n) std::cout << replay(rng, id++, n, entry).dump() << '\n';
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
