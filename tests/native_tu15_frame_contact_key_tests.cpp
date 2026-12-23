// Compiled by tools/validate_native_frame_contact_key_tu15.py.
#include "physics/runtime/native_tu15_frame_contact_key_scope.hpp"
#include "physics/runtime/native_tu15_frame_moving_shape_types_scope.hpp"
#include "physics/runtime/native_tu15_convex_process_frame.hpp"
#include "physics/runtime/native_tu15_frame_world_contacts.hpp"
#include "physics/runtime/native_tu15_contact_notifications.hpp"
#include "physics/runtime/native_tu15_update_event_service.hpp"
#include "physics/runtime/native_tu15_live_support_fp_scope.hpp"
#include "native_tu15_motion_transfer_common.hpp"

namespace {
using namespace motion_transfer_test;
namespace key = native_frame_contact_key;
namespace shapes = native_frame_moving_shape_types;
using Owner = native_frame_tick::Owner;
#include "contact_reference.inc"

enum class Mode {
    normal, observed, stopped_guard, stopped_store, stopped_child, changed_result, stale, active_fp,
    wrong_executor, nested, bad_extent, watched, split_stack, read_only, foreign_owner, caller_frame,
    missing_candidate, missing_contact, observe_writes, change_argument, change_hierarchy, change_after,
    change_eligible, every_store, parked, tracing, trace_child, unselected, switched, reset, nested_scope,
    collection_root, packet_sp, packet_receiver, packet_overlap, packet_range, packet_unaligned, packet_fp,
    packet_mmx, packet_no_fp, depth_changed,
    wrong_parent_stack, wrong_child_stack, parent_image, parent_fp, parent_mmx, inert_parent,
    nested_confirmation, nested_moving, before_confirmation, late_trace, late_reset, late_policy,
    wrong_site, repeat, enter_fault, exit_fault, push_guard, push_stop, push_trace, push_owner,
    push_restored, push_resumed, push_wrapped, count
};

struct Result {
    Abi abi;
    Word cursor, calls;
    std::uint64_t writes;
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Word> events;
    std::vector<Store> stores;
    std::string fault;
};

struct Fixture {
    SourceRuntimeMemory bank;
    Services services;
    Abi input{};
    Observer observer;
    const Serial *serial{};
    const Mode mode;
    bool prefix;
    Word pc{}, calls{}, stop, ordinal{};
    bool trace{}, second_trace{}, nested_caller_frame{}, guarding{}, watching{};
    unsigned execution_depth{1};
    std::vector<Word> vehicle_input_resets, events;
    std::vector<Store> stores;
    ObservedWorldState *contact{};
    unsigned confirmations{};
    static constexpr Word moving_entry = stack + 0xc00, confirmation = moving_entry - 0x2f0;

    struct Required {
        Fixture *self;
        void operator()(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call,
                        Abi &abi, const Observer &o) const {
            if (call.instruction == 0x2f8e04) {
                require(&m == &self->bank && !call.tail && call.target == 0x30cd00 && self->contact,
                        "Unexpected convex confirmation");
                auto *f = self;
                ++f->confirmations;
                if (f->mode == Mode::push_restored) f->services.required_owner_policy.matches = &Required::matches;
                if (f->mode == Mode::push_resumed) f->second_trace = false;
                if (f->mode >= Mode::push_restored) {
                    // Remove the transient PUSH observer too. The lookup must
                    // be declined solely because the service changed at CALL.
                    source_runtime_unregister_write_observer(f->bank, &f->watching);
                    f->watching = false;
                }
                // Resume the controlled 30CD00 traversal at the finder's 1DD77A CALL.
                f->pc = f->mode == Mode::wrong_site ? 0x1dd77bu : 0x1dd77au;
                if (f->mode == Mode::late_trace) f->second_trace = true;
                if (f->mode == Mode::late_reset) f->vehicle_input_resets.push_back(1);
                if (f->mode == Mode::late_policy) f->services.required_owner_policy.matches = nullptr;
                if (f->mode == Mode::enter_fault) throw std::runtime_error("before predicate");
                f->invoke(*f->contact);
                if (f->mode == Mode::repeat) {
                    f->contact->load(f->input);
                    f->pc = 0x1dd77a;
                    f->invoke(*f->contact);
                }
                if (f->mode == Mode::exit_fault) {
                    f->reject_reentry();
                    throw std::runtime_error("after predicate");
                }
                return;
            }
            require(&m == &self->bank && !call.tail && call.instruction == 0x229644 &&
                    call.target == 0x22e040, "Unexpected required contact child");
            ++self->calls;
            if (self->mode == Mode::late_policy) {
                self->services.required_owner_policy.matches = &Required::matches;
                self->reject_reentry();
                self->services.required_owner_policy.matches = nullptr;
            }
            if (self->mode == Mode::stopped_child) {
                abi.gp[5] ^= 0x7fffffff;
                abi.gp[4] -= 8;
                self->pc = call.target;
                throw std::runtime_error("stopped child");
            }
            selected_live(m, call.target, abi, *abi.floating_point, self->services, o);
            if (self->mode == Mode::changed_result) abi.gp[0] &= ~255u;
            if (self->mode == Mode::trace_child) self->second_trace = true;
            if (self->mode == Mode::change_after) self->put(self->input.gp[4] - 4, 0x93d83fff);
        }
        static bool matches(const Services::RequiredOwner &fn, const void *expected) noexcept {
            const auto *p = fn.target<Required>();
            return p && p->self == expected;
        }
    };

    void reject_reentry() {
        const auto *p = key::Provider::current;
        if (!p) return;
        ObservedWorldState nested(bank, observer, services, SourcePhysicsContactImage::TitleUpdate15);
        nested.selected_observation_pcs = true;
        nested.load(input);
        const auto saved = pc;
        pc = 0x1dd77a;
        require(!p->invoke(p->context, nested, &pc), "Callback inherited confirmation");
        pc = saved;
    }

    static bool valid_frame_transfer(const void *ctx, const Owner &owner, const Services &active) noexcept {
        const auto &self = *static_cast<const Fixture *>(ctx);
        return self.mode != Mode::stale && &active == &self.services && owner.receipts == &self &&
               &owner.bank == &self.bank && &owner.cursor == &self.pc && &owner.serial == self.serial;
    }
    void put(Word address, Word value) { bank.write(address, std::as_bytes(std::span(&value, 1))); }

    Fixture(const Json &row, Mode test, Word interrupt) : mode(test), prefix(row.at("prefix")), stop(interrupt) {
        input.gp = row.at("gp");
        input.xmm = row.at("xmm");
        input.eflags = row.at("eflags");
        input.fs_base = 0x62300000u;
        floating(input, row.at("before_fp"));
        for (const auto &r : row.at("banks")) {
            const Word base = r.at("address");
            auto bytes = decode(r.at("before"));
            if (mode == Mode::split_stack && base == stack) {
                const Word n = input.gp[4] - 52 - base;
                bank.mount(base, std::span(bytes).first(n), Access::ReadWrite, "split begin");
                bank.mount(base + n, std::span(bytes).subspan(n), Access::ReadWrite, "split end");
            } else {
                bank.mount(base, bytes, mode == Mode::read_only && base == stack ?
                           Access::ReadOnly : Access::ReadWrite, "contact test");
            }
        }
        if (mode == Mode::active_fp) { input.x87_depth = 1; input.x87[0] = 33.125L; }
        if (mode == Mode::missing_candidate) input.gp[6] = 0x61001fc6;
        if (mode == Mode::missing_contact) input.gp[3] = 0x61001f64;
        if (mode == Mode::reset) vehicle_input_resets.push_back(1);
        if (mode == Mode::observed || mode == Mode::stopped_store || mode == Mode::change_argument ||
            mode == Mode::change_hierarchy || mode == Mode::change_eligible) {
            observer = [this](const Store &event) {
                stores.push_back(event);
                if (mode == Mode::stopped_store && ++ordinal == stop)
                    throw std::runtime_error("stopped after write");
                if (mode == Mode::change_argument && event.instruction == 0x22df44)
                    put(input.gp[4] - 56, 0);
                if (mode == Mode::change_hierarchy && event.instruction == 0x22e010)
                    put(input.gp[4] - 16, 0x8000);
                if (mode == Mode::change_eligible && event.instruction == 0x22dfe3)
                    put(input.gp[4] - 12, 0x01234567);
            };
        }
        trace = mode == Mode::tracing;
        nested_caller_frame = mode == Mode::caller_frame;
        if (mode == Mode::nested) ++execution_depth;
        services.instruction = [this](Word value) {
            pc = value;
            if (trace || second_trace) events.push_back(pc);
        };
        services.instruction_cursor = {&pc, &trace, &second_trace, literal_sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true, true};
        services.required_owner = Required{this};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          this, &Required::matches};
        PhysicsLiveWorldTu15::seal(services);
        if (mode == Mode::foreign_owner) services.required_owner_policy.owner = &events;
        if (mode == Mode::wrong_executor) services.required_owner_policy.executor = {};
        if (mode == Mode::stopped_child || mode == Mode::changed_result || mode == Mode::trace_child ||
            mode == Mode::change_after)
            services.required_owner_policy.matches = nullptr;
        if (mode == Mode::stopped_guard || mode == Mode::push_guard) {
            source_runtime_register_write_guard(bank, &guarding, [this](Word address, std::size_t bytes) {
                events.insert(events.end(), {pc, address, Word(bytes)});
                if (mode == Mode::push_guard && address == confirmation) throw std::runtime_error("before confirmation");
                if (++ordinal == stop) throw std::runtime_error("stopped before write");
            });
            guarding = true;
        }
        if (mode == Mode::observe_writes || mode == Mode::switched || mode >= Mode::push_stop) {
            source_runtime_register_write_observer(bank, &watching, [this](Word address, std::size_t bytes) {
                events.insert(events.end(), {pc, address, Word(bytes)});
                if (address == confirmation) {
                    require(!key::Provider::current && pc == 0x2f8e04 && bytes == 4, "Early confirmation");
                    if (mode == Mode::push_stop) throw std::runtime_error("after confirmation");
                    if (mode == Mode::push_trace || mode == Mode::push_resumed) second_trace = true;
                    if (mode == Mode::push_owner || mode == Mode::push_restored)
                        services.required_owner_policy.matches = nullptr;
                    if (mode == Mode::push_wrapped) {
                        services.required_owner = [this](auto &m, auto &c, auto &a, auto &o) {
                            auto restored = Required{this};
                            auto held = std::move(services.required_owner);
                            restored.self->services.required_owner = restored;
                            restored(m, c, a, o);
                        };
                    }
                }
                if (mode == Mode::switched && address == input.gp[4] - 60) {
                    services.required_owner = [owner = Required{this}](auto &m, auto &c, auto &a, auto &o) {
                        owner(m, c, a, o);
                        a.gp[0] = 0;
                    };
                }
            });
            watching = true;
        }
    }
    ~Fixture() {
        if (guarding) source_runtime_unregister_write_guard(bank, &guarding);
        if (watching) source_runtime_unregister_write_observer(bank, &watching);
    }

    void invoke(ObservedWorldState &s) const {
        if (!prefix) return run_2295f0(s);
        // End immediately after the predicate's RET to check the full
        // result, including flags and scratch registers the caller kills.
        using namespace native_frame_world_contacts;
        const auto child = [](ObservedWorldState &v, Word site, Word target) { dispatch(v,target,site,false); };
        Contacts<ObservedWorldState> frame{{{s, child, 0x22def0, 0x22dff9, 0x4900}}};
        if (reference_mode() || !frame.admit()) return original_prefix(s);
        if (!key::apply(frame)) frame.checked_match_key();
    }
    Owner owner(Serial &number) {
        return {bank, number, mode == Mode::parked ? nullptr : this,
                pc, mode == Mode::bad_extent ? input.gp[4] : stack, stack + 0x1000,
                [](const void *p, Word, std::size_t) noexcept {
                    return static_cast<const Fixture *>(p)->mode != Mode::watched;
                }};
    }
    void moving_contact(ObservedWorldState &s, bool enabled, Serial &number) {
        auto entry = moving_entry;
        if (mode == Mode::packet_unaligned) ++entry;
        if (mode == Mode::packet_range) entry = stack + 0xff0;
        if (mode == Mode::wrong_child_stack) entry = stack + 0xaf0;
        std::optional<shapes::Scope<Fixture>> root, nested;
        if (enabled && mode != Mode::inert_parent)
            root.emplace(owner(number), services, *this, *input.floating_point, entry);
        if (mode == Mode::nested_moving && enabled)
            nested.emplace(owner(number), services, *this, *input.floating_point, entry);
        auto *prior = key::Provider::current;
        WorldState parent(bank, observer, services, mode == Mode::parent_image ?
                          SourcePhysicsContactImage::MapPack11 : SourcePhysicsContactImage::TitleUpdate15);
        parent.load(input);
        parent.gp[4] = entry - 0x2f0 + (mode == Mode::wrong_parent_stack ? 4 : 0);
        if (mode == Mode::parent_fp) parent.fp.push(7.0L);
        if (mode == Mode::parent_mmx) parent.active_mmx.emplace();
        contact = &s;
        auto dispatch = [&](WorldState &state, Word target, Word site, bool tail) {
            state.required(site, target, tail);
        };
        auto child = [&](WorldState &state, Word target, Word site, bool tail) {
            if (mode == Mode::nested_confirmation) return shapes::confirm(state, dispatch);
            dispatch(state, target, site, tail);
        };
        if (mode == Mode::before_confirmation) return invoke(s);
        try {
            if (mode >= Mode::push_guard) {
                parent.gp[4] += 4;
                native_convex_process_prefix_detail::Contact<WorldState>{{parent}}.confirm(child);
            } else shapes::confirm(parent, child);
        } catch (...) {
            require(key::Provider::current == prior, "Leaked stopped confirmation");
            throw;
        }
        require(key::Provider::current == prior && confirmations == 1, "Wrong confirmation owner");
    }
    Result run(bool enabled, bool collection = false, bool moving = false) {
        if ((collection || moving) && mode != Mode::collection_root) ++execution_depth;
        Serial number(bank, mode == Mode::every_store ? Serial::Visibility::EveryStore :
                                                      Serial::Visibility::CallBoundary);
        serial = &number;
        const auto before = serial->load();
        std::string fault;
        Abi result;
        {
            std::optional<key::Scope<Fixture>> scope, nested;
            if (enabled && collection) {
                auto entry = input;
                entry.gp[4] = stack + 0xc00;
                if (mode == Mode::packet_overlap) entry.gp[4] = input.gp[4] + 4;
                if (mode == Mode::packet_range) entry.gp[4] = stack + 0xff0;
                if (mode == Mode::packet_unaligned) ++entry.gp[4];
                if (mode == Mode::packet_fp) entry.x87_depth = 1;
                if (mode == Mode::packet_mmx) entry.active_mmx.emplace();
                if (mode == Mode::packet_no_fp) entry.floating_point.reset();
                NativeTu15CollectionInputs packet{entry.gp[4], entry.gp[1], 1, 2, 3, 4};
                if (mode == Mode::packet_sp) packet.stack += 4;
                if (mode == Mode::packet_receiver) ++packet.receiver;
                scope.emplace(owner(number), services, *this, packet, entry);
            } else if (enabled && !moving) scope.emplace(owner(number), services, *this);
            if (mode == Mode::depth_changed) ++execution_depth;
            if (mode == Mode::nested_scope && enabled) nested.emplace(owner(number), services, *this);
            native_live_support::FpScope environment(*input.floating_point);
            ObservedWorldState s(bank, observer, services, SourcePhysicsContactImage::TitleUpdate15);
            s.selected_observation_pcs = mode != Mode::unselected;
            s.load(input);
            try { if (moving) moving_contact(s, enabled, number); else invoke(s); }
            catch (const std::exception &e) { fault = e.what(); }
            result = s.save();
        }
        require(!key::Provider::current && !shapes::Provider::current, "Leaked predicate scope");
        return {result, pc, calls, serial->load() - before, bank.checkpoint(), events, stores, fault};
    }
};

std::vector<Store> stream(const Json &row) {
    std::vector<Store> result;
    for (const auto &item : row.at("stores"))
        result.push_back({item[0], item[1], decode(item[2]), decode(item[3])});
    return result;
}

void physical(const Json &row, const std::vector<Store> &stores, Fixture &current, const Result &result) {
    Abi expected = current.input;
    expected.gp = row.at("final_gp");
    expected.eflags = row.at("final_eflags");
    expected.xmm = row.at("final_xmm");
    floating(expected, row.at("final_fp"));
    if (!same(expected, result.abi)) {
        differences(expected, result.abi);
        throw std::runtime_error("Original CPU differs " + row.at("name").get<std::string>());
    }
    require(result.fault.empty() && result.writes == stores.size(), "Physical store count");
    require(result.cursor == row.at("exit"), "Wrong return or branch");
    if (current.mode == Mode::observed) require(result.stores == stores, "Physical ordered stores");
    for (const auto &r : row.at("banks")) {
        auto bytes = decode(r.at("before"));
        const Word base = r.at("address");
        for (const auto &store : stores) {
            if (store.address < base || store.address >= base + bytes.size()) continue;
            const auto offset = store.address - base;
            require(offset <= bytes.size() - store.written.size() &&
                    std::ranges::equal(store.before, std::span(bytes).subspan(offset, store.before.size())),
                    "Physical store preimage");
            std::memcpy(bytes.data() + offset, store.written.data(), store.written.size());
        }
        require(std::ranges::equal(bytes, current.bank.view(base, bytes.size())), "Physical memory differs");
    }
}

// A production observer forces checked execution. Run the same direct
// operation against a recorder too, so an overwritten push (22DEF0)
// cannot pass on the strength of final memory and the write count.
struct Recorder {
    Fixture &fixture;
    bool store(Word address, std::span<const std::byte> value) {
        const auto bytes = fixture.bank.view(address, value.size());
        fixture.stores.push_back({fixture.pc, address, {bytes.begin(),bytes.end()}, {value.begin(),value.end()}});
        fixture.bank.write(address, value);
        return true;
    }
};

std::size_t direct_stream(const Json &row, const std::vector<Store> &stores) {
    Fixture fixture(row, Mode::normal, 0);
    native_live_support::FpScope environment(*fixture.input.floating_point);
    WorldState s(fixture.bank, fixture.observer, fixture.services, SourcePhysicsContactImage::TitleUpdate15);
    s.load(fixture.input);
    const key::Comparison test{key::Key::contact(fixture.bank.view(s.gp[3],158)),
                              key::Key::candidate(fixture.bank.view(s.gp[6],60))};
    Recorder recorder{fixture};
    const bool match = test.run(s, recorder, fixture.pc);
    const auto count = 18 + 6*unsigned(test.pairs);
    require(test.indexed == row.at("indexed") && test.pairs == row.at("pair") && match == row.at("matched") &&
            count <= stores.size() && std::ranges::equal(fixture.stores, std::span(stores).first(count)),
            "Direct predicate ordered writes");
    return count;
}

struct Totals {
    std::uint64_t comparisons{}, direct{}, indexed{}, pairs{}, matches{}, stopped{}, prefixes{}, observed{}, recorded{};
    std::uint64_t collection_direct{}, moving_direct{};
    void compare(const Json &row, const std::vector<Store> &stores, Mode mode, bool enabled, Word stop,
                 bool collection, bool moving) {
        Fixture baseline(row, mode, stop), candidate(row, mode, stop);
        const auto checked = baseline.run(false, collection, moving);
        const auto actual = candidate.run(true, collection, moving);
        const bool eligible = enabled && row.at("direct").get<bool>();
        const unsigned selected = !eligible ? 0u : mode == Mode::repeat ? 2u :
                                  unsigned(mode == Mode::normal || mode == Mode::exit_fault);
        if (!same(checked.abi, actual.abi) || checked.memory != actual.memory ||
            checked.cursor != actual.cursor || checked.events != actual.events ||
            checked.writes != actual.writes || checked.fault != actual.fault || checked.stores != actual.stores ||
            checked.calls != actual.calls + selected) {
            differences(checked.abi, actual.abi);
            std::cerr << "case " << row.at("name") << " mode " << unsigned(mode) << " stop " << stop
                      << " calls " << checked.calls << "/" << actual.calls << " faults "
                      << checked.fault << "/" << actual.fault << '\n';
            throw std::runtime_error("Checked dispatch differs");
        }
        if (mode == Mode::normal || mode == Mode::observed) {
            physical(row, stores, candidate, actual);
            require(checked.calls == 1, "Missing checked call");
            if (mode == Mode::observed && !collection && !moving) observed += stores.size();
        }
        if (mode == Mode::missing_candidate)
            require(!actual.fault.empty() && actual.cursor == 0x22def1, "Candidate fault");
        if (mode == Mode::missing_contact)
            require(!actual.fault.empty() && actual.cursor == 0x22def5, "Contact fault");
        if (mode == Mode::read_only)
            require(!actual.fault.empty() && actual.cursor == 0x22def0 && !actual.writes, "Read-only stack");
        if (mode == Mode::change_argument || mode == Mode::change_hierarchy ||
            mode == Mode::changed_result || mode == Mode::switched)
            require(actual.fault.empty() && actual.cursor == 0x22dff9 && !(actual.abi.gp[0] & 255),
                    "Ignored mutable predicate");
        if (mode == Mode::change_after)
            require(!actual.fault.empty() && actual.cursor == 0x22e0f9, "Ignored reloaded first object");
        if (mode == Mode::change_eligible)
            require(actual.fault.empty() && actual.abi.gp[7] == 0x01234567, "Ignored callback stack mutation");
        if (mode == Mode::observe_writes) require(actual.events.size() == 3*stores.size(), "Mutation observations");
        if (mode == Mode::trace_child)
            require(!actual.events.empty() && actual.events.front() == 0x22df49 &&
                    actual.events.back() == 0x22dff1, "Trace continuation");
        if (mode == Mode::stopped_child)
            require(actual.cursor == 0x22e040 && actual.fault == "stopped child" &&
                    actual.abi.gp[4] == candidate.input.gp[4] - 68 &&
                    actual.abi.gp[5] == (0xc1900002u ^ 0x7fffffffu), "Stopped required owner");
        if (mode == Mode::repeat) require(checked.calls == 2 && actual.writes == 2*stores.size(), "Repeated row");
        if (mode == Mode::enter_fault) require(actual.fault == "before predicate" && !actual.writes, "Entry interruption");
        if (mode == Mode::exit_fault) require(actual.fault == "after predicate" && actual.writes == stores.size(),
                                              "Exit interruption");
        if (mode == Mode::late_trace || mode == Mode::push_trace)
            require(actual.events.size() > 3, "Activated trace");
        if (mode == Mode::parent_mmx) require(!actual.fault.empty() && !actual.writes, "MMX parent");
        if (mode == Mode::push_guard || mode == Mode::push_stop)
            require(actual.cursor == 0x2f8e04 && actual.writes == unsigned(mode == Mode::push_stop) &&
                    actual.fault == (mode == Mode::push_stop ? "after confirmation" : "before confirmation") &&
                    !candidate.confirmations, "Interrupted confirmation PUSH");
        if (mode != Mode::push_stop && mode != Mode::push_guard && mode != Mode::enter_fault &&
            mode != Mode::exit_fault && mode != Mode::parent_mmx &&
            mode != Mode::stopped_child && mode != Mode::read_only && mode != Mode::change_after &&
            mode != Mode::missing_candidate && mode != Mode::missing_contact &&
            mode != Mode::stopped_guard && mode != Mode::stopped_store)
            require(actual.fault.empty(), "Unexpected checked-path interruption");
        if (mode == Mode::stopped_guard || mode == Mode::stopped_store) {
            require(!actual.fault.empty() && actual.cursor == stores[stop - 1].instruction &&
                    actual.writes == stop - unsigned(mode == Mode::stopped_guard), "Interrupted store prefix");
            if (mode == Mode::stopped_store)
                require(std::ranges::equal(actual.stores, std::span(stores).first(stop)), "Observer prefix");
            ++prefixes;
        }
        ++comparisons;
        stopped += !actual.fault.empty();
        if (selected) {
            direct += selected;
            collection_direct += selected * collection;
            moving_direct += selected * moving;
            pairs += selected * row.at("pair").get<bool>();
            indexed += selected * row.at("indexed").get<bool>();
            matches += selected * row.at("matched").get<bool>();
            recorded += selected * direct_stream(row, stores);
        }
    }
};
} // namespace

int main(int argc, char **argv) try {
    require(argc == 3, "Expected input file and direct/control selector");
    const auto rows = Json::parse(std::ifstream(argv[1]));
    const auto selector = std::string_view(argv[2]);
    Totals totals;
    for (int route : {0, 1, 2}) for (const auto &row : rows) {
        const bool moving = route == 2, collection = route == 1;
        const bool enabled = selector == "direct" || (!moving && selector == "no-moving");
        const auto stores = stream(row);
        totals.compare(row, stores, Mode::normal, enabled, 0, collection, moving);
        totals.compare(row, stores, Mode::observed, enabled, 0, collection, moving);
        const auto id = row.at("id").get<unsigned>();
        if (enabled && (id == 1 || id == 21)) {
            for (Word stop = 1; stop <= stores.size(); ++stop) {
                totals.compare(row, stores, Mode::stopped_guard, true, stop, collection, moving);
                totals.compare(row, stores, Mode::stopped_store, true, stop, collection, moving);
            }
        }
        if (enabled && id == 1) {
            require(row.at("pair") && row.at("eligible") && row.at("exit") == 0x22dff1, "Required positive control");
            const auto end = moving ? Mode::count : collection ? Mode::wrong_parent_stack : Mode::collection_root;
            for (unsigned n = unsigned(Mode::stopped_child); n < unsigned(end); ++n) {
                const auto mode = Mode(n);
                if (moving && ((mode >= Mode::packet_sp && mode <= Mode::packet_overlap) ||
                               (mode >= Mode::packet_fp && mode <= Mode::packet_no_fp))) continue;
                totals.compare(row, stores, mode, true, 0, collection, moving);
            }
        }
    }
    const auto *m = key::metrics();
    require(m && m->direct == totals.direct && m->calls == m->direct + m->policy + m->inputs + m->writes &&
            m->indexed == totals.indexed && m->pairs == totals.pairs && m->indexed + m->pairs <= m->direct &&
            m->matches == totals.matches && m->stores == totals.recorded && m->stores == 18*m->direct + 6*m->pairs &&
            m->arguments == 11*m->direct + 4*m->pairs && m->moving_direct == totals.moving_direct &&
            m->moving_calls >= m->moving_direct && m->moving_calls <= m->calls, "Contact comparison accounting");
    std::cout << Json{{"comparisons",totals.comparisons},{"direct",totals.direct},{"all_stops",totals.stopped},
                      {"collection_direct",totals.collection_direct},{"moving_direct",m->moving_direct},
                      {"moving_calls",m->moving_calls},
                      {"interrupted_stores",totals.prefixes},{"observed",totals.observed},
                      {"policy",m->policy},{"inputs",m->inputs},{"calls",m->calls},
                      {"indexed",m->indexed},{"pairs",m->pairs},{"matches",m->matches},{"arguments",m->arguments},
                      {"writes",m->writes},{"stores",m->stores},{"recorded",totals.recorded}} << '\n';
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
