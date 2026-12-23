// Generated references come from tools/validate_native_frame_sandbox_aim.py.
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/weapons/native_tu15_frame_launch.hpp"
#include "gameplay/weapons/native_tu15_projectile_birth.hpp"
#include "gameplay/weapons/native_tu15_projectile_launch_frame.hpp"
#include "gameplay/weapons/native_tu15_projectile_normalize_vector.hpp"

namespace firing_test {
using namespace frame_misc_harness;
using namespace halo2::physics_world_runtime_detail;
namespace fire = native_frame_firing;
using Word = std::uint32_t;
struct WorldState : fire::State {
    using fire::State::State;
    using FrameFiring = fire::Launch;
};

constexpr Word top = 0x22000900, table = 0x21001020, rows = 0x21002030, unit = 0x21003300,
    query = 0x21004300, owner = 0x21005300, tag_table = 0x21006080, tag = 0x21007300,
    player = 0x21008300, context = 0x21009300, scratch = 0x2100a300, output = 0x2100b300,
    input = 0x2100c300, globals = 0x2100d300, pool = 0x2100e300, level = 0x2100f300;
constexpr Word unit_id = 0x12340001, none = 0xffffffff;
using Record = SourcePhysicsContactRecordStore;
using Provider = native_frame_stores::Provider;
enum Mode { ordinary, callback_only, no_writes, guarded, store_trace, instruction_trace, nonliteral,
            wrong_thread, other_image, alias, physical_alias, activate, interrupted };
struct Bank : Memory {
    Mode mode;
    Word &cursor;
    mutable unsigned reads{}, accesses{};
    unsigned stop{}, groups{}, attempts{};
    std::vector<Record> records;
    std::vector<Word> published;
    bool trace{};
    Word trigger{};
    Bank(const Case &c, Word &pc, Mode m, unsigned rejected, Word at)
        : Memory(c.memory.clone()), mode(m), cursor(pc), stop(rejected), trace(m == instruction_trace), trigger(at) {
        if (mode == physical_alias) pages[level >> 12] = pages[top >> 12];
    }
    void read(Word address, std::span<std::byte> bytes) const override {
        ++reads;
        if (++accesses == stop) throw std::runtime_error("interrupted read");
        Memory::read(address, bytes);
    }
    void write(Word address, std::span<const std::byte> bytes) override {
        if (++accesses == stop) throw std::runtime_error("interrupted write");
        Record e{cursor, address, {}, {}};
        e.before.resize(bytes.size());
        Memory::read(address, e.before);
        e.written.assign(bytes.begin(), bytes.end());
        Memory::write(address, bytes);
        records.push_back(std::move(e));
        if (trigger == 0x1adbf3 && cursor == 0x1af942) trace = true;
    }
    std::optional<std::span<const std::byte>> try_read_view(Word addr, std::size_t size) const noexcept override {
        if (mode == callback_only || mode == interrupted || size > 4096 - (addr & 4095)) return {};
        const auto it = pages.find(addr >> 12);
        if (it == pages.end()) return {};
        return std::span(*it->second).subspan(addr & 4095, size);
    }
    std::optional<std::span<const std::byte>> try_write_extent(Word address, std::size_t size) const noexcept override {
        if (mode == no_writes) return {};
        return try_read_view(address, size);
    }
    static bool submit(const void *, fire::State &s, Word base, std::span<const fire::Field> writes) {
        auto &m = static_cast<Bank &>(s.memory);
        ++m.attempts;
        if (m.trigger == 0x1adbf3 && writes.front().site == 0x1adbee) return false;
        if (m.mode == guarded || m.mode == interrupted || s.observe || m.trace || !s.live_instruction_cursor())
            return false;
        for (auto f : writes)
            if (!m.try_write_extent(base + f.offset, f.width)) return false;
        ++m.groups;
        m.published.push_back(writes.front().site);
        for (auto f : writes) {
            m.cursor = f.site;
            m.write(base + f.offset, std::as_bytes(std::span(&f.value, 1)).first(f.width));
        }
        return true;
    }
};

void event(WorldState &s, Word target, Word bytes) {
    auto &m = static_cast<Bank &>(s.memory);
    auto &g = s.gp;
    const Word sp = g[4], ret = r(m, sp);
    auto caller = s;
    caller.fp.status = s.fp.word();
    auto hash = mix(entry_hash(caller, target), ret);
    for (unsigned i = 0; i < bytes; i += 4) hash = mix(hash, r(m, sp + 4 + i));
    log_call(hash);
    auto store = [&](Word a, Word v) { w(m, s.observe, target, a, 4, v); };
    store(scratch, target);
    if (policy % 67 == 66) throw std::runtime_error("interrupted callback");
    if (m.trigger == ret) m.trace = true;
    switch (target) {
    case 0xcdbb0: g[0] = unit_id; break;
    case 0x1adc90: g[0] = policy % 43 != 42; break;
    case 0x1582f0:
        for (unsigned n = 0; n < 12; n += 4) {
            store(r(m, sp + 4) + n, r(m, input + 16 + n));
            store(r(m, sp + 8) + n, r(m, input + 32 + n));
        }
        break;
    case 0x1af670:
        store(g[0], 0x23450004);
        store(g[0] + 0x28, policy % 13 == 12);
        for (unsigned n = 0; n < 12; n += 4) store(g[0] + 8 + n, r(m, input + 48 + n));
        g[0] = 1;
        break;
    case 0xbbe00:
        for (unsigned n = 0; n < 12; n += 4) store(g[6] + n, r(m, input + 64 + n));
        break;
    case 0x30bd0: return native_tu15_projectile_normalize_vector::normalize(s);
    case 0xbcfb0: g[0] = 0x12340099; break;
    case 0x16c620:
        for (unsigned n = 0; n < 12; n += 4)
            store(r(m, sp + 24) + 8 + n, r(m, input + (policy % 11 ? 80 : 0) + n));
        break;
    case 0x11fd70: g[0] = policy & 1; break;
    case 0xb9b70: g[0] = unit_id; break;
    case 0xb1a70: break;
    default: throw std::logic_error("unexpected test target");
    }
    g[1] = ret;
    g[2] = s.flags.logic(target, 4);
    g[4] += 4 + bytes;
}
void run_cdbb0(WorldState &s) { event(s, 0xcdbb0, 0); }
void run_11fd70(WorldState &s) { event(s, 0x11fd70, 8); }
void run_bcfb0(WorldState &s) { event(s, 0xbcfb0, 0); }
void run_30bd0(WorldState &s) { event(s, 0x30bd0, 0); }
void run_b1a70(WorldState &s) { event(s, 0xb1a70, 4); }
void run_1af7e0(WorldState &) { throw std::runtime_error("positive range"); }
void run_1ae4a0(WorldState &) { throw std::logic_error("unexpected candidate"); }
bool selected_candidate(WorldState &s) {
    if (policy % 4 != 3) return false;
    event(s, 0x1af670, 16);
    return true;
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (target == 0xfdeb0) return s.required(site, target, tail);
    log_call(mix(site, target));
    event(s, target, target == 0x16c620 ? 24 : target == 0x1582f0 ? 8 : target == 0xbbe00 ? 0 : 4);
}
#include "firing.inc"

using Body = void (*)(WorldState &);
struct Test { Word entry; Body original, installed, retained; };
constexpr Test tests[]{
    {0x1ad7f0, canonical::run_1ad7f0, installed::run_1ad7f0, retained::run_1ad7f0},
    {0x10a114, canonical::run_10a114, installed::run_10a114, retained::run_10a114},
    {0x10a2b0, canonical::run_10a2b0, installed::run_10a2b0, retained::run_10a2b0},
    {0x10a379, canonical::run_10a379, installed::run_10a379, retained::run_10a379},
    {0x10a395, canonical::run_10a395, installed::run_10a395, retained::run_10a395},
};

Case build(Test test, Word n, Mode mode) {
    std::mt19937 rng(n ^ test.entry);
    std::mt19937_64 specials(test.entry + n);
    Case c;
    const Word sp = top + (n % 29 == 28 ? 1 : 0);
    random_abi(rng, c, sp);
    c.policy = n;
    auto &g = c.abi.gp;
    auto &m = c.memory;
    if (test.entry != 0x1ad7f0 || n % 4) {
        c.abi.x87_status &= 0x4700;
        c.abi.x87_depth = 0;
    }
    for (auto [pc, bits] : constants) m.put(pc, bits);
    for (Word i = 0; i < 0x380; i += 4) m.put(sp - 0x200 + i, rng());
    for (Word i = 0; i < 96; i += 4)
        m.put(input + i, n % 6 ? u(float(int(rng() % 513) - 256) / 16.f) : special_float(specials));
    for (Word i = 0; i < 12; i += 4) {
        m.put(output + i, n % 9 ? u(float(i + 1)) : special_float(specials));
        m.put(unit + 0x88 + i, rng());
    }
    m.put(0x4ecbd0, table);
    m.put(table + 0x44, rows);
    m.put(rows + 20, unit);
    m.put(unit, unit_id);
    m.put(unit + 0x14, n % 5 == 2 || n % 5 == 3 ? 0x12340002 : none);
    m.put(unit + 0x1fc, n % 5 == 3 ? 0xffff : n, 2);
    m.put(0x4f0414, tag_table);
    m.put(tag_table + 24, tag);
    m.put(tag + 0xbc, ((rng() & ~32) | (n % 4 == 2 ? 32 : 0)));
    m.put(0x4f54f4, pool);
    m.put(pool + 0x44, player - 0x21c);
    m.put(player + 0x2c, n % 5 == 4 ? none : unit_id);
    m.put(player + 0xc0, rng());
    m.put(0x4f3218, context);
    m.put(context + 12, n % 61 == 60 ? 4 : 2);
    m.put(0x51df54, globals);
    m.put(globals + 8, rng());
    m.put(scratch, 0);
    m.put(query + 0x18, 2);
    m.put(query + 0x1c, n % 4 == 3 ? u(1.f) : n % 7 == 0 ? 0x7fc33445 : u(-1.f));
    m.put(query + 0x20, n % 7 == 2 ? 0x7f800001 : n % 4 ? 0 : 0x80000000);
    const bool overlap = mode == alias || mode == physical_alias;
    const Word alternate = mode == physical_alias ? ((level & ~0xfffu) | (sp & 0xfff)) : sp;
    if (test.entry == 0x1ad7f0) {
        g[0] = n % 23 == 22 ? input : output;
        g[3] = input;
        m.put(sp + 4, unit_id);
        m.put(sp + 8, overlap ? alternate - 0xdc - 0x9c - 0x14 : query);
        m.put(sp + 12, n & 1);
        constexpr Word local = top - 0xdc;
        m.put(local + (sp - top) + 0xa4, n % 8 == 7 ? u(1.f) : u(.5f));
        m.put(local + (sp - top) + 0xa8, u(.875f));
    } else if (test.entry == 0x10a114) {
        g[5] = overlap ? alternate - 4 - 0x6c : owner;
        m.put(owner + 0x68, n % 3);
        m.put(owner + 0x6c, n % 5 ? u(.125f) : special_float(specials));
        m.put(sp + 0x20, n & 1);
        m.put(sp + 0x14, n % 7 ? n % 8 : rng());
        for (Word i = 0; i < 24; i += 4)
            m.put(sp + 0x12c + i, n % 8 ? u(float(i + 1) / 8.f) : special_float(specials));
    } else if (test.entry == 0x10a395) {
        g[1] = unit_id;
        if (overlap) {
            m.put(0x4f0414, alternate - 20 - 24);
            g[6] = tag;
        }
    } else {
        m.put(sp + (test.entry == 0x10a2b0 ? 0x25 : 0x13), n % 3 ? 0x83 : 0, 1);
    }
    return c;
}

void execute_case(Bank &m, Result &out, const Case &c, Body run) {
    SourcePhysicsContactRecordObserver observer;
    if (m.mode == store_trace) observer = [&](const Record &event) {
        out.stores.push_back(event);
        if (c.policy == 4 && out.stores.size() == 2) throw std::runtime_error("observed store rejected");
    };
    SourcePhysicsWorldRuntimeServices services;
    services.instruction = [&](Word pc) {
        out.cursor = pc;
        if (m.trace || m.mode == wrong_thread) out.instructions.push_back(pc);
        if (m.mode == instruction_trace && c.policy == 9 && out.instructions.size() == 11)
            throw std::runtime_error("observed instruction rejected");
    };
    services.required_owner = [&](SourcePhysicsContactMemory &mem, const SourcePhysicsContactRuntimeCall &edge,
                                  SourcePhysicsContactRuntimeAbi &abi, const SourcePhysicsContactRecordObserver &obs) {
        if (edge.target != 0xfdeb0 || edge.instruction != 0xff15c || edge.tail)
            throw std::logic_error("unknown required owner");
        const Word sp = abi.gp[4], velocity = r(mem, sp + 8);
        if (r(mem, sp) != 0xff161 || r(mem, sp + 4) != unit_id) throw std::logic_error("motion arguments");
        for (Word off = 0; off < 12; off += 4) log_call(r(mem, velocity + off));
        w(mem, obs, edge.instruction, scratch, 4, edge.target);
        abi.gp[4] += 12;
    };
    constexpr std::array service_sites{0x38846eu, 0x21f590u, 0x33b595u};
    auto &cursor = services.instruction_cursor;
    cursor.position = &out.cursor;
    cursor.first_trace = &m.trace;
    cursor.service_sites = service_sites;
    cursor.callback_type = &services.instruction.target_type();
    if (m.mode != wrong_thread) cursor.executor = std::this_thread::get_id();
    cursor.literal_service_sites = m.mode != nonliteral;
    Provider provider{&m, Bank::submit};
    const auto before = native_raw_x87_detail::capture();
    WorldState s{m, observer, services, m.mode == other_image ?
        SourcePhysicsContactImage::MapPack11 : SourcePhysicsContactImage::TitleUpdate15};
    s.load(c.abi);
    policy = c.policy;
    call_log = &out.calls;
    Provider::current = &provider;
    try { run(s); }
    catch (const std::exception &e) { out.fault = e.what(); }
    Provider::current = nullptr;
    call_log = nullptr;
    out.abi = s.save();
    out.mxcsr = _mm_getcsr();
    native_raw_x87_detail::restore(before);
}

unsigned compared{}, faults{}, active{}, resumptions{}, refused{}, groups{}, writes{}, callbacks{}, avoided_reads{};
std::map<Word, unsigned> selected;
bool reference{};
unsigned check(Test test, Word n, Mode mode, unsigned stop = 0, Word trigger = 0) {
    const auto c = build(test, n, mode);
    Result expected, actual;
    Bank a(c, expected.cursor, mode, stop, trigger), b(c, actual.cursor, mode, stop, trigger);
    execute_case(a, expected, c, mode == interrupted ? test.retained : test.original);
    execute_case(b, actual, c, test.installed);
    if (expected.fault != actual.fault || expected.calls != actual.calls || expected.stores != actual.stores ||
        !same_abi(expected.abi, actual.abi) || expected.mxcsr != actual.mxcsr ||
        expected.instructions != actual.instructions || expected.cursor != actual.cursor ||
        a.records != b.records || !a.same(b) || (stop && expected.fault.empty())) {
        std::fprintf(stderr, "firing mismatch %x fixture=%u mode=%u stop=%u trigger=%x "
            "pc=%x/%x fault='%s'/'%s' flags=%x/%x x87=%x/%x mxcsr=%x/%x calls=%zu/%zu "
            "stores=%zu/%zu instructions=%zu/%zu groups=%u\n", test.entry, n, mode, stop, trigger,
            actual.cursor, expected.cursor, actual.fault.c_str(), expected.fault.c_str(),
            actual.abi.eflags, expected.abi.eflags, actual.abi.x87_status, expected.abi.x87_status,
            actual.mxcsr, expected.mxcsr, actual.calls.size(), expected.calls.size(),
            b.records.size(), a.records.size(), actual.instructions.size(), expected.instructions.size(), b.groups);
        for (unsigned i = 0; i < 8; ++i) {
            if (actual.abi.gp[i] != expected.abi.gp[i]) std::fprintf(stderr, "r%u %x/%x\n", i,
                actual.abi.gp[i], expected.abi.gp[i]);
            if (actual.abi.xmm[i] != expected.abi.xmm[i]) std::fprintf(stderr, "x%u %x/%x\n", i,
                actual.abi.xmm[i][0], expected.abi.xmm[i][0]);
        }
        for (unsigned i = 0; i < std::min(b.records.size(), a.records.size()); ++i)
            if (a.records[i] != b.records[i]) {
                std::fprintf(stderr, "store %u at %x/%x addr %x/%x\n", i, b.records[i].instruction,
                             a.records[i].instruction, b.records[i].address, a.records[i].address);
                break;
            }
        std::exit(1);
    }
    if (reference || mode == guarded || mode == callback_only || mode == no_writes ||
        mode == store_trace || mode == instruction_trace || mode == interrupted ||
        mode == nonliteral || mode == wrong_thread || mode == other_image) {
        if (b.groups) throw std::logic_error("unauthorized group");
        ++refused;
    }
    for (auto pc : b.published) {
        ++selected[pc];
        if ((mode == alias || mode == physical_alias) && (pc == 0x1ad903 || pc == 0x10a121 || pc == 0x10a395))
            throw std::logic_error("aliased group");
    }
    ++compared;
    writes += b.records.size();
    callbacks += b.attempts;
    groups += b.groups;
    faults += !b.records.empty() && !actual.fault.empty();
    avoided_reads += a.reads >= b.reads ? a.reads - b.reads : 0;
    if (mode == activate && b.trace && !actual.instructions.empty()) ++resumptions;
    if (mode == ordinary && actual.fault.empty()) ++active;
    return a.accesses;
}

int run(unsigned cases, bool old) {
    reference = old;
    if (old) setenv("HALO2_REFERENCE_FRAME_FIRING", "1", 1);
    for (auto test : tests) {
        for (unsigned n = 0; n < cases; ++n) {
            check(test, n, ordinary);
            if (n >= 64) continue;
            for (auto mode : {callback_only, no_writes, guarded, store_trace, instruction_trace,
                             nonliteral, wrong_thread, other_image, alias, physical_alias})
                check(test, n, mode);
            if (n == 1 || n == 2 || n == 3 || n == 7) {
                const unsigned total = check(test, n, interrupted);
                for (unsigned stop = 1; stop <= total; ++stop) check(test, n, interrupted, stop);
            }
        }
    }
    for (Word ret : {0x1ad96d, 0x1ad9cd, 0x1ada22, 0x1adab2, 0x1adac7, 0x1adb02, 0x1adbf3, 0x1adc1e})
        check(tests[0], 7, activate, 0, ret);
    if (!old) for (Word pc : {0x1ad903, 0x1adbee, 0x10a121, 0x10a2c3, 0x10a381, 0x10a395})
        if (!selected[pc]) throw std::logic_error("missing direct group");
    if (resumptions != 8) throw std::logic_error("missing aim continuation");
    std::printf("{\"compared\":%u,\"ordinary_completed\":%u,\"faults_after_writes\":%u,"
                "\"trace_resumes\":%u,\"refusal_checks\":%u,\"groups\":%u,\"writes\":%u,"
                "\"provider_attempts\":%u,\"avoided_virtual_reads\":%u,\"sites\":{",
                compared, active, faults, resumptions, refused, groups, writes, callbacks, avoided_reads);
    bool comma = false;
    for (auto [pc, count] : selected) {
        std::printf("%s\"%x\":%u", comma ? "," : "", pc, count);
        comma = true;
    }
    std::puts("}}");
    return 0;
}
} // namespace firing_test
int main(int argc, char **argv) {
    if (argc != 3) return 2;
    return firing_test::run(unsigned(std::stoul(argv[1])), std::string(argv[2]) == "reference");
}
