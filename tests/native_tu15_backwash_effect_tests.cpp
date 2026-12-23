// Isolate the four CombatAction TU1.5 collision owners, including the
// original normalize-vector child. The validator produces only the private
// .inc files and the executable, all inside the managed scratch directory.
#include "native_tu15_movement_differential.hpp"
#ifdef HALO2_BACKWASH_ORIGINAL
#include <nlohmann/json.hpp>
#endif
#include "gameplay/units/native_tu15_backwash_effect.hpp"

using namespace frame_misc_harness;
using namespace movement_differential;
namespace {
constexpr Word stack = 0x61000980, work = 0x61001000, point = 0x61000100, ray = 0x61000200;
constexpr Word fraction = 0x61000300, normal = 0x61000400, result = 0x61000500;
constexpr Word vertex = 0x24f4b0, edge = 0x24f670, face = 0x24f9c0, nearest = 0x24fcc0;
constexpr Word none = 0xffffffff;
using Vec = std::array<float, 3>;

template<class Fn> void visit(WorldState& s, Word entry, Word after, Fn body) {
    returns.insert(after);
    log_call(mix(entry_hash(s, entry), after));
    if (after == reject_child) {
        s.gp[2] = 0x9708e63;
        s.flags.minus(4, 8, 4);
        throw std::runtime_error("Interrupted ray child");
    }
    body(s);
    if (after == trace_after) activate_trace();
}
void dispatch(WorldState&, Word, Word, bool);

#include "backwash_effect.inc"

void dispatch(WorldState& s, Word target, Word pc, bool tail) {
    if (tail || target != 0x30bd0 || (pc != 0x24f5fe && pc != 0x24f95a))
        throw std::logic_error("Unexpected normalization call");
    visit(s, target, pc + 5, run_30bd0);
}

struct Owner {
    Word entry;
    void (*original)(WorldState&);
    bool (*candidate)(WorldState&);
};
constexpr Owner entries[]{
#include "backwash_cases.inc"
};

std::set<Word> coverage(Word entry) {
    switch (entry) {
#include "backwash_sites.inc"
    default: throw std::logic_error("Unexpected collision entry");
    }
}

Case fixture(std::mt19937& rng, Word n, Word owner) {
    Case c;
    random_abi(rng, c, stack);
    c.census_child_range = {0x30bd0, 0x30c3c};
    // Keep room for the nested normalize routine except in dedicated x87
    // stack overflow probes. Live values and control words remain varied.
    c.abi.x87_depth %= 4;
    auto& m = c.memory;
    auto& gp = c.abi.gp;
    auto scalar = [&](Word address, float v) { m.put(address, std::bit_cast<Word>(v)); };
    auto vector = [&](Word address, Vec v) {
        for (Word i = 0; i < v.size(); ++i) scalar(address + 4 * i, v[i]);
    };
    auto metadata = [&](Word address) {
        for (Word i = 0; i != 16; i += 4) m.put(address + i, rng());
    };
    constexpr std::uint16_t axes[]{2,1,0, 1,2,0, 0,2,1, 2,0,1, 1,0,2, 0,1,2};
    for (Word i = 0; i < std::size(axes); ++i) m.put(0x44ac8c + 2 * i, axes[i], 2);
    m.put(0x45695c, 0x7f7fffff);
    m.put(0x46a0ec, 0x38d1b717);
    m.put(0x46a30c, 0xb8d1b717);
    m.put(0x46a0d0, 0x3f800000);
    m.put(0x46a0e8, 0);
    m.put(stack, 0x63000000);
    Word data = work, p = point, d = ray, t = fraction, plane = normal, hit = result;
    Vec start{0, 0, 2}, delta{0, 0, -4}, center{}, a{-1, 0, 0}, axis{2, 0, 0};
    Vec up{0, 0, 1};
    float radius = 1, distance = 0, width = 1;
    Word axes_index = 2, sign = 1, count = 4;
    Word spheres = 1, edges = 1, surfaces = 1;
    switch (n) {
    case 0: break; // Simultaneous vertex, edge and surface contact.
    case 1: start = {}; break;
    case 2: delta = {}; break;
    case 3: start = {0, 0, -2}; delta = {0, 0, 4}; break;
    case 4: start = {-3, 0, 2}; delta = {4, 0, -4}; break;
    case 5: start = {3, 0, 2}; delta = {-4, 0, -4}; break;
    case 6: start = {2, 0, 2}; break;
    case 7: start = {0, 2, 2}; break;
    case 8: start = {0, 0, .5f}; delta = {3, 0, 0}; break;
    case 9: start = {0, 0, .5f}; delta = {-3, 0, 0}; break;
    case 10: start = {0, 0, -.5f}; delta = {0, 0, -.25f}; break;
    case 11: start = {0, 0, .5f}; delta = {0, 0, 2}; break;
    case 12: delta = {0, 0, -.25f}; break;
    case 13: delta = {0, 0, 2}; break;
    case 14: spheres = 0; break;
    case 15: spheres = edges = 0; break;
    case 16: start = {-2, 0, 2}; delta = {5, 0, -4}; break;
    case 17: start = {2, 0, 2}; delta = {-5, 0, -4}; break;
    case 18: start = {-5, 0, 2}; delta = {5, 0, -4}; break;
    case 19: start = {5, 0, 2}; delta = {-5, 0, -4}; break;
    case 20: start = {-2, 0, 2}; break;
    case 21: delta = {0, 0, 0.00001f}; start = {0, 0, -.01f}; break;
    case 22: count = 0; break;
    case 23: count = none; break;
    case 24: spheres = edges = surfaces = 0xffff; break;
    case 25: spheres = edges = surfaces = 2; break;
    case 26: width = -.5f; radius = 0; break;
    case 27: axis = {}; break;
    case 28: t = d; plane = p; hit = d - 16; break;
    case 29: t = plane; hit = data + 9; break;
    case 30: t = p; plane = d; hit = p - 16; break;
    case 31: plane = data + (owner == vertex ? 8 : owner == edge ? 0x2008 : 0x4c08) + 20; break;
    case 32: data += 0xfee; d = ray + 0xdfd; break;
    case 33: data += 0x3ad; p = point + 0xef7; break;
    case 34: start = {0, 0, 0.5f}; delta = {0, 0, -0.0001f}; break;
    case 35: start = {-3, 0, .5f}; delta = {1, 0, 0}; break;
    case 36: start = {0, 0, .5f}; delta = {0, 0, -.25f}; break;
    case 37: start = {0, 0, .5f}; delta = {0, 0, .25f}; break;
    case 38: start = {0, 0, 1}; delta = {-2, 0, 1}; break;
    case 39: start = {0, 0, .5f}; delta = {2, 0, 0}; count = 1; break;
    default: {
        const auto scalar = [&] { return float(int(rng() % 129) - 64) / 16; };
        const auto triple = [&] { return Vec{scalar(), scalar(), scalar()}; };
        if (n % 5 != 0) { start = triple(); delta = triple(); }
        if (n % 3 != 0) { center = triple(); a = triple(); axis = triple(); }
        if (n % 2 != 0) {
            axes_index = rng() % 3; sign = rng() % 2; up = {};
            up[axes_index] = sign ? 1 : -1;
            radius = std::fabs(scalar()); distance = scalar(); width = std::fabs(scalar());
            count = rng() % 9;
        }
        if (n % 7 == 0) up = triple();
        if (n % 13 == 0) {
            constexpr Word special[]{0x7fc00001, 0xffc00002, 0x7f800001, 0x7f800000,
                                     0xff800000, 1, 0x807fffff, 0x80000000, 0x00800000};
            (n % 2 ? delta : start)[rng() % 3] = std::bit_cast<float>(special[rng() % std::size(special)]);
        }
        if (n % 19 == 0) c.abi.x87_depth = 4 + rng() % 5;
        if (n % 11 == 0) data += rng() % 4096;
        spheres = rng() % 3; edges = rng() % 3; surfaces = rng() % 3;
        break;
    }
    }
    vector(p, start);
    vector(d, delta);
    m.put(data, spheres, 2);
    m.put(data + 2, edges, 2);
    m.put(data + 4, surfaces, 2);
    const Word v = data + 8, e = data + 0x2008, f = data + 0x4c08;
    for (Word i = 0; i < 2; ++i) {
        const Word b = v + i * 32, l = e + i * 44, s = f + i * 108;
        metadata(b); metadata(l); metadata(s);
        vector(b + 16, i ? Vec{} : center);
        scalar(b + 28, i ? 1.5f : radius);
        vector(l + 16, i ? Vec{0, -1, 0} : a);
        vector(l + 28, i ? Vec{0, 2, 0} : axis);
        scalar(l + 40, i ? 1.75f : radius);
        vector(s + 16, i ? Vec{0, 0, 1} : up);
        scalar(s + 28, i ? 0.f : distance);
        scalar(s + 32, i ? 1.875f : width);
        m.put(s + 36, i ? 2 : axes_index, 2);
        m.put(s + 38, i ? 1 : sign, 1);
        m.put(s + 40, i ? 4 : count);
        constexpr float square[]{-1,-1, 1,-1, 1,1, -1,1, -2,0, -1,-2, 0,-2, 1,-2};
        for (Word j = 0; j < std::size(square); ++j) scalar(s + 44 + 4 * j, square[j]);
    }
    if (owner == nearest) {
        m.put(stack + 4, data); m.put(stack + 8, p); m.put(stack + 12, d); m.put(stack + 16, hit);
    } else {
        m.put(stack + 4, t);
        gp[1] = owner == vertex ? p : d;
        gp[2] = owner == vertex ? d : p;
        if (owner == face) {
            gp[0] = f;
            m.put(stack + 8, plane);
        } else {
            gp[6] = owner == vertex ? v : e;
            gp[7] = plane;
        }
    }
    return c;
}

bool validate(const Owner& owner, unsigned cases) {
    const auto [entry, original, candidate] = owner;
    TotalsByKind t;
    std::mt19937 rng(entry);
    auto missing = coverage(entry);
    const auto sites = missing.size();
    for (unsigned n = 0; n < cases; ++n) {
        auto c = fixture(rng, n, entry);
        c.on_observed_instruction = [&](Word pc) { missing.erase(pc); };
        if (!check(entry, n, c, t, original, candidate, 16)) return false;
        if (!census_mode && n >= 16 && !missing.empty()) {
            c.full_observation = true;
            Bank copy(c.memory);
            execute(copy, c, false, candidate, original);
        }
    }
    if (!t.read_faults || !t.fast_pages || !t.views || (!census_mode && !t.instruction_fallbacks))
        throw std::runtime_error("Missing memory path");
    std::printf(R"({"entry":"%x","cases":%u,"compared":%llu,"faults":%llu,"ordered_accesses":%u,)"
                R"("stores":%llu,"children":%llu,"read_faults":%u,"write_faults":%u,)"
                R"("observer_faults":%u,"child_faults":%u,"direct_pages":%u,"views":%u,)"
                R"("instruction_fallbacks":%u,"resume_sites":%zu,"sites":%zu})" "\n",
                entry, cases, (unsigned long long)t.total.compared, (unsigned long long)t.total.faults,
                t.ordered_accesses, (unsigned long long)t.total.stores, (unsigned long long)t.total.children,
                t.read_faults, t.write_faults, t.observer_faults, t.child_faults, t.fast_pages, t.views,
                t.instruction_fallbacks, t.resumed.size(), sites - missing.size());
    if (!census_mode && !missing.empty()) {
        for (Word pc : missing) std::fprintf(stderr, "Missing path %x in %x\n", pc, entry);
        return false;
    }
    return true;
}
#ifdef HALO2_BACKWASH_ORIGINAL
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
    for (auto [address, bytes] : {std::pair{0x44ac8cu, 36u}, {0x45695cu, 4u},
                                  {0x46a0d0u, 0x240u}, {0x61000000u, 0x7000u}}) {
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
    for (const auto& [entry, original, candidate] : entries) {
        std::mt19937 rng(entry);
        for (Word n = 0; n < 40; ++n) {
            auto c = fixture(rng, n, entry);
            auto& m = c.memory;
            for (Word p = 0x61000000; p < 0x61007000; p += 4096) m.page(p, true);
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
            Json row{{"id", id++}, {"name", "ray_" + std::to_string(entry) + "_" + std::to_string(n)},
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
#ifdef HALO2_BACKWASH_ORIGINAL
    if (mode == "physical") {
        emit_inputs();
        return 0;
    }
#endif
    set_mode(mode, "HALO2_VERIFY_BACKWASH_EFFECT");
    for (const auto& entry : entries)
        if (!validate(entry, requested)) return 1;
} catch (const std::exception& e) {
    std::fprintf(stderr, "Ray-feature comparison failed: %s\n", e.what());
    return 1;
}
