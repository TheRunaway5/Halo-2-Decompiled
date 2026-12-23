#pragma once
#include "physics/runtime/native_tu15_affine_inverse.hpp"
#include "physics/runtime/native_tu15_camera_instance_admission.hpp"
#include "physics/runtime/native_tu15_camera_instance_bitmap.hpp"
#include "physics/runtime/native_tu15_stack_probe_abi.hpp"
#include "physics/runtime/native_bsp_contact_tree.hpp"
#include "physics/runtime/native_tu15_observed_segment_sphere.hpp"
#include <nlohmann/json.hpp>
#include <iostream>

namespace {
using Json = nlohmann::json;
namespace external {
void run_1e6150(WorldState& s) {
    using namespace native_bsp_contact_visit_detail;
    visit_sphere_tree<true, tu15>(s, [](WorldState& node) {
        visit_projected_tree<true, tu15>(node, [](WorldState& leaf) {
            visit<true, tu15>(leaf, [](WorldState& segment, auto, auto) {
                native_tu15_observed_segment_sphere::test<ImageLayout<tu15>::intersects, true>(segment);
            });
        });
    });
}
#include "probe_external.inc"
}

// These executions link the real stack probe, BSP walk, object filter,
// vertex append and nested sphere queries. No child results are supplied.
void linked(WorldState& s, Word target) {
    auto child_route = [](WorldState& v, Word next, Word) { linked(v, next); };
    switch (target) {
#include "probe_routes.inc"
    case 0x16cf00:
    case 0x16d2a0:
    case 0x16d0e0:
        if (owner(target).candidate(s)) return;
        break;
    }
    throw std::logic_error("Unlinked sphere route " + std::to_string(target));
}

// A directed four-edge surface shared by the world and instance BSPs.
// Keep collision leaf records separate from the structure leaf mapping.
void surface(Memory& m, Word output) {
    constexpr Word records = bsp + 0x380, references = bsp + 0x3a0, faces = bsp + 0x3c0;
    constexpr Word edges = bsp + 0x400, vertices = bsp + 0x480;
#include "probe_constants.inc"
    for (const Word tree : {bsp, definitions + 112}) {
        m.put(tree + 20, records);
        m.put(tree + 28, references);
        m.put(tree + 44, faces);
        m.put(tree + 52, edges);
        m.put(tree + 60, vertices);
    }
    m.put(records + 1, 1, 1);
    m.put(references, 0x80008000);
    // The reverse face references the opposite winding of the same
    // plane. Its shared edges survive the coplanar face filter.
    m.put(faces + 8, 0x8000, 2);
    for (Word i = 0; i < 4; ++i) {
        const Word next = (i + 1) % 4;
        m.put(edges + 12 * i, i | (next << 16));
        m.put(edges + 12 * i + 4, next);
        m.put(edges + 12 * i + 8, 0x00010000);
        m.put(vertices + 16 * i, i == 1 || i == 2 ? one : 0);
        m.put(vertices + 16 * i + 4, i >= 2 ? one : 0);
        m.put(vertices + 16 * i + 12, i);
    }
    m.put(output + 0x4c08, 0);
    m.put(output + 0x5000, 0);
}

std::string hex_data(std::span<const std::byte> bytes) {
    constexpr char digits[] = "0123456789abcdef";
    std::string result;
    result.reserve(bytes.size() * 2);
    for (auto byte : bytes) {
        const auto value = std::to_integer<unsigned>(byte);
        result += digits[value >> 4];
        result += digits[value & 15];
    }
    return result;
}

Json replay(std::mt19937& rng, Word entry, unsigned n, unsigned id) {
    auto c = fixture(rng, entry, n);
    auto& m = c.memory;
    const auto& in = c.abi;
    const Word stack = in.gp[4];
    m.put(stack, 0x63000000);
    if (entry != 0x16d0e0 && n >= 16) surface(m, m.get(stack + (entry == 0x16cf00 ? 24 : 32)));
    linked_child = linked;
    Bank memory(m, Storage::pages);
    const auto result = execute(memory, c, true,
        [&](WorldState& s) { linked(s, entry); return true; }, [](WorldState&) {});
    if (!result.admitted || !result.fault.empty())
        throw std::runtime_error("Sphere replay " + std::to_string(id) + " failed " +
                                 result.fault + " at " + std::to_string(result.cursor));
    const auto& out = result.abi;
    if (in.x87_depth != out.x87_depth) throw std::logic_error("Sphere x87 depth");
    auto before = Json::array(), after = Json::array(), live = Json::array(), stores = Json::array();
    for (unsigned i = 0; i < in.x87_depth; ++i) {
        if (std::memcmp(&in.x87[i], &out.x87[i], 10)) throw std::logic_error("Sphere x87 lane");
        live.push_back(hex_data(std::as_bytes(std::span(&in.x87[i], 1)).first(10)));
    }
    for (const auto& e : result.stores)
        stores.push_back(Json{{"instruction", e.instruction}, {"address", e.address},
                              {"before", hex_data(e.before)}, {"written", hex_data(e.written)}});

    // Include complete input and output pages, combining adjacent pages
    // so even unaligned stack and result-array stores have one owner.
    // The physical XBE itself owns the immutable dispatch table in .text.
    for (auto it = m.pages.begin(); it != m.pages.end();) {
        const Word page = it->first;
        auto end = page;
        do { ++it; ++end; } while (it != m.pages.end() && it->first == end);
        if (page == (0x16d27c >> 12)) continue;
        const Word at = page * 4096;
        std::vector<std::byte> data((end - page) * 4096);
        m.read(at, data);
        before.push_back(Json{{"address", at}, {"before", hex_data(data)}});
        memory.read(at, data);
        after.push_back(Json{{"address", at}, {"after", hex_data(data)}});
    }
    auto fp = [](const auto& abi) {
        return Json::array({abi.floating_point->x87_control_word, abi.x87_status, abi.floating_point->mxcsr});
    };
    Json candidate{{"boundary_gp", out.gp}, {"boundary_eflags", out.eflags}, {"boundary_xmm", out.xmm},
                   {"after_fp", fp(out)}, {"banks", after}, {"writes", stores}};
    return Json{{"id", id}, {"name", std::to_string(entry) + "_" + std::to_string(n)}, {"entry", entry},
                {"stop_pc", 0x63000000u}, {"stop_before_entries", Json::array()}, {"strict_writes", true},
                {"max_steps", 20000}, {"gp", in.gp}, {"eflags", in.eflags}, {"xmm", in.xmm},
                {"live_x87", live}, {"before_fp", fp(in)}, {"banks", before}, {"result", candidate},
                {"matrix", m.get(stack + 4)}, {"source", m.get(stack + 8)}};
}
} // namespace

int main() try {
    unsigned id = 0;
    std::mt19937 rng(0x16d2a0);
    for (Word entry : entries)
        for (unsigned n = 0; n < 24; ++n) std::cout << replay(rng, entry, n, id++).dump() << '\n';
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
