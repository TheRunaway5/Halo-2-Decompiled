// Exercise the two native 130EB0 owners against the retained instruction
// body. The typed and checked calls use the same World allocation checks,
// asset load and completion code. Only the disk and job queue are local.
#include "physics/runtime/native_tu15_frame_geometry_read_kernel.hpp"
#include "physics/runtime/native_tu15_backwash_objects.hpp"
#include "rendering/models/native_tu15_lightmap_owner.hpp"
#include "native_tu15_motion_transfer_common.hpp"
#include <random>

namespace {
using namespace halo2;
using namespace motion_transfer_test;
namespace geometry = native_frame_geometry;
using State = geometry::State;
constexpr Word sp = stack + 0x900, top = sp - 16;
constexpr Word pool = 0x10700000, rows = pool + 0x100, tracking = rows + 12;
constexpr Word cache = pool + 0x200, pages = pool + 0x300, blocks = pool + 0x400;
constexpr Word descriptor = pool + 0x600, destination = pool + 0x1000;
constexpr Word token = 0xf8000002, offset = 0x29371800;
enum class Mode { original, live, shadow, prt, source_root, shadow_root };
enum class Case {
    clean, split_globals, changed_owner, short_read, retain_fault, write_fault, no_space, changed_size,
    moved_page, wrong_count, short_window, guarded, observed, anchored,
    high_anchor, stale, foreign, body_pose, nested, unsealed, direction, floating,
    age_on_stack, input_on_stack, missing_page, wrong_flags, not_ready, ordinary_scope,
    save_anchor, input_anchor, split_frame, split_stack, allocation_words, bind_words, both_words,
    wrong_abi, changed_frame, remounted, late_observer, stopped_frame, stopped_save,
    replacing_guard, bad_descriptor, every_store, late_anchor, suffix_guard, suffix_fail, late_rewrite
};
struct Result {
    Abi state;
    SourceRuntimeMemory::Checkpoint image;
    Word cursor{}, reads{}, jobs{}, callbacks{}, direct{}, dispatched{};
    Word priority{}, posted{}, entered{}, delivered{}, fields{}, mode{}, reloads{};
    std::uint64_t writes{};
    std::vector<std::pair<Word, Word>> seen;
    std::string error;
};
Word word(const SourcePhysicsContactMemory &m, Word at) {
    std::array<std::byte, 4> raw;
    m.read(at, raw);
    return std::bit_cast<Word>(raw);
}
struct Fixture {
    Case test;
    SourceRuntimeMemory bank;
    Result out;
    Services services;
    const std::thread::id main_thread = std::this_thread::get_id();
    bool body_pose_publication_active{}, nested_caller_frame{};
    unsigned execution_depth = 1;
    std::vector<Word> vehicle_input_resets;
    Word receipt{};
    struct Resources {
        Fixture &host;
        std::vector<std::byte> load(Word at, Word size) {
            auto &o = host.out;
            ++o.reads;
            o.priority = word(host.bank, top - 4);
            require(at == offset && (size == 512 || size == 1024), "wrong asset request");
            require(o.cursor == 0x130f68, "wrong resource call cursor");
            // No raw write lease may span a resource callback.
            source_runtime_register_write_observer(host.bank, &o, [&](Word a, std::size_t bytes) {
                o.seen.emplace_back(a, Word(bytes));
            });
            source_runtime_unregister_write_observer(host.bank, &o);
            _mm_setcsr(0x3f85);
            if (host.test == Case::short_read) throw FormatError("asset unavailable");
            return std::vector<std::byte>(size, std::byte{0x47});
        }
    } resources{*this};
    struct Job { Word descriptor, output, length; };
    Word retain_resource_read(Job job) {
        ++out.jobs;
        require(job.descriptor == descriptor && job.output == destination &&
                word(bank, destination) == 0x47474747 && word(bank, tracking) == 0, "wrong job order");
        if (test == Case::retain_fault) throw FormatError("job unavailable");
        return 0x77da013c;
    }
#define HALO2_GEOMETRY_TEST_OWNER
#include "geometry_read_reference.inc"
#undef HALO2_GEOMETRY_TEST_OWNER
    struct Child {
        Fixture *world;
        void operator()(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &c,
                        Abi &a, const Observer &) const {
            ++world->out.dispatched;
            world->checked(memory, c, a);
        }
        static bool matches(const Services::RequiredOwner &fn, const void *p) noexcept {
            const auto *owner = fn.target<Child>();
            return owner && owner->world == p;
        }
    };
    static bool valid_frame_transfer(const void *context, const geometry::Owner &owner,
                                     const Services &active) noexcept {
        const auto &w = *static_cast<const Fixture *>(context);
        return &active == &w.services && &owner.bank == &w.bank && &owner.cursor == &w.out.cursor &&
            w.test != Case::stale && Child::matches(active.required_owner, context);
    }
    void put(Word at, Word v) { bank.write(at, std::as_bytes(std::span(&v, 1))); }
    explicit Fixture(Case kind, Word n) : test(kind) {
        const auto mount = [&](Word at, unsigned size) {
            bank.mount(at, std::vector<std::byte>(size), Access::ReadWrite, "geometry read");
        };
        if (kind == Case::split_frame || kind == Case::split_stack) {
            const Word edge = kind == Case::split_frame ? sp + 8 : sp;
            mount(stack, edge - stack);
            mount(edge, stack + 4096 - edge);
        } else if (kind == Case::short_window) {
            mount(stack, top - stack - 12);
            mount(top - 12, stack + 4096 - top + 12);
        } else mount(stack, 4096);
        mount(pool, 4096);
        if (kind != Case::write_fault) mount(destination, 4096);
        if (kind == Case::split_globals || kind == Case::changed_owner) {
            for (Word at : {0x4f2d5cu, 0x4f2d64u, 0x4f2d6cu}) mount(at, 4);
        } else mount(0x4f2d5c, 20);
        put(0x4f2d5c, pool);
        put(0x4f2d64, destination - 1024);
        put(0x4f2d6c, cache);
        put(pool + 0x38, 4); put(pool + 0x44, rows);
        put(cache + 0x34, 40); put(cache + 0x64, pages);
        put(pages + 0x38, 5); put(pages + 0x44, blocks);
        put(blocks + 2 * 24 + 8, 4);
        put(descriptor, offset); put(descriptor + 4, n & 1 ? 512 : 513);
        put(descriptor + 24, 0x71dacebd ^ n);
        put(sp, 0x130acf); put(sp + 4, descriptor); put(sp + 8, n & 1);
        put(sp + 12, (n * 0x1033) ^ 0x5c2d0077);
        receipt = kind == Case::anchored ? top - 1 : kind == Case::high_anchor ? top + 26 : 0;
        if (kind == Case::save_anchor) receipt = sp - 1u;
        if (kind == Case::input_anchor) receipt = sp + 15u;
        body_pose_publication_active = kind == Case::body_pose;
        nested_caller_frame = kind == Case::nested;
        services.instruction = [this](Word pc) { out.cursor = pc; };
        services.instruction_cursor = {&out.cursor, nullptr, nullptr, literal_sites, main_thread,
                                       &services.instruction.target_type(), true, true};
        services.required_owner = Child{this};
        services.required_owner_policy = {&services.required_owner.target_type(), main_thread,
                                          this, &Child::matches};
        if (kind == Case::foreign) services.required_owner_policy.owner = &services;
        if (kind != Case::unsealed) PhysicsLiveWorldTu15::seal(services);
    }
    static Fixture &live(State &s) { return *s.services.required_owner.target<Child>()->world; }
    static void allocate(State &s) {
        auto &w = live(s);
        ++w.out.callbacks;
        require(word(w.bank, s.gp[4]) == 0x130ee6, "allocation return");
        w.out.mode = word(w.bank, s.gp[4] + 12);
        if (w.test == Case::allocation_words || w.test == Case::both_words) {
            w.put(sp + 4, 0x76543210); w.put(sp + 8, 0x89131234); w.put(sp + 12, 0x12f87604);
        }
        s.gp[4] += 16;
        s.gp[0] = w.test == Case::no_space ? 0xffffffffu : token;
    }
    static void bind(State &s) {
        auto &w = live(s);
        ++w.out.callbacks;
        require(word(w.bank, s.gp[4]) == 0x130f24, "tracking return");
        if (w.test == Case::bind_words || w.test == Case::both_words) {
            w.put(sp + 4, 0x4c7e0123); w.put(sp + 8, 0xff8188ac); w.put(sp + 12, 0xbbaa3399);
        }
        s.gp[4] += 4;
        s.gp[0] = 0xe1ab0001;
        if (w.test == Case::changed_size) w.put(descriptor + 4, 1);
        if (w.test == Case::moved_page) w.put(blocks + 2 * 24 + 8, 7);
        if (w.test == Case::wrong_count) w.put(pool + 0x38, 1);
        // The caller already has a token when the tracking child runs.
        // Retarget the owner to a different allocation with no live rows.
        if (w.test == Case::changed_owner) w.put(0x4f2d5c, pool + 0x800);
    }
    static void route(State &s, Word pc, Word) {
        if (pc == 0x130ee1) return allocate(s);
        if (pc == 0x130f1f) return bind(s);
        s.required(pc, 0x1a3b70, false);
    }
    Result run(Mode, bool, Word);
};
namespace source {
using namespace physics_world_runtime_detail;
void run_13fe50(State &s) { Fixture::allocate(s); }
void run_16e770(State &s) { Fixture::bind(s); }
void dispatch(State &s, Word target, Word site, bool tail) { s.required(site, target, tail); }
#include "geometry_read_reference.inc"
}
Result Fixture::run(Mode mode, bool direct, Word n) {
    const Word index = n * 7u & 15u;
    const Word age = blocks + index * 24u + 20u;
    const Word header = test == Case::input_on_stack ? top - 30 : descriptor;
    if (mode == Mode::prt) {
        put(sp, 0x2361f);
        put(header + 30, test == Case::not_ready ? 0 : 0xff);
        put(header + 32, 0xfa770000u | index);
        put(cache + 0x38, 0x898abcef ^ (n * 173u));
        if (test == Case::age_on_stack) put(pages + 0x44, top - index * 24u - 20u);
        if (test == Case::missing_page) put(pages + 0x44, 0x8f000000u);
        if (test == Case::high_anchor) receipt = age + 3;
        if (test == Case::anchored) receipt = top + 2;
    }
    const bool root = mode == Mode::source_root || mode == Mode::shadow_root;
    const bool guard = test == Case::guarded || test == Case::stopped_frame ||
                       test == Case::stopped_save || test == Case::replacing_guard;
    const bool late = test == Case::late_observer || test == Case::late_rewrite;
    const bool suffix = test == Case::suffix_guard || test == Case::suffix_fail;
    if (root) for (Word at = sp; at < sp + 16; at += 4) put(at, 0xccccccccu);
    const auto watch = [&](Word a, std::size_t size) {
        if ((test == Case::replacing_guard || test == Case::late_rewrite) && a == sp - 4)
            put(sp + 4, 0xf1234567);
        if (test == Case::suffix_fail && a == sp + 4u * (1u + n % 3u)) throw FormatError("suffix");
        if ((test == Case::stopped_frame && a == sp + 4 * (n & 3)) ||
            (test == Case::stopped_save && a == sp - 4 * (1 + (n & 1)))) throw FormatError("interrupted");
        out.seen.emplace_back(a, Word(size));
        if (test == Case::guarded && a == (mode == Mode::prt ? age : top - 20) && (n & 1)) throw FormatError("guard");
    };
    if (guard) source_runtime_register_write_guard(bank, this, watch);
    if (suffix) source_runtime_register_write_guard(bank, this, watch, sp + 4u * (1u + n % 3u));
    if (test == Case::observed) source_runtime_register_write_observer(bank, this, watch);
    Serial serial(bank, test == Case::every_store ? Serial::Visibility::EveryStore : Serial::Visibility::CallBoundary);
    geometry::Owner owner{bank, serial, &receipt, out.cursor, stack, stack + 4096,
        [](const void *p, Word a, std::size_t bytes) noexcept {
            return *static_cast<const Word *>(p) - a >= bytes;
        }};
    Observer observer;
    State s(bank, observer, services, SourcePhysicsContactImage::TitleUpdate15);
    Abi entry{};
    std::mt19937 rng(n);
    for (auto &g : entry.gp) g = rng();
    for (auto &v : entry.xmm) for (auto &x : v) x = rng();
    entry.gp[4] = sp;
    entry.gp[0] = (entry.gp[0] & 0xffffff00u) | ((n >> 1) & 1);
    if (mode == Mode::prt) {
        entry.gp[0] = test == Case::wrong_flags ? 1u : 3u;
        entry.gp[1] = header;
        if (test == Case::input_on_stack) entry.gp[7] = (index << 16u) | 0x81u;
    }
    entry.eflags = 0x202 | (rng() & 0x8d5) | (test == Case::direction ? 0x400 : 0);
    entry.x87_status = n & 63;
    entry.floating_point = SourcePhysicsFactoryFloatingPoint{0x27f, 0x1f80u | (n & 63) | ((n & 3) << 13)};
    if (test == Case::floating) { entry.x87_depth = 1; entry.x87[0] = -1.25L; }
    s.load(entry);
    std::optional<geometry::Scope<Fixture>> scope;
    if (direct) scope.emplace(*this, owner, services, mode == Mode::prt && test != Case::ordinary_scope
                              ? geometry::Caller::prt : geometry::Caller::acquisition);
    try {
        if (mode == Mode::prt) {
            if (geometry::try_prt(s, header)) ++out.direct;
            else source::resident(s);
        }
        if (root) {
            geometry::Acquisition args{test == Case::bad_descriptor ? 0xe0000100u : descriptor,
                                       n & 1u, (n * 0x1033u) ^ 0x5c2d0077u};
            using Handoff = geometry::Root<Fixture>;
            static geometry::InputCounts stats;
            const auto before = stats.direct, fields = stats.fields, reloads = stats.reloads;
            put(stack + 8, 0u);
            const auto base = serial.load();
            execution_depth = 0;
            Handoff call(*this, owner, services, entry, args, &stats);
            const auto publish = [&]() {
                if (mode == Mode::shadow_root && direct && call.publish()) return true;
                put(sp, 0x60300000u); put(sp + 4, args.descriptor);
                put(sp + 8, args.selective); put(sp + 12, args.priority);
                return false;
            };
            out.posted = publish();
            require(serial.load() == base + 4, "wrong root frame store count");
            execution_depth = 1;
            if (test == Case::changed_frame) put(sp + 4, 0xe0000100u);
            if (test == Case::remounted) {
                SourceRuntimeMemory staged;
                staged.restore(bank.checkpoint());
                staged.write(sp + 4, std::as_bytes(std::span(&token, 1)));
                bank.swap_backing(staged);
            }
            if (late)
                source_runtime_register_write_observer(bank, this, watch);
            if (test == Case::late_anchor) receipt = sp + 5;
            Abi other = entry;
            if (out.posted) out.entered = Handoff::enter(*this, test == Case::wrong_abi ? other : entry);
            try {
                if (mode == Mode::source_root) source::run_130eb0(s);
                else native_model_bitmap::LightmapOwner<State>{{s}}.resolve(source::dispatch, allocate, bind);
            } catch (const std::exception &e) {
                out.error = e.what();
            }
            out.delivered = Word(stats.direct - before);
            out.fields = Word(stats.fields - fields);
            out.reloads = Word(stats.reloads - reloads);
            if (late) source_runtime_unregister_write_observer(bank, this);
            require(!geometry::Delivery::current, "unconsumed request");
        }
        if (mode == Mode::original) source::run_130eb0(s);
        if (mode == Mode::live) {
            using namespace native_frame_callbacks;
            require(native_frame_callbacks::run(s, 0x130eb0, 0x130f80, route, &LiveObjectFrame::queue_cache_read) == 0,
                    "live owner declined the original caller");
        }
        if (mode == Mode::shadow)
            native_model_bitmap::LightmapOwner<State>{{s}}.resolve(source::dispatch, allocate, bind);
    } catch (const std::exception &e) {
        out.error = e.what();
    }
    out.state = s.save();
    if (guard || suffix) source_runtime_unregister_write_guard(bank, this);
    if (test == Case::observed) source_runtime_unregister_write_observer(bank, this);
    out.image = bank.checkpoint();
    out.writes = serial.load();
    return std::move(out);
}
bool equal(const Result &a, const Result &b) {
    return same(a.state, b.state) && a.image == b.image && a.cursor == b.cursor &&
           a.reads == b.reads && a.jobs == b.jobs && a.callbacks == b.callbacks && a.writes == b.writes &&
           a.error == b.error && a.seen == b.seen && a.priority == b.priority && a.mode == b.mode;
}
} // namespace

int main() {
    const bool active = !std::getenv("HALO2_REFERENCE_FRAME_GEOMETRY_READ") &&
        !std::getenv("HALO2_REFERENCE_GEOMETRY_RESOURCE") && !std::getenv("HALO2_REFERENCE_NATIVE_FRAME_TICK") &&
        !std::getenv("HALO2_REFERENCE_SOURCE_CALL_WORD_STORES") && !std::getenv("HALO2_REFERENCE_INSTRUCTION_CALLBACKS") &&
        !std::getenv("HALO2_REFERENCE_LITERAL_INSTRUCTIONS");
    const bool transfer = active && !std::getenv("HALO2_REFERENCE_FRAME_GEOMETRY_INPUTS");
    unsigned tested = 0, deliveries = 0, live = 0, failures = 0, fields = 0;
    for (Word n = 0; n < 16; ++n) {
        for (Case test : {Case::clean, Case::short_read, Case::retain_fault, Case::write_fault, Case::no_space,
                 Case::split_globals, Case::changed_owner, Case::changed_size, Case::moved_page, Case::wrong_count,
                 Case::short_window, Case::guarded, Case::observed, Case::anchored, Case::high_anchor, Case::stale,
                 Case::foreign, Case::body_pose, Case::nested, Case::unsealed, Case::direction, Case::floating,
                 Case::save_anchor, Case::input_anchor, Case::split_frame, Case::split_stack, Case::allocation_words,
                 Case::bind_words, Case::both_words, Case::wrong_abi, Case::changed_frame, Case::remounted,
                 Case::late_observer, Case::stopped_frame, Case::stopped_save, Case::replacing_guard,
                 Case::bad_descriptor, Case::every_store, Case::late_anchor,
                 Case::suffix_guard, Case::suffix_fail, Case::late_rewrite}) {
            const auto expected = Fixture(test, n).run(Mode::source_root, false, n);
            const bool eligible = test == Case::clean || test == Case::short_read || test == Case::retain_fault ||
                test == Case::write_fault || test == Case::no_space || test == Case::split_globals ||
                test == Case::changed_owner || test == Case::changed_size || test == Case::moved_page ||
                test == Case::wrong_count || test == Case::short_window || test == Case::anchored ||
                test == Case::split_stack || test == Case::allocation_words || test == Case::bind_words ||
                test == Case::both_words || test == Case::bad_descriptor || test == Case::every_store;
            const bool fail = test == Case::short_read || test == Case::retain_fault || test == Case::write_fault ||
                test == Case::moved_page || test == Case::wrong_count || test == Case::changed_owner ||
                test == Case::stopped_frame || test == Case::stopped_save || test == Case::changed_frame ||
                test == Case::remounted || test == Case::bad_descriptor || test == Case::suffix_fail ||
                test == Case::late_rewrite || test == Case::replacing_guard || (test == Case::guarded && (n & 1));
            for (bool direct : {false, true}) {
                const auto actual = Fixture(test, n).run(Mode::shadow_root, direct, n);
                const bool accepted = direct && transfer && eligible;
                const Word reads = accepted ? ((n & 2) ? 1u : 2u) : 0;
                if (!equal(expected, actual) || expected.error.empty() == fail ||
                    actual.delivered != accepted || actual.fields != reads ||
                    actual.reloads != (accepted && expected.callbacks == 2) ||
                    (expected.callbacks && expected.mode != ((n & 3) ? 1u : 5u))) {
                    std::cerr << "root case " << int(test) << " sample " << n << " bound " << direct
                              << " expected " << accepted << " got " << actual.posted << "/"
                              << actual.entered << "/" << actual.delivered << " fields " << actual.fields
                              << " PC " << std::hex << expected.cursor << "/" << actual.cursor << std::dec
                              << " mode " << expected.mode << "/" << actual.mode << " writes " << expected.writes
                              << "/" << actual.writes << " errors " << expected.error << "/" << actual.error << '\n';
                    differences(expected.state, actual.state);
                    return 1;
                }
                if (test == Case::allocation_words || test == Case::bind_words || test == Case::both_words) {
                    require(actual.priority == (test == Case::allocation_words ? 0x12f87604u : 0xbbaa3399u),
                            "priority was not reloaded after allocation");
                    ++live;
                }
                ++tested;
                deliveries += actual.delivered;
                fields += actual.fields;
                failures += !actual.error.empty();
            }
        }
    }
    std::cout << "geometry root comparisons=" << tested << " direct=" << deliveries
              << " fields=" << fields << " changed_priority=" << live << " faults=" << failures << '\n';
    unsigned comparisons = 0, admissions = 0, faults = 0;
    for (Word n = 0; n < 16; ++n) {
        for (Case test : {Case::clean, Case::short_read, Case::retain_fault, Case::write_fault, Case::no_space,
                          Case::split_globals, Case::changed_owner,
                          Case::changed_size, Case::moved_page, Case::wrong_count, Case::short_window,
                          Case::guarded, Case::observed, Case::anchored, Case::high_anchor, Case::stale,
                          Case::foreign, Case::body_pose, Case::nested, Case::unsealed, Case::direction, Case::floating}) {
            const auto original = Fixture(test, n).run(Mode::original, false, n);
            const bool fault = test == Case::short_read || test == Case::retain_fault ||
                test == Case::write_fault || test == Case::moved_page || test == Case::wrong_count ||
                test == Case::changed_owner ||
                (test == Case::guarded && (n & 1));
            require(original.error.empty() != fault, "unexpected source exit");
            const bool eligible = test == Case::clean || test == Case::split_globals || test == Case::changed_size ||
                test == Case::short_read || test == Case::retain_fault || test == Case::write_fault;
            for (Mode mode : {Mode::live, Mode::shadow}) for (bool direct : {false, true}) {
                const auto result = Fixture(test, n).run(mode, direct, n);
                const bool expected = active && eligible && direct;
                if (!equal(original, result) || result.dispatched + expected != original.dispatched) {
                    std::cerr << "geometry case " << int(test) << " sample " << n << " mode " << int(mode)
                              << " bound " << direct << " error " << original.error << '/' << result.error
                              << " ordinary " << result.dispatched << " expected direct " << expected
                              << " PC " << std::hex << original.cursor << '/' << result.cursor << std::dec
                              << " writes " << original.writes << '/' << result.writes << '\n';
                    differences(original.state, result.state);
                    return 1;
                }
                ++comparisons;
                admissions += expected;
                faults += expected && fault;
            }
        }
    }
    unsigned prt = 0, hits = 0;
    for (Word n = 0; n < 32; ++n) {
        for (Case test : {Case::clean, Case::split_globals, Case::age_on_stack, Case::input_on_stack,
                          Case::missing_page, Case::not_ready, Case::wrong_flags, Case::ordinary_scope,
                          Case::guarded, Case::observed, Case::anchored, Case::high_anchor, Case::stale,
                          Case::foreign, Case::body_pose, Case::nested, Case::unsealed, Case::direction, Case::floating}) {
            const auto expected = Fixture(test, n).run(Mode::prt, false, n);
            const auto actual = Fixture(test, n).run(Mode::prt, true, n);
            const bool eligible = active && (test == Case::clean || test == Case::split_globals);
            const bool fault = test == Case::missing_page || test == Case::not_ready ||
                               (test == Case::guarded && (n & 1));
            if (expected.error.empty() == fault || expected.direct || actual.direct != eligible || !equal(expected, actual)) {
                std::cerr << "geometry PRT case " << int(test) << " sample " << n
                          << " calls " << actual.direct << " expected " << eligible
                          << " PC " << std::hex << expected.cursor << '/' << actual.cursor << std::dec
                          << " error " << expected.error << '/' << actual.error << '\n';
                differences(expected.state, actual.state);
                return 1;
            }
            ++prt;
            hits += actual.direct;
        }
    }
    std::cout << "resident PRT comparisons=" << prt << " direct=" << hits << '\n';
    std::cout << "geometry comparisons=" << comparisons << " direct=" << admissions << " faults=" << faults << '\n';
    return 0;
}
