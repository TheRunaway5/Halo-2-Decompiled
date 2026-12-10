#include "gameplay/objects/native_tu15_object_function_evaluate_source_owner.hpp"
#include "native_tu15_mopp_ray_frame_test_memory.hpp"

#include <fstream>
#include <iostream>
#include <set>

using namespace halo2;
using namespace halo2::mopp_ray_frame_test;

namespace {
namespace candidate = halo2::native_object_function_evaluate_owner_detail;
constexpr std::uint32_t row = 0x61000600u;
constexpr std::uint32_t object = 0x12340002u;
constexpr std::uint32_t object_body = 0x61000900u;
constexpr std::uint32_t output = 0x61000c00u;
constexpr std::uint32_t timer = 0x61000d00u;
constexpr std::uint32_t description = 0x61000e00u;
constexpr std::uint32_t cache = 0x61001400u;
constexpr std::uint32_t stack = 0x62000800u;
constexpr std::uint32_t import_name = 0x6000087u;
constexpr std::uint32_t scale_name = 0x30005a6u;
constexpr std::uint32_t disable_name = 0x40005a7u;
constexpr std::uint32_t return_address = 0x63000000u;

struct Fixture {
    unsigned flags{}, scale{}, disable{}, cache_mode{}, minimum{};
    bool periodic{}, import_active{}, real_children{};
    unsigned variant{};
};

struct TestMemory final : Memory {
    const Fixture& fixture;
    WorldState* state{};
    J trace = J::array();
    int stop_at{-1};
    bool traced{};

    explicit TestMemory(const Fixture& fixture_) : fixture(fixture_) {}
    void put(std::uint32_t address, std::uint32_t value, unsigned width = 4) {
        const auto it = at(address, width);
        auto& data = banks.at(it->first);
        for (unsigned index = 0; index != width; ++index)
            data[address - it->first + index] = std::byte(value >> (index * 8u));
    }
    void event(std::string_view kind, std::uint32_t site, J values = {}) {
        if (!traced) return;
        trace.push_back(J{{"kind", kind}, {"pc", site}, {"abi", packet(*state, site)}, {"values", std::move(values)}});
        if (int(trace.size()) - 1 == stop_at) throw Boundary{};
    }
};

TestMemory& memory(WorldState& state) { return static_cast<TestMemory&>(state.memory); }

void child_event(WorldState& state, std::uint32_t target) {
    auto& m = memory(state);
    m.event("child", target, J::array({m.pc, r(state.memory, state.gp[4], 4)}));
}

void test_cache(WorldState& state) {
    auto& m = memory(state);
    const auto sp = state.gp[4];
    check(state.gp[3] == object && r(state.memory, sp + 4, 4) == import_name, "Wrong cache object or key");
    const auto result = r(state.memory, sp + 8, 4);
    const auto index = r(state.memory, sp + 12, 4);
    w(state.memory, state.observe, m.pc, index, 4, 0xffffffffu);
    if (m.fixture.cache_mode == 2) w(state.memory, state.observe, m.pc, result, 4, 0x3e800000u);
    state.set(0, m.fixture.cache_mode == 2, 1, 0);
    (void)state.pop(); state.gp[4] += 12u;
}

void test_type(WorldState& state) {
    auto& m = memory(state);
    const auto sp = state.gp[4];
    check(r(state.memory, sp + 4, 4) == object, "Wrong type-query object");
    const auto key = r(state.memory, sp + 8, 4);
    check(key == import_name || key == disable_name, "Wrong type-query key");
    const bool enabled = key == import_name ? m.fixture.import_active : m.fixture.disable == 2;
    constexpr std::array values{0x3f000000u, 0xbe800000u, 0x40000000u, 0x7fc30303u};
    w(state.memory, state.observe, m.pc, state.gp[3], 4, values[m.fixture.variant % values.size()]);
    w(state.memory, state.observe, m.pc, state.gp[7], 1, enabled);
    state.set(0, enabled, 1, 0);
    (void)state.pop(); state.gp[4] += 8u;
}

void test_curve(WorldState& state) {
    auto& m = memory(state);
    const auto sp = state.gp[4];
    check(state.gp[0] == row + 0x14u && r(state.memory, sp + 8, 4) == 0x3f800000u, "Wrong curve ABI");
    constexpr std::array values{0x3f400000u, 0xbe800000u, 0x40000000u, 0x7fc10101u};
    state.xmm[0] = _mm_set_ss(f(values[m.fixture.variant % values.size()]));
    (void)state.pop(); state.gp[4] += 8u;
}

void test_scale(WorldState& state) {
    auto& m = memory(state);
    const auto sp = state.gp[4];
    check(r(state.memory, sp + 4, 4) == object && r(state.memory, sp + 8, 4) == scale_name, "Wrong scale ABI");
    const auto result = r(state.memory, sp + 12, 4);
    constexpr std::array values{0x3f400000u, 0x3e800000u, 0x40000000u, 0x7fc20202u};
    w(state.memory, state.observe, m.pc, result, 4, values[m.fixture.variant % values.size()]);
    state.set(0, m.fixture.scale == 1, 1, 0);
    (void)state.pop(); state.gp[4] += 12u;
}

#include "bc8f0_direct.inc"
#include "bc8f0_literal.inc"

struct Result {
    J events, state, operations, writes;
    decltype(TestMemory::banks) banks;
    unsigned outcome{};
    friend bool operator==(const Result&, const Result&) = default;
};

enum class Binding { direct, prepared, switched };

Result run(const Fixture& fixture, Binding binding, bool reference, bool traced = true,
           std::string_view feedback = {}, int stop = -1) {
    TestMemory m{fixture};
    m.traced = traced;
    m.stop_at = stop;
    m.observer_preimages = traced;
    for (auto address : {0x46a000u, 0x474000u, 0x4ec000u, 0x51d000u, 0x61000000u, 0x62000000u})
        m.banks.emplace(address, std::vector<std::byte>(address == 0x61000000u || address == 0x51d000u ? 8192 : 4096));
    m.put(0x46a0c8u, 0x4f800000u); m.put(0x46a0d0u, 0x3f800000u);
    m.put(0x46a0e8u, 0u); m.put(0x46a160u, 0x37800080u);
    m.put(0x4ecbd0u, 0x61000100u); m.put(0x61000144u, 0x61000400u);
    m.put(0x61000420u, object_body); m.put(object_body + 0xc0u, fixture.cache_mode ? 0x200u : 0u, 2);
    m.put(0x474b90u, description); m.put(0x51daf4u, cache); m.put(0x51df54u, timer);
    m.put(timer + 4u, 0x3d088889u); m.put(timer + 8u, 3u + fixture.variant);
    for (unsigned index = 0; index != 32; ++index) m.put(cache + 0x280u + index * 4u, 0xffffffffu);
    if (fixture.cache_mode == 2) {
        m.put(cache + 0x280u, object); m.put(cache, import_name);
        m.put(cache + 4u, 0x3e800000u); m.put(cache + 8u, 0x3f400000u); m.put(cache + 16u, 100u);
    }
    m.put(row, fixture.flags); m.put(row + 4u, import_name);
    m.put(row + 0xcu, fixture.disable ? disable_name : 0u);
    m.put(row + 0x10u, fixture.minimum ? 0x3e800000u : 0u);
    m.put(row + 0x1cu, fixture.scale ? scale_name : 0u);
    // Authored periodic curves use a nonzero function blob; a zero count still gives a genuine empty curve.
    m.put(row + 0x18u, description + 0x200u); m.put(description + 0x200u, fixture.periodic ? 3u : 0u, 1);
    m.put(stack, return_address); m.put(stack + 4u, object); m.put(stack + 8u, output);
    m.put(output, 0xa1b2c3d4u);

    SourcePhysicsWorldRuntimeServices services;
    bool full_trace = true;
    if (traced) services.instruction = [&](std::uint32_t site) {
        m.pc = site;
        m.event("instruction", site);
        if (feedback == "signed-draw" && site == 0xbca2fu) m.state->flags.sf = !m.state->flags.of;
        if (feedback == "move-output" && site == 0xbcb56u) m.put(m.state->gp[4] + 0x28u, output + 4u);
    };
    static constexpr std::array service_sites{0x38846eu, 0x21f590u, 0x33b595u};
    if (binding == Binding::prepared)
        services.instruction_cursor = {&m.pc, &full_trace, nullptr, service_sites, std::this_thread::get_id(),
                                      &services.instruction.target_type(), true};
    auto observer = SourcePhysicsContactRecordObserver{};
    if (traced) observer = [&](const auto& event) {
        m.event("observer", event.instruction, J::array({event.address, hex(event.before), hex(event.written)}));
    };
    const auto fp = SourcePhysicsFactoryFloatingPoint{std::uint16_t(0x027fu | (fixture.variant % 4u) << 10u),
                                                     0x1f80u | (fixture.variant % 4u) << 13u};
    const physics_step_detail::FpScope scope{fp};
    const auto image = binding == Binding::switched ? SourcePhysicsContactImage::MapPack11 :
                                                    SourcePhysicsContactImage::TitleUpdate15;
    WorldState state{m, observer, services, image};
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = {row, 0xaabbccddu, 0x12345678u, 0x66778899u, stack, 0xbbccddeeu, 0xccddeeffu, 0xa5a5a5a5u};
    abi.eflags = 0x246u;
    abi.floating_point = fp;
    abi.x87_depth = 1;
    abi.x87[0] = 1.25L;
    state.load(abi);
    m.state = &state;
    unsigned outcome{};
    try {
        if (binding == Binding::prepared) {
            if (reference) prepared::retained_bc8f0(state);
            else prepared::run_bc8f0(state);
        } else {
            if (reference) direct::retained_bc8f0(state);
            else direct::run_bc8f0(state);
        }
    } catch (const Boundary&) { outcome = 1; }
    if (!outcome) check(state.gp[4] == stack + 12u, "BC8F0 returned with a mismatched guest stack");
    return {std::move(m.trace), packet(state, m.pc), std::move(m.operations), std::move(m.writes), std::move(m.banks), outcome};
}

void compare(const Result& baseline, const Result& changed, const std::string& name) {
    if (baseline == changed) return;
    std::size_t index{};
    while (index < baseline.events.size() && index < changed.events.size() && baseline.events[index] == changed.events[index]) ++index;
    const auto item = [index](const J& trace) { return index < trace.size() ? trace[index].dump() : std::string("end"); };
    throw std::runtime_error("BC8F0 mismatch " + name + " event " + std::to_string(index) +
                             "\nretained " + item(baseline.events) + "\nnative " + item(changed.events) +
                             "\nretained state " + baseline.state.dump() + "\nnative state " + changed.state.dump());
}
} // namespace

int main(int argc, char** argv) try {
    check(argc == 2, "Supply the BC8F0 report path");
    std::set<std::uint32_t> sites, child_calls;
    unsigned compared{}, real{}, prefixes{}, events{};
    for (unsigned number = 0; number != 384; ++number) {
        Fixture sample;
        sample.flags = number % 16u;
        sample.periodic = (number / 16u) % 2u;
        sample.import_active = (number / 32u) % 2u;
        sample.scale = (number / 64u) % 3u;
        sample.disable = (number / 128u + number / 16u) % 3u;
        sample.cache_mode = (number / 16u) % 5u < 3u ? 0u : 1u + (number / 16u) % 2u;
        sample.minimum = (number / 8u) % 2u;
        sample.variant = (number / 4u + number / 16u) % 4u;
        const auto name = std::to_string(number);
        for (const auto binding : {Binding::direct, Binding::prepared}) {
            const auto baseline = run(sample, binding, true);
            compare(baseline, run(sample, binding, false), name);
            ++compared;
            for (const auto& event : baseline.events) {
                if (event["kind"] == "child") child_calls.insert(event["values"][0].get<std::uint32_t>());
                if (event["kind"] == "instruction" && event["pc"] >= 0xbc8f0u && event["pc"] <= 0xbcb65u)
                    sites.insert(event["pc"].get<std::uint32_t>());
            }
            events += baseline.events.size();
            if (number % 31 == 0) {
                compare(run(sample, binding, true, false), run(sample, binding, false, false), name + "/no-observer");
                ++compared;
                for (unsigned stop = 0; stop < baseline.events.size(); stop += 17) {
                    const auto stopped = run(sample, binding, true, true, {}, int(stop));
                    check(stopped.outcome == 1, "Expected an interrupted BC8F0 boundary");
                    compare(stopped, run(sample, binding, false, true, {}, int(stop)), name + "/fault/" + std::to_string(stop));
                    ++prefixes;
                }
            }
        }
        if (number % 17 == 0) {
            sample.real_children = true;
            if (sample.scale == 2) sample.scale = 1;
            for (const auto binding : {Binding::direct, Binding::prepared}) {
                compare(run(sample, binding, true), run(sample, binding, false), name + "/real-children");
                ++real;
            }
        }
    }
    const Fixture special{13, 1, 0, 0, 0, true, true, false, 0};
    const auto synthetic = run(special, Binding::prepared, true, true, "signed-draw");
    compare(synthetic, run(special, Binding::prepared, false, true, "signed-draw"), "observer-signed-draw");
    compare(run(special, Binding::prepared, true, true, "move-output"),
            run(special, Binding::prepared, false, true, "move-output"), "observer-moved-output");
    compare(run(special, Binding::switched, true), run(special, Binding::switched, false), "MapPack11 fallback");
    const bool synthetic_site_covered = std::ranges::any_of(synthetic.events, [](const auto& event) {
        return event["kind"] == "instruction" && event["pc"] == 0xbca31u;
    });
    check(synthetic_site_covered, "BC8F0 forced signed periodic draw did not reach BCA31");
    const char* rollback = std::getenv("HALO2_REFERENCE_OBJECT_FUNCTION_EVALUATE");
    std::set<std::uint32_t> missing;
    std::set_difference(direct::parent_sites.begin(), direct::parent_sites.end(), sites.begin(), sites.end(),
                        std::inserter(missing, missing.end()));
    const J report = {{"passed", missing == std::set{0xbca31u}}, {"native_enabled", !(rollback && *rollback)},
        {"source_comparisons", compared}, {"real_child_comparisons", real}, {"exception_prefixes", prefixes},
        {"compared_events", events}, {"genuine_input_sites", sites.size()}, {"forced_feedback_site", 0xbca31u},
        {"missing_genuine_input_sites", missing}, {"child_call_sites", child_calls}};
    std::ofstream file(argv[1]); file << report.dump(2) << '\n';
    std::cout << report.dump() << '\n';
    return report.at("passed").get<bool>() && child_calls.size() == 6 ? 0 : 1;
} catch(const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
