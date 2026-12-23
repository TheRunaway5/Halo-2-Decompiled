// TU1.5 ShadowFrame bounds and segment clipping. Exercise aliases, rejects,
// reverse REP direction, interpolation and the optional output buffers.
#include "native_tu15_movement_differential.hpp"
#include "rendering/shadows/native_tu15_shadow_culling.hpp"
#ifdef HALO2_CULLING_ORIGINAL
#include <nlohmann/json.hpp>
#endif

using namespace frame_misc_harness;
using namespace movement_differential;
namespace {
constexpr Word expand_entry = 0x122130, clip_entry = 0x1681c0;
constexpr Word camera = 0x61000100, points = 0x61000500, projected = 0x61000900;
constexpr Word bounds = 0x61000c00, output_count = 0x61000d00, stack = 0x61001800;
constexpr Word empty = 0x55655c;
#include "shadow_culling.inc"

struct Owner {
    Word entry;
    void (*original)(WorldState&);
    bool (*candidate)(WorldState&);
    std::span<const Word> sites;
};
constexpr Owner owners[]{
#include "shadow_owners.inc"
};

Case fixture(Word entry, Word n) {
    Case c;
    std::mt19937 rng(entry + n);
    random_abi(rng, c, stack);
    auto& m = c.memory;
    auto& g = c.abi.gp;
    c.abi.eflags &= ~0x400u;
    const Word k = n % 40;
    m.put(stack, 0x63000000);
    auto scalar = [&](Word at, float value) { m.put(at, std::bit_cast<Word>(value)); };
    auto vector = [&](Word at, float x, float y, float z) {
        scalar(at, x); scalar(at + 4, y); scalar(at + 8, z);
    };
    m.put(0x474d40, empty);
    m.put(0x46a5a0, 0x37800006);
    m.put(0x46a340, 0xb7800006);
    m.put(0x46a30c, 0xb8d1b717);
    m.put(0x46a0d0, 0x3f800000);
    m.put(0x46a0dc, 0xbf800000);
    for (Word i = 0; i < 6; ++i) {
        const Word value = i & 1 ? 0xff7fffff : 0x7f7fffff;
        m.put(empty + 4 * i, value);
        m.put(bounds + 4 * i, value);
    }
    if (entry == expand_entry) {
        constexpr Word counts[]{7, 7, 1, 0, 4, 2, 3, 8, 5, 9, 11, 0xffffffff};
        g[0] = k == 8 ? points + 4 : bounds;
        g[2] = k < std::size(counts) ? counts[k] : rng() % 33;
        g[3] = k == 9 ? 0x61000ffb : points;
        for (Word i = 0; i < 32; ++i) {
            float v = float(i) - 2;
            if (k == 1) v = -v;
            vector(g[3] + 12 * i, v, v + 1, v - 2);
            if (n >= 12)
                for (Word j = 0; j < 3; ++j) m.put(g[3] + 12 * i + 4 * j, rng());
        }
        return c;
    }
    scalar(camera + 4, k == 2 ? 2.f : k == 9 ? -1.f : 1.f);
    vector(camera + 8, 1, 0, 0);
    vector(camera + 0x14, 0, 1, 0);
    vector(camera + 0x20, 0, 0, 1);
    vector(camera + 0x2c, .25f, -.5f, 0);
    vector(camera + 0x54, 0, 0, 1);
    m.put(camera + 0x84, k != 5 && k != 6, 1);
    m.put(camera + 0x85, k == 5, 1);
    scalar(camera + 0xb0, .125f);
    vector(camera + 0xb4, 0, 0, -10);
    vector(camera + 0xe4, 0, 0, 0);
    constexpr Word counts[]{6, 2, 4, 0, 1, 5, 3, 8, 2, 2, 2, 2, 24, 32, 2, 4};
    Word count = k < std::size(counts) ? counts[k] : rng() % 33;
    Word input = k == 13 ? 0x61000ffb : points;
    m.put(stack + 4, camera);
    scalar(stack + 8, k == 8 ? -1 : 0);
    m.put(stack + 12, input);
    m.put(stack + 16, count);
    m.put(stack + 20, k == 7 ? 0 : k == 14 ? bounds : k == 15 ? camera + 4 : projected);
    m.put(stack + 24, k == 7 || k == 4 ? 0 : output_count);
    m.put(stack + 28, k == 16 ? empty : bounds);
    m.put(stack + 32, k == 7 || k == 10 ? 0 : 1);
    m.put(stack + 36, k == 7 || k == 8 || k == 11 ? 0 : 1);
    for (Word i = 0; i < 32; ++i) {
        constexpr float depth[]{-1, 1, 1, -2, -3, -4, -20, -20};
        vector(input + 12 * i, float(i) - 2, 3 - float(i), depth[i % 8]);
    }
    if (k == 1) {
        vector(input, 1, 0, 1);
        vector(input + 12, 0, 1, 2);
    } else if (k == 2) {
        vector(input, 1, 0, -20);
        vector(input + 12, 0, 1, -2);
        vector(input + 24, 0, -2, -3);
        vector(input + 36, -1, 1, -20);
    } else if (k == 8) {
        // The two plane tests straddle the tolerance, but the direction
        // rounds to (131072,-131072,0) and has exactly zero dot product.
        vector(camera + 0x54, -1, -1, 0);
        vector(input, 0, -.002f, -1);
        vector(input + 12, 131072, -131072, -1);
        c.mxcsr = c.abi.floating_point->mxcsr = 0x1f80;
    } else if (k == 11) {
        c.abi.eflags |= 0x400;
    } else if (k >= 17) {
        const auto varying = [&] { return float(int(rng() % 129) - 64) / 4.f; };
        for (Word i = 0; i < count; ++i) {
            vector(input + 12 * i, varying(), varying(), varying());
            if (n % 5 == 0) m.put(input + 12 * i, rng());
        }
        for (Word i = 1; i <= 13; ++i) scalar(camera + 4 * i, varying());
        vector(camera + 0x54, varying(), varying(), varying());
        m.put(stack + 32, rng() & 1);
        m.put(stack + 36, rng() & 1);
        if (n % 7 == 0) m.put(camera + 4, 0x7fc01813);
        if (n % 11 == 0) m.put(camera + 0x54, 0x7f800123);
    }
    return c;
}

bool validate(const Owner& owner, unsigned cases) {
    const auto [entry, original, candidate, sites] = owner;
    std::set<Word> missing(sites.begin(), sites.end());
    TotalsByKind t;
    for (unsigned n = 0; n < cases; ++n) {
        auto c = fixture(entry, n);
        c.on_observed_instruction = [&](Word pc) { missing.erase(pc); };
        if (!check(entry, n, c, t, original, candidate, 12)) return false;
        if (n >= 12 && !missing.empty()) {
            c.full_observation = true;
            Bank copy(c.memory);
            const auto result = execute(copy, c, false, candidate, original);
            if (!result.fault.empty()) throw std::runtime_error(result.fault);
        }
    }
    if (!t.read_faults || !t.fast_pages || !t.views || !t.instruction_fallbacks)
        throw std::runtime_error("Missing culling memory path");
    std::printf(R"({"entry":"%x","cases":%u,"compared":%llu,"faults":%llu,"ordered_accesses":%u,)"
                R"("stores":%llu,"read_faults":%u,"write_faults":%u,)"
                R"("observer_faults":%u,"direct_pages":%u,"views":%u,)"
                R"("instruction_fallbacks":%u,"sites":%zu})" "\n",
                entry, cases, (unsigned long long)t.total.compared, (unsigned long long)t.total.faults,
                t.ordered_accesses, (unsigned long long)t.total.stores, t.read_faults, t.write_faults,
                t.observer_faults, t.fast_pages, t.views, t.instruction_fallbacks, sites.size() - missing.size());
    if (!missing.empty()) {
        for (Word pc : missing) std::fprintf(stderr, "Missing path %x in %x\n", pc, entry);
        return false;
    }
    return true;
}
#ifdef HALO2_CULLING_ORIGINAL
using Json = nlohmann::json;
std::string hex_bytes(std::span<const std::byte> bytes) {
    constexpr char digits[] = "0123456789abcdef";
    std::string text;
    text.reserve(bytes.size() * 2);
    for (const auto byte : bytes) {
        const auto v = std::to_integer<unsigned>(byte);
        text += digits[v >> 4];
        text += digits[v & 15u];
    }
    return text;
}

Json live(const SourcePhysicsWorldRuntimeAbi& abi) {
    auto values = Json::array();
    for (unsigned n = 0; n < abi.x87_depth; ++n)
        values.push_back(hex_bytes(std::as_bytes(std::span(&abi.x87[n], 1)).first(10)));
    return values;
}
Json controls(const SourcePhysicsWorldRuntimeAbi& abi) {
    return Json::array({abi.floating_point->x87_control_word, abi.x87_status, abi.floating_point->mxcsr});
}

Json banks(Memory& memory, const char* key) {
    auto values = Json::array();
    for (auto [address, bytes] : {std::pair{0x46a0d0u, 0x4d4u}, {0x474d40u, 4u},
                                  {empty, 24u}, {0x61000000u, 0x2000u}}) {
        std::vector<std::byte> data(bytes);
        memory.Memory::read(address, data);
        values.push_back(Json{{"address", address}, {key, hex_bytes(data)}});
    }
    return values;
}

// The external i386 observer receives the inputs alone. The comparison
// checks every store, all bytes, register lanes and the live x87 prefix.
void emit_inputs() {
    unsigned id = 0;
    for (const auto& [entry, original, candidate, sites] : owners) {
        for (Word n = 0; n < 40; ++n) {
            auto c = fixture(entry, n);
            auto& m = c.memory;
            for (Word p = 0x61000000; p < 0x61002000; p += 4096) m.page(p, true);
            const auto& in = c.abi;
            Bank fast(m, Storage::pages);
            const auto out = execute(fast, c, true, candidate, original);
            if (!out.admitted || !out.fault.empty()) throw std::runtime_error("Incomplete candidate path");
            auto stores = Json::array();
            for (const auto& change : out.stores)
                stores.push_back(Json{{"instruction", change.instruction}, {"address", change.address},
                                      {"before", hex_bytes(change.before)}, {"written", hex_bytes(change.written)}});
            Json observed{{"gp", out.abi.gp}, {"eflags", out.abi.eflags}, {"xmm", out.abi.xmm},
                          {"fp", controls(out.abi)}, {"after", banks(fast, "after")}, {"writes", stores}};
            if (live(in) != live(out.abi)) throw std::runtime_error("Unexpected x87 stack change");
            Json row{{"id", id++}, {"name", "culling_" + std::to_string(entry) + "_" + std::to_string(n)},
                     {"entry", entry}, {"stop_pc", 0x63000000}, {"stop_before_entries", Json::array()},
                     {"strict_writes", true}, {"max_steps", 10000}, {"gp", in.gp}, {"eflags", in.eflags},
                     {"xmm", in.xmm}, {"live_x87", live(in)}, {"before_fp", controls(in)},
                     {"matrix", m.get(stack + 4)}, {"source", m.get(stack + 8)},
                     {"stack_arguments", Json::array({m.get(stack + 12), m.get(stack + 16)})},
                     {"banks", banks(m, "before")}, {"candidate", observed}};
            std::puts(row.dump().c_str());
        }
    }
}
#endif
} // namespace

int main(int argc, char** argv) try {
    if (argc != 3) return 2;
    const auto requested = unsigned(std::stoul(argv[1]));
    const std::string mode = argv[2];
#ifdef HALO2_CULLING_ORIGINAL
    if (mode == "physical") {
        emit_inputs();
        return 0;
    }
#endif
    for (const auto& owner : owners)
        if (!validate(owner, requested)) return 1;
} catch (const std::exception& e) {
    std::fprintf(stderr, "Culling comparison failed: %s\n", e.what());
    return 1;
}
