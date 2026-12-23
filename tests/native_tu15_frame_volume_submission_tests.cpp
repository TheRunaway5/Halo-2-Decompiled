// Driven by tools/validate_native_frame_volume_submission.py.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/native_tu15_frame_volume_submission.hpp"

namespace {
using namespace frame_misc_harness;
using Word = std::uint32_t;
namespace volume = halo2::native_frame_volume;
using Provider = native_frame_stores::Provider;
using Field = native_frame_stores::Field;
#include "volumes.inc"

constexpr Word stack = 0x25000820, dest = 0x25001080, player = 0x25002100, portals = 0x25003080;
constexpr Word same_page = 0x25004000;
enum Variant { ordinary, alias, physical_alias, adapter, guard, policy_guard, observed, trace, mismatch, mp11 };
struct Fixture { Word pc; void (*before)(WorldState &); void (*after)(WorldState &); };
constexpr Fixture bodies[]{
    {0x42840, original::run_42840, installed::run_42840},
    {0x176240, original::run_176240, installed::run_176240},
    {0xa9be0, original::run_a9be0, installed::run_a9be0},
};

struct Bank : Memory {
    Word &cursor;
    Variant mode;
    unsigned stop, groups{}, declined{};
    mutable unsigned accesses{}, reads{};
    std::vector<SourcePhysicsContactRecordStore> output;
    Bank(const Case &c, Word pc, Word &last, Variant v, unsigned interrupt)
        : Memory(c.memory.clone()), cursor(last), mode(v), stop(interrupt) {
        if (mode == physical_alias) pages[same_page >> 12] = pages[(pc == 0x42840 ? dest : stack) >> 12];
    }
    void read(Word a, std::span<std::byte> b) const override {
        ++reads;
        if (++accesses == stop) throw std::runtime_error("read fault");
        Memory::read(a, b);
    }
    void write(Word a, std::span<const std::byte> b) override {
        if (++accesses == stop) throw std::runtime_error("write fault");
        SourcePhysicsContactRecordStore record{cursor, a, {}, {}};
        record.before.resize(b.size());
        Memory::read(a, record.before);
        record.written.assign(b.begin(), b.end());
        Memory::write(a, b);
        output.push_back(std::move(record));
    }
    std::optional<std::span<const std::byte>> try_read_view(Word a, std::size_t bytes) const noexcept override {
        if (mode == adapter || bytes > 4096 - (a & 4095)) return {};
        const auto it = pages.find(a >> 12);
        if (it == pages.end()) return {};
        return std::span(*it->second).subspan(a & 4095, bytes);
    }
    std::optional<std::span<const std::byte>> try_write_extent(Word a, std::size_t bytes) const noexcept override {
        return mode == guard ? std::nullopt : try_read_view(a, bytes);
    }
    static bool publish(const void *, WorldState &s, Word base, std::span<const Field> fields) {
        auto &m = static_cast<Bank &>(s.memory);
        if (m.mode == policy_guard) { ++m.declined; return false; }
        if (m.mode != ordinary || m.stop || s.observe || !s.live_instruction_cursor())
            throw std::logic_error("unsafe direct write");
        ++m.groups;
        for (auto field : fields) {
            m.cursor = field.site;
            m.write(base + field.offset, std::as_bytes(std::span(&field.value, 1)).first(field.width));
        }
        return true;
    }
};

Case fixture(Fixture test, unsigned n, Variant mode) {
    std::mt19937 rng(test.pc ^ n);
    std::mt19937_64 special(n);
    Case c;
    random_abi(rng, c, stack);
    auto &m = c.memory;
    auto &g = c.abi.gp;
    const bool overlap = mode == alias || mode == physical_alias;
    for (Word i = 0; i < 40; i += 4) m.put(stack - 16 + i, rng());
    if (test.pc == 0x176240) {
        const Word left = n % 7 == 0 ? 0x80000001u : 1u;
        const Word right = n % 7 == 1 ? 0x80000002u : 2u;
        const Word table = overlap ? ((mode == alias ? stack : (same_page | (stack & 4095))) -
            4 - volume::portal_keys - 2 * sizeof(volume::Portal)) : portals;
        m.put(stack + 4, left);
        m.put(stack + 8, right);
        m.put(stack + 12, table);
        const Word key = rng();
        m.put(portals + volume::portal_keys + sizeof(volume::Portal), key, 2);
        m.put(portals + volume::portal_keys + 2 * sizeof(volume::Portal), n % 5 == 0 ? key : rng(), 2);
        return c;
    }
    if (test.pc == 0xa9be0) return c;
    constexpr Word counts[]{0, 1, 1023, 1024, 1025, 0xffffffff, 0x80000000, 0x7fffffff};
    const Word count = counts[n % 8];
    m.put(volume::count, count);
    m.put(volume::volumes, dest - count * Word(sizeof(volume::LightVolume)));
    m.put(volume::overflow, n % 4 == 3 ? 0x80 : 0, 1);
    m.put(stack + 12, player + 12);
    for (Word i = 0; i < 112; i += 4) m.put(dest + i, rng());
    for (Word i = 0; i < 48; i += 4) m.put(player + i, n % 4 ? rng() : special_float(special));
    for (Word i = 0; i < 24; i += 4) m.put(volume::camera + i, n % 4 ? rng() : special_float(special));
    g[0] = player + 24;
    g[1] = !overlap ? player : (mode == alias ? dest : (same_page | (dest & 4095))) + 0x28;
    g[2] = player + 36;
    return c;
}

void execute_volume(Bank &m, Result &out, Case &c, void (*call)(WorldState &)) {
    const auto saved = _mm_getcsr();
    std::uint16_t control;
    asm volatile("fnstcw %0" : "=m"(control));
    SourcePhysicsContactRecordObserver observe;
    if (m.mode == observed) observe = [&](const auto &event) { out.stores.push_back(event); };
    SourcePhysicsWorldRuntimeServices services;
    bool tracing = m.mode == trace;
    services.instruction = [&](Word pc) {
        out.cursor = pc;
        if (tracing || m.mode == mismatch) out.instructions.push_back(pc);
    };
    constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
    auto &cursor = services.instruction_cursor;
    cursor.position = &out.cursor;
    cursor.service_sites = sites;
    cursor.callback_type = &services.instruction.target_type();
    if (m.mode != mismatch) cursor.executor = std::this_thread::get_id();
    cursor.first_trace = &tracing;
    cursor.literal_service_sites = true;
    WorldState s{m, observe, services, m.mode == mp11 ? SourcePhysicsContactImage::MapPack11 :
                                                         SourcePhysicsContactImage::TitleUpdate15};
    s.load(c.abi);
    Provider provider{&m, Bank::publish};
    Provider::current = &provider;
    try { call(s); }
    catch (const std::exception &ex) { out.fault = ex.what(); }
    Provider::current = nullptr;
    out.mxcsr = _mm_getcsr();
    out.abi = s.save();
    asm volatile("fnclex\n\tfldcw %0" :: "m"(control));
    _mm_setcsr(saved);
}

unsigned checked{}, writes{}, failures{}, volumes{}, keys{}, refusals{}, reads{}, trace_sites{};
unsigned compare_one(Fixture test, unsigned n, Variant mode, unsigned stop = 0) {
    auto c = fixture(test, n, mode);
    Result before, after;
    Bank a(c, test.pc, before.cursor, mode, stop), b(c, test.pc, after.cursor, mode, stop);
    execute_volume(a, before, c, test.before);
    execute_volume(b, after, c, test.after);
    if (!same_abi(before.abi, after.abi) || before.mxcsr != after.mxcsr || before.fault != after.fault ||
        before.stores != after.stores || before.instructions != after.instructions ||
        before.cursor != after.cursor || a.output != b.output || !a.same(b) ||
        (stop ? after.fault.empty() : !after.fault.empty())) {
        std::fprintf(stderr, "volume mismatch %x n=%u mode=%u stop=%u PC=%x/%x "
            "writes=%zu/%zu flags=%x/%x mxcsr=%x/%x error='%s'/'%s'\n", test.pc, n, mode, stop,
            after.cursor, before.cursor, b.output.size(), a.output.size(), after.abi.eflags,
            before.abi.eflags, after.mxcsr, before.mxcsr, after.fault.c_str(), before.fault.c_str());
        std::exit(1);
    }
    ++checked;
    writes += b.output.size();
    reads += a.reads - b.reads;
    failures += stop != 0;
    if (test.pc == 0x42840) volumes += b.groups;
    if (test.pc == 0x176240) keys += b.groups;
    refusals += b.declined;
    trace_sites += after.instructions.size();
    return a.accesses;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const bool reference = std::string(argv[2]) == "reference";
    if (reference) setenv("HALO2_REFERENCE_FRAME_VOLUMES", "1", 1);
    const auto cases = std::stoul(argv[1]);
    for (auto test : bodies) {
        for (unsigned n = 0; n < cases; ++n) {
            compare_one(test, n, ordinary);
            if (n >= 64) continue;
            for (auto mode : {alias, physical_alias, adapter, guard, policy_guard, observed, trace, mismatch, mp11}) {
                const auto total = compare_one(test, n, mode);
                if (mode == adapter && n < 8)
                    for (unsigned stop = 1; stop <= total; ++stop) compare_one(test, n, mode, stop);
            }
        }
    }
    if (reference ? (volumes || keys || refusals || reads) : !(volumes && keys && refusals && reads)) return 1;
    std::printf("{\"cases\":%u,\"stores\":%u,\"faults\":%u,\"direct_volumes\":%u,"
                "\"direct_comparisons\":%u,\"policy_refusals\":%u,\"avoided_reads\":%u,"
                "\"instructions_observed\":%u}\n", checked, writes, failures, volumes, keys, refusals, reads, trace_sites);
}
