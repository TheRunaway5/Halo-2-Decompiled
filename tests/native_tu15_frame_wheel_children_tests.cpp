// TU1.5 20FC19 through the TEST before 20FC34. Exercise both exact
// children and the enclosing wheel transfer against the ordinary hosts.
// The physical comparison is provided by validate_native_frame_wheel_children_tu15.py.

#include "native_tu15_motion_transfer_common.hpp"
#include "physics/runtime/native_tu15_frame_vehicle_contact_kernel.hpp"
#include "physics/runtime/native_tu15_contact_pair_frame.hpp"
#include "physics/runtime/native_tu15_object_queries_frame.hpp"
#include "physics/vehicles/native_tu15_vehicle_contact_updates.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include <time.h>
namespace {
using namespace motion_transfer_test;
using namespace halo2::physics_step_detail;
namespace wheel = halo2::native_frame_vehicle_contact;
using halo2::physics_vehicle_motion_math_detail::MathState;
using Image = halo2::SourcePhysicsContactImage;
struct Observed : WorldState {
    using WorldState::WorldState;
    bool selected_observation_pcs{true};
};
enum class Mode {
    normal,
    parent,
    watched,
    guard,
    receipt,
    serial,
    not_bound,
    invalid,
    trace,
    stale,
    changed_pointer,
    bad_pointer,
    bad_state,
    dflag,
    x87,
    mutation,
    late_throw,
    early_throw,
    saved,
    moved,
    wrong_pc,
    stale_hint,
    alias
};
struct Outcome {
    Abi abi{};
    std::vector<Store> events, raw;
    inline static thread_local Outcome *current{};
    static void capture(Word at, const std::byte *original, std::span<const std::byte> changed) {
        Store item{0, at, {}, {}};
        item.before.assign(original, original + changed.size());
        item.written.assign(changed.begin(), changed.end());
        current->raw.push_back(item);
    }
    std::vector<std::pair<Word, std::size_t>> guards;
    std::vector<Word> required, dirty;
    SourceRuntimeMemory::Checkpoint memory;
    std::array<Word, 8> regs{};
    std::string error;
    Word pc{}, top{}, flags{}, visit{}, skip{}, declined{}, selected{}, callbacks{}, id{};
    Word children{}, candidates{}, lists{}, child_inputs{}, child_stores{};
    std::uint64_t writes{};
    Mode mode{};
    bool trace_active{};
};
struct World {
    Outcome *out;
    const Services *services;
    static bool matches(const Services::RequiredOwner &fn, const void *ctx) noexcept {
        const auto *world = fn.target<World>();
        return world && world->out == ctx && world->out->mode != Mode::stale;
    }
    void operator()(SourcePhysicsContactMemory &bank, const SourcePhysicsContactRuntimeCall &call, Abi &abi,
                    const Observer &observer) const {
        if (call.tail || !((call.target == 0x20fcb0u && call.instruction == 0x20fc1fu) ||
                           (call.target == 0x1dd7b0u && call.instruction == 0x20fc2du)))
            throw std::logic_error("bad caller");
        if (!timed)
            out->required.push_back(call.target);
        FpScope fp(*abi.floating_point);
        if (call.target == 0x20fcb0u) {
            MathState child{bank, observer, *services, Image::TitleUpdate15};
            child.load(abi);
            try {
                if (out->mode == Mode::early_throw)
                    throw std::runtime_error("visit child");
                native_vehicle_contact_updates::Contact{{child}}.visit_contacts();
            } catch (...) {
                abi = child.save();
                throw;
            }
            abi = child.save();
        } else {
            Observed child{bank, observer, *services, Image::TitleUpdate15};
            child.load(abi);
            auto remove = [](Observed &s) { throw std::logic_error("unplanned remove"); };
            auto select = [&](Observed &s) {
                if (out->mode == Mode::late_throw)
                    throw std::runtime_error("selection child");
                native_object_queries::Top<Observed>{{s}}.top_entry();
                if (out->mode == Mode::mutation) {
                    ++out->callbacks;
                    w(s.memory, s.observe, 0x22dd90, out->top - 4, 4, 0x10000500);
                    w(s.memory, s.observe, 0x22dd90, 0x10000520, 4, 0x76540002u);
                    w(s.memory, s.observe, 0x22dd90, 0x10000882, 2, 15);
                    w(s.memory, s.observe, 0x22dd90, 0x1000023c, 4, 31);
                }
            };
            try {
                native_contact_pair::Admission<Observed>{{{child}}}.check(remove, select);
            } catch (...) {
                abi = child.save();
                throw;
            }
            abi = child.save();
        }
    }
    inline static bool timed{};
};
struct Route {
    void operator()(WorldState &s, Word target, Word site) {
        if (target == 0x230f60u) {
            // The parent submits an empty list. After the energy child, the
            // object, argument words and the new XMM0 must be authoritative.
            require(site == 0x20fc06u && s.pop() == 0x20fc0bu && s.pop() == 1u, "wrong energy frame");
            s.xmm[0] = _mm_set_ss(f(0x7fc00099u));
            auto put = [&](Word address, Word value) { w(s.memory, s.observe, site, address, 4, value); };
            put(s.gp[4] + 20, 0x10000710u);
            put(0x10000710u, 0xc0910002u);
            put(0x10000420u, 0x10000530u);
            put(0x100005e4u, 0x7115000au);
            put(0x10000f60u, ~0u);
            put(s.gp[5] + 0x34, 0x56789999u);
            put(s.gp[5] + 0x38, 0x00000000u);
            return;
        }
        s.required(site, target, false);
    }
};
struct Update {
    void operator()(WorldState &s) { throw std::logic_error("unexpected update"); }
};
using Frame = wheel::Frame<wheel::contact::Adapter<WorldState, Route, Update>>;
[[gnu::noinline]] void run(Frame &frame, Word kind, Word flag) {
    wheel::logic::Kept kept{};
    frame.refresh(kept);
    halo2::native_object_tick_detail::boundary::Memory<Frame> memory{frame};
    wheel::logic::visit_contacts(memory, frame, kept, kind, flag);
    if (!World::timed) {
        auto &out = *frame.s.services.required_owner.target<World>()->out;
        if (out.mode == Mode::mutation || out.mode == Mode::late_throw)
            out.trace_active = true;
    }
    frame.reload_energy_xmm0(frame.read(0x20fc24u, frame.slot(0x18u), 4));
    (void)frame.admit_budget(kept);
    frame.publish(0x20fc32u);
}
struct Summary {
    unsigned parents{}, raw{}, compared{}, guarded{}, interrupted{}, physical{}, stores{}, disqualified{}, calls{},
        visits{}, skip{}, declines{}, selected{}, callbacks{};
};
std::uint64_t now_ns() {
    timespec ts{};
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts);
    return std::uint64_t(ts.tv_sec) * 1000000000ull + ts.tv_nsec;
}
Outcome execute(const Json &row, Mode mode, bool candidate, unsigned cutoff = 0, Json *cost = nullptr) {
    Outcome out;
    out.mode = mode;
    out.id = row.at("id");
    auto &abi = out.abi;
    abi.gp = row.at("gp");
    abi.xmm = row.at("xmm");
    abi.eflags = row.at("eflags");
    floating(abi, row.at("before_fp"));
    abi.fs_base = 0x60704000;
    const Word top = out.top = abi.gp[4], kind = row.at("kind"), flag = row.at("skip");
    if (mode == Mode::x87) {
        abi.x87_depth = 1;
        abi.x87[0] = -7.0L;
    }
    if (mode == Mode::dflag)
        abi.eflags |= 0x400;
    if (mode == Mode::bad_state)
        abi.gp[7] = 0x11000000;
    if (mode == Mode::alias)
        abi.gp[7] = top - 24 - 0x20;
    if (mode == Mode::saved)
        abi.gp[6] = 1;
    SourceRuntimeMemory bank;
    for (const auto &region : row.at("banks")) {
        const Word address = region.at("address");
        bank.mount(address, decode(region.at("before")), Access::ReadWrite, "TU1.5 wheel");
    }
    if (mode == Mode::bad_pointer || mode == Mode::changed_pointer || mode == Mode::alias) {
        Word address = mode == Mode::bad_pointer ? 0x11000000u : mode == Mode::alias ? top - 4 : 0x10000710u;
        bank.write(top + 20, std::as_bytes(std::span(&address, 1)));
        if (mode == Mode::changed_pointer) {
            auto put = [&](Word addr, Word value) { bank.write(addr, std::as_bytes(std::span(&value, 1))); };
            put(address, 0xc0910002u);
            put(0x10000420u, 0x10000530u);
            put(0x100005e4u, 0x7115000au);
            put(0x10000f60u, ~0u);
        }
    }
    bool &tracing = out.trace_active;
    tracing = mode == Mode::trace;
    Word &pc = out.pc;
    Services live;
    live.instruction = [&](Word site) { pc = site; };
    std::array<Word, 3> sites = literal_sites;
    if (mode == Mode::wrong_pc)
        sites[0] = 0x1dd7d9u;
    if (mode == Mode::early_throw)
        sites[0] = 0x20fcb0u;
    live.instruction_cursor = {
        &pc, &tracing, nullptr, sites, std::this_thread::get_id(), &live.instruction.target_type(), true, true};
    live.required_owner = World{&out, &live};
    live.required_owner_policy = {&live.required_owner.target_type(), std::this_thread::get_id(), &out, World::matches};
    if (mode != Mode::moved)
        PhysicsLiveWorldTu15::seal(live);
    Observer observe;
    if (mode == Mode::watched)
        observe = [&](const Store &e) { out.events.push_back(e); };
    if (mode == Mode::guard)
        source_runtime_register_write_guard(bank, &out, [&](Word at, std::size_t width) {
            out.guards.emplace_back(at, width);
            if (out.guards.size() == cutoff)
                throw std::runtime_error("Rejected store");
        });
    Serial serial(bank, mode == Mode::serial ? Serial::Visibility::EveryStore : Serial::Visibility::CallBoundary);
    detail::SourceRuntimeDirtyPages dirty(bank);
    FpScope fp(*abi.floating_point);
    wheel::Owner owner{bank, serial, &mode, pc, stack, stack + 0x4000, [](const void *p, Word, std::size_t) noexcept {
                           return *static_cast<const Mode *>(p) != Mode::receipt;
                       }};
    const auto valid = [](const void *ctx, const wheel::Owner &, const Services &active) noexcept {
        const auto &mode = static_cast<const Outcome *>(ctx)->mode;
        return World::matches(active.required_owner, ctx) && mode != Mode::invalid;
    };
    const auto unused = [](wheel::State &, const wheel::Owner &, const Services &, const wheel::Request &) {
        return false;
    };
    wheel::Scope scope(owner, live, &out, valid, top + 4096, unused);
    WorldState s{bank, observe, live, Image::TitleUpdate15};
    s.load(abi);
    Route route{};
    Update update{};
    Frame frame{s, &pc, nullptr, route, update};
    frame.owner = mode == Mode::not_bound ? &owner : wheel::Scope::child_owner(s);
    wheel::Counts counts;
    frame.stats = cost ? nullptr : &counts;
    frame.child_calls = candidate ? wheel::ChildCalls::wheel : wheel::ChildCalls::routed;
    frame.empty = row.at("empty").get<bool>() != (mode == Mode::stale_hint);
    frame.load();
    if (cost) {
        const auto initial = s.save();
        // Timing reuses a frame. Verify that alternating batches cannot
        // inherit a prior candidate or suppress an ordinary child.
        for (bool on : {true, false}) {
            out.required.clear();
            s.load(initial);
            frame.load();
            frame.child_calls = on ? wheel::ChildCalls::wheel : wheel::ChildCalls::routed;
            run(frame, kind, flag);
            if (!on)
                require(!frame.candidate && out.required == std::vector<Word>{0x20fcb0u, 0x1dd7b0u},
                        "Inactive timing batch retained a child transfer");
            else
                require(frame.candidate == (frame.empty || flag != 0u), "Candidate timing batch is unbound");
        }
        World::timed = true;
        const auto batch = [&](bool on, unsigned reps) {
            frame.child_calls = on ? wheel::ChildCalls::wheel : wheel::ChildCalls::routed;
            const auto begin = now_ns();
            for (unsigned i = 0; i < reps; ++i) {
                s.load(initial);
                frame.load();
                run(frame, kind, flag);
            }
            return double(now_ns() - begin) / reps;
        };
        batch(false, 200);
        batch(true, 200);
        auto &samples = (*cost)[std::to_string(out.id)];
        for (unsigned i = 0; i < 33; ++i) {
            const bool alt = i % 2;
            double a = batch(alt, 700), b = batch(!alt, 700);
            samples.push_back({alt ? b : a, alt ? a : b});
        }
        World::timed = false;
        return out;
    }
#ifdef WHEEL_DIRECT_TRACE
    Outcome::current = &out;
    wheel::Window::probe = Outcome::capture;
#endif
    try {
        if (mode == Mode::parent) {
            const auto *permit = frame.owner;
            require(permit, "missing wheel parent owner");
            auto *m = wheel::metrics();
            require(m, "missing wheel counters");
            const auto before = m->first + m->second;
            const auto visits = m->visits, declines = m->declines, children = m->children, candidates = m->candidates;
            const auto saved = m->restored;
            wheel::State parent{bank, observe, live, Image::TitleUpdate15};
            parent.load(abi);
            parent.gp[4] = top + 40;
            parent.gp[3] = 0x10000700u;
            const wheel::Request request{out.id % 2 ? 0x20ad85u : 0x20ad4cu,
                                         parent.gp[3],
                                         parent.gp[4] + 0x11cu,
                                         parent.gp[4] + 0x44u,
                                         parent.gp[6],
                                         parent.gp[0]};
            bool accepted = candidate ? wheel::deliver<WorldState, wheel::ChildCalls::wheel>(parent, *permit, live,
                                                                                             request, route, update)
                                      : wheel::deliver<WorldState>(parent, *permit, live, request, route, update);
            require(accepted && m->first + m->second == before + 1 && m->restored == saved + 1, "parent routing");
            counts.children = m->children - children;
            counts.candidates = m->candidates - candidates;
            counts.visits = m->visits - visits;
            counts.declines = m->declines - declines;
            native_frame_tick::copy_live_state(s, parent);
            frame.load();
        } else
            run(frame, kind, flag);
    } catch (const std::runtime_error &e) {
        out.error = e.what();
    } catch (const std::out_of_range &e) {
        out.error = e.what();
    }
#ifdef WHEEL_DIRECT_TRACE
    Outcome::current = nullptr;
    wheel::Window::probe = nullptr;
#endif
    out.regs = frame.gp;
    out.flags = frame.flags.bits();
    out.visit = counts.visits;
    out.skip = counts.skipped;
    out.declined = counts.declines;
    out.selected = counts.selected;
    out.children = counts.children;
    out.candidates = counts.candidates;
    out.lists = counts.lists;
    out.child_inputs = counts.child_inputs;
    out.child_stores = counts.child_stores;
    abi = s.save();
    out.writes = serial.load();
    out.memory = bank.checkpoint();
    dirty.drain([&](Word address) { out.dirty.push_back(address); });
    if (mode == Mode::guard)
        source_runtime_unregister_write_guard(bank, &out);
    return out;
}
void physical(const Json &row, const Outcome &out) {
    Abi expected{};
    expected.gp = row.at("final_gp");
    expected.xmm = row.at("final_xmm");
    expected.eflags = row.at("final_eflags");
    expected.fs_base = out.abi.fs_base;
    floating(expected, row.at("final_fp"));
    if (!same(expected, out.abi) || !out.error.empty()) {
        differences(expected, out.abi);
        throw std::logic_error("physical ABI");
    }
    if (out.mode == Mode::watched) {
        std::size_t i = 0;
        for (const auto &w : row.at("writes")) {
            const auto &e = out.events.at(i++);
            if (!(w[0] == e.instruction && w[1] == e.address && decode(w[2]) == e.before &&
                  decode(w[3]) == e.written)) {
                std::cerr << i << " events " << std::hex << e.instruction << " " << e.address << " " << w << "\n";
                throw std::logic_error("store preimages");
            }
        }
        require(i == out.events.size() && i == out.writes, "event count");
    }
}
void compare(const Json &row, Mode mode, unsigned cutoff, Summary &s, int selection) {
    const auto base = execute(row, mode, false, cutoff);
    const auto fast = execute(row, mode, true, cutoff);
    const auto fail = [&](const char *what) {
        std::cerr << "row " << row.at("id") << " mode " << unsigned(mode) << " cutoff " << cutoff << " " << what << " "
                  << base.error << " / " << fast.error << " routes " << Json(base.required) << " "
                  << Json(fast.required) << " visits " << fast.visit << ' ' << fast.declined << '\n';
        differences(base.abi, fast.abi);
        throw std::logic_error(what);
    };
    if (!same(base.abi, fast.abi) || base.error != fast.error || base.pc != fast.pc || base.regs != fast.regs ||
        base.flags != fast.flags || base.dirty != fast.dirty || base.writes != fast.writes ||
        base.guards != fast.guards || base.memory != fast.memory || base.callbacks != fast.callbacks)
        fail("state");
    if ((!(selection & 1) && fast.visit) || (!(selection & 2) && fast.declined))
        fail("control");
    if (mode == Mode::parent) {
        if (fast.children != 1 || fast.candidates != 1 || fast.visit != unsigned(selection & 1) ||
            fast.declined != unsigned(bool(selection & 2)) || base.visit || base.declined ||
            fast.required.size() + fast.visit + fast.declined != 2)
            fail("standalone child override");
        ++s.parents;
        return;
    }
    if (fast.children != 1 || fast.candidates > 1 || fast.skip > fast.visit || fast.selected > fast.declined ||
        fast.lists > fast.declined || fast.visit > fast.candidates || fast.declined > fast.candidates ||
        fast.child_inputs != 2 * fast.visit + fast.declined ||
        fast.child_stores != 7 * (fast.visit + fast.declined) - 2 * fast.skip + fast.lists + fast.selected)
        fail("accounting");
    if (mode == Mode::normal || mode == Mode::watched) {
        physical(row, fast);
        ++s.physical;
        if (mode == Mode::watched)
            s.stores += fast.events.size();
    }
    if (mode == Mode::guard) {
        if (fast.guards.size() != cutoff || fast.error != "Rejected store")
            fail("missing fault");
        ++s.guarded;
    }
    if (mode != Mode::normal && mode != Mode::changed_pointer && mode != Mode::bad_state && mode != Mode::stale_hint &&
        mode != Mode::saved && mode != Mode::wrong_pc && mode != Mode::mutation && mode != Mode::late_throw) {
        if (fast.visit || fast.declined || base.required != fast.required)
            fail("policy");
        ++s.disqualified;
    }
    if ((mode == Mode::wrong_pc || mode == Mode::mutation || mode == Mode::late_throw) && fast.declined &&
        (mode == Mode::wrong_pc || fast.selected))
        fail("active service");
    if (mode == Mode::mutation && row.at("variant") == 0 &&
        ((fast.abi.gp[0] & 255) != 0 || !fast.visit || !fast.callbacks))
        fail("late state input reload");
    s.interrupted += !fast.error.empty();
    s.callbacks += fast.callbacks;
    ++s.compared;
    if (mode == Mode::normal) {
#ifdef WHEEL_DIRECT_TRACE
        std::size_t j = 0;
        bool budget = false;
        for (const auto &w : row.at("writes")) {
            if (w[0] == 0x20fc2a)
                budget = true;
            if (budget ? fast.declined : fast.visit) {
                const auto &e = fast.raw.at(j++);
                if (w[1] != e.address || decode(w[2]) != e.before || decode(w[3]) != e.written)
                    fail("direct stack preimage");
            }
        }
        if (j != fast.raw.size() || j != fast.child_stores)
            fail("raw event count");
        s.raw += j;
#endif
        s.visits += fast.visit;
        s.declines += fast.declined;
        s.skip += fast.skip;
        s.selected += fast.selected;
        s.calls += fast.required.size();
    }
}
} // namespace
int main(int argc, char **argv) {
    Json rows;
    std::ifstream(argv[1]) >> rows;
    Summary s{};
    const int selection = std::stoi(argv[2]);
    Json cost;
    for (const auto &row : rows) {
        const auto id = row.at("id").get<unsigned>();
        try {
            compare(row, Mode::normal, 0, s, selection);
            if (argc > 3 && (id == 0 || id == 1 || id == 2 || id == 3 || id == 4 || id == 5 || id == 6 || id == 7 ||
                             id == 8 || id == 9 || id == 15))
                execute(row, Mode::normal, true, 0, &cost);
            if ((id % 18 <= 2 || id % 18 == 5) && !std::getenv("HALO2_REFERENCE_FRAME_VEHICLE_CONTACT"))
                compare(row, Mode::parent, 0, s, selection);
            if (selection != 3)
                continue;
            for (auto mode : {Mode::watched, Mode::receipt, Mode::serial,          Mode::not_bound,   Mode::invalid,
                              Mode::trace,   Mode::stale,   Mode::changed_pointer, Mode::bad_pointer, Mode::bad_state,
                              Mode::dflag,   Mode::x87,     Mode::mutation,        Mode::late_throw,  Mode::early_throw,
                              Mode::saved,   Mode::moved,   Mode::wrong_pc,        Mode::stale_hint,  Mode::alias})
                compare(row, mode, 0, s, selection);
            for (unsigned i = 1; i <= row.at("writes").size(); ++i)
                compare(row, Mode::guard, i, s, selection);
        } catch (const std::exception &e) {
            std::cerr << "id " << id << " " << e.what() << "\n";
            return 1;
        }
    }
    if ((((selection & 1) != 0) != (s.visits > 0)) || (((selection & 2) != 0) != (s.declines > 0)))
        return 2;
    std::cout << Json{{"parents", s.parents},
                      {"direct_stores", s.raw},
                      {"comparisons", s.compared},
                      {"visits", s.visits},
                      {"skipped", s.skip},
                      {"declines", s.declines},
                      {"selected", s.selected},
                      {"routed", s.calls},
                      {"physical", s.physical},
                      {"stores", s.stores},
                      {"interrupted", s.interrupted},
                      {"guarded", s.guarded},
                      {"disqualified", s.disqualified},
                      {"callbacks", s.callbacks},
                      {"timing", cost}};
}
