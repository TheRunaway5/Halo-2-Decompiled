// TU1.5 ModelRender light probe integration. The direct color child comes
// from the same prepared provider on both paths. The dispatched resource
// child exercises the title's ready and invalid branches.
#include "native_tu15_movement_differential.hpp"
#include "rendering/models/native_tu15_frame_model_render.hpp"
#include "rendering/models/native_tu15_model_color_observed.hpp"
#ifdef HALO2_MODEL_LIGHT_ORIGINAL
#include <nlohmann/json.hpp>
#endif

using namespace frame_misc_harness;
using namespace movement_differential;
namespace {
constexpr Word resolve = 0xd5ae0, interpolate = 0xd5b70;
constexpr Word model = 0x61000100, table = 0x61000300, description = 0x61000400;
constexpr Word stream = 0x61000500, cache = 0x61000600, parts = 0x61000800;
constexpr Word mesh = 0x61000900, triangle = 0x61000a00, colors = 0x61000c00;
constexpr Word output = 0x61000d00, stack = 0x61001800;

template<class Function>
void visit(WorldState& s, Word entry, Word after, Function child) {
    returns.insert(after);
    log_call(mix(entry_hash(s, entry), after));
    if (after == reject_child) {
        s.gp[1] = 0xbaadd00d;
        s.flags.minus(7, 9, 4);
        throw std::runtime_error("Interrupted lighting child");
    }
    child(s);
    if (after == trace_after) activate_trace();
}

void run_130eb0(WorldState&) { throw std::logic_error("Unexpected resource queue path"); }
void dispatch(WorldState&, Word, Word, bool);
void run_1346c0(WorldState&);
#include "model_lighting.inc"

void dispatch(WorldState& s, Word target, Word pc, bool tail) {
    if (target != 0x130980 || pc != 0xd5b23 || tail)
        throw std::logic_error("Unexpected light probe dispatch");
    visit(s, target, pc + 5, run_130980);
}

void run_1346c0(WorldState& s) {
    // No extra guest read to recover a call PC. The three output slots
    // at +10, +1c and +28 identify the caller after its return push.
    const Word offset = s.gp[0] - s.gp[4] - 4;
    if (offset != 0x10 && offset != 0x1c && offset != 0x28)
        throw std::logic_error("Unexpected color argument");
    visit(s, 0x1346c0, 0xd5ba9 + 16 * ((offset - 0x10) / 12), unpack_color);
}

struct Owner {
    Word entry;
    void (*original)(WorldState&);
    bool (*candidate)(WorldState&);
    std::span<const Word> sites;
};
constexpr Owner owners[]{
#include "model_lighting_owners.inc"
};

Case fixture(Word entry, Word n) {
    Case c;
    std::mt19937 rng(entry + n);
    random_abi(rng, c, stack);
    auto& m = c.memory;
    auto& g = c.abi.gp;
    const Word k = n % 40;
    m.put(stack, 0x63000000);
    m.put(0x46a0c4, 0x3b808081);
    m.put(0x46a0c8, 0x4f800000);
    m.put(0x4f2d6c, cache);
    if (entry == resolve) {
        const Word part = rng();
        const Word index = rng() & 0xffff;
        const bool direct = k & 1;
        const Word offset = k == 6 ? 0x61000fff : parts;
        const Word head = k == 8 ? 0x61000ffb : stream;
        g[0] = rng();
        g[1] = model;
        g[2] = (rng() & 0xffffff00) | (direct ? 0x81 : 0);
        m.put(stack + 4, part);
        m.put(model + (direct ? 0x54 : 0x64), table - 12 * g[0]);
        m.put(table + 2, index, 2);
        m.put(table + 8, offset - (direct ? 0 : 2 * part));
        m.put(model + 0x44, description - 0x38 * index);
        m.put(description, k == 2 ? 0xfd : 2, 1);
        m.put(description + 0x2a, k == 3 || k == 4 ? 0 : 1, 1);
        m.put(description + 0x14, k == 4 ? 2 : 0);
        m.put(description + 0x18, 0xffffffff);
        m.put(description + 0x2c, (rng() & 0xffff0000) | 1);
        m.put(cache + 0x38, rng());
        m.put(cache + 0x64, cache + 0x80);
        m.put(cache + 0xc4, cache + 0x100);
        m.put(cache + 0x12c, rng());
        m.put(description + 0x34, stream + 0x80);
        m.put(stream + 0x84, head - 0x20);
        m.put(head, k % 3 ? 0x2e : 0x14, 1);
        m.put(head + 4, rng());
        m.put(head + 8, rng());
        m.put(offset, k == 5 ? 0xffff : rng(), 2);
        return c;
    }

    const bool packed = k & 1;
    const Word input = k == 4 || k == 5 ? 0x61000fff : colors;
    const Word indices = k == 6 || k == 7 ? 0x61000fff : triangle;
    const Word view = k == 8 || k == 9 ? 0x61000ffb : stream;
    g[1] = k == 2 ? 0 : view;
    g[2] = rng();
    g[3] = k == 10 || k == 11 ? stack - 32 : k == 12 ? input :
           k == 13 ? indices : k == 14 ? 0x61000fff : output;
    m.put(stack + 4, mesh);
    m.put(mesh + 0x24, indices - 6 * g[2]);
    m.put(view, packed ? 0x2e : 0x15, 1);
    const Word offset = rng();
    m.put(view + 4, offset);
    m.put(view + 12, input - offset);
    for (Word i = 0; i < 3; ++i) {
        m.put(indices + 2 * i, k == 3 ? 0 : i, 2);
        m.put(input + (packed ? 4 : 3) * i, rng());
    }
    constexpr Word weights[]{0, 0x3f800000, 0x3e800000, 0x3fc00000, 0x80000000, 1, 0x7f800000,
                             0xff800000, 0x7fc19001, 0xbf800000, 0x7f801234, 0x00800000};
    m.put(stack + 8, k < 24 ? weights[k / 2] : rng());
    m.put(stack + 12, k < 24 ? 0x3f000000 : rng());
    return c;
}

// The non-specialized RGB child publishes every PC to the instruction
// service. Let it do so on both sides, including across a replaced callable.
bool check_callbacks(const Owner& owner, Word n, Case& c, TotalsByKind& t) {
    const auto [entry, original, candidate, sites] = owner;
    if (!n) check_refusals(c, candidate);
    const auto compare = [&](Storage mode, Word after, unsigned change) {
        Bank left(c.memory), right(c.memory, mode);
        const auto a = switch_trace(left, c, original, candidate, false, after, change);
        const auto b = switch_trace(right, c, original, candidate, true, after, change);
        if (!match(entry, n, a, left, b, right)) return false;
        if (after && (a.instructions.empty() || a.instructions.front() != after)) return false;
        ++t.total.compared;
        t.total.stores += a.stores.size();
        t.views += right.views;
        t.fast_pages += mode == Storage::pages && right.log.size() < left.log.size();
        if (mode == Storage::ordered) t.ordered_accesses += left.log.size();
        return true;
    };
    returns.clear();
    for (auto mode : {Storage::ordered, Storage::view, Storage::pages})
        if (!compare(mode, 0, 0)) return false;
    const auto active = returns;
    for (Word pc : active) {
        if (!t.resumed.insert(pc).second) continue;
        for (unsigned change = 0; change < 3; ++change)
            if (!compare(Storage::ordered, pc, change)) return false;
    }
    return true;
}

bool validate(const Owner& owner, unsigned cases, bool callbacks) {
    const auto [entry, original, candidate, sites] = owner;
    std::set<Word> missing(sites.begin(), sites.end());
    TotalsByKind t;
    for (unsigned n = 0; n < cases; ++n) {
        auto c = fixture(entry, n);
        c.on_observed_instruction = [&](Word pc) { missing.erase(pc); };
        if (callbacks) {
            if (!check_callbacks(owner, n, c, t)) return false;
        } else if (!check(entry, n, c, t, original, candidate, 12)) return false;
        if ((callbacks || n >= 12) && !missing.empty()) {
            c.full_observation = true;
            Bank copy(c.memory);
            const auto result = execute(copy, c, false, candidate, original);
            if (!result.fault.empty()) throw std::runtime_error(result.fault);
        }
    }
    const std::set<Word> expected = entry == resolve ? std::set<Word>{0xd5b28} :
        std::set<Word>{0xd5ba9, 0xd5bb9, 0xd5bc9};
    if (t.resumed != expected) throw std::runtime_error("Missing child route");
    if (!t.fast_pages || !t.views || (!callbacks && (!t.child_faults || !t.read_faults || !t.instruction_fallbacks)))
        throw std::runtime_error("Missing model lighting memory path");
    std::printf(R"({"entry":"%x","cases":%u,"compared":%llu,"faults":%llu,"ordered_accesses":%u,)"
                R"("stores":%llu,"read_faults":%u,"write_faults":%u,)"
                R"("observer_faults":%u,"direct_pages":%u,"views":%u,)"
                R"("child_faults":%u,"child_continuations":%zu,)"
                R"("instruction_fallbacks":%u,"sites":%zu})" "\n",
                entry, cases, (unsigned long long)t.total.compared, (unsigned long long)t.total.faults,
                t.ordered_accesses, (unsigned long long)t.total.stores, t.read_faults, t.write_faults,
                t.observer_faults, t.fast_pages, t.views, t.child_faults, t.resumed.size(),
                t.instruction_fallbacks, sites.size() - missing.size());
    if (!missing.empty()) {
        for (Word pc : missing) std::fprintf(stderr, "Missing path %x in %x\n", pc, entry);
        return false;
    }
    return true;
}
#ifdef HALO2_MODEL_LIGHT_ORIGINAL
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
    for (auto [address, bytes] : {std::pair{0x46a0c4u, 8u}, {0x4f2d6cu, 4u}, {0x61000000u, 0x2000u}}) {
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
            const auto out = switch_trace(fast, c, original, candidate, true, 0, 0);
            if (!out.admitted || !out.fault.empty()) throw std::runtime_error("Incomplete candidate path");
            auto stores = Json::array();
            for (const auto& change : out.stores)
                stores.push_back(Json{{"instruction", change.instruction}, {"address", change.address},
                                      {"before", hex_bytes(change.before)}, {"written", hex_bytes(change.written)}});
            Json observed{{"gp", out.abi.gp}, {"eflags", out.abi.eflags}, {"xmm", out.abi.xmm},
                          {"fp", controls(out.abi)}, {"after", banks(fast, "after")}, {"writes", stores}};
            if (live(in) != live(out.abi)) throw std::runtime_error("Unexpected x87 stack change");
            Json row{{"id", id++}, {"name", "model_lighting_" + std::to_string(entry) + "_" + std::to_string(n)},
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
#ifdef HALO2_MODEL_LIGHT_ORIGINAL
    if (mode == "physical") {
        emit_inputs();
        return 0;
    }
#endif
    for (const auto& owner : owners)
        if (!validate(owner, requested, mode == "callbacks")) return 1;
} catch (const std::exception& e) {
    std::fprintf(stderr, "Model lighting comparison failed: %s\n", e.what());
    return 1;
}
