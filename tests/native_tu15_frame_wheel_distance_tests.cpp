// Original 20FC01 -> 230F60 through each immediate consumer. The driver
// installs the selected checked World body and supplies independent TU1.5
// stop frames at 20FC0B, 20FC19 and 20FC2A.
#include "native_tu15_motion_transfer_common.hpp"
#include "physics/runtime/native_tu15_frame_vehicle_contact_kernel.hpp"
#include "physics/runtime/native_tu15_frame_world_observed.hpp"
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
#include "distance_world.inc"

enum class Mode {
    normal, parent, watched, guard, interrupt, receipt, serial, not_bound, invalid, trace,
    stale, moved, dflag, x87, wrong_pc, table, alias, shared, cursor, bad_pointer, selector, mutation, late_throw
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

    std::vector<Word> dirty;
    SourceRuntimeMemory::Checkpoint memory;
    std::array<Word, 8> regs{};
    std::string error;
    Word pc{}, top{}, flags{}, id{}, checked{}, callbacks{}, visits{};
    Word calls{}, direct{}, rows{}, stores{};
    std::uint64_t writes{};
    Mode mode{};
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
        if (call.tail) throw std::logic_error("unexpected tail");
        FpScope fp(*abi.floating_point);
        if (call.instruction == 0x20fc06u && call.target == 0x230f60u) {
            if (!timed) ++out->checked;
            ObservedWorldState child{bank, observer, *services, Image::TitleUpdate15};
            child.selected_observation_pcs = true;
            child.load(abi);
            try {
                run_22c660(child);
            } catch (...) {
                abi = child.save();
                throw;
            }
            abi = child.save();
        } else if (call.instruction == 0x20fc1fu && call.target == 0x20fcb0u) {
            MathState child{bank, observer, *services, Image::TitleUpdate15};
            child.load(abi);
            try {
                native_vehicle_contact_updates::Contact{{child}}.visit_contacts();
                if (out->mode == Mode::mutation || out->mode == Mode::late_throw) {
                    ++out->callbacks;
                    w(bank, observer, call.instruction, out->top + 24, 4, 0x7fc00017u);
                    if (out->mode == Mode::late_throw)
                        throw std::runtime_error("after contact");
                }
            } catch (...) {
                abi = child.save();
                throw;
            }
            abi = child.save();
        } else if (call.instruction == 0x20fc2du && call.target == 0x1dd7b0u && out->mode == Mode::parent) {
            ObservedWorldState child{bank, observer, *services, Image::TitleUpdate15};
            child.selected_observation_pcs = true;
            child.load(abi);
            auto remove = [](ObservedWorldState &) { throw std::logic_error("unexpected remove"); };
            auto select = [](ObservedWorldState &s) { native_object_queries::Top<ObservedWorldState>{{s}}.top_entry(); };
            native_contact_pair::Admission<ObservedWorldState>{{{child}}}.check(remove,select);
            abi = child.save();
        } else {
            throw std::logic_error("unexpected target");
        }
    }
    inline static bool timed{};
};

struct Route {
    void operator()(WorldState &s, Word target, Word site) { s.required(site,target,false); }
};
struct Update {
    void operator()(WorldState &s) { throw std::logic_error("unexpected update"); }
};
using Frame = wheel::Frame<wheel::contact::Adapter<WorldState, Route, Update>>;
[[gnu::noinline]] void run(Frame &frame, Word stop, Mode mode = Mode::normal) {
    using enum wheel::logic::Access;
    wheel::logic::Kept kept{};
    frame.refresh(kept);
    halo2::native_object_tick_detail::boundary::Memory<Frame> memory{frame};
    const Word energy = frame.evaluate_energy(kept);
    if (stop == 0x20fc0bu) return;
    const Word kind = memory.load32(alloc_effect_kind, kept.descriptor + wheel::logic::desc_field::effect_kind);
    frame.clear_eax();
    const auto flag = memory.load8(alloc_skip_flag, kept.descriptor + wheel::logic::desc_field::skip_update);
    memory.store32(spill_energy, frame.slot(0x18u), energy);
    if (stop == 0x20fc19u) return frame.publish(0x20fc13u);
    if (mode == Mode::mutation || mode == Mode::late_throw) frame.child_calls = wheel::ChildCalls::routed;
    wheel::logic::visit_contacts(memory, frame, kept, kind, flag);
    frame.reload_energy_xmm0(memory.load32(reload_energy, frame.slot(0x18u)));
    frame.publish(0x20fc24u);
}

struct Summary {
    unsigned parents{}, refused{}, raw{}, compared{}, guarded{}, interrupted{}, physical{}, stores{}, disqualified{},
        calls{}, direct{}, rows{}, checked{}, callbacks{}, visits{}, exceptions{};
};
std::uint64_t now_ns() {
    timespec ts{};
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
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
    const Word top = out.top = abi.gp[4];
    const Word stop = row.at("stop");
    if (mode == Mode::x87) {
        abi.x87_depth = 1;
        abi.x87[0] = -7.0L;
    }
    if (mode == Mode::dflag)
        abi.eflags |= 0x400;
    if (mode == Mode::alias)
        abi.gp[5] = top - 20 - 0x1cu;
    SourceRuntimeMemory bank;
    for (const auto &region : row.at("banks")) {
        const Word address = region.at("address");
        if (mode == Mode::shared && address == stack) {
            auto data = std::make_shared<std::vector<std::byte>>(decode(region.at("before")));
            auto watch = [&](Word at, std::size_t width) { out.guards.emplace_back(at, width); };
            bank.mount(stack, std::make_shared<SourceRuntimeMemoryBacking>(data,*data,watch),
                       Access::ReadWrite, "watched shared stack");
        } else {
            bank.mount(address, decode(region.at("before")), Access::ReadWrite, "wheel distance");
        }
    }
    std::shared_ptr<std::array<Word,3>> origin;
    if (mode == Mode::cursor) {
        origin = std::make_shared<std::array<Word,3>>();
        bank.mount(0x11000000u, std::make_shared<SourceRuntimeMemoryBacking>(
            origin, std::as_writable_bytes(std::span(*origin))), Access::ReadWrite, "instruction alias");
        abi.gp[5] = 0x11000000u - 0x1cu;
    }
    // Only the jump table is read from text in this instruction window.
    std::array<Word,4> jumps{0x23100bu,0x23100bu,0x23100bu,0x23100bu};
    if (mode == Mode::table) jumps[1] = 0x11000000;
    bank.mount(0x231038u, std::as_bytes(std::span(jumps)), Access::ReadOnly, "TU1.5 selector table");
    if (mode == Mode::bad_pointer) {
        const Word bad = 0x11000000;
        bank.write(0x4f54f4u, std::as_bytes(std::span(&bad,1)));
    }
    bool tracing = mode == Mode::trace;
    Word &pc = origin ? (*origin)[0] : out.pc;
    Services live;
    live.instruction = [&](Word site) { pc = site; };
    std::array<Word, 3> sites = literal_sites;
    if (mode == Mode::wrong_pc) sites[0] = 0x230f77u;
    live.instruction_cursor = {
        &pc, &tracing, nullptr, sites, std::this_thread::get_id(), &live.instruction.target_type(), true, true};
    live.required_owner = World{&out, &live};
    live.required_owner_policy = {&live.required_owner.target_type(), std::this_thread::get_id(), &out, World::matches};
    if (mode != Mode::moved)
        PhysicsLiveWorldTu15::seal(live);
    Observer observe;
    if (mode == Mode::watched || mode == Mode::selector || mode == Mode::interrupt)
        observe = [&](const Store &e) {
            out.events.push_back(e);
            if (mode == Mode::selector && e.instruction == 0x20fc01u) {
                ++out.callbacks;
                const Word selector = 3;
                bank.write(top - 4, std::as_bytes(std::span(&selector,1)));
            }
            if (mode == Mode::interrupt && out.events.size() == cutoff)
                throw std::runtime_error("Observed store");
        };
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
    frame.child_calls = candidate && !wheel::disabled() ? wheel::ChildCalls::wheel : wheel::ChildCalls::routed;
    frame.empty = row.at("empty");
    frame.load();
    if (cost) {
        const auto initial = s.save();
        const bool eligible = row.at("eligible");
        for (bool on : {true,false}) {
            out.checked = 0;
            s.load(initial);
            frame.load();
            frame.child_calls = on ? wheel::ChildCalls::wheel : wheel::ChildCalls::routed;
            run(frame,stop);
            require(out.checked == unsigned(!on || !eligible), "unrecognized timing route");
        }
        World::timed = true;
        const auto batch = [&](bool on, unsigned reps) {
            frame.child_calls = on ? wheel::ChildCalls::wheel : wheel::ChildCalls::routed;
            const auto begin = now_ns();
            for (unsigned i = 0; i < reps; ++i) {
                s.load(initial);
                frame.load();
                run(frame,stop);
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
            auto *m = wheel::metrics();
            if (!frame.owner || !m) throw std::logic_error("unbound parent");
            const auto before = m->first + m->second, restored = m->restored;
            const auto calls = m->distance_calls, direct = m->distance_direct;
            const auto rows = m->distance_rows, stores = m->distance_stores;
            wheel::State parent{bank,observe,live,Image::TitleUpdate15};
            parent.load(abi);
            parent.gp[4] = top + 40;
            parent.gp[3] = 0x10000700u;
            const wheel::Request request{row.at("second").get<bool>() ? 0x20ad85u : 0x20ad4cu, parent.gp[3],
                parent.gp[4] + 0x11cu, parent.gp[4] + 0x44u, parent.gp[6], parent.gp[0]};
            const bool accepted = candidate ?
                wheel::deliver<WorldState,wheel::ChildCalls::wheel>(parent,*frame.owner,live,request,route,update) :
                wheel::deliver<WorldState>(parent,*frame.owner,live,request,route,update);
            // The scalar-vector reference switch rejects every ordinary
            // memory view, including the parent's initial 40-byte stack.
            const bool expected = !std::getenv("HALO2_REFERENCE_SCALAR_VECTOR_READS");
            if (accepted != expected || m->first + m->second != before + expected ||
                m->restored != restored + expected || (!expected && serial.load() != 0))
                throw std::logic_error("parent selection");
            counts.distance_calls = m->distance_calls - calls;
            counts.distance_direct = m->distance_direct - direct;
            counts.distance_rows = m->distance_rows - rows;
            counts.distance_stores = m->distance_stores - stores;
            native_frame_tick::copy_live_state(s,parent);
            frame.load();
        } else {
            run(frame, stop, mode);
        }
    } catch (const std::runtime_error &e) {
        out.error = e.what();
    } catch (const std::out_of_range &e) {
        out.error = e.what();
    }
#ifdef WHEEL_DIRECT_TRACE
    Outcome::current = nullptr;
    wheel::Window::probe = nullptr;
#endif
    out.pc = pc;
    out.regs = frame.gp;
    out.flags = frame.flags.bits();
    out.calls = counts.distance_calls;
    out.direct = counts.distance_direct;
    out.rows = counts.distance_rows;
    out.stores = counts.distance_stores;
    out.visits = counts.visits;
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

void compare(const Json &row, Mode mode, unsigned cutoff, Summary &s, bool enabled) {
    const auto base = execute(row, mode, false, cutoff);
    const auto fast = execute(row, mode, true, cutoff);
    const auto fail = [&](const char *what) {
        std::cerr << "row " << row.at("id") << " mode " << unsigned(mode) << " cutoff " << cutoff << " " << what
                  << " " << base.error << " / " << fast.error << " calls " << fast.calls << ", direct " << fast.direct
                  << ", rows " << fast.rows << ", pc " << std::hex << base.pc << "/" << fast.pc << std::dec << '\n';
        differences(base.abi,fast.abi);
        throw std::logic_error(what);
    };
    if (!same(base.abi, fast.abi) || base.error != fast.error || base.pc != fast.pc || base.regs != fast.regs ||
        base.flags != fast.flags || base.dirty != fast.dirty || base.writes != fast.writes || base.events != fast.events ||
        base.guards != fast.guards || base.memory != fast.memory || base.callbacks != fast.callbacks)
        fail("state");
    const bool eligible = enabled && row.at("eligible").get<bool>() &&
                          (mode == Mode::normal || mode == Mode::parent || mode == Mode::mutation || mode == Mode::late_throw);
    if (fast.calls != unsigned(enabled) || fast.direct != unsigned(eligible) || fast.stores != fast.direct * 5 ||
        fast.rows != (eligible ? row.at("players").get<unsigned>() : 0) || fast.checked + fast.direct != base.checked ||
        base.calls || base.direct || base.stores || base.rows)
        fail("route or accounting");
    if (mode == Mode::parent) {
        if (!fast.error.empty()) fail("enclosing wheel");
        if (std::getenv("HALO2_REFERENCE_SCALAR_VECTOR_READS")) {
            if (base.checked || fast.checked || fast.writes) fail("refused wheel");
            ++s.refused;
        } else {
            if (base.checked != 1) fail("missing enclosing wheel");
            ++s.parents;
        }
    }
    if (mode == Mode::normal || mode == Mode::watched) {
        physical(row,fast);
        ++s.physical;
        s.stores += fast.events.size();
        if (mode == Mode::normal) {
            s.calls += fast.calls;
            s.direct += fast.direct;
            s.rows += fast.rows;
            s.checked += fast.checked;
            s.visits += fast.visits;
#ifdef WHEEL_DIRECT_TRACE
            if (fast.raw.size() < fast.stores) fail("missing direct write");
            for (unsigned i = 0; i < fast.stores; ++i) {
                const auto &w = row.at("writes").at(i);
                const auto &e = fast.raw.at(i);
                if (w[1] != e.address || decode(w[2]) != e.before || decode(w[3]) != e.written)
                    fail("direct stack preimage or order");
                ++s.raw;
            }
#endif
        }
    }
    if (mode == Mode::guard) {
        if (fast.guards.size() != cutoff || fast.error != "Rejected store") fail("guard");
        ++s.guarded;
    }
    if (mode == Mode::interrupt) {
        if (fast.events.size() != cutoff || fast.error != "Observed store") fail("observer stop");
        ++s.interrupted;
    }
    if (mode == Mode::shared && fast.guards.size() != 5) fail("shared stack guard");
    if (mode == Mode::table && (fast.error.empty() || fast.pc != 0x231004u)) fail("jump target");
    if (mode == Mode::bad_pointer && (fast.error.empty() || fast.pc != 0x230f77u)) fail("pointer failure");
    if (mode == Mode::selector && (fast.callbacks != 1 || fast.abi.gp[2] != 3)) fail("changed selector");
    if (mode == Mode::mutation && (fast.callbacks != 1 || fast.abi.xmm[0][0] != 0x7fc00017u)) fail("spill reload");
    if (mode == Mode::late_throw && (fast.callbacks != 1 || fast.error != "after contact")) fail("late throw");
    s.exceptions += !fast.error.empty();
    s.callbacks += fast.callbacks;
    s.disqualified += !eligible;
    ++s.compared;
}
} // namespace

int main(int argc, char **argv) {
    Json rows, cost;
    std::ifstream(argv[1]) >> rows;
    Summary s{};
    const bool enabled = std::stoi(argv[2]);
    for (const auto &row : rows) {
        const auto id = row.at("id").get<unsigned>();
        try {
            compare(row, Mode::normal, 0, s, enabled);
            if (id % 3 == 0 && row.at("variant").get<unsigned>() < 3 && !wheel::disabled())
                compare(row, Mode::parent, 0, s, enabled);
            if (!enabled) continue;
            compare(row, Mode::watched, 0, s, enabled);
            for (unsigned i = 1; i <= row.at("writes").size(); ++i) {
                compare(row, Mode::guard, i, s, enabled);
                compare(row, Mode::interrupt, i, s, enabled);
            }
            if (id % 36 == 0) {
                for (auto m : {Mode::receipt, Mode::serial, Mode::not_bound, Mode::invalid, Mode::trace,
                               Mode::stale, Mode::moved, Mode::dflag, Mode::x87, Mode::wrong_pc, Mode::table,
                               Mode::alias, Mode::shared, Mode::cursor, Mode::bad_pointer, Mode::selector})
                    compare(row, m, 0, s, enabled);
            }
            if (id % 36 == 2) {
                compare(row, Mode::mutation, 0, s, enabled);
                compare(row, Mode::late_throw, 0, s, enabled);
            }
            if (argc > 3 && (id == 0 || id == 3 || id == 15 || id == 18 || id == 21 || id == 24))
                execute(row, Mode::normal, true, 0, &cost);
        } catch (const std::exception &e) {
            std::cerr << "id " << id << " " << e.what() << "\n";
            return 1;
        }
    }
    std::cout << Json{{"direct_stores", s.raw},
                      {"parents", s.parents},
                      {"refused", s.refused},
                      {"comparisons", s.compared},
                      {"distance_calls", s.calls},
                      {"distance_direct", s.direct},
                      {"distance_rows", s.rows},
                      {"checked", s.checked},
                      {"direct_visits", s.visits},
                      {"physical", s.physical},
                      {"stores", s.stores},
                      {"interrupted", s.interrupted},
                      {"guarded", s.guarded},
                      {"exceptions", s.exceptions},
                      {"disqualified", s.disqualified},
                      {"callbacks", s.callbacks},
                      {"timing", cost}};
}
