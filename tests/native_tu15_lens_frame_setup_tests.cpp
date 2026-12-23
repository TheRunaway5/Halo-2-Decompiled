#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_lens_frame_setup.hpp"
#include "rendering/effects/native_tu15_lens_world_pass_handoff.hpp"
#include <cfenv>
#include <tuple>

using namespace frame_misc_harness;
namespace {
using Word = std::uint32_t;
constexpr Word stack = 0x20300ac0, device = 0x30102007, curve = 0x30103008, vector_data = 0x30104020;
constexpr Word entries[]{0x13660, 0x1bdd0, 0x1ccd0, 0x1fd00, 0x226f0, 0x16aa0};
enum class Storage { ordered, pages, view };
enum class Mode { plain, cursor, trace, dynamic, census };
enum class Event { instruction, read, write, observe, child };
// With --xbe the validator also runs the final straight-line window
// from an independently captured entry, stopping before 2BCB0. Output
// is a transient stream consumed inside the test's private directory.
bool emit_samples{};
struct Prefix {
    Word entry{};
    SourcePhysicsWorldRuntimeAbi abi{};
    std::array<Word, 12> stack{};
};

struct Planned {};
struct Outcome : Result {
    std::optional<std::array<Word, 6>> pass;
    bool planning{}, checked{};
    Prefix prefix;
    using Action = std::tuple<Event, Word, Word, Word>;
    std::vector<Action> events;
    std::size_t reject{};
    unsigned views{}, setup_instructions{};
    bool record_reads{}, record_cursor{};
    void visit(Event kind, Word address, Word width = 0) {
        if (kind == Event::read && !record_reads) return;
        events.emplace_back(kind, record_cursor ? cursor : 0u, address, width);
        if (reject == events.size()) throw std::runtime_error("Interrupted lens operation");
    }
};
Outcome *current{};
struct Bank : Memory {
    const Storage storage;
    std::unique_ptr<SourceDirectPageIndex> index;
    explicit Bank(const Memory &src, Storage mode) : Memory(src.clone()), storage(mode) {
        if (mode != Storage::pages) return;
        index = std::make_unique<SourceDirectPageIndex>();
        for (const auto &[address, page] : pages) {
            auto &block = index->blocks[address >> 10];
            if (!block) block = std::make_unique<SourceDirectPageIndex::Block>();
            (*block)[address & 1023].bytes = page->data();
        }
        direct_pages_ = index.get();
    }
    std::optional<std::span<const std::byte>> try_read_view(Word at, std::size_t n) const noexcept override {
        if (storage != Storage::view || n > 4096 - (at & 4095)) return {};
        auto it = pages.find(at >> 12);
        if (it == pages.end()) return {};
        ++current->views;
        return std::span<const std::byte>(it->second->data() + (at & 4095), n);
    }
    void read(Word at, std::span<std::byte> dst) const override {
        current->visit(Event::read, at, dst.size());
        Memory::read(at, dst);
    }
    void write(Word at, std::span<const std::byte> src) override {
        current->visit(Event::write, at, src.size());
        Memory::write(at, src);
    }
};

// The four internal setup children are the real canonical or installed
// routines. Capture every external child at its actual call boundary.
void child(WorldState &s, Word target, Word site, Word cleanup) {
    auto &g = s.gp;
    const auto after = r(s.memory, g[4]);
    log_call(mix(mix(entry_hash(s, target), after), site));
    current->visit(Event::child, target, after);
    if (after == 0x13720 || after == 0x1373f)
        w(s.memory, s.observe, target, g[6] + 0x40, 4, after == 0x13720 ? 0x40800000 : 0x40a00000);
    g[0] = 0xc0ffee00 | (target == 0x1de00 && policy % 20 != 17 ? 1 : 0);
    g[1] = site ^ 0xabc123;
    g[2] = ~target;
    s.flags.logic(g[1], 4);
    s.xmm[0] = _mm_set_ss(0.25f);
    s.pop();
    g[4] += cleanup;
}
void run_4044b0(WorldState &s) { child(s, 0x4044b0, 0, 0); }
void run_1de00(WorldState &s) { child(s, 0x1de00, 0, 0); }
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail || (target != 0x2bcb0 && target != 0x21a60))
        throw std::logic_error("Unexpected lens dispatch");
    if (current->planning && target == 0x2bcb0) {
        s.required(site, target, false);
        throw std::logic_error("Planning continued past the first world pass");
    }
    child(s, target, site, target == 0x2bcb0 ? 24 : 12);
}

#include "lens_frame_bodies.inc"

Case fixture(Word entry, unsigned n, std::mt19937 &rng) {
    Case c;
    random_abi(rng, c, stack);
    c.policy = n;
    auto &m = c.memory;
    const Word k = n % 20;
    auto &g = c.abi.gp;
    if (entry == 0x1ccd0 && k % 2) g[2] = 0;
    if (entry == 0x13660) g[3] = (g[3] & ~0xffu) | (k == 4 ? 1 : 0);
    for (Word offset = 0; offset < 0x60; offset += 4) m.put(stack - offset, rng());
    for (Word p : {0x491894, 0x491898, 0x4918c4, 0x4918c8, 0x491878,
                   0x492398, 0x49239c, 0x4923a0, 0x4923a4, 0x4923a8, 0x4cd3a0}) m.put(p, rng());
    constexpr Word modes[]{0, 4, 5, 7, 1, 8, 6, 0x80000000, 0xffffffff, 0x7fffffff};
    m.put(0x4920b8, k < 10 ? modes[k] : 0);
    m.put(0x491e22, k == 1 ? 2 : 0, 2);
    m.put(0x491e6a, k == 8 ? 4 : 0, 2);
    m.put(0x491e68, k == 9 ? 7 : 0, 2);
    m.put(0x491e6e, k == 10 || k == 16 ? 512 : 640, 2);
    m.put(0x491e6c, k == 11 ? 256 : 480, 2);
    m.put(0x4c686c, k == 12 ? 2 : k == 13 ? 0x80000000 : 1);
    m.put(0x411568, device);
    for (unsigned offset = 0; offset < 12; offset += 4) m.put(device + 0x924 + offset, rng());
    m.put(0x515ec0, k == 5 ? 0 : curve);
    m.put(curve + 0xac, k >= 14, 1);
    m.put(curve + 0xd8, k == 15 ? 0x80000000 : k == 19 ? 0x7fc01010 : 0x3f400000);
    m.put(curve + 0xdc, k == 14 ? 0 : 0x3f000000);
    m.put(curve + 0xe0, k == 14 ? 0 : 0x3f000000);
    m.put(0x46a0d0, 0x3f800000);
    m.put(0x46a0ec, 0);
    m.put(0x46a0f0, 0);
    m.put(0x46a0f4, 0);
    m.put(0x46a1d0, 0);
    m.put(0x46a1d4, 0x3ff00000);
    m.put(0x4920c0, 0);
    m.put(0x4920c4, 0x3fe00000);
    m.put(0x474c78, vector_data);
    m.put(0x474c80, vector_data + 12);
    m.put(vector_data, 1);
    if (n >= 20) {
        if (n % 7 == 0) m.put(0x4920b8, rng());
        if (n % 9 == 0) m.put(0x4c686c, rng());
        if (n % 3 == 0) m.put(curve + 0xd8, rng());
        if (n % 11 == 0) m.write_clear_dword_addr = 0x492398;
        if (n % 23 == 0) m.drop(stack);
        if (n % 29 == 0) m.drop(0x491e22);
        if (n % 37 == 0) m.drop(0x4920b8);
        if (n % 41 == 0) m.drop(curve);
        if (n % 43 == 0) m.denied_write = 0x4923a0;
    }
    return c;
}

Outcome evaluate(Bank &bank, Word entry, const Case &c, bool installed, Mode mode, std::size_t reject,
                 bool planning = false) {
    Outcome out;
    out.record_reads = bank.storage == Storage::ordered;
    out.record_cursor = mode != Mode::plain && mode != Mode::census;
    out.reject = reject;
    current = &out;
    bool trace = mode == Mode::trace;
    WorldState *state_at_pc{};
    SourcePhysicsWorldRuntimeServices services;
    if (mode != Mode::plain) services.instruction = [&](Word pc) {
        out.cursor = pc;
        if (emit_samples && planning && !installed && trace &&
            (pc == 0x1367d || pc == 0x13709 || pc == 0x13756)) {
            auto &p = out.prefix;
            p.entry = pc;
            p.abi = state_at_pc->save();
            bank.Memory::read(p.abi.gp[4] - 28, std::as_writable_bytes(std::span(p.stack)));
        }
        if (pc < 0x1fd1d || pc > 0x2048e) ++out.setup_instructions;
        if (trace) {
            out.instructions.push_back(pc);
            out.visit(Event::instruction, pc);
        }
    };
    constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
    if (mode == Mode::cursor || mode == Mode::dynamic) {
        auto &cursor = services.instruction_cursor;
        cursor.position = &out.cursor;
        cursor.service_sites = sites;
        cursor.callback_type = &services.instruction.target_type();
        cursor.executor = std::this_thread::get_id();
        cursor.literal_service_sites = true;
        cursor.first_trace = &trace;
    }
    SourcePhysicsContactRecordObserver observe;
    if (mode != Mode::plain) observe = [&](const SourcePhysicsContactRecordStore &e) {
        out.stores.push_back(e);
        out.visit(Event::observe, e.address, e.written.size());
        if (mode == Mode::dynamic) {
            trace = true;
            if (e.instruction == 0x1bde8) {
                bank.put(0x4923a0, 0x52525252);
                bank.put(0x4923a4, 0x3a3a3a3a);
                bank.put(0x491898, 0x79797979);
            }
            if (e.instruction == 0x136c1) bank.put(0x4920b8, 6);
            if (e.instruction == 0x1cce0) bank.put(0x411568, 0);
        }
    };
    std::optional<native_lens_frame_draw::Binding> binding;
    std::optional<native_lens_frame_draw::Plan> plan;
    if (planning) {
        out.planning = true;
        services.required_owner = [&](auto &memory, const auto &call, auto &state, const auto &) {
            if (call.target != 0x2bcb0 || call.tail) throw std::logic_error("Unexpected pass owner");
            std::array<Word, 6> args;
            for (Word n = 0; n < args.size(); ++n)
                args[n] = r(memory, state.gp[4] + 4 + 4*n);
            out.checked = true;
            out.pass = args;
            throw Planned{};
        };
        binding.emplace(bank);
        if (installed) plan.emplace(bank, services, out.pass);
    }
    std::fenv_t saved;
    std::fegetenv(&saved);
    WorldState state{bank, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(c.abi);
    state_at_pc = &state;
    _mm_setcsr(c.mxcsr);
    policy = c.policy;
    call_log = &out.calls;
    try {
        if (installed) candidate::run(entry, state);
        else translated::run(entry, state);
    } catch (const Planned &) {
        if (!planning || !out.checked) throw;
    } catch (const std::exception &e) {
        out.fault = e.what();
    }
    out.mxcsr = _mm_getcsr();
    out.abi = state.save();
    current = nullptr;
    call_log = nullptr;
    std::fesetenv(&saved);
    return out;
}

struct Summary {
    std::size_t compared{}, faults{}, stores{}, calls{}, instructions{}, views{};
    std::array<unsigned, 5> injected{};
    std::set<Word> visited;
    std::set<Outcome::Action> interrupted;
    std::set<Word> child_sites;
};

bool compare(Word entry, const Case &c, Mode mode, Storage storage, Summary &summary, std::size_t reject = 0) {
    Bank left(c.memory, storage), right(c.memory, storage);
    const auto a = evaluate(left, entry, c, false, mode, reject);
    const auto b = evaluate(right, entry, c, true, mode, reject);
    const bool census = mode == Mode::census;
    if (a.fault != b.fault || (reject && a.fault != "Interrupted lens operation") ||
        (!reject && c.policy < 20 && !a.fault.empty()) ||
        a.events != b.events || a.stores != b.stores || a.calls != b.calls ||
        a.instructions != b.instructions || (a.record_cursor && a.cursor != b.cursor) ||
        (census && b.setup_instructions) || a.mxcsr != b.mxcsr ||
        !same_abi(a.abi, b.abi) || !left.same(right)) {
        std::fprintf(stderr, "Lens entry %x case %u mode %d at %zu: '%s' vs '%s', pc %x/%x, "
                     "flags %x/%x, MXCSR %x/%x, x87 %x/%x, stores %zu/%zu, children %zu/%zu, "
                     "events %zu/%zu, instructions %zu/%zu, census %u\n", entry, c.policy,
                     int(mode), reject, a.fault.c_str(), b.fault.c_str(), a.cursor, b.cursor,
                     a.abi.eflags, b.abi.eflags, a.mxcsr, b.mxcsr, a.abi.x87_status, b.abi.x87_status,
                     a.stores.size(), b.stores.size(), a.calls.size(), b.calls.size(),
                     a.events.size(), b.events.size(), a.instructions.size(), b.instructions.size(), b.setup_instructions);
        for (unsigned i = 0; i < 8; ++i)
            if (a.abi.gp[i] != b.abi.gp[i]) std::fprintf(stderr, "gp%u %x/%x\n", i, a.abi.gp[i], b.abi.gp[i]);
        return false;
    }
    ++summary.compared;
    summary.faults += !a.fault.empty();
    summary.views += b.views;
    summary.stores += a.stores.size();
    summary.calls += a.calls.size();
    summary.instructions += a.instructions.size();
    if (!reject && mode == Mode::trace && c.policy < 20) {
        summary.visited.insert(a.instructions.begin(), a.instructions.end());
        // Interruption before a read, before write commit, after commit in
        // the observer, at a child, or at the instruction callback itself.
        // Test each operation once, including register/FP state on failure.
        for (std::size_t i = 0; i < a.events.size(); ++i) {
            const auto &event = a.events[i];
            if (std::get<0>(event) == Event::child) summary.child_sites.insert(std::get<3>(event));
            if (!summary.interrupted.insert(event).second) continue;
            if (!compare(entry, c, mode, storage, summary, i + 1)) return false;
            ++summary.injected[unsigned(std::get<0>(event))];
        }
    }
    return true;
}
} // namespace

void sample(const Prefix &prefix, const Outcome &direct, Bank &memory) {
    if (!prefix.entry || prefix.abi.gp[4] != direct.abi.gp[4] + 28)
        throw std::logic_error("Missing lens prefix");
    const auto state = [](const auto &a) {
        for (auto gp : a.gp) std::printf(" %u", gp);
        for (const auto &reg : a.xmm) for (auto word : reg) std::printf(" %u", word);
        std::printf(" %u %u %u %u %u", a.eflags, unsigned(a.floating_point->x87_control_word),
                    unsigned(a.x87_status), a.floating_point->mxcsr, unsigned(a.x87_depth));
        for (unsigned n = 0; n < a.x87_depth; ++n) {
            std::printf(" ");
            const auto *p = reinterpret_cast<const unsigned char *>(&a.x87[n]);
            for (unsigned i = 0; i < 10; ++i) std::printf("%02x", unsigned(p[i]));
        }
    };
    std::printf("plan %u", prefix.entry);
    state(prefix.abi);
    for (auto word : prefix.stack) std::printf(" %u", word);
    state(direct.abi);
    for (auto word : *direct.pass) std::printf(" %u", word);
    // Each of the final seven writes owns a different dword. Compare
    // the address, width, written value and previous bytes in the driver.
    const auto &events = direct.events;
    if (events.size() < 7) throw std::logic_error("Short lens trace");
    for (auto i = events.size() - 7; i < events.size(); ++i) {
        const auto [kind, pc, address, size] = events[i];
        if (kind != Event::write || size != 4) throw std::logic_error("Missing lens push");
        Word value;
        memory.Memory::read(address, std::as_writable_bytes(std::span(&value, 1)));
        std::printf(" %u %u", address, value);
    }
    std::puts("");
}

struct PlanCases {
    std::size_t direct{}, fallback{}, faults{}, words{};
    std::set<Word> returns;

    void compare(const Case &c, Mode mode, Storage storage, bool direct_allowed, std::size_t reject = 0) {
        Bank left(c.memory, storage), right(c.memory, storage);
        const auto a = evaluate(left, 0x13660, c, false, mode, reject, true);
        const auto b = evaluate(right, 0x13660, c, true, mode, reject, true);
        const bool direct_path = b.pass && !b.checked;
        if (a.pass != b.pass || (a.pass && !a.checked) || a.fault != b.fault ||
            (!reject && c.policy < 20 && !a.pass) ||
            (reject && a.fault != "Interrupted lens operation") ||
            direct_path != (direct_allowed && b.pass && mode == Mode::plain && storage == Storage::view) ||
            a.events != b.events || a.stores != b.stores || a.calls != b.calls ||
            a.instructions != b.instructions || a.mxcsr != b.mxcsr ||
            !same_abi(a.abi, b.abi) || !left.same(right)) {
            std::fprintf(stderr, "Lens planning case %u mode %d at %zu: %d/%d checked %d/%d "
                         "faults '%s'/'%s' ABI %d memory %d\n", c.policy, int(mode), reject,
                         bool(a.pass), bool(b.pass), a.checked, b.checked, a.fault.c_str(), b.fault.c_str(),
                         same_abi(a.abi, b.abi), left.same(right));
            throw std::logic_error("Lens planning mismatch");
        }
        if (!b.pass) ++faults;
        else if (direct_path) {
            ++direct;
            words += b.pass->size();
            std::array<std::byte, 4> bytes;
            right.Memory::read(b.abi.gp[4], bytes);
            Word ret;
            std::memcpy(&ret, bytes.data(), sizeof(ret));
            returns.insert(ret);
            if (emit_samples) {
                Bank traced(c.memory, Storage::view);
                const auto from_source = evaluate(traced, 0x13660, c, false, Mode::trace, 0, true);
                if (from_source.pass != b.pass || !same_abi(from_source.abi, b.abi) || !traced.same(right))
                    throw std::logic_error("Lens trace changed the pass");
                sample(from_source.prefix, b, right);
            }
        } else ++fallback;
        // Interrupt each ordered store or child before the typed result.
        if (!reject && direct_allowed && mode == Mode::plain && storage == Storage::view && c.policy < 20)
            for (std::size_t n = 1; n <= a.events.size(); ++n)
                compare(c, mode, storage, direct_allowed, n);
    }
};

void check_plan_owners(const Case &c) {
    using namespace native_lens_frame_draw;
    Bank bank(c.memory, Storage::view), other(c.memory, Storage::view);
    Outcome r;
    current = &r;
    SourcePhysicsWorldRuntimeServices services;
    const auto required = [](auto &&...) { throw std::logic_error("Unexpected plan call"); };
    services.required_owner = required;
    SourcePhysicsContactRecordObserver observer;
    WorldState state{bank, observer, services, SourcePhysicsContactImage::TitleUpdate15};
    state.gp[4] = stack;
    std::optional<std::array<Word, 6>> result;
    Binding binding(bank);
    auto check = [&](bool admit) {
        if (Plan::stop<0x13768>(state, {1, 1, 1, 1, 0, 0}) != admit || bool(result) != admit)
            throw std::logic_error("Wrong lens planning owner");
    };
    check(false);
    {
        Plan plan(bank, services, result);
        services.required_owner = [](auto &&...) {};
        check(false);
        services.required_owner = required;
        services.instruction = [](Word) {};
        check(false);
        services.instruction = {};
        observer = [](const auto &) {};
        check(false);
        observer = {};
        state.active_mmx.emplace();
        check(false);
        state.active_mmx.reset();
        {
            Binding nested(other);
            check(false);
            Plan detached(other, services, result);
            check(false);
        }
        state.gp[4] = 0xfffffff0u;
        check(false);
        state.gp[4] = stack;
        check(true);
        const auto first = *result;
        if (Plan::stop<0x13768>(state, {}) || *result != first)
            throw std::logic_error("Duplicate planning handoff");
    }
    result.reset();
    check(false);
    current = nullptr;
}

int main(int argc, char **argv) {
    if (argc == 4 && std::string_view(argv[3]) == "samples") emit_samples = true;
    else if (argc != 3) return 2;
    const auto cases = unsigned(std::stoul(argv[1]));
    const std::string mode = argv[2];
    std::mt19937 rng(0x13660);
    Summary summary;
    PlanCases plans;
    for (Word entry : entries) {
        for (unsigned n = 0; n < cases; ++n) {
            const auto c = fixture(entry, n, rng);
            if (entry == 0x13660) {
                if (mode == "normal" && n == 0) check_plan_owners(c);
                plans.compare(c, Mode::plain, Storage::view, mode == "normal");
                if (n < 20) {
                    // In the instruction census a native bridge intentionally
                    // suppresses its own PC callbacks. Check its memory and
                    // observer handoff using the same policy as the main run.
                    plans.compare(c, mode == "census" ? Mode::census : Mode::trace, Storage::view, false);
                    plans.compare(c, Mode::plain, Storage::ordered, false);
                }
            }
            if (mode == "census") {
                if (!compare(entry, c, Mode::census, Storage::ordered, summary)) return 1;
                continue;
            }
            if (!compare(entry, c, Mode::plain, Storage::pages, summary) ||
                !compare(entry, c, Mode::cursor, Storage::view, summary) ||
                !compare(entry, c, Mode::trace, Storage::ordered, summary) ||
                !compare(entry, c, Mode::dynamic, Storage::view, summary)) return 1;
        }
    }
    if (mode != "census") {
        for (Word pc : {0x1367d, 0x136a5, 0x136ae, 0x136c1, 0x136c8, 0x136f2, 0x13700, 0x13709,
                        0x13756, 0x1bde8, 0x1be29, 0x1cce0, 0x1cd00, 0x1fd09, 0x1fd17, 0x1fd1d,
                        0x2048d, 0x22725, 0x16aaf, 0x16ab5}) {
            if (!summary.visited.contains(pc)) {
                std::fprintf(stderr, "Missed lens branch %x\n", pc);
                return 1;
            }
        }
        for (Word after : {0x13691, 0x13705, 0x13720, 0x1373f, 0x13750, 0x1376d, 0x1ccfb, 0x1cd05})
            if (!summary.child_sites.contains(after)) return 1;
        for (auto count : summary.injected) if (!count) return 1;
        if (mode == "normal" && !summary.views) return 1;
    }
    if (mode == "normal" && (!plans.direct || plans.returns != std::set<Word>{0x13691,0x13720,0x1376d}))
        throw std::logic_error("Missing 13660 planning path");
    std::printf(R"({"plans":%zu,"checked_plans":%zu,"plan_faults":%zu,"plan_words":%zu,)",
                plans.direct, plans.fallback, plans.faults, plans.words);
    std::printf(R"("compared":%zu,"faults":%zu,"stores":%zu,"calls":%zu,"instructions":%zu,)"
                R"("covered_pcs":%zu,"views":%zu,"child_sites":%zu,"instruction_faults":%u,)"
                R"("read_faults":%u,"write_faults":%u,"observer_faults":%u,"child_faults":%u})" "\n",
                summary.compared, summary.faults, summary.stores, summary.calls, summary.instructions,
                summary.visited.size(), summary.views, summary.child_sites.size(), summary.injected[0],
                summary.injected[1], summary.injected[2], summary.injected[3], summary.injected[4]);
}
