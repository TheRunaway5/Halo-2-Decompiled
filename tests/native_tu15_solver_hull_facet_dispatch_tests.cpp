#include "native_tu15_mopp_ray_frame_test_memory.hpp"
#include "physics/runtime/native_tu15_solver_hull_facets_source_owner.hpp"
#ifdef HALO2_TEST_HULL_OWNER
#include "physics/runtime/native_tu15_solver_hull_retained_owner.hpp"
#include "search_headers.inc"
#endif
#include <iostream>
#include <set>

namespace {
using namespace halo2;
using namespace halo2::mopp_ray_frame_test;
using Word = std::uint32_t;
struct WorldState final : physics_world_runtime_detail::WorldState {
    using physics_world_runtime_detail::WorldState::WorldState;
    unsigned sites{};
#ifdef HALO2_TEST_HULL_OWNER
    std::function<void(WorldState &, Word, Word)> child;
#endif
    void instruction_literal(Word pc) {
        ++sites;
        physics_world_runtime_detail::WorldState::instruction_literal(pc);
    }
};
#ifdef HALO2_TEST_HULL_OWNER
#include "search_dispatch.inc"
#else
#include "facet_dispatch.inc"
#endif

struct WatchedMemory : Memory {
    std::function<void()> after;
    void read(Word address, std::span<std::byte> out) const override {
        Memory::read(address, out);
        after();
    }
    void write(Word address, std::span<const std::byte> data) override {
        Memory::write(address, data);
        after();
    }
};

SourcePhysicsWorldRuntimeAbi input(const J &row) {
    SourcePhysicsWorldRuntimeAbi a{};
    a.gp = row.at("gp").get<decltype(a.gp)>();
    a.eflags = row.at("eflags");
    a.fs_base = row.value("fs_base", 0u);
    a.xmm = row.at("xmm").get<decltype(a.xmm)>();
    a.floating_point = SourcePhysicsFactoryFloatingPoint{row.at("before_fp")[0].get<std::uint16_t>(), row.at("before_fp")[2]};
    a.x87_status = row.at("before_fp")[1];
    a.x87_depth = row.at("live_x87").size();
    for (unsigned n = 0; n < a.x87_depth; ++n) {
        const auto value = bytes(row.at("live_x87")[n]);
        check(value.size() == 10, "Invalid live x87 value");
        std::memcpy(&a.x87[n], value.data(), 10);
    }
    return a;
}

enum class Change { none, initial, trace, second, replace, stop };
struct Result {
    J abi, events = J::array();
    std::vector<Word> trace;
    unsigned callbacks{}, literals{};
    bool rejected{};
};
Result run(WatchedMemory &m, const SourcePhysicsWorldRuntimeAbi &abi, Word entry, bool native,
           Change change, unsigned at) {
    Result result;
    bool active = change == Change::initial, second{}, altered{};
    SourcePhysicsWorldRuntimeServices services;
    const auto instruction = [&](Word pc) {
        m.pc = pc;
        ++result.callbacks;
        if (active || second || altered) {
            result.trace.push_back(pc);
            if (change == Change::stop) throw Boundary{};
        }
    };
    services.instruction = instruction;
    constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
    auto &cursor = services.instruction_cursor;
    cursor.position = &m.pc;
    cursor.service_sites = sites;
    cursor.callback_type = &services.instruction.target_type();
    cursor.executor = std::this_thread::get_id();
    cursor.literal_service_sites = true;
    cursor.observation_only_stores = true;
    cursor.first_trace = &active;
    cursor.second_trace = &second;
    services.reciprocal_sqrt = [&](Word operand) {
        const auto value = _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(operand)));
        const auto bits = std::bit_cast<Word>(_mm_cvtss_f32(_mm_rsqrt_ss(value)));
        result.events.push_back(J{operand, bits});
        return bits;
    };
    unsigned io{};
    m.after = [&] {
        if (++io != at) return;
        if (change == Change::trace || change == Change::stop) active = true;
        if (change == Change::second) second = true;
        if (change == Change::replace) {
            altered = true;
            services.instruction = [&](Word pc) { instruction(pc); };
        }
    };
    WorldState *current{};
    SourcePhysicsContactRecordObserver observer = [&](const auto &e) {
        result.events.push_back(J{e.instruction, e.address, hex(e.before), hex(e.written), packet(*current, e.instruction)});
    };
    physics_step_detail::FpScope environment(*abi.floating_point);
    WorldState s{m, observer, services, SourcePhysicsContactImage::TitleUpdate15};
    current = &s;
    s.load(abi);
#ifdef HALO2_TEST_HULL_OWNER
    auto &children = result.events;
    const auto before = [](WorldState &, Word) {};
#include "search_children.inc"
    s.child = call;
#endif
    try {
        switch (entry) {
#ifdef HALO2_TEST_HULL_OWNER
        case 0x313bb0u: (native ? selected::run_313bb0 : original::run_313bb0)(s); break;
#else
        case 0x3148e0u: (native ? selected::run_3148e0 : original::run_3148e0)(s); break;
        case 0x314c40u: (native ? selected::run_314c40 : original::run_314c40)(s); break;
        case 0x314cb0u: (native ? selected::run_314cb0 : original::run_314cb0)(s); break;
        case 0x3149b0u: (native ? selected::run_3149b0 : original::run_3149b0)(s); break;
        case 0x314d80u: (native ? selected::run_314d80 : original::run_314d80)(s); break;
        case 0x313ab0u: (native ? selected::run_313ab0 : original::run_313ab0)(s); break;
#endif
        default: throw std::runtime_error("Unrecognized original facet owner");
        }
    } catch (const Boundary &) {
        result.rejected = true;
    }
    result.abi = packet(s, m.pc);
    result.literals = s.sites;
    m.after = {};
    return result;
}
} // namespace

int main() try {
    J rows;
    std::cin >> rows;
    unsigned cases{}, comparisons{}, resumed{}, rejected{};
    std::set<Word> native, visited;
    for (const auto &row : rows) {
        const Word entry = row.at("entry");
        const auto abi = input(row);
        WatchedMemory seed;
#ifdef HALO2_TEST_HULL_OWNER
        seed.banks[0x3146f8u] = bytes(row.at("actual_table"));
#endif
        for (const auto &bank : row.at("banks")) seed.banks[bank.at("address").get<Word>()] = bytes(bank.at("before"));
        const auto compare = [&](Change change, unsigned at) {
            auto a = seed, b = seed;
            const auto old = run(a, abi, entry, false, change, at);
            const auto live = run(b, abi, entry, true, change, at);
            if (a.banks != b.banks || a.operations != b.operations || a.writes != b.writes ||
                old.abi != live.abi || old.events != live.events || old.trace != live.trace || old.rejected != live.rejected) {
                std::cerr << "entry=" << std::hex << entry << " row=" << std::dec << cases
                          << " change=" << unsigned(change) << " io=" << at
                          << " abi=" << (old.abi == live.abi) << " trace=" << (old.trace == live.trace)
                          << " events=" << (old.events == live.events) << " io=" << (a.operations == b.operations) << '\n';
                throw std::runtime_error("Facet dispatch diverged");
            }
            if (change == Change::none) {
                check(!live.callbacks && !live.rejected, "Unexpected fast route callback");
                if (live.literals < old.callbacks) native.insert(entry);
            } else if (change == Change::initial) {
                check(live.callbacks == old.callbacks && live.callbacks, "Initial trace was skipped");
            } else if (!live.trace.empty()) {
                if (live.rejected) ++rejected;
                else ++resumed;
            }
            ++comparisons;
            return a.operations;
        };
        auto operations = compare(Change::none, 0);
        compare(Change::initial, 0);
        unsigned n{};
        for (const auto &op : operations) {
            ++n;
            const auto pc = op.at("instruction").get<Word>();
#ifdef HALO2_TEST_HULL_OWNER
            if (pc < 0x313bb0u || pc > 0x3146f4u) continue;
#endif
            if (visited.insert(pc).second)
                for (auto mode : {Change::trace, Change::second, Change::replace, Change::stop}) compare(mode, n);
        }
        ++cases;
    }
    std::cout << J{{"cases", cases}, {"native", native.size()}, {"compared", comparisons},
                   {"io_sites", visited.size()}, {"resumed", resumed}, {"rejected", rejected}} << '\n';
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
