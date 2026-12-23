#include "physics/runtime/native_tu15_frame_lift_kernel.hpp"
#include <iostream>
#include <random>
#include <string_view>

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
namespace lift = native_frame_lift;
using lift::Word;
using lift::State;
using lift::Services;
using lift::Binding;
using Observer = SourcePhysicsContactRecordObserver;
using Abi = SourcePhysicsContactRuntimeAbi;
using Serial = SourceRuntimeWriteSerial;
using Access = SourceRuntimeMemory::Access;

namespace oracle {
using namespace physics_vehicle_motion_math_detail;
inline __m128 original_mul_ss(__m128 a, __m128 b) {
    asm volatile("mulss %1,%0" : "+x"(a) : "x"(b) : "memory");
    return a;
}
#include "lift_reference.inc"
}

enum Mode { normal, inactive, list, abutting, physical, clock_alias, incomplete, guard, observer,
            trace, trace2, wrapper, missing, remap, foreign, store, receipt, anchor, invalid_pc,
            boundary, truncated, full, wrong_image, other_owner, missing_clock, watched, read_only,
            scene, scene_unsealed, scene_observed, scene_foreign, scene_copy, scene_override };
constexpr Word top = 0x600e00f7, frame = top - 0x1e0, body = 0x8021fff5, timer = 0x5024a1;
constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
struct Outcome {
    Abi abi;
    Word pc;
    std::uint64_t stores;
    SourceRuntimeMemory::Checkpoint bytes;
    std::vector<Word> events;
    std::string error;
    bool native;
};
struct Fixture {
    Mode mode;
    SourceRuntimeMemory bank;
    Abi input{};
    Services source, bound, alternate;
    std::vector<Binding> bindings{std::begin(oracle::map), std::end(oracle::map)};
    Observer observe;
    Word pc{}, other{};
    bool first{}, second{};
    std::vector<Word> events;
    std::optional<Serial> watch;
    Fixture(unsigned seed, Mode m) : mode(m) {
        std::mt19937 rng(seed);
        auto mount = [&](Word p, Word n) {
            std::vector<std::byte> bytes(n);
            for (auto &b : bytes) b = std::byte(rng());
            bank.mount(p, std::move(bytes), Access::ReadWrite, "lift fixture");
        };
        const auto put = [&](Word a, const auto &v) { bank.write(a, std::as_bytes(std::span(&v, 1))); };
        for (auto &x : input.gp) x = rng();
        for (auto &lane : input.xmm) for (auto &x : lane) x = rng();
        input.gp[4] = top;
        input.eflags = 0x202 | (rng() & 0xcd5u);
        input.x87_depth = m == full ? 7 : seed % 7;
        input.x87_status = (rng() & 0x7f00);
        for (auto &x : input.x87) x = (int(rng() % 1000) - 50) / 7.0L;
        input.floating_point = SourcePhysicsFactoryFloatingPoint{
            std::uint16_t(0x27f | ((seed & 3) << 10)), Word(0x1f80 | (seed & 3) << 13 | ((seed & 4) ? 0x8040 : 0))};
        const Word object = m == abutting ? frame : m == physical ? frame + 0x3f : body;
        lift::Component state{};
        state.flags = (rng() & ~0x106000u) | ((seed & 1) ? 0x2000u : 0) |
                      (m == inactive ? 0u : (seed & 2) ? 0x4000u : 0x100000u);
        state.list = m == list ? 0xdeadbeef : 0;
        state.strength = rng();
        state.intensity = rng();
        mount(frame, 0x200);
        if (object != body) put(object, state);
        else bank.mount(body, std::as_bytes(std::span(&state, 1)).first(m == truncated ? 0x94 : sizeof(state)),
                        m == read_only ? Access::ReadOnly : Access::ReadWrite, "lift body");
        constexpr Word special[]{0, 0x80000000, 0x7fc12345, 0x7f821234, 0xff800000, 1, 0x3f800000, 0x3f000000};
        mount(0x46a0cc, 0x24);
        mount(0x51df54, 4);
        mount(timer, 4);
        put(top + 4, object);
        put(top + 8, seed % 3 ? special[seed % 8] : Word(rng()));
        put(0x46a0ec, seed % 5 ? 0x3f000000u : special[(seed + 3) % 8]);
        put(0x46a0cc, seed % 4 ? 0x3f000000u : special[(seed >> 2) % 8]);
        put(0x51df54, m == missing_clock ? 0x12345000u : m == clock_alias ? frame + 2u : timer);
        put(timer + 2, std::uint16_t(seed % 2 ? rng() : seed % 64));
        first = m == trace || m == scene_observed;
        second = m == trace2;
        source.instruction = [this](Word at) { pc = at; if (first || second) events.push_back(at); };
        source.instruction_cursor = {&pc, &first, &second, sites, std::this_thread::get_id(),
                                     &source.instruction.target_type(), true};
        if (m == foreign || m == scene_foreign) source.instruction_cursor.executor = {};
        if (m == remap) ++bindings[seed % bindings.size()].value;
        if (m == missing) bindings.erase(bindings.begin() + seed % bindings.size());
        if (m == incomplete) source.instruction_cursor.service_sites = {};
        bound = source;
        if (m < scene) bound.instruction = PhysicsInstructionRemapTu15{&source, bindings};
        else if (m != scene_unsealed) PhysicsLiveWorldTu15::seal(source);
        if (m == scene_override) bound.instruction = [this](Word site) { pc = site; };
        if (m == wrapper) bound.instruction = [f = bound.instruction](Word pc) { f(pc); };
        if (m == store) observe = [this](auto &e) { events.push_back(e.instruction); };
        if (m == observer) source_runtime_register_write_observer(bank, &events, [this](Word at, std::size_t) {
            events.push_back(at);
        });
        if (m == guard) source_runtime_register_write_guard(bank, this, [this](Word at, std::size_t) {
            events.push_back(at);
            if (at == body + 0x1b) throw std::runtime_error("lift protection");
        });
        if (m == watched) watch.emplace(bank);
    }
    ~Fixture() {
        if (mode == observer) source_runtime_unregister_write_observer(bank, &events);
        if (mode == guard) source_runtime_unregister_write_guard(bank, this);
    }
    Outcome run(bool selected) {
        Serial serial(bank, Serial::Visibility::CallBoundary);
        lift::Owner owner{bank, serial, mode == receipt ? nullptr : this, mode == invalid_pc ? other : pc,
                          mode == boundary ? frame + 1 : frame, top + 12,
                          [](const void *p, Word at, std::size_t) noexcept {
                              return static_cast<const Fixture *>(p)->mode != anchor || at != body + 4;
                          }};
        physics_step_detail::FpScope fp(*input.floating_point);
        State state{bank, observe, bound, mode == wrong_image ? SourcePhysicsContactImage::MapPack11 :
                                                              SourcePhysicsContactImage::TitleUpdate15};
        state.load(input);
        std::string error;
        bool admitted = false;
        try {
            if (selected) {
                lift::Scope active(owner, mode == other_owner ? alternate : source);
                admitted = mode >= scene
                    ? lift::selected(state, mode == scene_copy ? bound : source, oracle::integer_spill_observed)
                    : oracle::installed(state);
            }
            if (!admitted) oracle::original(state);
        } catch (const std::exception &e) { error = e.what(); }
        if (lift::Provider::current) throw std::runtime_error("Lost lift scope");
        return {state.save(), pc, serial.load(), bank.checkpoint(), events, error, admitted};
    }
};
unsigned checked{}, native{}, faults{};
void compare(unsigned seed, Mode mode) {
    const auto reference = Fixture(seed, mode).run(false);
    const auto selected = Fixture(seed, mode).run(true);
    const auto &a = reference.abi, &b = selected.abi;
    // Popped spill slots can retain NaNs, including distinct payloads.
    // Compare x87 extended encodings without host padding or FP operations.
    static_assert(std::numeric_limits<long double>::digits == 64);
    const auto fp_same = std::equal(a.x87.begin(), a.x87.end(), b.x87.begin(),
        [](const auto &x, const auto &y) { return !std::memcmp(&x, &y, 10); });
    const bool admitted = !lift::reference() && (mode == normal || mode == inactive || mode == scene);
    if (admitted != selected.native || reference.stores != selected.stores || reference.pc != selected.pc ||
        reference.error != selected.error || reference.events != selected.events || reference.bytes != selected.bytes ||
        a.gp != b.gp || a.xmm != b.xmm || a.eflags != b.eflags || a.x87_status != b.x87_status ||
        a.x87_depth != b.x87_depth || !fp_same || a.floating_point->mxcsr != b.floating_point->mxcsr ||
        a.floating_point->x87_control_word != b.floating_point->x87_control_word) {
        std::cerr << "lift mismatch mode=" << mode << " seed=" << seed << " native=" << selected.native
                  << " count=" << reference.stores << "/" << selected.stores << " pc=" << std::hex << reference.pc
                  << "/" << selected.pc << " fp=" << a.x87_status << "/" << b.x87_status << " mxcsr="
                  << a.floating_point->mxcsr << "/" << b.floating_point->mxcsr << " errors=" << reference.error
                  << "/" << selected.error << "\n";
        throw std::runtime_error("TU1.5 lift discrepancy");
    }
    ++checked;
    native += selected.native;
    faults += !selected.error.empty();
}
} // namespace
int main(int argc, char **argv) {
    if (argc > 1 && std::string_view(argv[1]) == "reference") setenv("HALO2_REFERENCE_FRAME_LIFT", "1", 1);
    for (unsigned i = 0; i < 1024; ++i) {
        compare(i, normal);
        compare(i, scene);
    }
    for (auto m : {scene_unsealed, scene_observed, scene_foreign, scene_copy, scene_override}) compare(1, m);
    for (unsigned i = 0; i < std::size(oracle::map); ++i) {
        compare(i, remap);
        compare(i, missing);
    }
    for (auto m : {inactive, list, abutting, physical, clock_alias, incomplete, guard, observer, trace,
                   trace2, wrapper, foreign, store, receipt, anchor, invalid_pc, boundary, truncated,
                   full, wrong_image, other_owner, missing_clock, watched, read_only}) compare(1, m);
    std::cout << "TU1.5 lift comparisons=" << checked << " native=" << native << " faults=" << faults << "\n";
}
