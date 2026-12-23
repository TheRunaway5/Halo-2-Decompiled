// Match both the item notice caller and its live child against the
// retained TU1.5 instruction bodies. Real removals stay with the callback.
#include "physics/runtime/native_tu15_frame_item_detach_scope.hpp"
#include "gameplay/objects/native_tu15_item_notice.hpp"
#include "native_tu15_motion_transfer_common.hpp"
#include <random>

namespace {
using namespace halo2;
using namespace motion_transfer_test;
namespace detach = native_frame_item_detach;
using State = detach::State;
constexpr Word sp = stack + 0x900, pool = 0x10700000, world = pool + 0x22c;
constexpr Word rows = pool + 0x400, body = pool + 0x600, island = pool + 0x700, items = pool + 0x800;
enum class Case {
    detached, empty, negative, absent, member, release, secondary, alias, row_alias, missing,
    short_window, anchored, observed, guarded, stale, foreign, nested, unsealed, direction,
    floating, pose, wrong_pc, wrong_body, unreadable_table, wrapped, mixed
};
struct Result {
    Abi state;
    SourceRuntimeMemory::Checkpoint image;
    Word cursor{}, dispatched{}, releases{}, secondary{};
    std::uint64_t writes{};
    std::vector<std::pair<Word, Word>> seen;
    std::string error;
};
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
    struct Child {
        Fixture *world;
        void operator()(SourcePhysicsContactMemory &, const SourcePhysicsContactRuntimeCall &,
                        Abi &, const Observer &) const;
        static bool matches(const Services::RequiredOwner &fn, const void *p) noexcept {
            const auto *owner = fn.target<Child>();
            return owner && owner->world == p;
        }
    };
    static bool valid_frame_transfer(const void *context, const detach::Owner &owner,
                                     const Services &active) noexcept {
        const auto &w = *static_cast<const Fixture *>(context);
        return &active == &w.services && &owner.bank == &w.bank && &owner.cursor == &w.out.cursor &&
            w.test != Case::stale && Child::matches(active.required_owner, context);
    }
    static Fixture &live(State &s) { return *s.services.required_owner.target<Child>()->world; }
    void put(Word at, Word value) { bank.write(at, std::as_bytes(std::span(&value, 1))); }
    explicit Fixture(Case kind) : test(kind) {
        bank.mount(stack, std::vector<std::byte>(4096), Access::ReadWrite, "item stack");
        bank.mount(pool, std::vector<std::byte>(4096), Access::ReadWrite, "item list");
        services.instruction = [this](Word pc) { out.cursor = pc; };
        services.instruction_cursor = {&out.cursor, nullptr, nullptr, literal_sites, main_thread,
                                       &services.instruction.target_type(), true, true};
        services.required_owner = Child{this};
        services.required_owner_policy = {&services.required_owner.target_type(), main_thread, this, &Child::matches};
        if (kind == Case::foreign) services.required_owner_policy.owner = &services;
        if (kind != Case::unsealed) PhysicsLiveWorldTu15::seal(services);
        body_pose_publication_active = test == Case::pose;
        nested_caller_frame = test == Case::nested;
    }
    Result run(bool parent, bool fast, Word n);
};
namespace source {
using namespace physics_world_runtime_detail;
void run_283450(State &s) {
    ++Fixture::live(s).out.releases;
    s.gp[4] += 4;
    s.gp[0] = 1;
}
void run_316d40(State &s) {
    ++Fixture::live(s).out.secondary;
    s.gp[4] += 8;
}
void dispatch(State &s, Word target, Word pc, bool tail) { s.required(pc, target, tail); }
#include "item_detach_reference.inc"
} // namespace source
void Fixture::Child::operator()(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &c,
                                Abi &entry, const Observer &observer) const {
    require(!c.tail && c.instruction == 0x1d9f37 && c.target == 0x315cb0, "unexpected item dispatch");
    ++world->out.dispatched;
    State child(memory, observer, world->services, SourcePhysicsContactImage::TitleUpdate15);
    child.load(entry);
    try {
        source::run_315cb0(child);
    } catch (...) {
        entry = child.save();
        throw;
    }
    entry = child.save();
}
Result Fixture::run(bool parent, bool fast, Word n) {
    const Word top = parent ? sp - 12 : sp;
    const Word item = test == Case::alias ? top - 12 : test == Case::wrapped ? 0xfffffffcu : body;
    const Word size = test == Case::negative ? 0xffffffffu : test == Case::empty ? 0u :
                      test == Case::row_alias ? 1u : 1u + n % 32u;
    put(sp, parent ? 0x4ae719 : 0x1d9f3c);
    put(pool + 4, 0x20u); put(pool + 0x70, items);
    put(pool + 0x74, test == Case::mixed ? 3u : 1u);
    put(items + 0x40, item);
    put(items + 0xa0, body + 0x80);
    put(items + 0x100, item);
    put(body + 4, test == Case::release ? 1u << 16 : 2u << 16);
    put(body + 8, test == Case::detached ? 0 : world);
    put(body + 0x44, test == Case::missing ? 0u : island);
    put(world + 0x108, test == Case::unreadable_table ? pool + 0x1000 : test == Case::row_alias ? top - 20 : rows);
    put(world + 0x10c, size);
    put(island + 0x24, test == Case::secondary ? n : 0xffffffffu);
    put(island + 0x29, test == Case::secondary || !(n & 1) ? 0u : ((n * 29u) & 255u));
    if (test == Case::member || test == Case::release) put(rows + 4 * (n % size), item);
    if (test == Case::anchored) receipt = top - 1;
    const auto watch = [&](Word at, std::size_t bytes) {
        out.seen.emplace_back(at, Word(bytes));
        if (test == Case::guarded && at == top - (1u + n % 6u) * 4u)
            throw FormatError("interrupted item save");
    };
    if (test == Case::observed) source_runtime_register_write_observer(bank, this, watch);
    if (test == Case::guarded) source_runtime_register_write_guard(bank, this, watch);
    Serial serial(bank, Serial::Visibility::CallBoundary);
    detach::Owner owner{bank, serial, &receipt, out.cursor, test == Case::short_window ? top - 23 : stack, stack + 4096,
        [](const void *p, Word at, std::size_t bytes) noexcept {
            return *static_cast<const Word *>(p) - at >= bytes;
        }};
    Observer observer;
    State s(bank, observer, services, SourcePhysicsContactImage::TitleUpdate15);
    Abi entry{};
    std::mt19937 rng(n);
    for (auto &g : entry.gp) g = rng();
    for (auto &v : entry.xmm) for (auto &x : v) x = rng();
    entry.gp[1] = item;
    entry.gp[4] = sp;
    entry.gp[6] = pool;
    entry.eflags = 0x202 | (rng() & 0x8d5) | (test == Case::direction ? 0x400 : 0);
    entry.x87_status = (n & 63) | ((n & 7u) << 11);
    entry.floating_point = SourcePhysicsFactoryFloatingPoint{0x27f, 0x1f80u | (n & 63) | ((n & 3) << 13)};
    if (test == Case::floating) { entry.x87_depth = 1; entry.x87[0] = -1.25L; }
    s.load(entry);
    out.cursor = test == Case::wrong_pc ? 0x1d9f36 : 0x1d9f37;
    std::optional<detach::Scope<Fixture>> scope;
    if (fast) scope.emplace(owner, services, *this, *entry.floating_point);
    try {
        if (!parent) {
            if (!detach::complete(s, &out.cursor, test == Case::wrong_body ? item + 1 : item))
                s.required(0x1d9f37, 0x315cb0, false);
        } else {
            const auto route = [](State &v, Word target, Word pc) { source::dispatch(v, target, pc, false); };
            if (!fast || !native_item_notice_detail::bridge(s, source::run_1d9f10, route))
                source::run_1d9f10(s);
        }
    } catch (const std::exception &e) {
        out.error = e.what();
    }
    out.state = s.save();
    if (test == Case::guarded) source_runtime_unregister_write_guard(bank, this);
    if (test == Case::observed) source_runtime_unregister_write_observer(bank, this);
    out.image = bank.checkpoint();
    out.writes = serial.load();
    return std::move(out);
}
bool equal(const Result &a, const Result &b) {
    return same(a.state, b.state) && a.image == b.image && a.cursor == b.cursor &&
           a.releases == b.releases && a.secondary == b.secondary && a.writes == b.writes &&
           a.error == b.error && a.seen == b.seen;
}
} // namespace

int main() {
    const bool active = !std::getenv("HALO2_REFERENCE_FRAME_ITEM_DETACH");
    unsigned comparisons = 0, direct = 0, faults = 0;
    for (bool parent : {false, true}) for (Word n = 0; n < 32; ++n) {
        for (Case t : {Case::detached, Case::empty, Case::negative, Case::absent, Case::member, Case::release,
                      Case::secondary, Case::alias, Case::row_alias, Case::missing, Case::short_window,
                      Case::anchored, Case::observed, Case::guarded, Case::stale, Case::foreign, Case::nested,
                      Case::unsealed, Case::direction, Case::floating, Case::pose, Case::wrong_pc, Case::wrong_body,
                      Case::unreadable_table, Case::wrapped, Case::mixed}) {
            if ((parent && (t == Case::wrong_pc || t == Case::wrong_body)) || (!parent && t == Case::mixed)) continue;
            const auto a = Fixture(t).run(parent, false, n);
            const auto b = Fixture(t).run(parent, true, n);
            const unsigned bypass = active && t <= Case::absent ? 1u : active && t == Case::mixed ? 3u : 0u;
            const bool fault = t == Case::guarded || t == Case::wrapped || t == Case::unreadable_table ||
                               t == Case::missing || t == Case::alias;
            if (!equal(a,b) || b.dispatched + bypass != a.dispatched || (fault && b.error.empty()) ||
                (!fault && !b.error.empty()) ||
                b.releases != unsigned(t == Case::release) || b.secondary != unsigned(t == Case::secondary)) {
                std::cerr << "item " << int(t) << " parent=" << parent << " n=" << n << " dispatch="
                          << a.dispatched << '/' << b.dispatched << " cursor=" << a.cursor << '/' << b.cursor
                          << " error=" << a.error << '/' << b.error << " stores=" << a.writes << '/' << b.writes << '\n';
                differences(a.state, b.state);
                return 1;
            }
            require(!detach::Provider::current, "leaked item scope");
            ++comparisons;
            direct += bypass;
            faults += !b.error.empty();
        }
    }
    std::cout << comparisons << " paired item detach cases, " << direct << " direct, " << faults << " faults\n";
}
