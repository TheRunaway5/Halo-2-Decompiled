#pragma once
#include "native_tu15_frame_misc_harness.hpp"
#include <tuple>

namespace update_query_harness {
using namespace frame_misc_harness;
using Word = std::uint32_t;
inline bool test_rebind() {
    static const bool enabled = std::getenv("HALO2_TEST_REBIND_VIEWS") != nullptr;
    return enabled;
}
inline unsigned remapped_pages{};
struct Bank : Memory {
    bool ordinary;
    mutable unsigned views{};
    mutable std::vector<std::tuple<bool, Word, std::size_t>> events;
    std::size_t reject{};
    // In the opt-in mixed-adapter test, retain poisoned old pages to
    // expose stale pointers deterministically without use-after-free.
    mutable std::array<Word, 16> borrowed{};
    mutable unsigned used{};
    std::vector<std::shared_ptr<std::array<std::byte, 4096>>> retired;
    void remap() {
        while (used) {
            auto &page = pages.at(borrowed[--used]);
            retired.push_back(page);
            page = std::make_shared<std::array<std::byte, 4096>>(*page);
            for (auto &value : *retired.back()) value ^= std::byte{0xa5};
            ++remapped_pages;
        }
    }
    Bank(const Case &c, bool direct, unsigned stop) : Memory(c.memory.clone()), ordinary(direct), reject(stop) {}
    void read(Word address, std::span<std::byte> out) const override {
        if (used) const_cast<Bank *>(this)->remap();
        events.emplace_back(false, address, out.size());
        if (events.size() == reject) throw std::runtime_error("Read interrupted");
        Memory::read(address, out);
    }
    void write(Word address, std::span<const std::byte> data) override {
        if (used) remap();
        events.emplace_back(true, address, data.size());
        if (events.size() == reject) throw std::runtime_error("Write interrupted");
        Memory::write(address, data);
    }
    std::optional<std::span<const std::byte>> try_read_view(Word address, std::size_t size) const noexcept override {
        if (!ordinary || size > 4096 - (address & 4095u)) return {};
        const auto p = pages.find(address >> 12);
        if (p == pages.end()) return {};
        if (test_rebind()) {
            // Alternate ordinary and callback-only pages by fixture.
            if ((policy & 2u) && (p->first & 1u) == (policy & 1u)) return {};
            if (std::find(borrowed.begin(), borrowed.begin() + used, p->first) == borrowed.begin() + used) {
                if (used == borrowed.size()) return {};
                borrowed[used++] = p->first;
            }
        }
        ++views;
        return std::span(*p->second).subspan(address & 4095, size);
    }
};

inline Totals totals;
inline unsigned interruptions{}, views{}, resumed{};
inline Word root_owner{};
template<class State, class Fixture, class TraceTarget>
void check(Word pc, void (*reference_body)(State &), bool (*native)(State &), unsigned cases, bool reference,
           Fixture fixture, TraceTarget trace_target, unsigned inject = 10, bool prior_owner = false,
           const SourcePhysicsContactRuntimeServices::RequiredOwner &required = {}) {
    root_owner = pc;
    std::mt19937 rng(pc);
    std::mt19937_64 random_fp(pc);
    auto compare_case = [&](const Case &c, bool ordinary, unsigned stop = 0) {
        Bank a(c, false, stop), b(c, ordinary, stop);
        const auto expected = execute<State>(a, c, false, native, reference_body, required);
        const auto actual = execute<State>(b, c, true, native, reference_body, required);
        if (reference) {
            if (actual.admitted || !b.events.empty() || !actual.fault.empty())
                throw std::runtime_error("Reference switch did not refuse");
            ++totals.refused;
            return 0u;
        }
        if ((!actual.admitted && actual.fault.empty()) || expected.fault != actual.fault ||
            expected.calls != actual.calls || expected.stores != actual.stores ||
            expected.mxcsr != actual.mxcsr || !same_abi(expected.abi, actual.abi) ||
            expected.instructions != actual.instructions || !a.same(b) || (!ordinary && a.events != b.events) ||
            (!census_mode && expected.cursor != actual.cursor) || (stop && expected.fault.empty())) {
            std::fprintf(stderr, "%x n=%u direct=%u stop=%u fault '%s'/'%s' pc=%x/%x events=%zu/%zu "
                         "stores=%zu/%zu calls=%zu/%zu flags=%x/%x MXCSR=%x/%x x87=%x/%x\n",
                         pc, c.policy, ordinary, stop, actual.fault.c_str(), expected.fault.c_str(),
                         actual.cursor, expected.cursor, b.events.size(), a.events.size(), actual.stores.size(),
                         expected.stores.size(), actual.calls.size(), expected.calls.size(), actual.abi.eflags,
                         expected.abi.eflags, actual.mxcsr, expected.mxcsr, actual.abi.x87_status, expected.abi.x87_status);
            for (unsigned i = 0; i < 8; ++i) {
                if (actual.abi.gp[i] != expected.abi.gp[i])
                    std::fprintf(stderr, "r%u=%x/%x\n", i, actual.abi.gp[i], expected.abi.gp[i]);
                if (actual.abi.xmm[i] != expected.abi.xmm[i])
                    std::fprintf(stderr, "x%u=%x/%x\n", i, actual.abi.xmm[i][0], expected.abi.xmm[i][0]);
            }
            const auto mismatch = std::mismatch(actual.stores.begin(), actual.stores.end(),
                                                expected.stores.begin(), expected.stores.end());
            if (mismatch.first != actual.stores.end() && mismatch.second != expected.stores.end()) {
                for (const auto *store : {&*mismatch.first, &*mismatch.second}) {
                    std::fprintf(stderr, "store pc=%x address=%x bytes=", store->instruction, store->address);
                    for (auto b : store->written) std::fprintf(stderr, "%02x", std::to_integer<unsigned>(b));
                    std::fputc('\n', stderr);
                }
            }
            std::exit(1);
        }
        ++totals.compared;
        totals.children += actual.calls.size();
        totals.stores += actual.stores.size();
        totals.faults += !actual.fault.empty();
        interruptions += stop != 0;
        views += b.views;
        // A fully instrumented caller observes entry as well as returns.
        // Those traces are compared above but aren't continuation handoffs.
        if (c.full_observation && actual.instructions.empty())
            throw std::runtime_error("Observed TU1.5 caller produced no instruction trace");
        resumed += !c.full_observation && !actual.instructions.empty();
        return unsigned(a.events.size());
    };
    for (unsigned n = 0; n < cases; ++n) {
        auto c = fixture(pc, n, rng, random_fp);
        if (n == 0 && !census_mode && !prior_owner) check_refusals<State>(c, native);
        const auto events = compare_case(c, false);
        if (reference) break;
        compare_case(c, true);
        if (n < inject)
            for (unsigned i = 1; i <= events; ++i) compare_case(c, false, i);

        if (!census_mode) {
            const Word child_pc = trace_target(pc, n);
            if (child_pc) {
                c.activate_trace_at_store = child_pc;
                const auto before = resumed;
                compare_case(c, true);
                if (resumed == before) {
                    std::fprintf(stderr, "%x n=%u missed trace handoff at %x\n", pc, n, child_pc);
                    throw std::runtime_error("Missed trace handoff");
                }
            }
        }
    }
}
inline bool report(unsigned handoffs, bool reference) {
    if (test_rebind()) std::printf("{\"remapped_pages\":%u,", remapped_pages);
    else std::printf("{");
    std::printf("\"compared\":%llu,\"stores\":%llu,\"faults\":%llu,\"children\":%llu,"
                "\"refusals\":%llu,\"borrowed\":%u,\"interrupted\":%u,\"resumed\":%u}\n",
                (unsigned long long)totals.compared, (unsigned long long)totals.stores,
                (unsigned long long)totals.faults, (unsigned long long)totals.children,
                (unsigned long long)totals.refused, views, interruptions, resumed);
    return reference || (interruptions >= 500 && views && (census_mode || resumed == handoffs));
}
} // namespace update_query_harness
