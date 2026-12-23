// Compiled by tools/validate_native_frame_instance_query_tu15.py.
#include "native_tu15_motion_transfer_common.hpp"
#include "halo2/detail/source_runtime_excluded_writes.hpp"
#include "physics/runtime/native_tu15_frame_instance_query_scope.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <ctime>
#include <cstdio>
namespace halo2 {
void run_ordinary_query(SourcePhysicsContactMemory &, SourcePhysicsContactRuntimeAbi &,
                        SourcePhysicsFactoryFloatingPoint, const SourcePhysicsContactRuntimeServices &,
                        const SourcePhysicsContactRecordObserver &);
}
namespace {
using namespace motion_transfer_test;
namespace q = native_frame_instance_query;
namespace world = native_world_leaves_detail;
namespace logic = world::logic::structure_aabb_query;
using Owner = native_frame_tick::Owner;
struct S : physics_world_runtime_detail::WorldState {
    using WorldState::WorldState;
    bool selected_observation_pcs = true;
};
constexpr SourcePhysicsFactoryFloatingPoint controls{0x27f, 0x1f80};

enum class Mode {
    normal,
    observe,
    guard,
    stop_observer,
    stale,
    nested,
    wrong_executor,
    active_fp,
    unsealed,
    wrong_cursor,
    redirected,
    replaced,
    lost_owner,
    watched,
    split,
    changed_image,
    no_controls,
    active_mmx,
    wrong_depth,
    alias_table,
    alias_shape,
    rewritten_return,
    child_trace,
    stop_child,
    changed_fp,
    stop_fp,
    status_only,
    unreadable,
    read_only,
    changed_code,
    bad_code,
    no_world,
    no_capture,
    traced,
    cold,
    bad_inputs,
    switched_guard,
    switched_owner,
    nested_scope,
    stop_late_guard,
    broken_restore,
    check_regs,
    watch_stop,
    watch_mutate,
    changes_depth,
    late_nested,
    collection,
    other_receiver,
    other_stack,
    unaligned_stack,
    pending_provider,
    other_child,
    other_hits,
    other_ebp,
    no_packet_fp,
    packet_x87,
    packet_mmx,
    packet_control,
    packet_depth,
    packet_changed,
    packet_nested,
    packet_limit,
    packet_observer,
    packet_cursor,
    packet_watched,
    image_ranges,
    split_slot,
    split_mask,
    missing_slot,
    missing_mask,
    count
};
struct Result {
    Abi abi;
    std::array<Word, 4> hardware;
    Word cursor;
    std::uint64_t writes;
    SourceRuntimeMemory::Checkpoint memory;
    std::string fault;
};
struct Fixture {
    SourceRuntimeMemory bank;
    Services services;
    Observer observer;
    Abi input{};
    std::optional<Abi> boundary;
    bool trace{}, second{}, nested_caller_frame{}, recording{}, watching{};
    unsigned execution_depth = 1;
    std::vector<Word> vehicle_input_resets, events;
    std::vector<Store> stores;
    Word pc{}, calls{}, mopps{}, stops{}, stop{}, guarded{}, indirect{};
    const Serial *serial{};
    Mode mode{};
    Word top, shape, table, hits, parent{};
    SourcePhysicsFactoryFloatingPoint controls{};
    static inline thread_local Fixture *current{};
    static void enter(q::State &s, q::Transfer &x) {
        current->switch_guard();
        q::enter(s, x);
    }
    void switch_guard() {
        if (mode == Mode::switched_guard || mode == Mode::switched_owner || mode == Mode::stop_late_guard)
            guard();
    }
    struct Required {
        Fixture *self;
        void operator()(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &c, Abi &a,
                        const Observer &o) const {
            require(&m == &self->bank && !c.tail, "Invalid required owner");
            auto &f = *self;
            const auto mode = f.mode;
            if (c.instruction == 0x1f262e && c.target == 0x2e9640) {
                ++f.calls;
                f.switch_guard();
                run_ordinary_query(m, a, f.controls, f.services, o);
                return;
            }
            if (c.instruction == 0x1f262e && (mode == Mode::redirected || mode == Mode::alias_table)) {
                f.indirect = c.target;
                a.gp[4] += 20;
                return;
            }
            if (c.instruction == 0x30a1cb && c.target == 0x309940) {
                ++f.mopps;
                f.boundary = a;
                if (mode == Mode::rewritten_return)
                    f.put(f.top - 20, 0x18521456);
                if (mode == Mode::broken_restore)
                    f.put(f.top - 24, 0x18521456);
                if (mode == Mode::child_trace)
                    f.second = true;
                if (mode == Mode::check_regs) {
                    a.gp[0] = 0x3f800000;
                    a.eflags ^= 0x41;
                    a.fs_base += 0x434;
                    a.xmm[2][2] ^= 0xfff0012;
                }
                if (mode == Mode::changed_fp || mode == Mode::stop_fp) {
                    a.floating_point->x87_control_word = 0x77f;
                    a.floating_point->mxcsr = 0x3fb1u;
                    a.x87_status ^= 0x0035u;
                }
                if (mode == Mode::status_only)
                    a.x87_status ^= 0x0035u;
                if (mode == Mode::stop_child || mode == Mode::stop_fp) {
                    a.gp[4] += 4;
                    throw std::runtime_error("stopped in traversal");
                }
                a.gp[4] += 12;
                return;
            }
            throw std::runtime_error("wrong target");
        }
        static bool matches(const Services::RequiredOwner &f, const void *context) noexcept {
            const auto *p = f.target<Required>();
            return p && p->self == context;
        }
    };
    static bool valid_frame_transfer(const void *ctx, const Owner &owner, const Services &svc) noexcept {
        const auto &w = *static_cast<const Fixture *>(ctx);
        return w.mode != Mode::stale && owner.receipts == ctx && &owner.bank == &w.bank &&
               &owner.cursor == &w.pc && &owner.serial == w.serial && &w.services == &svc &&
               svc.immutable_instruction_cursor.identifies(svc) && Required::matches(svc.required_owner, ctx);
    }
    static bool unwatched(const void *ctx, Word, std::size_t) noexcept {
        const auto mode = static_cast<const Fixture *>(ctx)->mode;
        return mode != Mode::watched && mode != Mode::packet_watched;
    }
    void put(Word at, Word v) { bank.write(at, std::as_bytes(std::span(&v, 1))); }
    void guard() {
        source_runtime_register_write_guard(bank, this, [this](Word at, std::size_t count) {
            events.insert(events.end(), {pc, at, Word(count)});
            if (++guarded == stop)
                throw std::runtime_error("guard stopped");
            if (guarded != 1)
                return;
            if (mode == Mode::switched_owner)
                services.required_owner = {};
            if (mode == Mode::switched_guard)
                put(top - 4, 0x71717171);
        });
        recording = true;
    }

    // Exclude progressively less of the descending setup from observation.
    // At the first included word, either interrupt or rewrite arguments in
    // the *active* frame. That frame changes at the constructor call.
    std::array<Word, 9> mutation_offsets{24, 100, 104, 108, 112, 116, 120, 124, 240};
    void install_watch() {
        const auto threshold = top - mutation_offsets.at(stop - 1) + 4;
        source_runtime_register_write_observer(bank, this,
                                               halo2::detail::SourceRuntimeExcludedWrites(
                                                   threshold, stack + 4096, [this](Word at, std::size_t bytes) {
                                                       events.insert(events.end(), {pc, at, Word(bytes)});
                                                       if (++guarded != 1)
                                                           return;
                                                       if (at != top - mutation_offsets.at(stop - 1))
                                                           throw std::runtime_error("wrong partial write");
                                                       if (mode == Mode::watch_stop)
                                                           throw std::runtime_error("stopped boundary");
                                                       const Word packet = top - (at <= top - 124 ? 96u : 0u);
                                                       put(packet - 4, 0x71717171);
                                                       put(packet - 8, 0x3f800000);
                                                       put(packet - 12, top + 0x60);
                                                       put(packet - 16, top + 0x30);
                                                   }));
        watching = true;
    }
    Fixture(const Json &row, Mode m, Word failure = 0) : stop(failure), mode(m) {
        input.gp = row.at("gp");
        input.xmm = row.at("xmm");
        input.eflags = row.at("eflags");
        input.fs_base = 0x62300000u;
        floating(input, row.at("before_fp"));
        controls = *input.floating_point;
        table = input.gp[0];
        shape = input.gp[1] + 0x50;
        top = input.gp[4];
        hits = input.gp[6];
        if (mode >= Mode::collection && mode < Mode::image_ranges) {
            const Word alignment = row.at("id").get<Word>() - 24u;
            require(alignment < 4u, "wrong collection case");
            parent = top + 0x844u + alignment * 4u;
            execution_depth = mode == Mode::packet_depth ? 1 : 2;
            if (mode == Mode::other_hits)
                hits = input.gp[6] += 4;
            if (mode == Mode::other_ebp)
                input.gp[5] += 4;
        }
        for (const auto &region : row.at("banks")) {
            const Word base = region.at("address");
            auto data = decode(region.at("before"));
            if ((mode >= Mode::image_ranges || mode == Mode::collection) && base == 0x461000u) {
                // The live slot (461F30+2C) and absolute-value mask are in the same
                // image page. A complete operand may be smaller than a page.
                require(table == 0x461f30u, "wrong image table");
                auto section = [&](Word offset, Word end) {
                    bank.mount(base + offset, std::span(data).subspan(offset, end - offset),
                               Access::ReadOnly, "query image");
                };
                const Word mask_end = mode == Mode::split_mask || mode == Mode::missing_mask ? 0x95f : 0x960;
                const Word slot_end = mode == Mode::split_slot || mode == Mode::missing_slot ? 0xf5f : 0xf60;
                section(0, 0x950);
                section(0x950, mask_end);
                section(mode == Mode::missing_mask ? 0x960 : mask_end, 0xf5c);
                section(0xf5c, slot_end);
                section(mode == Mode::missing_slot ? 0xf60 : slot_end, 0x1000);
                require(!bank.direct_page(table + 44, 4) && !bank.direct_page(0x461950, 16), "whole image page");
            } else if (mode == Mode::split && base == stack) {
                const auto off = top - 64u - base;
                bank.mount(base, std::span(data).first(off), Access::ReadWrite, "low");
                bank.mount(base + off, std::span(data).subspan(off), Access::ReadWrite, "high");
            } else
                bank.mount(base, data,
                           mode == Mode::read_only && base == stack ? Access::ReadOnly : Access::ReadWrite,
                           "instance");
        }
        if (mode == Mode::active_fp) {
            input.x87_depth = 1;
            input.x87[0] = 1.375L;
        }
        if (mode == Mode::active_mmx) {
            input.active_mmx.emplace();
            input.x87_status &= ~0x3800u;
        }
        if (mode == Mode::alias_table)
            table = input.gp[0] = top - 16u - 44u;
        if (mode == Mode::alias_shape) {
            shape = top - 4u - 16u;
            input.gp[1] = shape - 0x50;
        }
        if (mode == Mode::bad_code)
            put(shape + 16, 0x91919191);
        if (mode == Mode::changed_code)
            put(shape + 16, top - 64u);
        if (mode == Mode::unreadable)
            table = input.gp[0] = 0x93939393u;
        if (mode == Mode::redirected)
            put(table + 44u, 0x11223344);
        if (mode == Mode::nested)
            nested_caller_frame = true;
        if (mode == Mode::wrong_depth)
            execution_depth = 2;
        if (mode == Mode::traced)
            trace = true;
        if (mode == Mode::bad_inputs)
            hits += 8;
        services.instruction = [this](Word site) {
            pc = site;
            events.push_back(site);
        };
        services.instruction_cursor = {&pc,
                                       &trace,
                                       &second,
                                       literal_sites,
                                       std::this_thread::get_id(),
                                       &services.instruction.target_type(),
                                       true,
                                       true};
        services.required_owner = Required{this};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          this, &Required::matches};
        if (mode == Mode::wrong_executor)
            services.required_owner_policy.executor = {};
        if (mode == Mode::replaced)
            services.required_owner = [old = Required{this}](auto &m, const auto &c, auto &a, const auto &o) {
                old(m, c, a, o);
                a.gp[0] ^= 0x11111111;
            };
        if (mode == Mode::lost_owner)
            services.required_owner = {};
        if (mode != Mode::unsealed)
            PhysicsLiveWorldTu15::seal(services);
        if (mode == Mode::observe || mode == Mode::stop_observer || mode == Mode::packet_observer)
            observer = [this](const Store &e) {
                stores.push_back(e);
                if (++stops == stop)
                    throw std::runtime_error("observer stopped");
            };
        if (mode == Mode::guard)
            guard();
        if (mode == Mode::watch_stop || mode == Mode::watch_mutate)
            install_watch();
    }
    ~Fixture() {
        if (watching)
            source_runtime_unregister_write_observer(bank, this);
        if (recording)
            source_runtime_unregister_write_guard(bank, this);
    }
    [[gnu::noinline]] void run(S &s) {
        world::Publication pub{&pc, {}};
        world::Port<S> p{s, pub, nullptr};
        auto call = [](auto &s, Word t, Word site) { s.required(site, t, false); };
        struct Route {
            decltype(call) dispatch;
        } route{call};
        world::AabbQueryAbi<S, Route> frame{p, route, s.gp[5], top};
        world::Memory<decltype(p), decltype(frame)> memory{p, frame};
        pc = mode == Mode::wrong_cursor || mode == Mode::packet_cursor ? 0x1f6efdu - 1 : 0x1f6efdu;
        try {
            logic::dispatch_instance(memory, frame, frame.local, table, shape, hits, s.gp[7] - 1u);
        } catch (...) {
            p.abandon();
            throw;
        }
        p.abandon();
    }

    Result execute(bool enabled) {
        current = this;
        physics_step_detail::FpScope scope(controls);
        Serial writes(bank, Serial::Visibility::CallBoundary);
        serial = &writes;
        Owner permit{bank, writes, this, pc, stack, stack + 4096, &unwatched};
        S s{bank, observer, services,
            mode == Mode::changed_image ? SourcePhysicsContactImage::MapPack11
                                        : SourcePhysicsContactImage::TitleUpdate15};
        s.selected_observation_pcs = mode != Mode::no_capture;
        s.load(input);
        if (mode != Mode::cold && mode != Mode::guard && mode != Mode::read_only) {
            Word word;
            std::memcpy(&word, bank.view(stack + 0xf00, 4).data(), 4);
            put(stack + 0xf00, word);
        }
        const auto before = writes.load();
        std::string fault;
        {
            std::optional<q::Scope<Fixture>> previous, use, nested;
            if (enabled && mode == Mode::pending_provider) {
                execution_depth = 1;
                previous.emplace(permit, services, *this, controls, enter);
                execution_depth = 2;
            }
            const auto *prior = q::Provider::current;
            if (enabled && parent) {
                NativeTu15CollectionInputs packet{parent, 0x610000c0, 0, 0, 0, 0};
                if (mode == Mode::other_child)
                    packet.stack += 16;
                if (mode == Mode::unaligned_stack)
                    ++packet.stack;
                auto origin = input;
                origin.gp[4] = packet.stack;
                origin.gp[1] = packet.receiver;
                if (mode == Mode::other_receiver)
                    ++origin.gp[1];
                if (mode == Mode::other_stack)
                    origin.gp[4] += 4;
                if (mode == Mode::no_packet_fp)
                    origin.floating_point.reset();
                if (mode == Mode::packet_x87)
                    origin.x87_depth = 1;
                if (mode == Mode::packet_mmx)
                    origin.active_mmx.emplace();
                if (mode == Mode::packet_control)
                    origin.floating_point->mxcsr = 0;
                if (mode == Mode::packet_limit)
                    permit.high = packet.stack + 19;
                use.emplace(permit, services, *this, packet, origin);
                if (mode == Mode::packet_changed)
                    execution_depth = 1;
                if (mode == Mode::packet_nested)
                    nested_caller_frame = true;
            } else if (enabled && mode != Mode::no_world)
                use.emplace(permit, services, *this, controls, enter);
            auto *old = q::Provider::current;
            if (enabled && mode == Mode::no_controls)
                nested.emplace(permit, services, *this, SourcePhysicsFactoryFloatingPoint{0, 0}, enter);
            if (enabled && mode == Mode::nested_scope)
                nested.emplace(permit, services, *this, controls, enter);
            if (mode == Mode::changes_depth)
                execution_depth = 2;
            if (mode == Mode::late_nested)
                nested_caller_frame = true;
            try {
                run(s);
            } catch (const std::exception &e) {
                fault = e.what();
            }
            nested.reset();
            require(q::Provider::current == old, "nested scope leaked");
            use.reset();
            require(q::Provider::current == prior, "previous provider lost");
        }
        require(!q::Provider::current, "scope leaked");
        std::array<Word, 7> raw{};
        asm volatile("fnstenv %0\n\tfldenv %0" : "=m"(raw)::"memory");
        const std::array<Word, 4> hw{raw[0] & 65535u, raw[1] & 65535u, raw[2] & 65535u, _mm_getcsr()};
        return {s.save(), hw, pc, writes.load() - before, bank.checkpoint(), fault};
    }
};
void physical(const Json &row, Fixture &current, const Result &result) {
    require(result.fault.empty(), "physical fault");
    require(current.boundary.has_value(), "missed MOPP traversal");
    Abi expected = current.input;
    expected.gp = row.at("final_gp");
    expected.xmm = row.at("final_xmm");
    expected.eflags = row.at("final_eflags");
    floating(expected, row.at("final_fp"));
    if (!same(expected, *current.boundary)) {
        differences(expected, *current.boundary);
        for (unsigned i = 0; i < 8; ++i)
            for (unsigned j = 0; j < 4; ++j)
                if (expected.xmm[i][j] != current.boundary->xmm[i][j])
                    std::cerr << "lane " << i << "." << j << " " << std::hex << expected.xmm[i][j] << " vs "
                              << current.boundary->xmm[i][j] << std::dec << "\n";
        std::cerr << "case " << row.at("name") << "\n";
        throw std::runtime_error("Physical CPU");
    }
    std::vector<Store> stores;
    for (const auto &w : row.at("stores")) {
        const Word pc = w[0], base = w[1];
        auto before = decode(w[2]), written = decode(w[3]);
        for (std::size_t i = 0; i < before.size(); i += 8) {
            const auto n = std::min(before.size(), i + 8);
            stores.push_back({pc,
                              base + Word(i),
                              {before.begin() + i, before.begin() + n},
                              {written.begin() + i, written.begin() + n}});
        }
    }
    require(stores.size() == result.writes, "physical store count");
    if (current.mode == Mode::observe && current.stores != stores) {
        std::cerr << stores.size() << " phys vs " << current.stores.size() << " host\n";
        for (std::size_t i = 0; i < stores.size() && i < current.stores.size(); ++i) {
            if (stores[i] == current.stores[i])
                continue;
            std::cerr << "event " << i << " pc " << std::hex << stores[i].instruction << "/"
                      << current.stores[i].instruction << " at " << stores[i].address << "/"
                      << current.stores[i].address << std::dec << "\n";
            break;
        }
        throw std::runtime_error("physical store order");
    }
    for (const auto &region : row.at("banks")) {
        auto data = decode(region.at("before"));
        const Word base = region.at("address");
        for (auto &w : stores) {
            const Word off = w.address - base;
            if (off >= data.size())
                continue;
            require(w.before.size() <= data.size() - off &&
                        std::ranges::equal(w.before, std::span(data).subspan(off, w.before.size())),
                    "Physical preimage");
            std::memcpy(data.data() + off, w.written.data(), w.written.size());
        }
        if ((current.mode >= Mode::image_ranges || current.mode == Mode::collection) && base == 0x461000u) {
            std::vector<std::byte> actual(data.size());
            current.bank.read(base, actual);
            require(actual == data, "Physical image sections");
        } else {
            require(std::ranges::equal(data, current.bank.view(base, data.size())), "Physical memory");
        }
    }
}
} // namespace

int main(int argc, char **argv) try {
    require(argc == 3, "cases and mode");
    const bool collection = std::string_view(argv[2]) == "direct";
    const bool enabled = collection || std::string_view(argv[2]) == "REFERENCE_FRAME_COLLECTION_INSTANCE";
    auto *stats = q::metrics();
    require(stats, "missing counters");
    unsigned comparisons = 0, stopped = 0;
    auto rows = Json::parse(std::ifstream(argv[1]));
    for (const auto &row : rows) {
        const unsigned index = row.at("id");
        const bool island = index >= 24;
        const unsigned first = island ? unsigned(Mode::collection) : 0;
        const unsigned limit = island ? unsigned(Mode::image_ranges)
                                      : enabled && index < 3 ? unsigned(Mode::count) : 2;
        for (unsigned id = first; id < limit; ++id) {
            if (!island && id >= unsigned(Mode::collection) && id < unsigned(Mode::image_ranges))
                continue;
            const Mode mode = Mode(id);
            const unsigned attempts = mode == Mode::guard || mode == Mode::stop_observer       ? 55
                                      : mode == Mode::stop_late_guard                          ? 49
                                      : mode == Mode::watch_stop || mode == Mode::watch_mutate ? 9
                                                                                               : 1;
            for (unsigned j = 1; j <= attempts; ++j) {
                Fixture baseline(row, mode, attempts == 1 ? 0 : j), active(row, mode, attempts == 1 ? 0 : j);
                auto a = baseline.execute(false);
                auto begin = stats->direct + stats->faults, args = stats->arguments;
                auto b = active.execute(true);
                ++comparisons;
                const bool selected =
                    enabled &&
                    (mode == Mode::normal || mode == Mode::nested_scope || mode == Mode::alias_shape ||
                     mode == Mode::rewritten_return || mode == Mode::child_trace || mode == Mode::stop_child ||
                     mode == Mode::changed_fp || mode == Mode::stop_fp || mode == Mode::status_only ||
                     mode == Mode::changed_code || mode == Mode::bad_code || mode == Mode::switched_guard ||
                     mode == Mode::switched_owner || mode == Mode::stop_late_guard ||
                     mode == Mode::broken_restore || mode == Mode::check_regs || mode == Mode::watch_stop ||
                     mode == Mode::watch_mutate || mode == Mode::image_ranges ||
                     (collection && mode == Mode::collection));
                if (!same(a.abi, b.abi) || a.hardware != b.hardware || a.memory != b.memory ||
                    a.cursor != b.cursor || a.writes != b.writes || a.fault != b.fault ||
                    baseline.stores != active.stores || baseline.events != active.events ||
                    baseline.mopps != active.mopps || baseline.indirect != active.indirect ||
                    bool(baseline.boundary) != bool(active.boundary) ||
                    (active.boundary && !same(*baseline.boundary, *active.boundary)) ||
                    baseline.calls != active.calls + unsigned(selected) ||
                    stats->direct + stats->faults != begin + unsigned(selected)) {
                    differences(a.abi, b.abi);
                    std::cerr << "case " << row.at("name") << " mode " << id << " idx " << j << " hw "
                              << Json(a.hardware) << "/" << Json(b.hardware) << " pc " << a.cursor << "/"
                              << b.cursor << " calls " << baseline.calls << "/" << active.calls << " selected "
                              << selected << " writes " << a.writes << "/" << b.writes << " exceptions "
                              << a.fault << "/" << b.fault << "\n";
                    throw std::runtime_error("Different results");
                }
                if (mode == Mode::normal || mode == Mode::observe || mode == Mode::image_ranges ||
                    mode == Mode::split_slot || mode == Mode::split_mask || mode == Mode::collection)
                    physical(row, active, b);
                if (mode == Mode::missing_slot || mode == Mode::missing_mask)
                    require(!b.fault.empty(), "missing operand did not fault");
                if (mode == Mode::normal || mode == Mode::image_ranges || island)
                    require(stats->arguments == args + 9 * unsigned(selected), "wrong arguments");
                if (mode == Mode::guard || mode == Mode::stop_late_guard) {
                    require(b.fault == "guard stopped" && active.guarded == j, "guard did not stop");
                    ++stopped;
                }
                if (mode == Mode::stop_observer) {
                    require(b.fault == "observer stopped" && active.stores.size() == j,
                            "observer did not stop");
                    ++stopped;
                }
                if (mode == Mode::stop_child || mode == Mode::stop_fp)
                    require(b.fault == "stopped in traversal", "MOPP stop");
                if (mode == Mode::watch_stop || mode == Mode::watch_mutate) {
                    constexpr unsigned used[] = {0, 2, 3, 4, 4, 4, 4, 4, 4};
                    require(active.guarded && stats->arguments == args + used[j - 1], "partial dispatch count");
                    if (mode == Mode::watch_stop) {
                        require(b.fault == "stopped boundary", "different partial stop");
                        ++stopped;
                    } else
                        require(b.fault.empty() && active.boundary, "partial write not used");
                }
                if (mode == Mode::redirected)
                    require(active.indirect == 0x11223344u, "redirect");
                if (mode == Mode::alias_table)
                    require(active.indirect == active.top + 0xc0u, "aliased table order");
            }
        }
    }
    auto &m = *stats;
    require(m.calls == m.direct + m.target + m.faults + m.guards + m.policy + m.inputs + m.writes,
            "counter conservation");
    std::cout << Json{{"comparisons", comparisons},
                      {"stops", stopped},
                      {"direct", m.direct},
                      {"collection", m.collection},
                      {"errors", m.faults},
                      {"arguments", m.arguments}}
              << "\n";
} catch (const std::exception &e) {
    std::cerr << e.what() << "\n";
    return 2;
}
