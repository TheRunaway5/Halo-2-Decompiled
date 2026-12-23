#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_lens_frame_device.hpp"

using namespace frame_misc_harness;
namespace {
using Word = std::uint32_t;
constexpr Word stack = 0x12000a00, base = 0x11002000, commands = 0x13000400;
constexpr Word textures = 0x14000100, cache = 0x52df98;
struct Declined {};

// The two external child boundaries receive the real return site, command
// cursor, registers, partial flags, source-order writes and spill slots.
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail || (target != 0x404bc0 && target != 0x405600))
        throw std::logic_error("Unexpected device dispatch");
    const Word sp = s.gp[4];
    auto hash = mix(entry_hash(s, target), site);
    hash = mix(hash, r(s.memory, sp));
    if (target == 0x404bc0) hash = mix(hash, r(s.memory, sp + 4));
    log_call(hash);
    if (policy % 19 == 12) throw std::runtime_error("Device child refused");
    s.gp[1] ^= target;
    s.gp[2] = s.flags.plus(s.gp[2], site, 4);
    if (target == 0x405600) {
        if (policy % 4 == 2)
            w(s.memory, s.observe, target, cache + 16 + s.gp[6] * 4, 4, 0);
        s.pop();
    } else {
        s.gp[0] = commands + 0x400;
        if (policy % 3 == 2)
            w(s.memory, s.observe, target, base + 4, 4, commands + 0x780);
        s.pop();
        s.gp[4] += 4;
    }
}

#include "lens_device.inc"

struct Owner {
    Word pc;
    void (*native)(WorldState &);
    void (*reference)(WorldState &);
};
constexpr Owner owners[]{
    {0x1cf30, candidate::run_1cf30, original::run_1cf30},
    {0x402400, candidate::run_402400, original::run_402400},
    {0x4054c0, candidate::run_4054c0, original::run_4054c0},
    {0x406fe0, candidate::run_406fe0, original::run_406fe0},
    {0x409b60, candidate::run_409b60, original::run_409b60},
    {0x409ee0, candidate::run_409ee0, original::run_409ee0},
    {0x40d4e0, candidate::run_40d4e0, original::run_40d4e0},
};

enum class Access { ordered, view, direct };
struct Bank : Memory {
    Access access;
    unsigned stop;
    mutable std::vector<std::uint64_t> events;
    mutable unsigned views{}, cache_reads{}, cache_views{};
    SourceDirectPageIndex index{};
    Bank(const Case &c, Access kind, unsigned cut) : access(kind), stop(cut) {
        static_cast<Memory &>(*this) = c.memory.clone();
        if (kind == Access::direct) {
            for (const auto &[id, bytes] : pages) {
                auto &block = index.blocks[id >> 10];
                if (!block) block = std::make_unique<SourceDirectPageIndex::Block>();
                (*block)[id & 1023].bytes = bytes->data();
            }
            direct_pages_ = &index;
        }
    }
    void event(Word address, std::size_t width, bool store) const {
        events.push_back((std::uint64_t(address) << 8) | (width << 1) | store);
        if (events.size() == stop) throw std::runtime_error("Rejected device operand");
    }
    void read(Word address, std::span<std::byte> out) const override {
        event(address, out.size(), false);
        if (address - cache < 32) ++cache_reads;
        Memory::read(address, out);
    }
    void write(Word address, std::span<const std::byte> in) override {
        event(address, in.size(), true);
        Memory::write(address, in);
    }
    std::optional<std::span<const std::byte>> try_read_view(Word address, std::size_t length) const noexcept override {
        if (access != Access::view || length > 4096 - (address & 4095)) return {};
        const auto p = pages.find(address >> 12);
        if (p == pages.end()) return {};
        ++views;
        if (address == cache) ++cache_views;
        return std::span(*p->second).subspan(address & 4095, length);
    }
};

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp) {
    Case c;
    random_abi(rng, c, stack);
    c.policy = n;
    auto &m = c.memory;
    const Word k = n % 16, stage = n % 4;
    c.abi.gp[0] = stage;
    c.abi.gp[7] = base;
    m.put(stack, rng());
    m.put(0x411568, base);
    m.put(0x411570, rng());
    m.put(0x412728, rng());
    m.put(base, commands);
    m.put(base + 4, k == 2 || k == 6 ? commands : commands + 0x780);
    m.put(base + 0x2c, rng());
    m.put(base + 0x784, !census_mode && k == 11 ? 0 : 1);
    m.put(base + 0x78c, !census_mode && k == 9 ? 1 : 0);
    m.put(base + 0x790, rng());
    m.put(commands, rng());
    m.put(0x46a26c, 0x43800000);
    m.put(0x46a0cc, 0x3f000000);
    m.put(base + 0x968, k < 8 ? 0x3e800000 : special_float(fp));
    for (Word i = 0; i < 32; ++i) {
        m.put(0x411700 + i * 4, rng());
        m.put(0x40daa4 + i * 4, rng());
    }
    m.put(0x40da44, 0x40d59e);
    for (Word i = 0; i < 4; ++i) {
        const Word old = textures + i * 128, texture = old + 32;
        constexpr Word formats[]{0x2a20, 0x3104, 0x2900, 0x3200, 0x4444};
        const auto format = formats[(n + i) % 5];
        m.put(base + 12 + i * 4, k == 5 ? format & 0x20f4 : 0x80000000);
        m.put(base + 0x774 + i * 4, rng());
        m.put(base + 0xf88 + i * 4, k % 3 == 0 ? 0 : old);
        m.put(old, k % 2 == 0 ? 0x80000 : 0x80001);
        m.put(old + 8, rng());
        m.put(texture, rng());
        m.put(texture + 4, rng());
        m.put(texture + 12, format);
        m.put(texture + 16, k % 4 ? rng() : 0);
        m.put(cache + i * 4, old);
        m.put(cache + 16 + i * 4, k == 0 || (k == 1 && i) ? old : k == 3 ? 0 : texture);
        const Word row = 0x40eeb0 + 128 * i;
        for (Word offset = 0; offset < 128; offset += 4) m.put(row + offset, rng());
        m.put(row + 12, k < 2 ? 2 : (n + 2 * i) % 6);
        m.put(row + 16, k < 2 ? 2 : (n + i) % 7);
        m.put(row + 20, rng() % 3);
        m.put(row + 24, k % 3 ? special_float(fp) : rng());
        m.put(row + 32, k % 2 ? 0 : rng());
        m.put(row + 48, k % 2 ? 24 : 25);
        m.put(row + 112, 0xbadc0000 | (rng() % 16));
    }
    m.put(stack + 4, base);
    m.put(stack + 8, pc == 0x409ee0 ? k : rng());
    if (pc == 0x406fe0) m.put(stack + 4, k % 2 ? special_float(fp) : rng());
    if (pc == 0x4054c0) m.put(stack + 4, rng());
    if (pc == 0x402400) m.put(stack + 4, k % 5 ? textures + 128 * stage + 32 : 0);
    if (n > 32 && n % 31 == 0) m.drop(base);
    if (n > 32 && n % 37 == 0) m.drop(commands);
    if (n > 32 && n % 41 == 0) m.drop(0x411700);
    if (n > 32 && n % 43 == 0) m.drop(stack);
    if (n > 32 && n % 47 == 0) m.drop(0x46a26c);
    if (n > 32 && n % 53 == 0) m.drop(textures);
    if (n > 32 && n % 59 == 0) m.drop(cache);
    return c;
}

struct Counts {
    Totals totals;
    unsigned cuts{}, interruptions{}, activations{}, rejections{}, views{}, cache_reduction{};
    std::set<Word> instructions, stores;
};

unsigned compare_device(const Owner &owner, const Case &c, Counts &counts, Access mode,
                        unsigned cut = 0, Result *trace = nullptr) {
    Bank actual(c, mode, cut), expected(c, mode, cut);
    auto enter = [&](WorldState &s) { owner.native(s); return true; };
    const auto a = execute(actual, c, true, enter, owner.reference);
    const auto b = execute(expected, c, false, enter, owner.reference);
    if (a.fault != b.fault || a.stores != b.stores || a.calls != b.calls ||
        a.instructions != b.instructions || (!census_mode && a.cursor != b.cursor) ||
        !same_abi(a.abi, b.abi) || a.mxcsr != b.mxcsr || !actual.same(expected) ||
        (mode == Access::ordered && actual.events != expected.events) ||
        (cut && b.fault != "Rejected device operand")) {
        std::fprintf(stderr, "owner %x n=%u mode=%u cut=%u fault '%s'/'%s' pc=%x/%x events=%zu/%zu "
                     "stores=%zu/%zu calls=%zu/%zu flags=%x/%x mxcsr=%x/%x x87=%x/%x\n",
                     owner.pc, c.policy, unsigned(mode), cut, a.fault.c_str(), b.fault.c_str(), a.cursor, b.cursor,
                     actual.events.size(), expected.events.size(), a.stores.size(), b.stores.size(), a.calls.size(),
                     b.calls.size(), a.abi.eflags, b.abi.eflags, a.mxcsr, b.mxcsr, a.abi.x87_status, b.abi.x87_status);
        for (unsigned i = 0; i < 8; ++i)
            if (a.abi.gp[i] != b.abi.gp[i]) std::fprintf(stderr, "r%u=%x/%x\n", i, a.abi.gp[i], b.abi.gp[i]);
        std::exit(1);
    }
    if (owner.pc == 0x1cf30 && mode == Access::view && c.policy == 0 && !c.full_observation &&
        !c.activate_trace_at_store && !c.reject_after_store_pc) {
        if (actual.cache_views != 1 || actual.cache_reads || expected.cache_reads != 8)
            throw std::runtime_error("Unchanged texture slots lost their single direct view");
        ++counts.cache_reduction;
    }
    if (trace) *trace = b;
    ++counts.totals.compared;
    counts.totals.faults += !b.fault.empty();
    counts.totals.children += b.calls.size();
    counts.totals.stores += b.stores.size();
    counts.views += actual.views;
    counts.cuts += cut != 0;
    return unsigned(expected.events.size());
}

void check(const Owner &owner, Case c, Counts &counts) {
    const unsigned n = c.policy;
    const auto accesses = compare_device(owner, c, counts, Access::ordered);
    compare_device(owner, c, counts, Access::view);
    compare_device(owner, c, counts, Access::direct);
    if (census_mode) return;
    if (n < 7)
        for (unsigned cut = 1; cut <= accesses; ++cut) compare_device(owner, c, counts, Access::ordered, cut);
    if (n >= 32) return;
    Result trace;
    c.full_observation = true;
    compare_device(owner, c, counts, Access::ordered, 0, &trace);
    for (const Word pc : trace.instructions) {
        if (!counts.instructions.insert(pc).second) continue;
        c.reject_instruction = pc;
        compare_device(owner, c, counts, Access::ordered);
        ++counts.interruptions;
    }
    c.full_observation = false;
    c.reject_instruction = 0;
    for (const auto &store : trace.stores) {
        if (!counts.stores.insert(store.instruction).second) continue;
        c.activate_trace_at_store = store.instruction;
        compare_device(owner, c, counts, Access::view);
        ++counts.activations;
        c.activate_trace_at_store = 0;
        c.reject_after_store_pc = store.instruction;
        compare_device(owner, c, counts, Access::view);
        ++counts.rejections;
        c.reject_after_store_pc = 0;
    }
}

void refusal(const Owner &owner, SourcePhysicsContactImage image) {
    Memory memory;
    SourcePhysicsContactRecordObserver observe;
    SourcePhysicsWorldRuntimeServices services;
    WorldState s(memory, observe, services, image);
    try { owner.native(s); } catch (const Declined &) { return; }
    throw std::runtime_error("Lens device entry accepted disabled image or reference switch");
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 1;
    const std::string mode = argv[1];
    census_mode = mode == "census";
    const unsigned cases = std::stoul(argv[2]);
    std::mt19937 rng(0x409ee0);
    std::mt19937_64 fp(0x402400);
    Counts all;
    for (const auto &owner : owners) {
        refusal(owner, SourcePhysicsContactImage::MapPack11);
        if (mode == "reference") {
            refusal(owner, SourcePhysicsContactImage::TitleUpdate15);
            ++all.totals.refused;
            continue;
        }
        for (unsigned n = 0; n < cases; ++n) check(owner, fixture(owner.pc, n, rng, fp), all);
    }
    if (mode != "reference" && !all.cache_reduction) return 1;
    if (mode == "direct" && (!all.cuts || !all.interruptions || !all.activations || !all.rejections)) return 1;
    report(cases, all.totals, all.instructions.size(), std::size(owners), mode);
    std::printf("operand_faults=%u instruction_interruptions=%u trace_activations=%u observer_rejections=%u "
                "views=%u eight_slot_reads_to_one_view=%u\n",
                all.cuts, all.interruptions, all.activations, all.rejections, all.views, all.cache_reduction);
}
