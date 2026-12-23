#include "physics/runtime/native_tu15_frame_ray_program.hpp"
#include "physics/runtime/native_tu15_frame_effect_update_state.hpp"
#include "physics/runtime/native_tu15_mopp_ray_dispatch_tables.hpp"
#include "physics/runtime/native_tu15_mopp_ray_setup_provider.hpp"
#include "physics/runtime/native_tu15_bsp_segment.hpp"
#include "native_tu15_motion_transfer_common.hpp"

namespace halo2 {
using LiveState = native_frame_effect_update::SharedState;
struct Stop {};
static thread_local bool finish_empty;
static void run_30aa70(LiveState &s) {
    using namespace native_mopp_ray_traversal_detail;
    const auto result = entry_prefix<EntryOwner::death>(s);
    if (result == EntryContinuation::retained || s.ray_input)
        throw std::runtime_error("unavailable program entry");
    if (!finish_empty)
        throw Stop{};
    std::uint32_t target{};
    if (s.gp[0] != 0 || !native_mopp_ray_dispatch_detail::read_dispatch_tables(s, target) ||
        target != 0x30b6afu || !native_mopp_ray_dispatch_detail::empty_case(s))
        throw std::runtime_error("unavailable empty return");
}
} // namespace halo2
#define HALO2_FRAME_RAY_PROGRAM 1
#include "physics/runtime/native_tu15_frame_update_entry.hpp"

namespace {
using namespace motion_transfer_test;
namespace ray = native_frame_mopp_ray;
namespace setup = native_mopp_ray_setup_detail;
enum class Mode {
    ordinary,
    stale,
    watched,
    guarded,
    observer,
    changed,
    protected_argument,
    protected_local,
    bound,
    high,
    serial,
    split,
    no_provider,
    alias,
    physical_guard,
    no_world,
    nested,
    throw_entry,
    active_fp,
    direction,
    count
};
struct Result {
    Abi abi;
    Word cursor;
    std::uint64_t writes;
    SourceRuntimeMemory::Checkpoint after;
    std::string error;
    std::vector<Word> records;
    bool consumed;
    bool same_as(const Result &b) const {
        return same(abi, b.abi) && cursor == b.cursor && writes == b.writes && after == b.after &&
               error == b.error && records == b.records;
    }
};
struct Fixture {
    SourceRuntimeMemory bank;
    Services services;
    Abi input{};
    Observer observer;
    Mode mode;
    bool trace{}, other{};
    Word pc{}, top{}, local{}, sp{};
    const Serial *serial{};
    std::vector<Word> records;
    struct Required {
        Fixture *f;
        void operator()(SourcePhysicsContactMemory &, const SourcePhysicsContactRuntimeCall &, Abi &,
                        const Observer &) const {
            throw std::runtime_error("unselected owner");
        }
        static bool matches(const Services::RequiredOwner &fn, const void *ctx) noexcept {
            auto *target = fn.target<Required>();
            return target && target->f == ctx;
        }
    };
    static bool valid(const void *ctx, const ray::Owner &owner, const Services &services) noexcept {
        const auto &f = *static_cast<const Fixture *>(ctx);
        return f.mode != Mode::stale && owner.receipts == ctx && &owner.bank == &f.bank &&
               &owner.cursor == &f.pc && &owner.serial == f.serial && &services == &f.services &&
               services.immutable_instruction_cursor.identifies(services) &&
               Required::matches(services.required_owner, ctx);
    }
    static bool unwatched(const void *ctx, Word, std::size_t) noexcept {
        return static_cast<const Fixture *>(ctx)->mode != Mode::watched;
    }
    void put(Word at, Word value) { bank.write(at, std::as_bytes(std::span(&value, 1))); }
    Fixture(const Json &row, Mode which) : mode(which) {
        input.gp = row.at("gp");
        input.xmm = row.at("xmm");
        input.eflags = row.at("eflags");
        floating(input, row.at("before_fp"));
        if (mode == Mode::direction)
            input.eflags |= 0x400;
        if (mode == Mode::active_fp) {
            input.x87_depth = 1;
            input.x87[0] = 3.25L;
        }
        sp = input.gp[4];
        top = ((sp - 4) & ~15u) - 0x60u;
        local = ((top - 4) & ~15u) - 0x1a0u;
        for (const auto &region : row.at("banks")) {
            const Word base = region.at("address");
            auto bytes = decode(region.at("before"));
            if (base == stack && mode == Mode::physical_guard) {
                auto holder = std::make_shared<std::vector<std::byte>>(bytes);
                auto watch = [this](Word at, std::size_t width) {
                    records.insert(records.end(), {at, Word(width), pc});
                };
                bank.mount(stack,
                           std::make_shared<SourceRuntimeMemoryBacking>(holder, std::span(*holder), watch),
                           Access::ReadWrite, "physical");
            } else if (base == stack && mode == Mode::split) {
                const auto n = top - stack + 5u;
                bank.mount(base, std::span(bytes).first(n), Access::ReadWrite, "prefix");
                bank.mount(base + n, std::span(bytes).subspan(n), Access::ReadWrite, "suffix");
            } else
                bank.mount(base, bytes, Access::ReadWrite, "test");
        }
        finish_empty = row.at("stop") == 0x63000000u;
        if (finish_empty) {
            const auto table = decode(row.at("table"));
            bank.mount(0x30b000, table, Access::ReadOnly, "tables");
        }
        if (mode == Mode::alias) {
            // The EBX save changes the first opcode. A hoisted read would see 0x37.
            put(sp + 8, local + 8 - 0x30);
            put(local + 8, 0x37);
            put(local + 8 - 0x30 + 0xc, 0x3f800000);
            input.gp[3] &= 0xffffff00u;
        }
        services.instruction = [this](Word site) { pc = site; };
        services.instruction_cursor = {&pc,
                                       &trace,
                                       &other,
                                       literal_sites,
                                       std::this_thread::get_id(),
                                       &services.instruction.target_type(),
                                       true,
                                       true};
        services.required_owner = Required{this};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          this, &Required::matches};
        PhysicsLiveWorldTu15::seal(services);
        if (mode == Mode::observer)
            source_runtime_register_write_observer(bank, &records, [this](Word at, std::size_t width) {
                records.insert(records.end(), {at, Word(width), pc});
            });
        if (guard())
            source_runtime_register_write_guard(bank, &records, [this](Word at, std::size_t width) {
                records.insert(records.end(), {at, Word(width), pc});
                if (mode == Mode::protected_argument && at == top + 4)
                    throw std::runtime_error("argument protected");
                if (mode == Mode::protected_local && at == local + 0x28)
                    throw std::runtime_error("local protected");
                if (mode == Mode::changed && at == top)
                    put(top + 4, 0xbad00000);
                if (mode == Mode::throw_entry && at == top - 4)
                    throw std::runtime_error("entry protected");
            });
    }
    bool guard() const {
        return mode == Mode::guarded || mode == Mode::changed || mode == Mode::throw_entry ||
               mode == Mode::protected_argument || mode == Mode::protected_local;
    }
    ~Fixture() {
        if (guard())
            source_runtime_unregister_write_guard(bank, &records);
        if (mode == Mode::observer)
            source_runtime_unregister_write_observer(bank, &records);
    }
    // Reproduce the ordinary packet boundary. Stop both paths after the
    // last prologue read, just before the first dispatch table access.
    void checked(WorldState &s) {
        Abi packet = s.save();
        auto call = [&] {
            physics_step_detail::FpScope controls(*packet.floating_point);
            LiveState child{bank, observer, services, s.image};
            child.load(packet);
            try {
                run_30aa70(child);
            } catch (...) {
                packet = child.save();
                throw;
            }
            packet = child.save();
        };
        try {
            call();
        } catch (...) {
            s.load(packet);
            throw;
        }
        s.load(packet);
    }
    Result run(bool enabled) {
        physics_step_detail::FpScope controls(*input.floating_point);
        Serial writes(bank, Serial::Visibility::CallBoundary);
        serial = &writes;
        std::optional<Serial> every;
        if (mode == Mode::serial)
            every.emplace(bank);
        ray::Owner owner{bank,
                         writes,
                         this,
                         pc,
                         mode == Mode::bound ? local + 1 : stack,
                         mode == Mode::high ? sp + 4 : stack + 0x8000,
                         &unwatched};
        WorldState s{bank, observer, services, SourcePhysicsContactImage::TitleUpdate15};
        s.load(input);
        const auto initial = writes.load();
        auto *stats = ray::program::metrics();
        const auto direct = stats ? stats->direct : 0;
        std::string error;
        {
            std::optional<ray::Scope> outer, inner;
            if (enabled && mode != Mode::no_provider)
                outer.emplace(owner, mode == Mode::no_world ? nullptr : this, valid, nullptr, nullptr,
                              ray::program::launch);
            if (enabled && mode == Mode::nested)
                inner.emplace(owner, this, valid, nullptr, nullptr, ray::program::launch);
            try {
                const auto next = setup::setup_provider<true>(
                    s, [&] { checked(s); }, native_bsp_segment_detail::spill_reference);
                if (next != setup::setup_complete)
                    throw std::runtime_error("setup at " + std::to_string(next));
                require(finish_empty, "unexpected whole return");
            } catch (const Stop &) {
                error = "classified";
            } catch (const std::exception &e) {
                error = e.what();
            }
        }
        require(!ray::Provider::current, "provider escaped");
        return {s.save(), pc,      writes.load() - initial,        bank.checkpoint(),
                error,    records, stats && stats->direct > direct};
    }
};
void physical(const Json &row, const Fixture &f, const Result &r) {
    auto expected = f.input;
    expected.gp = row.at("final_gp");
    expected.xmm = row.at("final_xmm");
    expected.eflags = row.at("final_eflags");
    floating(expected, row.at("final_fp"));
    if (!same(expected, r.abi)) {
        differences(expected, r.abi);
        throw std::runtime_error("physical packet");
    }
    std::uint64_t stores = 0;
    for (const auto &event : row.at("writes"))
        stores += event.at("written").get<std::string>().size() == 32 ? 2 : 1;
    require(r.writes == stores, "physical writes");
    for (const auto &region : row.at("banks")) {
        const auto data = decode(region.at("after"));
        const auto p = f.bank.view(region.at("address").get<Word>(), data.size());
        if (!std::ranges::equal(p, data)) {
            int shown = 0;
            for (std::size_t k = 0; k < p.size() && shown < 20; ++k)
                if (data[k] != p[k]) {
                    std::cerr << std::hex << region.at("address").get<Word>() + k << ":" << int(data[k])
                              << "/" << int(p[k]) << " ";
                    ++shown;
                }
            std::cerr << "at " << std::dec << row.at("id") << "\n";
            throw std::runtime_error("physical bytes");
        }
    }
}
} // namespace
int main(int argc, char **argv) try {
    auto data = Json::parse(std::ifstream(argv[1]));
    auto *stats = ray::program::metrics();
    require(stats, "expected stats");
    unsigned comparisons = 0, failures = 0, returns = 0, declined = 0;
    const bool before = argc == 3 && std::string_view(argv[2]) == "before";
    const bool first_read = argc == 3 && std::string_view(argv[2]) == "first_read";
    for (auto &row : data) {
        const auto id = row.at("id").get<unsigned>();
        const auto valid = row.at("opcode").get<Word>() <= 0x6b;
        for (unsigned n = 0; n < (argc == 2 && id < 8 ? unsigned(Mode::count) : 1u); ++n) {
            auto mode = Mode(n);
            Fixture f(row, mode), g(row, mode);
            const auto a = f.run(false), b = g.run(true);
            ++comparisons;
            bool direct = argc == 2 && valid && (mode == Mode::ordinary || mode == Mode::nested);
            if (!a.same_as(b) || b.consumed != direct) {
                std::cerr << "row " << id << " mode " << n << " cursor " << std::hex << a.cursor << " "
                          << b.cursor << std::dec << " direct " << b.consumed << " stores " << a.writes << " "
                          << b.writes << " errors " << a.error << " " << b.error << "\n";
                differences(a.abi, b.abi);
                throw std::runtime_error("compared programs");
            }
            if (before || first_read) {
                if (b.error != "setup at " + std::to_string(before ? 0 : 0x30b899u) ||
                    b.writes != unsigned(first_read)) {
                    std::cerr << "mode " << argv[2] << " row " << id << " result " << b.error << " stores "
                              << b.writes << "\n";
                    throw std::runtime_error("incorrect setup continuation");
                }
                ++declined;
                continue;
            }
            if (mode == Mode::alias)
                require(b.abi.gp[0] == 0, "stale opcode");
            if (mode == Mode::changed)
                require(b.abi.gp[3] == 0xbad00000u, "stale variables");
            if (mode == Mode::ordinary) {
                if (finish_empty)
                    returns += b.consumed;
                if (!finish_empty && b.error != "classified")
                    std::cerr << "row " << id << " error " << b.error << "\n";
                require(finish_empty ? b.error.empty() : b.error == "classified",
                        "program did not reach return");
                physical(row, g, b);
            }
            if (!finish_empty && b.error != "classified")
                ++failures;
            if (mode == Mode::observer) {
                std::vector<Word> expected;
                for (const auto &entry : row.at("writes")) {
                    Word at = entry.at("address"), pc = entry.at("instruction");
                    auto width = Word(decode(entry.at("written")).size());
                    for (Word k = 0; k < width; k += 8)
                        expected.insert(expected.end(), {at + k, std::min(width, 8u), pc});
                }
                if (expected != b.records) {
                    for (size_t i = 0; i < std::min(expected.size(), b.records.size()); ++i)
                        if (expected[i] != b.records[i]) {
                            std::cerr << "write " << i / 3 << " col " << i % 3 << " expected " << std::hex
                                      << expected[i] << " got " << b.records[i] << "\n";
                            break;
                        }
                    throw std::runtime_error("original write order");
                }
            }
        }
    }
    require(stats->stores == 14 * stats->direct && stats->faults + returns == stats->direct,
            "program arguments or interruption count");
    std::cout << Json{{"comparisons", comparisons}, {"faults", failures},      {"direct", stats->direct},
                      {"returns", returns},         {"declined", declined},    {"calls", stats->calls},
                      {"policy", stats->policy},    {"inputs", stats->inputs}, {"writes", stats->writes},
                      {"stores", stats->stores}}
              << '\n';
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << "\n";
    return 1;
}
