// Compare each installed observer-aware entry against the authenticated
// TU1.5 function. Keep the live collector identity, including for nested
// emissions. The memory double records committed bytes without a tee.
#include "native_tu15_movement_differential.hpp"
#include "native_tu15_particle_birth_observer_fixture.hpp"
#include "physics/runtime/native_tu15_cluster_visible.hpp"
#include "physics/runtime/native_tu15_kind_entry.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_lookup_datum_slot_by_handle.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_blend_event_color_channel.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_test_emitter_flag_bit7.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_test_emitter_flag_bit8.hpp"

namespace {
using namespace frame_misc_harness;
using namespace movement_differential;
using Original = void (*)(WorldState&);
using Native = bool (*)(WorldState&);
constexpr Word event = 0x10050fddu;
constexpr Word colors = 0x11010020u;
Word resumed_pc{};
unsigned sample{};

struct Recording : Bank {
    using Bank::Bank;
    Result* result{};
    Word* position{};
    void write(Word address, std::span<const std::byte> input) override {
        SourcePhysicsContactRecordStore store;
        store.instruction = *position;
        store.address = address;
        store.before.resize(input.size());
        Memory::read(address, store.before);
        Bank::write(address, input);
        store.written.assign(input.begin(), input.end());
        result->stores.push_back(std::move(store));
    }
};

// Exercise the genuine dispatch edges, volatile return state, preserved
// register changes, packed colors and nested observer forwarding.
void dispatch(WorldState& s, Word target, Word site, bool tail) {
    if (tail || (target != 0x1346c0u && target != 0x1349e0u))
        throw std::runtime_error("Unexpected color dispatch");
    const auto hash = mix(entry_hash(s, target), site);
    log_call(hash);
    const auto after = s.pop();
    returns.insert(after);
    if (after == reject_child) {
        s.gp[1] = 0x332f99a5;
        s.flags.minus(0, 4, 4);
        throw std::runtime_error("Interrupted color service");
    }
    if (target == 0x1346c0u) {
        std::mt19937_64 rng(hash);
        constexpr Word special[]{0x7fc00011u, 0xffc00002u, 0x7f800041u, 0x80000001u};
        for (unsigned i=0; i<3; ++i) {
            const Word value = sample % 8 < 4 ? special[(i + (site == 0x178995u)) % 4] :
                sample % 8 < 6 ? special_float(rng) : Word(rng());
            w(s.memory, s.observe, 0x1346c0u, s.gp[0]+4*i, 4, value);
        }
    } else {
        const auto rgb = r(s.memory, s.gp[4], 4);
        for (Word i=0; i<3; ++i) log_call(r(s.memory, rgb + i*4, 4));
    }
    // The observer recognizes only actual color producer sites.
    w(s.memory, s.observe, 0x17b0a3u, colors, 4, Word(hash));
    w(s.memory, s.observe, 0x17b0a9u, colors+4, 4, Word(hash >> 32));
    s.gp[0] = target == 0x1346c0u ? s.gp[0] : Word(hash);
    s.gp[1] = Word(hash >> 17);
    s.gp[7] ^= Word(hash);
    s.gp[6] = event + (sample & 8u);
    s.xmm[0] = _mm_castsi128_ps(_mm_cvtsi32_si128(int(hash)));
    s.flags.load(Word(hash) & 0x8d5u);
    if (after == trace_after) activate_trace();
}

// The generator authenticates the original MULSS memory operands against
// the supplied title update. Keep the physical destination's NaN payload.
__m128 original_memory_mul(__m128 lhs, __m128 rhs) {
    asm volatile("mulss %1,%0" : "+x"(lhs) : "m"(rhs));
    return lhs;
}

#include "firing_queries.inc"

Case fixture(Word pc, unsigned n) {
    std::mt19937 rng(pc ^ (n * 0x632be59bu));
    Case c;
    auto& m = c.memory;
    const Word stack = 0x20011000u + n % 27u;
    for (Word i=stack-128; i<stack+48; i+=4) m.put(i, rng());
    random_abi(rng, c, stack);
    auto& g = c.abi.gp;
    const Word base = (n & 8u) ? 0xfffffffbu : 0x10010ffbu;
    const Word data = 0x1001fffdu;
    switch (pc) {
    case 0x11e060: {
        const Word counts[]{0, 1, 2, 3, ~0u, 0x80000000u, 0x7fffffffu, 1};
        g[6] = base;
        g[2] = (n % 12 < 8) ? n % 4 : Word(rng() | 4u);
        const Word table[]{0x11e070, 0x11e074, 0x11e074, 0x11e070, 0x1d4a9, 0xf001beef, 0x11e074, 0x11e074};
        m.put(0x11e09cu+g[2]*4u,table[n%8]);
        m.put(base+0x2a8u,counts[n%8]);
        m.put(base+0x2acu,n & 1 ? rng() : 0xfffffff9u);
        break;
    }
    case 0x11e780: {
        const Word groups[]{0, 31, 32, 63, 0x8000, 0xffff, 0x7fff, Word(rng() & 65535u)};
        const Word cluster = groups[n%8];
        const Word index = Word(std::int32_t(std::int16_t(cluster)) >> 5);
        g[0] = base;
        m.put(base+4u,cluster,2);
        m.put(0x4f3218u,data-0x1178u-index*4u);
        m.put(data, (n & 8u) ? 0u : 1u << (cluster&31u));
        break;
    }
    case 0x16e940: {
        const Word stride = (n&16) ? rng() : 32;
        const Word handle = (0xf923u << 16) | Word(n%4);
        g[6] = base;
        g[0] = n % 8 == 0 ? ~0u : handle;
        m.put(base+0x38u, n % 8 == 1 ? 1 : n % 8 == 2 ? ~0u : 32);
        m.put(base+0x24u,stride);
        const Word slot = n % 8 == 7 ? stack-4u : data+2u;
        m.put(base+0x44u,slot - stride * (handle&65535u));
        m.put(slot,n % 8 == 3 ? 0 : n % 8 == 4 ? 0x1234u : handle>>16,2);
        break;
    }
    case 0x178920:
        g[0] = (g[0]&~255u) | ((n&2u) ? 0x81u : 0u);
        g[6] = n % 16 == 9 ? stack-0x50u : event;
        m.put(stack+4u,(n&1u) ? 0x80u : 0,1);
        m.put(0x46a0ccu,(n&4u) ? 0x3f000000u : 0xffc000ffu);
        m.put(event+0x50u,rng());
        m.put(event+0x58u,rng());
        m.put(colors,rng());
        m.put(colors+4u,rng());
        break;
    case 0x22ad40:
    case 0x22ad50:
        g[1] = base-4u;
        m.put(base+4u,data);
        m.put(data,n%4 == 0 ? 0u : n%4 == 1 ? ~0u : rng());
        break;
    default: throw std::runtime_error("Unbound firing query");
    }
    return c;
}

enum class Change {
    first, second, callback, service, thread, no_position, mmx, external, observer_fault, move_position, end
};
Result execute_query(Recording& memory, const Case& c, Original original, Native native,
                     Word resume, Change change) {
    std::fenv_t saved;
    std::fegetenv(&saved);
    Result result;
    Word moved{};
    memory.result = &result;
    memory.position = &result.cursor;
    bool tracing = false;
    SourcePhysicsContactRecordObserver outer;
    SourceWeaponEffectPresentation birth, nested;
    NativeWeaponEffectBirthColorCollector root(birth,outer);
    auto first = root.borrow();
    NativeWeaponEffectBirthColorCollector child(nested,root.observer());
    auto second = child.borrow();
    const bool use_nested = sample % 5 < 3;
    const auto& observer = use_nested ? child.observer() : root.observer();
    SourcePhysicsWorldRuntimeServices services;
    services.instruction = [&](Word pc) {
        *memory.position = pc;
        result.instructions.push_back(pc);
    };
    auto& cursor = services.instruction_cursor;
    cursor.position = memory.position;
    cursor.executor = std::this_thread::get_id();
    cursor.callback_type = &services.instruction.target_type();
    cursor.service_sites = halo2::native_census_detail::service_sites;
    cursor.literal_service_sites = true;
    if (change == Change::first) cursor.first_trace = &tracing;
    if (change == Change::second) cursor.second_trace = &tracing;
    WorldState state{memory,observer,services,SourcePhysicsContactImage::TitleUpdate15};
    state.load(c.abi);
    _mm_setcsr(c.mxcsr);
    call_log = &result.calls;
    trace_after = resume;
    const std::array service_site{resume};
    activate_trace = [&] {
        switch(change) {
        case Change::first:
        case Change::second: tracing = true; break;
        case Change::callback:
            services.instruction = [&](Word pc) {
                result.cursor = pc;
                result.instructions.push_back(pc);
            };
            break;
        case Change::service: cursor.service_sites = service_site; break;
        case Change::thread: cursor.executor = {}; break;
        case Change::no_position: cursor.position = nullptr; break;
        case Change::mmx: state.active_mmx.emplace(); break;
        case Change::external:
        case Change::observer_fault:
            outer = [&](const auto& store) {
                log_call(mix(store.instruction,store.address));
                if (change == Change::observer_fault) throw std::runtime_error("Observed committed color");
            };
            break;
        case Change::move_position:
            moved = result.cursor;
            cursor.position = memory.position = &moved;
            break;
        case Change::end: throw std::logic_error("Unexpected firing query change");
        }
    };
    resumed_pc = 0;
    try {
        if (native) result.admitted = native(state);
        else original(state);
    } catch (const std::exception& e) {
        result.fault = e.what();
    }
    call_log = nullptr;
    activate_trace = {};
    trace_after = 0;
    if (use_nested && (birth.colors_observed != nested.colors_observed ||
        (birth.colors_observed && (birth.colors.a != nested.colors.a || birth.colors.b != nested.colors.b))))
        throw std::runtime_error("Nested color receipt diverged");
    if (birth.colors_observed) result.calls.push_back(mix(birth.colors.a,birth.colors.b));
    if (memory.position == &moved) {
        result.calls.push_back(result.cursor);
        result.cursor = moved;
    }
    result.mxcsr = _mm_getcsr();
    result.abi = state.save();
    std::fesetenv(&saved);
    return result;
}

void refusals(Case& c, Native candidate, bool forced) {
    check_birth_observer_refusals(c, candidate);
    BirthObserverFixture live;
    SourcePhysicsWorldRuntimeServices services;
    Word position{};
    services.instruction = [](Word) {};
    auto& cursor = services.instruction_cursor;
    cursor.position = &position;
    cursor.executor = std::this_thread::get_id();
    cursor.callback_type = &services.instruction.target_type();
    cursor.service_sites = halo2::native_census_detail::service_sites;
    cursor.literal_service_sites = true;
    const auto before = c.memory.clone();
    auto refuse = [&](SourcePhysicsContactImage image, auto change) {
        WorldState state{c.memory,live.collector.observer(),services,image};
        state.load(c.abi);
        const auto abi = state.save();
        change(state);
        if (candidate(state) || position || !before.same(c.memory) ||
            state.gp != abi.gp || state.flags.bits() != (abi.eflags & 0x8d5u))
            throw std::runtime_error("Ineligible color collector touched live query");
    };
    const auto unchanged = [](auto&){};
    constexpr auto tu = SourcePhysicsContactImage::TitleUpdate15;
    if (forced) refuse(tu, unchanged);
    refuse(SourcePhysicsContactImage::MapPack11,unchanged);
    refuse(tu,[](auto& s){s.active_mmx.emplace();});
    refuse(tu,[&](auto&){cursor.position = nullptr;});
    cursor.position = &position;
    refuse(tu,[&](auto&){cursor.literal_service_sites = false;});
    cursor.literal_service_sites = true;
    const std::array injected{0x178934u};
    refuse(tu,[&](auto&){cursor.service_sites = injected;});
    cursor.service_sites = halo2::native_census_detail::service_sites;
    refuse(tu,[&](auto&){cursor.executor = {};});
    std::exception_ptr failed;
    std::thread other([&] {
        try {
            // A valid cursor on this executor cannot borrow another
            // executor's live color observer.
            cursor.executor = std::this_thread::get_id();
            refuse(tu,unchanged);
        } catch (...) { failed = std::current_exception(); }
    });
    other.join();
    if (failed) std::rethrow_exception(failed);
}

void check(Word pc, const char* unit, unsigned requested, Original original, Native native, bool forced) {
    unsigned count{}, faults{}, stores{}, fast{}, resumes{}, read_faults{}, write_faults{};
    std::set<Word> continuations;
    for (sample=0; sample<requested; ++sample) {
        auto c = fixture(pc,sample);
        if (!sample) refusals(c,native,forced);
        if (forced) break;
        auto compare = [&](Storage storage, std::size_t reject=0, Word resume=0, Change change=Change::end) {
            Recording left(c.memory), right(c.memory,storage);
            left.reject = right.reject = reject;
            returns.clear();
            const auto expected = execute_query(left,c,original,nullptr,resume,change);
            const auto actual = execute_query(right,c,original,native,resume,change);
            if (!match(pc,sample,expected,left,actual,right))
                throw std::runtime_error("Observed firing query differential failed");
            const Word desired = change == Change::move_position ? 0 : resume;
            if (resumed_pc != desired) throw std::runtime_error("Child returned at the wrong site");
            if (resume && change <= Change::no_position &&
                (actual.instructions.empty() || actual.instructions.front() != resume))
                throw std::runtime_error("Missing live continuation callback");
            if ((reject || reject_child || change == Change::observer_fault) && expected.fault.empty())
                throw std::runtime_error("Missed injected fault");
            if (!reject && !reject_child && !resume && !expected.fault.empty() &&
                !(pc == 0x11e060u && sample%12 < 8 && (sample%8 == 4 || sample%8 == 5)))
                throw std::runtime_error("Unexpected baseline fault: "+expected.fault);
            ++count;
            faults += !expected.fault.empty();
            stores += expected.stores.size();
            fast += storage == Storage::pages && right.log.size() < left.log.size();
            resumes += resumed_pc != 0;
            return left.log;
        };
        const auto events = compare(Storage::ordered);
        const auto sites = returns;
        compare(Storage::pages);
        compare(Storage::view);
        if (sample < 32) {
            for (std::size_t n=0; n<events.size(); ++n) {
                compare(Storage::ordered,n+1);
                if (std::get<0>(events[n])) ++write_faults;
                else ++read_faults;
            }
        }
        for (Word site: sites) {
            if (!continuations.insert(site).second) continue;
            reject_child = site;
            compare(Storage::ordered);
            reject_child = 0;
            for (unsigned k=0; k<unsigned(Change::end); ++k)
                compare(Storage::ordered,0,site,Change(k));
        }
    }
    if (!forced) std::printf(R"({"unit":"%s","entry":"%x","compared":%u,"faults":%u,"stores":%u,)"
        R"("read_faults":%u,"write_faults":%u,"direct":%u,"continuations":%zu,"resumes":%u})" "\n",
        unit,pc,count,faults,stores,read_faults,write_faults,fast,continuations.size(),resumes);
}
} // namespace

int main(int argc, char** argv) try {
    if (argc < 2 || argc > 3) return 2;
    const auto requested = unsigned(std::stoul(argv[1]));
    const bool forced = argc == 3;
#include "firing_query_routes.inc"
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr,"%s\n",e.what());
    return 1;
}
