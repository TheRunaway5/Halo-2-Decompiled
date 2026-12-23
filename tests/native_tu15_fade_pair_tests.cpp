// The companion validator supplies authentic live state, the 4BC76–4BC9E
// original instruction results and a temporary store/PC recorder. Keep
// test hooks out of the runtime and exercise the production fade logic.
#include <array>
#include <cstddef>
#include <cstring>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <vector>
struct Write {
    unsigned pc, at, width;
    std::uint64_t before, written;
    bool operator==(const Write &) const = default;
};
static std::vector<Write> actual;
static std::vector<unsigned> visited;
static void capture(std::uint32_t pc, std::uint32_t at, unsigned n, std::uint64_t value, const std::byte *src) {
    std::uint64_t before{};
    std::memcpy(&before, src, n);
    actual.push_back({pc, at, n, before, value & (~std::uint64_t{} >> (64 - 8 * n))});
}
#include "rendering/native_tu15_fade_words.hpp"
#include "rendering/native_tu15_object_fade.hpp"
namespace halo2 {
class PhysicsLiveWorldTu15 {
  public:
    static void seal(SourcePhysicsContactRuntimeServices &s) { s.immutable_instruction_cursor.services_ = &s; }
};
} // namespace halo2
namespace {
using namespace halo2;
using namespace physics_world_runtime_detail;
using namespace native_object_fade_detail;
#include "live.inc"
using Word = std::uint32_t;
using Abi = SourcePhysicsContactRuntimeAbi;
using AccessMode = SourceRuntimeMemory::Access;
using Serial = SourceRuntimeWriteSerial;
using Store = SourcePhysicsContactRecordStore;
using Scope = native_model_unit_push::Scope;
using Services = SourcePhysicsContactRuntimeServices;
constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
constexpr Word bottom = 0x600ef000u;
void require(bool ok, const char *msg) {
    if (!ok)
        throw std::runtime_error(msg);
}
enum class Mode {
    normal,
    watch,
    write_guard,
    observed,
    unsealed,
    first,
    second,
    thread,
    mmx,
    fp,
    alias,
    pointer,
    shadow,
    return_parent,
    return_grandparent,
    held,
    missing_slot,
    readonly,
    split,
    crossing,
    wrong_services,
    extra_serial,
    immediate,
    wrong_code,
    rebind,
    callback,
    mutate,
    stop,
    changed_scale,
    unowned,
    scale_alias,
    crash_scale,
    remap_scale,
    anchor_callee,
    anchor_shadow,
    unaligned,
    zero_scale,
    wrong_root,
    bad_slot,
    inner,
    restored,
    bad_top,
    total
};
struct Fixture {
    SourceRuntimeMemory memory;
    Services services;
    SourcePhysicsContactRecordObserver observer;
    Word pc{};
    bool trace{}, second{};
    Word rejected{};
    Word instructions{}, ordinal{};
    Mode mode{};
    std::vector<Word> events;
    explicit Fixture(Mode m = Mode::normal) : mode(m) {
        services.instruction = [this](Word at) {
            ++instructions;
            pc = at;
            events.push_back(at);
        };
        services.instruction_cursor = {
            &pc,  &trace, &second, sites, std::this_thread::get_id(), &services.instruction.target_type(),
            true, true};
        if (mode == Mode::thread)
            services.instruction_cursor.executor = {};
        if (mode != Mode::unsealed)
            PhysicsLiveWorldTu15::seal(services);
    }
    bool anchors(Word at, std::size_t n) const noexcept { return rejected >= at && rejected - at < n; }
    void put(Word at, Word value) { memory.write(at, std::as_bytes(std::span(&value, 1))); }
};

// Only the installed LiveState with a silent hook can borrow storage.
// A distinct empty hook exercises the ordinary provider with the same state.
struct Ordinary : Noop {};
template <bool Direct> bool step(LiveState &s) {
    unsigned calls = 0;
    auto call = [&](auto &child, Word target, Word site, auto &) {
        require(target == 0x32cc0cu && site == (!calls ? 0x4bc80u : 0x4bc95u), "changed CRT call");
        ++calls;
        native_crt_ftol2::run<true, native_crt_ftol2::X87Status::StoreRounding>(child);
    };
    std::conditional_t<Direct, Noop, Ordinary> before;
    Adapter adapter{s, call, before};
    Kept k{0.f, s.gp[3], s.gp[5], s.gp[6], s.gp[7]};
    logic::object_fade::write_fades(adapter, adapter, k);
    require(!calls || calls == 2u, "partial conversion");
    return calls == 0;
}
bool same(const Abi &a, const Abi &b) {
    for (unsigned i = 0; i < a.x87_depth; ++i)
        if (std::memcmp(&a.x87[i], &b.x87[i], 10))
            return false;
    return a.gp == b.gp && a.eflags == b.eflags && a.fs_base == b.fs_base && a.xmm == b.xmm && a.floating_point &&
           b.floating_point && a.floating_point->x87_control_word == b.floating_point->x87_control_word &&
           a.floating_point->mxcsr == b.floating_point->mxcsr && a.x87_status == b.x87_status &&
           a.x87_depth == b.x87_depth && bool(a.active_mmx) == bool(b.active_mmx) &&
           (!a.active_mmx || (a.active_mmx->known_mask == b.active_mmx->known_mask &&
                              a.active_mmx->physical == b.active_mmx->physical));
}

struct Corpus {
    Word id{};
    Abi in{}, out{};
    std::array<std::byte, 80 + 0x244> before{}, after{};
    std::vector<Write> writes;
    std::vector<Word> instructions;
    static void copy(FILE *file, void *where, std::size_t n) {
        require(std::fread(where, 1, n, file) == n, "short fixture");
    }
    static Word word(FILE *file) {
        Word v{};
        copy(file, &v, 4);
        return v;
    }
    static void read_abi(FILE *file, Abi &a) {
        copy(file, a.gp.data(), 32);
        a.eflags = word(file);
        a.fs_base = word(file);
        a.x87_status = word(file);
        a.floating_point = physics_contact_runtime_detail::FP{std::uint16_t(word(file)), word(file)};
        copy(file, a.xmm.data(), 128);
    }
    explicit Corpus(FILE *file) {
        id = word(file);
        read_abi(file, in);
        read_abi(file, out);
        copy(file, before.data(), before.size());
        copy(file, after.data(), after.size());
        instructions.resize(word(file));
        copy(file, instructions.data(), 4 * instructions.size());
        auto count = word(file);
        writes.resize(count);
        for (auto &w : writes) {
            w.pc = word(file);
            w.at = word(file);
            w.width = word(file);
            copy(file, &w.before, 8);
            copy(file, &w.written, 8);
        }
    }
};
struct Result {
    Abi abi{};
    SourceRuntimeMemory::Checkpoint banks;
    Word cursor{}, callbacks{};
    std::vector<Word> events;
    std::vector<Store> observed;
    std::uint64_t serial{}, extra{};
    bool accepted{}, fault{};
    std::string why;
};
bool equal(const Result &a, const Result &b) {
    return same(a.abi, b.abi) && a.banks == b.banks && a.cursor == b.cursor && a.callbacks == b.callbacks &&
           a.events == b.events && a.observed == b.observed && a.serial == b.serial && a.extra == b.extra &&
           a.fault == b.fault && a.why == b.why;
}
std::vector<Write> records(const std::vector<Store> &stores) {
    std::vector<Write> ret;
    for (const auto &event : stores) {
        Write w{event.instruction, event.address, Word(event.written.size())};
        std::memcpy(&w.before, event.before.data(), w.width);
        std::memcpy(&w.written, event.written.data(), w.width);
        ret.push_back(w);
    }
    return ret;
}
template <bool Direct> Result compare(const Corpus &row, Mode mode, Word strike = 0) {
    Fixture f(mode);
    Abi a = row.in;
    if (mode == Mode::crossing)
        a.gp[4] = bottom + 4096 + 4;
    if (mode == Mode::unaligned)
        a.gp[4] += 1;
    const Word top = a.gp[4];
    Word parent;
    std::memcpy(&parent, row.before.data() + 80 + 0x18, 4);
    const bool root = parent == 0x3d8c0u || parent == 0x3d93du;
    std::array<std::byte, 8192> page{};
    std::copy(row.before.begin(), row.before.end(), page.begin() + (top - 80u - bottom));
    const auto set = [&](Word at, Word x) { std::memcpy(page.data() + (top - bottom + at), &x, 4); };
    if (mode == Mode::crossing || mode == Mode::unaligned) {
        set(0x1cu, top + 0x1f4u);
        set(0x20u, top + 0x37u);
    }
    if (mode == Mode::pointer)
        set(0x1cu, top - 4);
    if (mode == Mode::shadow)
        set(0x20u, top + 0x10u);
    if (mode == Mode::return_parent)
        set(0x18u, 0x136415u);
    if (mode == Mode::return_grandparent)
        set(root ? 0x50u : 0x21cu, 0x13626au);
    if (mode == Mode::bad_slot)
        set(root ? 0x58u : 0x1cu, 0x32u);
    if (mode == Mode::held)
        f.rejected = top + (root ? 0x54u : 0x1f4u);
    if (mode == Mode::anchor_callee)
        f.rejected = top - 8u;
    if (mode == Mode::anchor_shadow)
        f.rejected = top + 0x37u;
    if (mode == Mode::scale_alias) {
        auto owned = std::make_shared<decltype(page)>(page);
        Word scale = 0x437f0000u;
        std::memcpy(owned->data() + top - bottom - 4, &scale, 4);
        using Back = SourceRuntimeMemoryBacking;
        f.memory.mount(bottom, std::make_shared<Back>(owned, std::span(*owned)), AccessMode::ReadWrite, "storage");
        f.memory.mount(0x46a148u, std::make_shared<Back>(owned, std::span(*owned).subspan(top - bottom - 4, 4)),
                       AccessMode::ReadOnly, "scale alias");
    } else if (mode == Mode::split || mode == Mode::missing_slot) {
        const Word split = ((top - 40u) & ~15u) + 16u;
        const Word gap = mode == Mode::missing_slot ? 4 : 0;
        f.memory.mount(bottom, std::span(page).first(split - bottom), AccessMode::ReadWrite, "lower");
        f.memory.mount(split + gap, std::span(page).subspan(split + gap - bottom), AccessMode::ReadWrite, "upper");
    } else
        f.memory.mount(bottom, page, mode == Mode::readonly ? AccessMode::ReadOnly : AccessMode::ReadWrite,
                       "frame");
    std::array<std::byte, 4096> ro{};
    const Word scale = mode == Mode::changed_scale ? 0x43000000u : mode == Mode::zero_scale ? 0 : 0x437f0000u;
    std::memcpy(ro.data() + 0x148, &scale, 4);
    if (mode != Mode::scale_alias && mode != Mode::crash_scale)
        f.memory.mount(0x46a000u, ro, AccessMode::ReadOnly, "scale");
    if (mode == Mode::alias) {
        auto memory = f.memory.mutable_view(top + 8u, 4);
        f.services.instruction_cursor.position = new (memory.data()) Word(0);
    }
    if (mode == Mode::mmx)
        a.active_mmx = SourcePhysicsMmxAlias{};
    if (mode == Mode::fp) {
        a.x87[0] = 1.5L;
        a.x87_depth = 1;
        a.x87_status |= 0x3800u;
    }
    Result r;
    const auto watch = [&](Word addr, std::size_t n) {
        f.events.insert(f.events.end(), {f.pc, addr, Word(n)});
        if (mode == Mode::stop && strike && ++f.ordinal == strike)
            throw std::runtime_error("interrupt");
    };
    if (mode == Mode::watch)
        source_runtime_register_write_observer(f.memory, &f.observer, watch);
    if (mode == Mode::write_guard || mode == Mode::stop)
        source_runtime_register_write_guard(f.memory, &f.observer, watch);
    if (mode == Mode::mutate || mode == Mode::observed || mode == Mode::callback || mode == Mode::remap_scale)
        f.observer = [&](const Store &e) {
            r.observed.push_back(e);
            if (mode == Mode::callback && r.observed.size() == strike)
                throw std::runtime_error("observer");
            if (mode == Mode::mutate && e.instruction == 0x32cc1bu)
                f.put(e.address, 0x341);
            if (mode == Mode::remap_scale && e.instruction == 0x4bc80u) {
                f.memory.release(0x46a000u);
                ro.fill(std::byte{});
                f.memory.mount(0x46a000u, ro, AccessMode::ReadOnly, "replacement");
            }
        };
    Serial serial(f.memory,
                  mode == Mode::immediate ? Serial::Visibility::EveryStore : Serial::Visibility::CallBoundary);
    std::optional<Serial> extra;
    if (mode == Mode::extra_serial)
        extra.emplace(f.memory);
    Services other;
    std::optional<Scope> owner;
    auto &svc = mode == Mode::wrong_services ? other : f.services;
    if (mode != Mode::unowned) {
        if (mode == Mode::bad_top)
            owner.emplace(f.memory, serial, svc, f, Scope::ShadowFade{0u});
        else if (root != (mode == Mode::wrong_root))
            owner.emplace(f.memory, serial, svc, f, Scope::ShadowFade{top + 0x50u});
        else
            owner.emplace(f.memory, serial, svc, f);
    }
    std::optional<Scope> nested;
    if (mode == Mode::inner)
        nested.emplace(f.memory, serial, other, f);
    if (mode == Mode::restored) {
        Scope child(f.memory, serial, other, f);
    }
    LiveState s{f.memory, f.observer, f.services,
                mode == Mode::wrong_code ? SourcePhysicsContactImage::MapPack11
                                         : SourcePhysicsContactImage::TitleUpdate15};
    s.load(a);
    f.trace = mode == Mode::first;
    f.second = mode == Mode::second;
    if (mode == Mode::rebind)
        f.services.instruction = [&](Word pc) {
            ++f.instructions;
            f.pc = pc;
        };
    actual.clear();
    visited.clear();
    try {
        r.accepted = step<Direct>(s);
    } catch (const std::exception &e) {
        r.fault = true;
        r.why = e.what();
    }
    r.abi = s.save();
    r.cursor = f.pc;
    r.serial = serial.load();
    r.extra = extra ? extra->load() : 0;
    r.callbacks = f.instructions;
    r.events = f.events;
    if (mode == Mode::watch)
        source_runtime_unregister_write_observer(f.memory, &f.observer);
    if (mode == Mode::write_guard || mode == Mode::stop)
        source_runtime_unregister_write_guard(f.memory, &f.observer);
    r.banks = f.memory.checkpoint();
    if (mode == Mode::normal || mode == Mode::observed) {
        if (r.fault || !same(r.abi, row.out)) {
            std::fprintf(stderr, "id %u mode %u direct %u %s, flags %x vs %x cw %x vs %x sw %x vs %x mx %x vs %x\n",
                         row.id, Word(mode), Direct, r.why.c_str(), r.abi.eflags, row.out.eflags,
                         r.abi.floating_point->x87_control_word, row.out.floating_point->x87_control_word,
                         r.abi.x87_status, row.out.x87_status, r.abi.floating_point->mxcsr,
                         row.out.floating_point->mxcsr);
            throw std::runtime_error("physical ABI mismatch");
        }
        require(r.serial == row.writes.size() && r.cursor == 0x4bc9eu, "serial or last instruction");
        decltype(row.after) image{};
        f.memory.read(top - 80, image);
        require(image == row.after, "physical bank mismatch");
        if (r.accepted)
            require(actual == row.writes && visited == row.instructions,
                    "physical direct instruction or write sequence");
        if (mode == Mode::observed)
            require(records(r.observed) == row.writes, "physical observed write sequence");
    }
    return r;
}
int verify(char **argv) {
    FILE *file = std::fopen(argv[1], "rb");
    require(file, "no input");
    const auto limit = Corpus::word(file);
    const bool forced = std::stoul(argv[2]);
    Word direct = 0, writes = 0, denied = 0, changes = 0, interruptions = 0, refused_mount = 0;
    require(limit > 0 && limit % 3 == 0, "model and two shadow frames required");
    for (Word i = 0; i < limit; ++i) {
        Corpus row(file);
        auto ref = compare<false>(row, Mode::normal);
        auto trial = compare<true>(row, Mode::normal);
        require(equal(ref, trial) && trial.accepted == !forced, "normal control");
        direct += trial.accepted;
        writes += trial.serial;
        compare<true>(row, Mode::observed);
        // Replay interruptions on both sides of every original store
        // for each frame shape, including every rounding mode.
        if (i % (limit / 3) >= 8 && i % 32)
            continue;
        for (Word j = 1; j < Word(Mode::total); ++j) {
            auto m = Mode(j);
            // The ordinary bank itself rejects two virtual addresses
            // for overlapping bytes in different mounted storage owners.
            if (m == Mode::scale_alias) {
                bool refused = false;
                try {
                    compare<true>(row, m);
                } catch (const std::logic_error &e) {
                    refused = std::string(e.what()) == "Native runtime allocations overlap their backing";
                }
                require(refused, "overlapping host storage unexpectedly allowed");
                ++refused_mount;
                continue;
            }
            bool fault = m == Mode::stop || m == Mode::callback;
            for (Word rep = 1; rep <= (fault ? row.writes.size() : std::size_t(1)); ++rep) {
                auto o = compare<false>(row, m, rep);
                auto d = compare<true>(row, m, rep);
                bool expect = (m == Mode::changed_scale || m == Mode::zero_scale || m == Mode::restored) && !forced;
                if (!equal(o, d) || d.accepted != expect || (fault && !d.fault)) {
                    std::fprintf(stderr, "id %u mode %u rep %u expected %u got %u fault %s same %u\n", row.id, j,
                                 rep, expect, d.accepted, d.why.c_str(), equal(o, d));
                    throw std::runtime_error("control divergence");
                }
                if (m == Mode::readonly || m == Mode::missing_slot || m == Mode::crash_scale)
                    require(d.fault, "lost original fault");
                if (m == Mode::changed_scale || m == Mode::zero_scale)
                    changes += d.abi.gp != ref.abi.gp || d.banks != ref.banks;
                if (m == Mode::first || m == Mode::second)
                    require(d.callbacks > 0, "missing instruction trace");
                if (m == Mode::watch || m == Mode::write_guard) {
                    require(d.events.size() == 3 * row.writes.size(), "lost event");
                    for (unsigned z = 0; z < row.writes.size(); ++z) {
                        const auto &w = row.writes[z];
                        require(d.events[z * 3] == w.pc && d.events[z * 3 + 1] == w.at &&
                                    d.events[z * 3 + 2] == w.width,
                                "guard/observer event mismatch");
                    }
                }
                interruptions += fault;
                denied += !d.accepted;
            }
        }
    }
    std::fclose(file);
    std::printf("{\"cases\":%u,\"writes\":%u,\"direct\":%u,\"denied\":%u,\"interruptions\":%u,\"changed\":%u,"
                "\"refused_mount\":%u}\n",
                limit, writes, direct, denied, interruptions, changes, refused_mount);
    return 0;
}

} // namespace
int main(int argc, char **argv) try {
    require(argc == 3, "expected cases and reference flag");
    return verify(argv);
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
