// The complete collision query has its own replay suite. This test compares
// its entry and continuation against the original scalar primary call,
// including each preparation fault and every visible stack byte.
#include "native_tu15_movement_differential.hpp"
#include "gameplay/weapons/native_tu15_projectile_ray_query.hpp"
#include "physics/runtime/native_tu15_collision_ray.hpp"

namespace {
using namespace movement_differential;
namespace primary = halo2::native_projectile_ray_query;
namespace collision = halo2::native_collision_ray_detail;
constexpr Word entry = 0x101030, call = 0x1010ab, next = 0x1010b0;
constexpr Word packet = 0x10006004, object = 0x100043fc, definition = 0x10005200;
constexpr Word pool = 0x10001000, headers = 0x10002000, tags = 0x10003000;
constexpr Word endpoint = 0x10007000;
using Slot = collision::PreparedArguments::Slot;
struct LiveState : WorldState {
    using WorldState::WorldState;
    Slot primary_ray;
};
enum class Mode {
    quiet, normal, trace, service, observer, armed, replaced, mutate, reroute,
    reject_instruction, reject_observer, reject_entry, reject_child, mmx, count
};
struct StackBank : Bank {
    using Bank::Bank;
    unsigned direct{};
    bool try_callback_free_write(Word at, std::span<const std::byte> bytes) noexcept override {
        if (kind != Storage::pages || denied_write == at || !direct_page(at, bytes.size())) return false;
        std::memcpy(pages.at(at >> 12)->data() + (at & 4095), bytes.data(), bytes.size());
        ++direct;
        return true;
    }
};
struct Counts {
    unsigned comparisons{}, typed{}, direct{}, exceptions{}, views{}, mutations{}, traces{};
} counts;

void require(bool condition, const char* message) {
    if (!condition) throw std::logic_error(message);
}

Case fixture(std::mt19937& rng, unsigned n) {
    Case c;
    const auto stack = 0x20008000 + (n % 9 == 1 ? 0x50u : 0x600u + n % 4);
    random_abi(rng, c, stack);
    auto& m = c.memory;
    c.abi.gp[1] = 0x81550003;
    c.abi.gp[7] = endpoint;
    m.put(0x4ecbd0, pool);
    m.put(pool + 0x44, headers);
    m.put(headers + 3 * 12 + 8, object);
    m.put(object, 0xa9220002);
    m.put(object + 0x140, rng());
    m.put(0x4f0414, tags);
    m.put(tags + 2 * 16 + 8, definition);
    m.put(definition + 0xc8, 0);
    m.put(0x46a0ec, 0x33800000);
    for (Word i = 0; i != 12; i += 4) {
        m.put(object + 0x64 + i, rng());
        m.put(endpoint + i, rng());
    }
    for (Word i = 0; i < 0x80; i += 4) m.put(stack - 0x70 + i, rng());
    m.put(stack + 4, packet);
    m.put(packet, rng());
    return c;
}

Result execute_case(StackBank& memory, const Case& input, bool candidate, Mode mode, unsigned n) {
    Result out;
    bool trace = mode == Mode::trace, second{};
    SourcePhysicsWorldRuntimeServices services;
    auto record = [&](Word pc) {
        out.cursor = pc;
        out.instructions.push_back(pc);
        if (pc == call && mode == Mode::reject_instruction) throw std::runtime_error("instruction");
    };
    if (mode != Mode::quiet) services.instruction = record;
    std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
    if (mode == Mode::service || mode == Mode::reject_instruction) sites[0] = call;
    auto& cursor = services.instruction_cursor;
    cursor.position = &out.cursor;
    cursor.executor = std::this_thread::get_id();
    cursor.callback_type = &services.instruction.target_type();
    cursor.literal_service_sites = true;
    cursor.observation_only_stores = mode != Mode::observer;
    cursor.first_trace = &trace;
    cursor.second_trace = &second;
    cursor.service_sites = sites;
    SourcePhysicsContactRecordObserver observe;
    if (mode != Mode::quiet) observe = [&](const auto& event) {
        out.stores.push_back(event);
        if (event.instruction == 0x1010a5 && mode == Mode::replaced)
            services.instruction = [&](Word pc) { record(pc); };
        if (event.instruction != call) return;
        if (mode == Mode::mutate) memory.put(event.address + 4 * (1 + n % 6), 0xabcdef01);
        if (mode == Mode::armed) second = true;
        if (mode == Mode::reject_observer) throw std::runtime_error("observer");
    };
    LiveState state(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    state.load(input.abi);
    if (mode == Mode::mmx) state.active_mmx.emplace();
    const auto original_mxcsr = _mm_getcsr();
    _mm_setcsr(input.mxcsr);
    const auto target = [&](LiveState& s) {
        if (mode == Mode::reject_entry) throw std::runtime_error("entry");
        auto duplicate = s.primary_ray;
        require(!duplicate.take(), "Copied state inherited primary entry");
        const auto* prepared = s.primary_ray.take();
        require(!s.primary_ray.take(), "Primary entry consumed twice");
        const auto sp = s.gp[4];
        require(memory.get(sp) == next, "Missing committed return address");
        const bool contiguous = 24 <= 4096 - ((sp + 4) & 4095);
        const bool ordinary = mode == Mode::quiet || mode == Mode::normal || mode == Mode::reject_child;
        require(bool(prepared) == (candidate && ordinary && contiguous && memory.kind != Storage::ordered),
                "Bad primary admission");
        if (prepared) ++counts.typed;
        else if (candidate && mode == Mode::mutate) ++counts.mutations;
        const auto args = prepared ? prepared->value() : collision::arguments(s);
        std::uint64_t hash = entry_hash(s, 0x16c620);
        for (Word w : {args.entry_esp, args.mask, args.origin, args.displacement,
                       args.ignore_first, args.ignore_second, args.result}) hash = mix(hash, w);
        out.calls.push_back(hash);
        s.instruction_literal(0x16c620);
        s.gp[0] = (args.displacement & ~255u) | (n & 1);
        if (mode == Mode::reject_child) throw std::runtime_error("child");
        s.gp[4] += 28;
    };
    try {
        auto request = primary::prepare(state);
        if (mode == Mode::reroute) request.entry_esp += 4;
        if (candidate) primary::invoke_prepared(state, request, target);
        else primary::invoke_primary(state, target);
        const auto continuation = primary::route(state);
        require(continuation == 0x1010b4 || continuation == 0x101319, "Unexpected continuation");
        if (continuation == 0x1010b4) primary::finish<true>(state);
        else primary::finish<false>(state);
        out.admitted = true;
    } catch (const std::runtime_error& error) {
        out.fault = error.what();
    }
    require(!state.primary_ray.take(), "Prepared arguments escaped the call");
    out.mxcsr = _mm_getcsr();
    _mm_setcsr(original_mxcsr);
    out.abi = state.save();
    return out;
}

void check(const Case& c, Mode mode, unsigned n, Storage kind, std::size_t reject = 0) {
    StackBank left(c.memory), right(c.memory, kind);
    left.reject = right.reject = reject;
    const auto expected = execute_case(left, c, false, mode, n);
    const auto actual = execute_case(right, c, true, mode, n);
    require(match(entry, n, expected, left, actual, right), "Primary handoff diverged");
    const bool interrupted = mode >= Mode::reject_instruction && mode <= Mode::reject_child;
    require(!expected.fault.empty() == (reject != 0 || interrupted), "Missed injected interruption");
    ++counts.comparisons;
    counts.direct += right.direct;
    counts.views += right.views;
    counts.exceptions += !actual.fault.empty();
    counts.traces += !actual.instructions.empty();
    if (mode == Mode::normal && kind == Storage::ordered && !reject && n < 8)
        for (std::size_t i = 1; i <= left.log.size(); ++i) check(c, mode, n, kind, i);
}
} // namespace

int main() {
    std::mt19937 rng(0x1010ab);
    for (unsigned n = 0; n < 144; ++n) {
        const auto c = fixture(rng, n);
        for (unsigned mode = 0; mode < unsigned(Mode::count); ++mode)
            for (auto storage : {Storage::ordered, Storage::view, Storage::pages})
                check(c, Mode(mode), n, storage);
    }
    require(counts.typed && counts.direct && counts.exceptions && counts.views &&
            counts.mutations && counts.traces, "Incomplete primary call coverage");
    std::printf("Primary handoff %u comparisons, %u typed calls, %u direct writes, %u exceptions, "
                "%u views, %u amended packets, %u traces\n", counts.comparisons, counts.typed,
                counts.direct, counts.exceptions, counts.views, counts.mutations, counts.traces);
}
