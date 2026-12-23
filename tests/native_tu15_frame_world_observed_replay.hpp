// Optional physical samples of the four new bodies. The original i386
// observer stops at the first call, with its return address already pushed.
#pragma once
#include <iostream>
#include <nlohmann/json.hpp>

namespace {
using Json = nlohmann::json;
std::string hex_bytes(std::span<const std::byte> bytes) {
    constexpr char hex[] = "0123456789abcdef";
    std::string out;
    out.reserve(bytes.size() * 2);
    for (auto value : bytes) {
        const auto v = std::to_integer<unsigned>(value);
        out += hex[v >> 4];
        out += hex[v & 15];
    }
    return out;
}
Json xmm_words(const Snapshot &state) {
    auto lanes = Json::array();
    for (unsigned i = 0; i < 32; i += 4)
        lanes.push_back(Json::array({state.xmm[i], state.xmm[i + 1], state.xmm[i + 2], state.xmm[i + 3]}));
    return lanes;
}
Json replay(unsigned id, Case test) {
    constexpr Word stop = 0x63000000;
    const auto &o = owner(test.entry);
    const Word sp = stack + test.skew;
    test.stop = none;
    Bank start(test), memory(test);
    start.put(sp, stop);
    memory.put(sp, stop);
    memory.run(true);
    if ((!memory.children.empty() && memory.failure != 3) ||
        (memory.children.empty() && memory.failure) || memory.children.size() > 1 || !memory.views)
        throw std::logic_error("World physical sample missed its boundary");
    const auto &in = memory.initial, &out = memory.final;
    Word end = stop;
    if (!memory.children.empty()) {
        const auto &child = memory.children.front();
        end = child.target;
        for (const auto &route : routes) {
            if (route.site != child.site || !route.direct) continue;
            end = selected(child.target, SourcePhysicsContactImage::TitleUpdate15);
        }
    }
    auto before = Json::array(), after = Json::array(), stores = Json::array(), live = Json::array();
    if (in.fp.count != out.fp.count) throw std::runtime_error("x87 depth changed");
    for (unsigned i = 0; i < in.fp.count; ++i) {
        if (std::memcmp(&in.fp.lanes[i], &out.fp.lanes[i], 10)) throw std::runtime_error("x87 lane changed");
        live.push_back(hex_bytes(std::as_bytes(std::span(&in.fp.lanes[i], 1)).first(10)));
    }
    for (const auto &e : memory.stores)
        stores.push_back(Json{{"instruction", e.instruction + o.first - o.id}, {"address", e.address},
                              {"before", hex_bytes(e.before)}, {"written", hex_bytes(e.written)}});
    auto bank = [&](Word at, unsigned count) {
        auto offset = Bank::position(at, count);
        if (offset == none) throw std::runtime_error("invalid replay bank");
        before.push_back(Json{{"address", at}, {"before", hex_bytes(std::span(start.bytes).subspan(offset, count))}});
        after.push_back(Json{{"address", at}, {"after", hex_bytes(std::span(memory.bytes).subspan(offset, count))}});
    };
    bank(base, 0x6000);
    bank(0x4f6000, 0x2000);
    bank(0x50eb00, 0x300);
    for (Word addr : {0x46a0d0, 0x46a0dc, 0x46a0ec, 0x46a130, 0x46a104, 0x455dc4, 0x474d04,
                      0x474d10, 0x4ecc10, 0x4f54f4, 0x474c24, 0x48d1b0, 0x48d0a0, 0x4f9b5c,
                      0x52d68c, 0x52d690, 0x52be5c})
        bank(addr, 4);
    const auto fp = [&](const Snapshot &state) {
        const auto status = (state.fp.status & ~0x383fu) | (state.fp.top << 11) | state.status;
        return Json::array({test.cw, status, state.mxcsr});
    };
    auto stops = Json::array();
    switch (test.entry) {
    case 0x1dc1a0: stops = Json::array({0x1d7660, 0x184c50}); break;
    case 0x2287a0: stops = Json::array({0x17a0f0, 0x22e1b0, 0x22e390, 0x16e8a0}); break;
    case 0x31b950: stops = Json::array({0x3388a0}); break;
    }
    Json candidate{{"stopped_at", end}, {"boundary_gp", out.gp}, {"boundary_eflags", out.other | out.flags.bits()},
                   {"boundary_xmm", xmm_words(out)}, {"after_fp", fp(out)}, {"banks", after}, {"writes", stores}};
    return Json{{"id", id}, {"name", std::to_string(o.first) + "_" + std::to_string(test.mask)},
                {"entry", o.first}, {"stop_pc", stop}, {"stop_before_entries", stops}, {"max_steps", 4096},
                {"strict_writes", true}, {"gp", in.gp}, {"eflags", in.other | in.flags.bits()}, {"xmm", xmm_words(in)},
                {"before_fp", fp(in)}, {"live_x87", live}, {"banks", before}, {"result", candidate},
                {"matrix", start.peek(sp + 4)}, {"source", start.peek(sp + 8)}};
}
} // namespace

int main() try {
    unsigned id = 0;
    std::mt19937 rnd(0x1896u);
    for (const auto &o : owners) {
        if (!o.added) continue;
        for (Word i = 0; i < 24; ++i) {
            Case test{.entry = o.id};
            test.skew = i % 16;
            test.depth = i % 6;
            test.seed = Word(rnd());
            test.cw = 0x27f | (i % 4) << 10;
            test.csr = 0x1f80 | (i % 4) << 13;
            if (o.id == 0x1dc1a0) {
                constexpr Word masks[]{0, 1, 2, 4, 8, 16, 32, 192, 224, 1025, 2049, 3073};
                test.mask = masks[i % std::size(masks)];
                if (i % 12 == 5) test.left = test.right = 0;
            } else if (o.id == 0x2287a0) {
                constexpr Word masks[]{0, 8, 16, 24, 31, 24 | 32, 24 | 128, 24 | 512,
                                       24 | 32 | 4096, 24 | 64 | 512, 31 | 512 | 1024, 24 | 32 | 12288};
                test.mask = masks[i % std::size(masks)];
            } else if (o.id == 0x22c660) {
                test.mask = i % 6;
                test.left = i % 12 == 0 ? 0x7fc01111u : Word(rnd());
                test.right = i % 12 == 0 ? 0xffc02222u : Word(rnd());
            } else {
                test.mask = i % 4;
            }
            std::cout << replay(id++, test).dump() << '\n';
        }
    }
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
