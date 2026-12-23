#include "native_tu15_frame_misc_harness.hpp"
#include <fstream>
#include <string_view>
#include "contrails.inc"

// Standalone test executable. Only a table whose identity is immutable
// throughout the comparison may claim the World executor's cursor contract.
namespace halo2 {
class PhysicsLiveWorldTu15 {
public:
    static void seal(SourcePhysicsContactRuntimeServices &services) {
        services.immutable_instruction_cursor.services_ = &services;
    }
};
}

namespace {
using namespace halo2;
using namespace frame_misc_harness;
namespace trail = native_frame_contrail;
using Word = std::uint32_t;
using Services = SourcePhysicsContactRuntimeServices;
using Abi = SourcePhysicsContactRuntimeAbi;
using Observer = SourcePhysicsContactRecordObserver;
using Record = SourcePhysicsContactRecordStore;
using Field = native_frame_stores::Field;
using Provider = native_frame_stores::Provider;
using State = comparison::WorldState;
using Routine = void (*)(State &);
using trail::DrawMemory;
enum Mode { ordinary, adapter, read_only, policy_guard, callback, other_executor, wrong_owner,
            unsealed, unscoped, tracing, alias, physical_alias, interrupted, activate, unavailable };
constexpr Word sp = 0x21000800, pool = 0x22000100, controls = 0x22001100, tag = 0x22002100,
               rows = 0x22003100, globals = 0x22004100, body = 0x22005100, noise = 0x22006100,
               velocity = 0x22007100, origin = 0x22008100, output = 0x22009100, blend = 0x2200a100,
               zero = 0x2200b100, bsp = 0x2200c100, tree = 0x2200d100, planes = 0x2200e100,
               mirror = 0x2200f000, scratch = DrawMemory::base + 0xf0000, vertices = DrawMemory::base + 0x10000;

[[noreturn]] void mismatch(const char *test, unsigned n, unsigned mode, unsigned cut) {
    std::fprintf(stderr, "contrail mismatch %s case=%u mode=%u cut=%u\n", test, n, mode, cut);
    std::abort();
}
struct Bank : Memory {
    Mode mode;
    Word pc{}, trigger{};
    bool trace{};
    mutable unsigned accesses{}, reads{}, views{};
    unsigned stop{}, groups{}, declined{};
    std::vector<Record> writes;
    Bank(const Case &c, Mode m, Word cut = 0, Word at = 0)
        : Memory(c.memory.clone()), mode(m), trigger(at), trace(m == tracing), stop(cut) {
        if (mode == physical_alias) pages[mirror >> 12] = pages[sp >> 12];
    }
    void read(Word at, std::span<std::byte> out) const override {
        ++reads;
        if (++accesses == stop) throw std::runtime_error("Contrail read interrupted");
        Memory::read(at, out);
    }
    void write(Word at, std::span<const std::byte> in) override {
        if (++accesses == stop) throw std::runtime_error("Contrail write interrupted");
        Record r{pc, at, {}, {}};
        r.before.resize(in.size());
        Memory::read(at, r.before);
        r.written.assign(in.begin(), in.end());
        Memory::write(at, in);
        writes.push_back(std::move(r));
        if (mode == activate && pc == trigger) trace = true;
    }
    std::optional<std::span<const std::byte>> try_read_view(Word p, std::size_t n) const noexcept override {
        if (mode == adapter || mode == interrupted || n > 4096 - (p & 4095)) return {};
        const auto it = pages.find(p >> 12);
        if (it == pages.end()) return {};
        ++views;
        return std::span(*it->second).subspan(p & 4095, n);
    }
    std::optional<std::span<const std::byte>> try_write_extent(Word p, std::size_t n) const noexcept override {
        if (mode == read_only) return {};
        return try_read_view(p, n);
    }
    static bool submit(const void *context, physics_world_runtime_detail::WorldState &s, Word base,
                       std::span<const Field> fields) {
        auto &m = static_cast<Bank &>(s.memory);
        if (context != &m || m.trace || s.observe || !s.live_instruction_cursor() || m.stop)
            throw std::logic_error("Incorrect publication owner");
        if (m.mode == policy_guard || m.mode == activate) { ++m.declined; return false; }
        if (m.mode != ordinary && m.mode != unavailable) throw std::logic_error("Unqualified publication");
        ++m.groups;
        for (auto f : fields) {
            m.pc = f.site;
            m.write(base + f.offset, std::as_bytes(std::span(&f.value, 1)).first(f.width));
        }
        return true;
    }
};

struct Seen : Result {
    std::vector<Abi> packet;
    bool same(const Seen &o) const {
        return same_abi(abi, o.abi) && mxcsr == o.mxcsr && stores == o.stores && calls == o.calls &&
               std::ranges::equal(packet, o.packet, same_abi) && instructions == o.instructions && fault == o.fault;
    }
};
struct Required {
    Services *services;
    Seen *out;
    void operator()(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call,
                    Abi &a, const Observer &observe) const {
        out->calls.push_back((std::uint64_t(call.instruction) << 32) | call.target);
        out->packet.push_back(a);
        const auto child = [&](auto entry, auto &state) {
            state.load(a);
            try { entry(state); } catch (...) { a = state.save(); throw; }
            a = state.save();
        };
        constexpr auto tu = SourcePhysicsContactImage::TitleUpdate15;
        if (call.instruction == 0x17f8e9 && call.target == 0x37dc0a && !call.tail) {
            physics_vehicle_motion_math_detail::MathState state{m, observe, *services, tu};
            child(test_math::run_37a15a, state);
        } else if (call.instruction == 0x219884 && call.target == 0x11e600 && !call.tail) {
            State state{m, observe, *services, tu};
            child(comparison::location::run_11e600, state);
        } else throw std::runtime_error("Unexpected required child");
        out->packet.push_back(a);
    }
    static bool matches(const Services::RequiredOwner &owner, const void *key) noexcept {
        const auto *actual = owner.target<Required>();
        return actual && actual->services == key;
    }
};

Seen run(Bank &m, SourcePhysicsContactMemory &memory, const Abi &input, Routine fn, bool draw) {
    Seen out;
    Observer observe;
    if (m.mode == callback) observe = [&](const auto &e) { out.stores.push_back(e); };
    Services services;
    if (m.mode != unavailable) {
        services.required_owner = Required{&services, &out};
        auto &q = services.required_owner_policy;
        q.callback_type = &services.required_owner.target_type();
        q.executor = std::this_thread::get_id();
        q.owner = m.mode == wrong_owner ? static_cast<const void *>(&out) : &services;
        q.matches = Required::matches;
    }
    if (!draw || m.trace) services.instruction = [&](Word pc) {
        m.pc = pc;
        if (m.trace || m.mode == other_executor) out.instructions.push_back(pc);
    };
    constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
    auto &c = services.instruction_cursor;
    c.position = &m.pc;
    c.first_trace = &m.trace;
    if (m.mode != other_executor) c.executor = std::this_thread::get_id();
    c.literal_service_sites = true;
    c.service_sites = sites;
    c.callback_type = &services.instruction.target_type();
    if (m.mode != unsealed) PhysicsLiveWorldTu15::seal(services);
    std::optional<native_contrail_vertex_emission_detail::ScopedDrawServices> scope;
    if (draw && m.mode != unscoped) scope.emplace(services);
    FpScope fp({0x27f, 0x1f80});
    State s{memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    s.load(input);
    const Provider provider{&m, Bank::submit};
    if (!draw) Provider::current = &provider;
    try { fn(s); }
    catch (const std::exception &e) { out.fault = e.what(); }
    Provider::current = nullptr;
    out.mxcsr = _mm_getcsr();
    out.abi = s.save();
    return out;
}

Case weather(unsigned n, Mode mode, bool nested) {
    Case c;
    auto &m = c.memory;
    auto &g = c.abi.gp;
    std::mt19937 rng(0x219330 + n);
    random_abi(rng, c, sp);
    const auto scalar = [&](float v) { return std::bit_cast<Word>(v); };
    for (Word off = 0; off < 0x200; off += 4) m.put(sp - 0x140 + off, rng());
    const bool tagged = nested || (n & 1);
    const bool authored = n % 9 == 2;
    const bool missing = n % 9 == 0 || n % 9 == 1;
    const Word index = missing ? 0xffffu : n % 9 == 3 ? 4u : 0u;
    m.put(0x4ecc18, globals);
    m.put(globals + 0xa0, rows);
    m.put(tag + 4, missing ? 0xffffu : 0, 2);
    m.put(rows + 0x76, index, 2);
    m.put(0x506794, 1, 2);
    m.put(0x506798, authored, 1);
    m.put(0x5067a8, scalar(.5f));
    m.put(0x506b98, n + 1);
    m.put(globals + 0x88, body);
    m.put(body + 0x50, 0xaaaa0000);
    m.put(0x4f0414, pool);
    m.put(pool + 8, noise);
    m.put(noise + 0x10, scalar(.25f));
    m.put(noise + 0x14, scalar(.75f));
    for (Word i = 0; i < 0x900; i += 4) m.put(0x505e94 + i, scalar(float(i + 3) / 8));
    m.put(0x46a178, scalar(2.f));
    m.put(0x46a174, scalar(.25f));
    m.put(0x46a128, scalar(4.f));
    m.put(0x46a170, scalar(.125f));
    m.put(0x46a16c, scalar(.375f));
    m.put(0x46a168, scalar(.625f));

    const Word args = nested ? sp + 4 : sp - 0xa4;
    Word vector = zero;
    if (mode == alias || mode == physical_alias) {
        vector = mode == alias ? args - 8 : mirror + ((args - 8) & 4095u);
    }
    m.put(0x474d04, vector);
    for (Word i = 0; i < 3; ++i) {
        m.put(zero + 4 * i, scalar(float(i) * .25f));
        m.put(origin + 4 * i, scalar(float(i) + 2.f));
        m.put(velocity + 4 * i, scalar(-float(i) - 4.f));
        m.put(blend + 4 * i, scalar(float(i) + .75f));
        m.put(output + 4 * i, scalar(float(i) - 3.5f));
    }
    if (nested) {
        g[1] = tag;
        g[7] = args + 0x24;
        m.put(args, origin);
        m.put(args + 4, n & 3);
        return c;
    }
    g[0] = velocity;
    m.put(sp + 4, 4u | Word(!tagged) | (n & 2u));
    m.put(sp + 8, controls);
    m.put(sp + 12, tag);
    m.put(sp + 16, index);
    m.put(sp + 20, origin);
    m.put(sp + 24, (n & 4) ? blend : 0);
    m.put(sp + 36, scalar(.125f * float((n & 3) + 1)));
    m.put(sp + 40, scalar(.625f));
    m.put(0x46a0e8, 0);
    m.put(0x46a0d0, scalar(1.f));
    m.put(0x46a11c, scalar(.5f));
    m.put(0x46a0f0, 0);
    m.put(0x46a0f4, 0);
    m.put(0x52be68, output);
    m.put(0x505e84, scalar(.25f));
    m.put(0x505e88, scalar(.5f));
    m.put(controls, (n * 8u) & 0x38u);
    m.put(controls + 4, scalar((n & 2) ? .25f : .5f));
    m.put(controls + 0x20, scalar(2.f));
    m.put(controls + 0x24, scalar(2.5f));
    m.put(controls + 0x28, scalar(3.f));

    // Genuine BSP queries. The packed front and back child ordinals are
    // signed 24-bit words. Exercise absent, outside and ordinary leaves.
    m.put(0x474c24, n % 3 == 0 ? 0xffffu : 1u, 2);
    m.put(0x4ecc0c, bsp);
    m.put(bsp + 4, tree);
    m.put(bsp + 12, planes);
    m.put(tree, 0, 2);
    m.put(tree + 2, n % 3 == 1 ? 0xffffff : 0x800000, 3);
    m.put(tree + 5, n % 3 == 1 ? 0xffffff : 0x800000, 3);
    m.put(planes, scalar(1.f));
    m.put(planes + 4, 0);
    m.put(planes + 8, 0);
    m.put(planes + 12, scalar(2.f));
    m.put(globals + 0x30, globals + 0x100);
    m.put(globals + 0x100, 0x7f, 2);
    return c;
}

unsigned checks{}, faults{}, groups{}, refused{}, reads{}, calls{}, traced{}, writes{};
unsigned effect(unsigned n, Mode mode, bool nested = false, unsigned stop = 0, Word trigger = 0) {
    auto c = weather(n, mode, nested);
    Bank a(c, mode, stop, trigger), b(c, mode, stop, trigger);
    const auto before = run(a, a, c.abi, nested ? comparison::original::run_219e00 :
                                                comparison::original::run_219330, false);
    const auto after = run(b, b, c.abi, nested ? comparison::installed::run_219e00 :
                                               comparison::installed::run_219330, false);
    const bool error = stop || mode == unavailable;
    if (!before.same(after) || a.pc != b.pc || a.writes != b.writes || !a.same(b) ||
        error == after.fault.empty() || (mode == activate && after.instructions.empty()) ||
        (!error && !nested && after.calls.size() != 1)) {
        std::fprintf(stderr, "pc=%x/%x stores=%zu/%zu flags=%x/%x mxcsr=%x/%x calls=%zu/%zu errors=%s/%s\n",
            a.pc, b.pc, a.writes.size(), b.writes.size(), before.abi.eflags, after.abi.eflags,
            before.mxcsr, after.mxcsr, before.calls.size(), after.calls.size(),
            before.fault.c_str(), after.fault.c_str());
        mismatch(nested ? "tagged" : "weather", n, mode, stop);
    }
    const bool direct = (mode == ordinary || mode == unavailable) && !trail::reference() && n % 9 != 2;
    if (b.groups != Word(direct)) mismatch("admission", n, mode, stop);
    ++checks;
    faults += error;
    groups += b.groups;
    refused += b.declined;
    reads += a.reads - b.reads;
    calls += unsigned(after.calls.size());
    traced += unsigned(after.instructions.size());
    writes += unsigned(b.writes.size());
    return a.accesses;
}

struct Reader {
    std::ifstream stream;
    explicit Reader(const char *path) : stream(path, std::ios::binary) {
        stream.exceptions(std::ios::badbit | std::ios::failbit);
    }
    void bytes(std::span<std::byte> dst) {
        stream.read(reinterpret_cast<char *>(dst.data()), std::streamsize(dst.size()));
    }
    template<class T> T get() {
        T value{};
        bytes(std::as_writable_bytes(std::span(&value, 1)));
        return value;
    }
};
struct StripInput {
    Case c;
    Abi exit;
    Word facings, fades, curves;
    std::vector<std::byte> expected;
    explicit StripInput(Reader &r) {
        c.abi.gp = r.get<decltype(c.abi.gp)>();
        c.abi.eflags = 0x202;
        exit.gp = r.get<decltype(exit.gp)>();
        exit.eflags = r.get<Word>();
        exit.xmm = r.get<decltype(exit.xmm)>();
        facings = r.get<Word>();
        fades = r.get<Word>();
        curves = r.get<Word>();
        const auto count = r.get<Word>();
        for (Word j = 0; j < count; ++j) {
            const auto at = r.get<Word>();
            std::vector<std::byte> bytes(r.get<Word>());
            r.bytes(bytes);
            for (Word i = 0; i < bytes.size(); ++i) c.memory.put(at + i, std::to_integer<Word>(bytes[i]), 1);
        }
        expected.resize(r.get<Word>());
        r.bytes(expected);
        if (c.abi.gp[4] != 0x2800800 || c.memory.get(c.abi.gp[4] + 4) != 0x2408000 ||
            exit.gp[4] != 0x2800810) throw std::logic_error("Unknown fixture stack");
        c.abi.gp[4] = scratch;
        exit.gp[4] = scratch + 16;
    }

    void recolor(Word channel, Word extent) {
        auto &m = c.memory;
        m.put(0x2400008, 0x12340000);
        m.put(0x240000c, 0, 2);
        m.put(0x2401000, m.get(0x2401000) & ~0x80u);
        m.put(0x474c70, zero);
        m.put(0x4ecbd0, pool);
        m.put(pool + 0x44, rows);
        m.put(rows + 8, body);
        m.put(body, 0x80000000);
        m.put(0x4f0414, globals);
        m.put(globals + 8, tag);
        m.put(tag + 0x98, noise);
        m.put(noise + 12, channel, 2);
        m.put(body + 0x124, extent, 2);
        m.put(body + 0x126, 0x200, 2);
        for (Word i = 0; i < 3; ++i) m.put(zero + i * 4, 0x3f800000);
        for (Word i = 0; i < 12; ++i) m.put(body + 0x200 + 4 * i, std::bit_cast<Word>(float(i) * .0625f));
    }
};

unsigned fixtures{}, facings{}, fades{}, curves{}, draw_guards{}, direct_inputs{};
unsigned draw(StripInput &c, unsigned n, Mode mode = ordinary, bool retail = false,
              unsigned stop = 0, bool invalid_target = false) {
    Vec3 camera{};
    if (c.c.memory.pages.contains(0x4c65c0 >> 12))
        c.c.memory.read(0x4c65c0, std::as_writable_bytes(std::span(&camera, 1)));
    Bank a(c.c, mode, stop), b(c.c, mode, stop);
    DrawMemory left(a, camera), right(b, camera);
    for (auto *memory : {&left, &right}) {
        c.c.memory.read(0x2800000, {memory->private_bytes(scratch - 0x800, 4096), 4096});
        c.c.memory.read(0x2408000, {memory->private_bytes(vertices, c.expected.size()), c.expected.size()});
        memory->word(scratch + 4, vertices);
    }
    const auto before = run(a, left, c.c.abi, comparison::original::run_42ce0, true);
    const auto after = run(b, right, c.c.abi, comparison::installed::run_42ce0, true);
    const auto *x = left.private_bytes(DrawMemory::base, 0x100000);
    const auto *y = right.private_bytes(DrawMemory::base, 0x100000);
    const bool error = stop || invalid_target;
    if (!before.same(after) || std::memcmp(x, y, 0x100000) || !a.same(b) || error == after.fault.empty() ||
        (!error && after.calls.size() != c.curves)) {
        const auto diff = std::mismatch(x, x + 0x100000, y);
        std::fprintf(stderr, "private diff=%zx flags=%x/%x fp=%x/%x x87=%x/%x calls=%zu/%zu faults='%s'/'%s'\n",
            std::size_t(diff.first - x), before.abi.eflags, after.abi.eflags, before.mxcsr, after.mxcsr,
            before.abi.x87_status, after.abi.x87_status, before.calls.size(), after.calls.size(),
            before.fault.c_str(), after.fault.c_str());
        mismatch("draw", n, mode, stop);
    }
    if (retail) {
        if (std::memcmp(right.private_bytes(vertices, c.expected.size()), c.expected.data(), c.expected.size()) ||
            after.abi.gp != c.exit.gp || ((after.abi.eflags ^ c.exit.eflags) & 0xcd5) || after.abi.xmm != c.exit.xmm)
            mismatch("retail vertices", n, mode, stop);
        ++fixtures;
        facings += c.facings;
        fades += c.fades;
        curves += c.curves;
    }
    if (a.views || (trail::reference() && b.views)) mismatch("draw admission", n, mode, stop);
    direct_inputs += b.views;
    ++checks;
    draw_guards += !retail;
    faults += error;
    traced += unsigned(after.instructions.size());
    return a.accesses;
}

void boundaries() {
    Case c;
    const auto end = DrawMemory::base + 0x100000;
    for (auto at : {0x4c65c0u, 0x4c65ccu, DrawMemory::base, end})
        for (int i = -8; i < 8; ++i) c.memory.put(at + i, 0x35, 1);
    Bank m(c, ordinary);
    DrawMemory bank(m, {1, 2, 3});
    for (auto at : {0x4c65c0u, 0x4c65ccu, DrawMemory::base, end}) {
        for (Word j = 1; j <= 7; ++j) {
            const auto start = at - j;
            if (bank.try_read_view(start, 8)) mismatch("partial view", j, 0, at);
            std::array<std::byte, 8> data;
            bank.read(start, data);
            if (!std::ranges::all_of(data, [](auto b) { return b == std::byte(0x35); }))
                mismatch("overlay crossing", j, 0, at);
        }
    }
    if (bank.private_bytes(DrawMemory::base - 1, 4) || bank.private_bytes(end - 3, 4) ||
        !bank.private_bytes(end - 4, 4) || !bank.try_read_view(0x4c65c0, 12) ||
        !bank.try_read_view(DrawMemory::base, 0x100000) || bank.try_read_view(0xfffffffe, 4))
        mismatch("private boundaries", 0, 0, 0);
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 4) return 2;
    if (std::string_view(argv[2]) == "reference") setenv("HALO2_REFERENCE_FRAME_CONTRAIL", "1", 1);
    boundaries();
    Reader stream(argv[3]);
    const auto count = stream.get<Word>();
    for (Word i = 0; i < count; ++i) {
        StripInput in(stream);
        draw(in, i, ordinary, true);
        if (!i) {
            for (Mode m : {tracing, unscoped, callback, adapter}) draw(in, i, m);
            const auto reads = draw(in, i, interrupted);
            for (unsigned j = 1; j <= reads; ++j) draw(in, i, interrupted, false, j);
            for (Word channel : {0u, 1u, 2u, 0xffffu}) {
                in.recolor(channel, 48);
                draw(in, i);
                draw(in, i, adapter);
            }
            in.recolor(0xffff, 0xffff);
            draw(in, i);
            const Word row = 0x436f0 + in.c.memory.get(0x2401018, 2) * 4;
            in.c.memory.put(row, 0x436df);
            draw(in, i);
            in.c.memory.put(row, 0xdeadbeef);
            draw(in, i, ordinary, false, 0, true);
        }
    }
    const unsigned iterations = std::stoul(argv[1]);
    for (unsigned n = 0; n < iterations; ++n) {
        effect(n, ordinary);
        effect(n, ordinary, true);
        if (n < 32) {
            for (auto m : {adapter, read_only, policy_guard, callback, tracing, wrong_owner, other_executor,
                           unsealed, alias, physical_alias}) {
                effect(n, m);
                effect(n, m, true);
            }
            effect(n, unavailable);
            effect(n, activate, false, 0, (n & 1) ? 0x2193d6 : 0x2193c0);
            effect(n, activate, false, 0, 0x219884);
            effect(n, activate, true, 0, 0x219e32);
        }
        if (n < 6) {
            const auto accesses = effect(n, interrupted);
            for (unsigned j = 1; j <= accesses; ++j) effect(n, interrupted, false, j);
        }
    }
    if (fixtures != 229 || facings != 833 || fades != 824 || curves != 180 ||
        (trail::reference() ? groups || direct_inputs || refused : !groups || !direct_inputs || !refused))
        mismatch("coverage", 0, 0, 0);
    std::printf("{\"comparisons\":%u,\"retail_strips\":%u,\"orientation_targets\":%u,\"fades\":%u,"
                "\"curve_calls\":%u,\"draw_guards\":%u,\"direct_draw_inputs\":%u,\"location_calls\":%u,"
                "\"vector_groups\":%u,\"policy_refusals\":%u,\"avoided_effect_reads\":%u,\"traced\":%u,"
                "\"effect_stores\":%u,\"faults\":%u}\n", checks, fixtures, facings, fades, curves, draw_guards,
                direct_inputs, calls, groups, refused, reads, traced, writes, faults);
}
