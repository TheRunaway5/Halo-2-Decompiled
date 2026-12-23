// Differential and original-instruction fixtures for the TU1.5 lift force,
// rigid body transform and constraint endpoint owners.
#include "native_tu15_movement_differential.hpp"
#ifdef HALO2_FORCE_ORIGINAL
#include <nlohmann/json.hpp>
#endif
#include "physics/runtime/native_tu15_turf_forces.hpp"
using namespace frame_misc_harness;
using namespace movement_differential;
using MathState = physics_vehicle_motion_math_detail::MathState;
using Binding = PhysicsInstructionRemapTu15::Binding;

namespace {
constexpr Word stack = 0x61000c00, output = 0x61000100;
constexpr Word source = 0x61001000, list = source + 0x100, rows = source + 0x140;
constexpr Word objects = source + 0x200, table = source + 0x280, object = source + 0x300;
constexpr Word tags = source + 0x400, definition = source + 0x480, model = source + 0x500;
constexpr Word physics = source + 0x580, blocks = source + 0x600, force = source + 0x680;
constexpr Word components = source + 0x800, target = source + 0x900, body = source + 0xa00;
constexpr Word rigid = source + 0xb00, motion = source + 0xc00, time_data = source + 0xd00;
constexpr Word allocator = source + 0xe00, vtable = source + 0xe40;
constexpr Word constraint = source + 0x200, primary = source + 0x300, secondary = source + 0x400;
constexpr Word props_a = source + 0x500, props_b = source + 0x600;
constexpr Word lift_entry = 0x1da750, transform_entry = 0x1d8b90, constraint_entry = 0xde8c0;
constexpr Word none = 0xffffffff, handle = 0x81010001, one = 0x3f800000;

Word bits(float value) { return std::bit_cast<Word>(value); }

#ifdef HALO2_FORCE_ORIGINAL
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

Json registers(const SourcePhysicsWorldRuntimeAbi& abi) {
    auto values = Json::array();
    for (unsigned n = 0; n < abi.x87_depth; ++n)
        values.push_back(hex_bytes(std::as_bytes(std::span(&abi.x87[n], 1)).first(10)));
    auto fp = Json::array({abi.floating_point->x87_control_word, abi.x87_status, abi.floating_point->mxcsr});
    return Json{{"gp", abi.gp}, {"eflags", abi.eflags}, {"xmm", abi.xmm}, {"live_x87", values}, {"before_fp", fp}};
}

constexpr std::pair<Word, Word> regions[]{
    {0x44abec, 0x60}, {0x46a0cc, 0xb8}, {0x474d04, 16}, {0x48c938, 4},
    {0x4ecbd0, 4}, {0x4f0414, 4}, {0x51df54, 4}, {0x52be5c, 16}, {0x61000000, 0x2000},
};
Json banks(SourcePhysicsContactMemory& memory, const char* key) {
    auto values = Json::array();
    for (auto [address, bytes] : regions) {
        std::vector<std::byte> data(bytes);
        memory.read(address, data);
        values.push_back(Json{{"address", address}, {key, hex_bytes(data)}});
    }
    return values;
}

// Exercise the parent up to the first real ABI boundary, then each of its
// continuations from independently declared callee outputs. No child is
// executed by the i386 observer. Each case has explicit bank and GP inputs.
struct Capture {
    Word id{}, owner{}, variant{};
    Json row;
    bool inside{};
    std::vector<SourcePhysicsContactRecordStore> writes;
    void store(const SourcePhysicsContactRecordStore& event) {
        if (!inside) return;
        // The C++ observer splits a single MOVAPS into two ordered qwords.
        if (!writes.empty() && writes.back().instruction == event.instruction &&
            writes.back().written.size() == 8 && event.written.size() == 8 &&
            writes.back().address + 8 == event.address) {
            auto& prior = writes.back();
            prior.before.insert(prior.before.end(), event.before.begin(), event.before.end());
            prior.written.insert(prior.written.end(), event.written.begin(), event.written.end());
        } else writes.push_back(event);
    }
    void start(WorldState& state, Word entry) {
        row = registers(state.save());
        row["entry"] = entry;
        row["owner"] = owner;
        row["variant"] = variant;
        row["id"] = id++;
        row["name"] = "force_" + std::to_string(owner) + "_" + std::to_string(variant) +
                      "_" + std::to_string(entry);
        row["strict_writes"] = true;
        row["stop_before_entries"] = Json::array();
        row["return_pc"] = r(state.memory, state.gp[4], 4);
        row["matrix"] = r(state.memory, state.gp[4] + 4, 4);
        row["source"] = r(state.memory, state.gp[4] + 8, 4);
        row["banks"] = banks(state.memory, "before");
        writes.clear();
        inside = true;
    }
    void stop(WorldState& state, Word target) {
        inside = false;
        row["stop_pc"] = target;
        auto result = registers(state.save());
        result["banks"] = banks(state.memory, "after");
        result["writes"] = Json::array();
        for (const auto& change : writes)
            result["writes"].push_back(Json{{"instruction", change.instruction}, {"address", change.address},
                                            {"before", hex_bytes(change.before)}, {"written", hex_bytes(change.written)}});
        row["candidate"] = std::move(result);
        std::puts(row.dump().c_str());
    }
};
Capture* capture;
#endif

void child(WorldState& state, Word target_pc, Word site = 0) {
#ifdef HALO2_FORCE_ORIGINAL
    if (capture) capture->stop(state, target_pc);
#endif
    auto& g = state.gp;
    const auto after = r(state.memory, g[4], 4);
    returns.insert(after);
    log_call(mix(mix(entry_hash(state, target_pc), after), site));
    if (after == reject_child) {
        state.flags.minus(1, 2, 4);
        g[2] = 0xbad00;
        throw std::runtime_error("Interrupted lift child");
    }
    const auto put = [&](Word at, Word value, unsigned width = 4) {
        w(state.memory, state.observe, target_pc, at, width, value);
    };
    const auto vector = [&](Word at, float x, float y, float z) {
        put(at, bits(x)); put(at + 4, bits(y)); put(at + 8, bits(z));
    };
    const auto arg = [&](Word n) { return r(state.memory, g[4] + 4 + n * 4, 4); };
    const Word k = policy % 40;
    Word cleanup = 0, value = 0x17890000 + k;
    float scalar = 1;
    switch (target_pc) {
    case 0x2e4650:
        put(g[1] + 16, arg(0));
        cleanup = 4;
        break;
    case 0xbcdf0:
        value = k == 4 ? 0 : object;
        cleanup = 4;
        break;
    case 0x315c90:
        value = arg(0);
        put(value, k == 8 || k == 14 ? 0 : 1, 1);
        cleanup = 4;
        break;
    case 0xbad60:
        vector(g[3] + 4, 0, 0, 1);
        vector(g[3] + 40, 2, .5f, 1);
        value = k == 11 ? 0 : 1;
        cleanup = 12;
        break;
    case 0xbc190:
        vector(arg(0) + 4, 1, 0, 0);
        vector(arg(0) + 40, 0, 2, 0);
        cleanup = 4;
        break;
    case 0xe1480: case 0x11b930: break;
    case 0x1d8d80: vector(g[1], .25f, -.5f, .75f); break;
    case 0x1d8c80:
        vector(g[1], 1, 2, .5f);
        state.xmm[2] = _mm_set_ss(.25f);
        state.xmm[3] = _mm_set_ss(.5f);
        state.xmm[4] = _mm_set_ss(.75f);
        break;
    case 0x30bd0:
        scalar = k == 10 ? 0.f : k == 17 ? .25f : 2.f;
        if (scalar != 0) vector(g[0], .6f, .8f, 0);
        break;
    case 0x1d8e60: scalar = .75f; break;
    case 0x1da530:
        cleanup = 40;
        scalar = k == 18 ? 0.f : k == 19 ? 3.f : .25f;
        put(arg(9), bits(k == 15 ? 1.5f : k == 16 ? -.5f : k == 22 ? 0.f :
                         after == 0x1dabc3 ? .875f : after == 0x1daf9e ? .625f : .375f));
        break;
    case 0x24570:
        state.fp.push(k == 12 ? 0.L : k == 36 ? -.5L : k == 14 ? .0625L : 3.L);
        break;
    case 0x1d92c0: put(output, r(state.memory, g[2], 4)); break;
    case 0x1d8b90: put(g[6], one); break;
    case 0x145680: case 0x1459b0: case 0x144a60: value = g[0]; break;
    case 0x120150: vector(g[6], .6f, .8f, 0); put(g[7], bits(.5f)); break;
    case 0xb17d0: vector(g[0], 1, -1, .5f); cleanup = 4; break;
    case 0x1d9100: put(output + 4, r(state.memory, g[1], 4)); cleanup = 4; break;
    case 0x149e00: cleanup = 12; break;
    default: throw std::logic_error("Unexpected lift child");
    }
    g[4] += 4 + cleanup;
    g[0] = value;
    g[1] = 0x18181818;
    g[2] = 0x28282828;
    state.flags.minus(k, 7, 4);
    state.xmm[0] = _mm_castsi128_ps(_mm_set_epi32(0x7895, 0x1298, 0x4657, bits(scalar)));
    if (after == trace_after && activate_trace) activate_trace();
#ifdef HALO2_FORCE_ORIGINAL
    if (capture) capture->start(state, after);
#endif
}

void direct(MathState& s, Word target) { child(s, target); }
void native_lift_scalar_call(MathState& s, Word site, Word continuation) {
    s.push(site, continuation);
    child(s, 0x1da530, site);
}
bool native_lift_marker_call(MathState& s) {
    if (policy % 40 != 34) return false;
    log_call(entry_hash(s, 0xbad60));
    s.gp[4] += 12;
    s.set(0, 1, 2, 0);
    return true;
}
bool native_lift_body_velocity_call(MathState& s, Word site) {
    if (policy % 40 != 35) return false;
    log_call(entry_hash(s, site));
    if (site == 0x1db64f) s.gp[4] += 4;
    return true;
}

#include "turf_owners.inc"

struct Owner {
    Word entry;
    void (*original)(MathState&);
    bool (*candidate)(MathState&);
    std::span<const Binding> sites;
};
constexpr Owner owners[]{
#include "turf_cases.inc"
};

Case fixture(Word entry, unsigned n) {
    std::mt19937 rng(entry ^ n);
    Case c;
    random_abi(rng, c, stack);
    auto& g = c.abi.gp;
    auto& m = c.memory;
    c.policy = n;
    const Word k = n % 40;
    m.put(stack, 0x63000000);
    m.put(0x46a0d0, one);
    if (entry == constraint_entry) {
        g[0] = 1;
        g[1] = source;
        g[3] = k == 6 ? output : output + 4;
        m.put(stack + 4, k == 7 ? props_b : output);
        m.put(source + 0x7c, rows);
        m.put(rows + 12 + 8, constraint);
        m.put(constraint + 12, primary);
        m.put(constraint + 16, secondary);
        m.put(primary + 0x30, props_a);
        m.put(primary + 0x34, k == 1 ? 0 : k == 2 ? none : 3);
        m.put(secondary + 0x30, props_b);
        m.put(secondary + 0x34, k == 3 ? 0 : k == 4 ? none : 3);
        for (Word j = 0; j < 3; ++j) {
            m.put(props_a + j * 8, j == 2 && k != 5 ? 0x2002 : 8);
            m.put(props_a + j * 8 + 4, rng());
            m.put(props_b + j * 8, j == 0 && k != 8 ? 0x2001 : j == 1 && k != 9 ? 0x2002 : 9);
            m.put(props_b + j * 8 + 4, k == 10 ? none : rng());
        }
        return c;
    }
    m.put(source + 0x70, body);
    m.put(body + 0x40, rigid);
    m.put(rigid + 0x3c, motion);
    if (entry == transform_entry) {
        g[0] = 0;
        g[1] = source;
        g[6] = k == 2 ? stack - 0x48 : k == 3 ? motion + 0x80 : output;
        m.put(source + 4, k % 2 == 0 ? 0 : 0x40);
        for (Word j = 0; j < 16; ++j) m.put(motion + 0x80 + 4 * j, rng());
        return c;
    }
    m.put(stack + 4, source);
    m.put(stack + 8, bits(k == 2 ? 0.f : k == 28 ? .0001f : k == 29 ? -1.f : 1.f));
    m.put(0x46a0cc, bits(.5f));
    m.put(0x46a0dc, bits(-1.f));
    m.put(0x46a0e8, 0);
    m.put(0x46a0ec, 0x38d1b717);
    m.put(0x46a148, bits(255.f));
    m.put(0x46a180, 0x3a83126f);
    m.put(0x474d04, 0x44abec);
    m.put(0x474d10, 0x44ac40);
    m.put(0x44abec, 0);
    m.put(0x44ac48, one);
    m.put(0x51df54, time_data);
    m.put(time_data + 2, k == 22 ? 0 : k == 27 ? 0xff9c : k == 23 ? 0xffff : k == 24 ? 300 : 30, 2);
    m.put(time_data + 4, bits(.25f));
    m.put(0x52be68, time_data + 8);
    m.put(time_data + 8, bits(k == 20 ? .125f : 4.f));
    m.put(0x48c938, allocator);
    m.put(allocator, vtable);
    m.put(vtable + 0x14, 0x149e00);
    m.put(source + 4, k == 1 ? 0 : k == 8 || k == 31 ? 0x6000 : 0x4000);
    m.put(source + 8, handle);
    m.put(source + 0x1a, k == 2 || k == 22 ? 0 : k == 25 ? 254 : 32, 1);
    m.put(source + 0x1b, k == 22 ? 0 : k == 23 || k == 27 ? 254 : k == 2 || k == 24 ? 2 : 125, 1);
    m.put(source + 0x94, k == 27 ? 0 : list);
    m.put(list, rows);
    m.put(list + 4, k == 26 ? 0 : k == 30 ? 2 : 1);
    m.put(list + 8, k == 5 ? none : 2);
    m.put(rows, 0);
    m.put(rows + 1, k == 6 ? 0xff : k == 7 ? 5 : 0, 1);
    m.put(rows + 4, k == 3 || k == 30 ? none : handle);
    m.put(rows + 8, 0);
    m.put(rows + 12, handle);
    m.put(0x4ecbd0, objects);
    m.put(objects + 0x44, table);
    m.put(table + 12 + 8, object);
    m.put(table + 12 + 3, k == 11 ? 12 : k == 12 ? 6 : 0, 1);
    m.put(object, handle);
    m.put(object + 0xb4, k == 5 ? none : handle);
    m.put(0x4f0414, tags);
    m.put(tags + 24, definition);
    m.put(definition + 0x38, 2);
    m.put(tags + 40, model);
    m.put(model + 0x24, 3);
    m.put(tags + 56, physics);
    m.put(physics + 0x44, blocks);
    m.put(physics + 0x2c, force);
    m.put(blocks + 8, 0, 2);
    m.put(0x52be5c, components);
    m.put(components + 0x44, target - 0xa0);
    m.put(target + 8, handle);
    m.put(target + 4, k == 32 ? 2 : 0);
    m.put(target + 0x70, body);
    m.put(target + 0x74, 1);
    m.put(rigid + 0x40, k == 14 || k == 31 ? 1 : 0, 1);
    m.put(force, k == 18 || k == 25 ? 0x06000006 : 2);
    m.put(force + 8, 0x7000000);
    m.put(force + 12, k == 10 ? 0x7000001 : 0x7000002);
    m.put(force + 0x18, bits(5));
    m.put(force + 0x1c, bits(1));
    for (Word slot : {0x20u, 0x28u, 0x30u, 0x58u}) {
        m.put(force + slot, bits(k == 9 ? 0.f : k == 13 ? -1.f : 2.f));
        m.put(force + slot + 4, bits(k == 33 ? 0.f : 3.f));
    }
    m.put(force + 0x54, bits(1.f));
    if (n >= 40) {
        if (n % 7 == 0) c.abi.x87_depth = 6 + n % 3;
        const auto varying = [&] { return bits(float(int(rng() % 129) - 64) / 8.f); };
        for (Word slot : {0x20u, 0x28u, 0x30u, 0x58u}) {
            m.put(force + slot, varying());
            m.put(force + slot + 4, varying());
        }
        if (n % 13 == 0) m.put(force + 0x28, 0x7fc00001);
        m.put(force, rng());
        m.put(force + 0x1c, varying());
        m.put(time_data + 2, rng(), 2);
    }
    return c;
}

template<class F>
bool invoke(WorldState& world, F fn, std::span<const Binding> bindings) {
    auto remap = world.services;
    if (!bindings.empty()) remap.instruction = PhysicsInstructionRemapTu15{&world.services, bindings};
    MathState state{world.memory, world.observe, bindings.empty() ? world.services : remap, world.image};
    auto incoming = world.save();
    incoming.active_mmx.reset();
    state.load(incoming);
    state.active_mmx = world.active_mmx;
    try {
        const bool completed = fn(state);
        if (completed) world.load(state.save());
        return completed;
    } catch (...) { world.load(state.save()); throw; }
}

unsigned reject_invalid_maps(const Owner& owner, Case& c) {
    SourcePhysicsContactRecordObserver observer;
    SourcePhysicsWorldRuntimeServices upstream;
    upstream.instruction = [](Word) { throw std::runtime_error("Unexpected remapped instruction"); };
    constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
    Word cursor{};
    upstream.instruction_cursor = {&cursor, nullptr, nullptr, sites, std::this_thread::get_id(),
                                   &upstream.instruction.target_type(), true, false};
    Bank bank(c.memory);
    unsigned rejected{};
    for (unsigned i = 0; i < owner.sites.size(); ++i) {
        for (bool remove : {false, true}) {
            std::vector rows(owner.sites.begin(), owner.sites.end());
            if (remove) rows.erase(rows.begin() + i);
            else ++rows[i].value;
            WorldState initial{bank, observer, upstream, SourcePhysicsContactImage::TitleUpdate15};
            initial.load(c.abi);
            if (invoke(initial, owner.candidate, rows) || !bank.log.empty() || cursor)
                throw std::runtime_error("Invalid force remap touched source storage");
            ++rejected;
        }
    }
    return rejected;
}

bool validate(const Owner& owner, unsigned count, bool mapped) {
    auto [entry, original, candidate, sites] = owner;
    if (!mapped) sites = {};
    const auto authority = [&](WorldState& s) {
        return invoke(s, [&](MathState& v) { original(v); return true; }, sites);
    };
    const auto subject = [&](WorldState& s) { return invoke(s, candidate, sites); };
    std::set<Word> missing;
    for (auto site : owner.sites) missing.insert(site.key);
    TotalsByKind t;
    unsigned rejected{};
    for (unsigned n = 0; n < count; ++n) {
        auto c = fixture(entry, n);
        if (!n && mapped) rejected = reject_invalid_maps(owner, c);
        c.on_observed_instruction = [&](Word pc) { missing.erase(pc); };
        if (!check(entry, n, c, t, authority, subject, 15)) return false;
        if (n >= 15 && n < 40) {
            c.full_observation = true;
            Bank copy(c.memory);
            auto result = execute(copy, c, false, subject, authority, required_child);
            if (!result.fault.empty()) throw std::runtime_error(result.fault);
        }
    }
    if (!t.read_faults || !t.fast_pages || !t.views || !t.instruction_fallbacks)
        throw std::runtime_error("Missing force memory path");
    std::printf(R"({"entry":"%x","cases":%u,"compared":%llu,"faults":%llu,"ordered_accesses":%u,)"
                R"("stores":%llu,"children":%llu,"read_faults":%u,"write_faults":%u,)"
                R"("observer_faults":%u,"child_faults":%u,"direct_pages":%u,"views":%u,)"
                R"("instruction_fallbacks":%u,"resume_sites":%zu,"rejected_maps":%u,"sites":%zu})" "\n",
                entry, count, (unsigned long long)t.total.compared, (unsigned long long)t.total.faults,
                t.ordered_accesses, (unsigned long long)t.total.stores, (unsigned long long)t.total.children,
                t.read_faults, t.write_faults, t.observer_faults, t.child_faults, t.fast_pages, t.views,
                t.instruction_fallbacks, t.resumed.size(), rejected, owner.sites.size() - missing.size());
    if (!missing.empty()) {
        for (Word pc : missing) std::fprintf(stderr, "Missing path %x in %x\n", pc, entry);
        return false;
    }
    return true;
}
#ifdef HALO2_FORCE_ORIGINAL
void emit_inputs() {
    Capture record;
    capture = &record;
    for (const auto& owner : owners) {
        record.owner = owner.entry;
        // 34 and 35 exercise the typed marker and velocity contracts only.
        for (unsigned n = 0; n < (owner.entry == lift_entry ? 37 : 12); ++n) {
            if (n == 34 || n == 35) continue;
            record.variant = n;
            auto c = fixture(owner.entry, n);
            for (const auto& [address, bytes] : regions) c.memory.page(address, true);
            Bank fast(c.memory, Storage::pages);
            SourcePhysicsContactRecordObserver observe = [&](const auto& e) { record.store(e); };
            SourcePhysicsWorldRuntimeServices services;
            services.required_owner = required_child;
            Word cursor{};
            services.instruction = [](Word) { throw std::runtime_error("Unexpected fallback during capture"); };
            constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
            services.instruction_cursor = {&cursor, nullptr, nullptr, sites, std::this_thread::get_id(),
                                           &services.instruction.target_type(), true, true};
            policy = c.policy;
            MathState state{fast, observe, services, SourcePhysicsContactImage::TitleUpdate15};
            state.load(c.abi);
            record.start(state, owner.entry);
            if (!owner.candidate(state)) throw std::runtime_error("Incomplete candidate path");
            record.stop(state, 0x63000000);
        }
    }
    capture = nullptr;
}
#endif
} // namespace

int main(int argc, char** argv) try {
    if (argc != 3) return 2;
    const unsigned requested = unsigned(std::stoul(argv[1]));
    const std::string mode = argv[2];
    required_child = [](auto& memory, const auto& call, auto& abi, const auto& observer) {
        SourcePhysicsWorldRuntimeServices services;
        WorldState state{memory, observer, services, SourcePhysicsContactImage::TitleUpdate15};
        state.load(abi);
        try { child(state, call.target, call.instruction); }
        catch (...) { abi = state.save(); throw; }
        abi = state.save();
    };
#ifdef HALO2_FORCE_ORIGINAL
    if (mode == "physical") {
        emit_inputs();
        return 0;
    }
#endif
    for (const auto& owner : owners)
        if (!validate(owner, requested, mode == "remapped")) return 1;
} catch (const std::exception& e) {
    std::fprintf(stderr, "Force comparison failed: %s\n", e.what());
    return 1;
}
