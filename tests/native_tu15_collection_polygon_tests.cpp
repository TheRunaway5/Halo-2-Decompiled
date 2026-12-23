// Run the authenticated 1F5FE0 and the installed handler on separate runtime
// banks. Their saved words, local point, shape bytes and write serial must all
// agree, including the state at a failed table access or rejected store.
#define run_1f16f0 original_polygon
#include "polygon_fixture.inc"
#undef run_1f16f0
namespace t_world::installed {
#include "polygon_installed.inc"
}

namespace {
using Word = std::uint32_t;
using Scope = native_collection_exchange::Scope;
using Serial = SourceRuntimeWriteSerial;
enum class Mode {
    plain, partial, watched, guarded, anchor, traversal, every_store, trace, other_service,
    alias_transform, short_table, long_ring, missing_vertex, missing_edge, missing_matrix,
    missing_save_page, missing_surface, read_only, bad_second_edge, shape_over_args, count
};

struct Receipt {
    bool pinned;
    bool anchors(Word at, std::size_t size) const { return pinned && shape + 24 - at < size; }
};

Case polygon_case(std::mt19937 &rng, unsigned seed, Mode mode) {
    // Fill the table lengths and the otherwise unused left surface indices.
    // The original only inspects the right one to select a side.
    constexpr unsigned kinds[]{0, 1, 2, 4, 6, 7, 8, 9, 10, 11, 12, 14};
    auto test = author(rng, kinds[seed % std::size(kinds)] * owners);
    auto &m = test.memory;
    const auto index = physics_step_detail::r(m, stack + 16, 4);
    m.put(bsp + 0x28, 32);
    m.put(bsp + 0x30, 64);
    m.put(bsp + 0x38, 64);
    for (Word e = 0; e < 64; ++e) m.put(edges + e * 12 + 8, index, 2);
    test.abi.fs_base = 0x4f0000u;
    test.abi.x87_depth = seed % 8;
    for (unsigned k = 0; k < test.abi.x87_depth; ++k) test.abi.x87[k] = double(k) - 3.125;
    switch (mode) {
    case Mode::alias_transform: test.abi.gp[7] = shape; break;
    case Mode::shape_over_args: test.abi.gp[1] = stack - 16; break;
    case Mode::short_table: m.put(bsp + 0x30, 0); break;
    case Mode::missing_vertex: m.pages.erase(vertices >> 12); break;
    case Mode::missing_edge: m.pages.erase(edges >> 12); break;
    case Mode::missing_matrix: m.pages.erase(transform >> 12); test.abi.gp[7] = transform; break;
    case Mode::missing_save_page: m.pages.erase((stack - 1) >> 12); break;
    case Mode::missing_surface: m.pages.erase(surfaces >> 12); break;
    case Mode::bad_second_edge: case Mode::long_ring:
        m.put(surfaces + 8 * index + 2, 0, 2);
        for (Word e = 0; e < 17; ++e) {
            m.put(edges + 12 * e, e, 2);
            m.put(edges + 12 * e + 4, mode == Mode::bad_second_edge ? 0xffffu : (e + 1) % 17, 2);
            m.put(edges + 12 * e + 10, 0xffffu, 2);
        }
        break;
    default: break;
    }
    return test;
}

unsigned extent(Word base, Mode mode) {
    return base == shape && mode == Mode::partial ? 0x200u : 4096u;
}

struct Trial : Result {
    SourceRuntimeMemory bank;
    std::vector<std::pair<Word, std::size_t>> guard;
    std::vector<Word> trace;
    std::uint64_t serial{};
    Trial(const Case &c, Mode mode, bool installed, bool direct, Word reject = 0) {
        using Access = SourceRuntimeMemory::Access;
        for (const auto &[index, bytes] : c.memory.pages) {
            const auto base = index << 12;
            const auto access = base == shape && mode == Mode::read_only ? Access::ReadOnly : Access::ReadWrite;
            bank.mount(base, std::span(*bytes).first(extent(base, mode)), access, "polygon fixture");
        }
        Serial writes(bank, mode == Mode::every_store ? Serial::Visibility::EveryStore : Serial::Visibility::CallBoundary);
        const Receipt receipt{mode == Mode::anchor};
        SourcePhysicsContactRecordObserver observer;
        if (mode == Mode::watched) observer = [&](const auto &e) { stores.push_back(e); };
        if (mode == Mode::guarded)
            source_runtime_register_write_guard(bank, this, [&](Word at, std::size_t size) {
                guard.emplace_back(at, size);
                if (reject && cursor == reject) throw std::runtime_error("guarded polygon write");
            });
        bool active = mode == Mode::trace;
        SourcePhysicsWorldRuntimeServices services, other;
        services.instruction = [&](Word site) {
            cursor = site;
            if (active) trace.push_back(site);
        };
        services.instruction_cursor = {&cursor, &active, nullptr, native_census_detail::service_sites,
            std::this_thread::get_id(), &services.instruction.target_type(), true, true};
        t_world::ObservedWorldState state{bank, observer, services, SourcePhysicsContactImage::TitleUpdate15};
        state.selected_observation_pcs = true;
        auto &statistics = *native_collection_polygon::counts();
        const auto before = statistics.direct;
        std::optional<Scope> scope;
        if (installed && !native_collection_exchange::reference())
            scope.emplace(bank, writes, mode == Mode::other_service ? other : services, receipt,
                mode == Mode::traversal ? Scope::Access::traversal : Scope::Access::collection);
        const auto saved = _mm_getcsr();
        _mm_setcsr(c.mxcsr);
        state.load(c.abi);
        try { (installed ? t_world::installed::run_1f16f0 : t_world::original_polygon)(state); }
        catch (const std::exception &error) { fault = error.what(); }
        mxcsr = _mm_getcsr();
        _mm_setcsr(saved);
        admitted = statistics.direct != before;
        abi = state.save();
        serial = writes.load();
        scope.reset();
        if (mode == Mode::guarded) source_runtime_unregister_write_guard(bank, this);
        if (admitted != (installed && direct && mode <= Mode::partial))
            throw std::runtime_error("Unexpected polygon admission");
    }

    bool same(const Trial &b, const Case &c, Mode mode) const {
        if (fault != b.fault || mxcsr != b.mxcsr || !same_abi(abi, b.abi) || abi.fs_base != b.abi.fs_base ||
            cursor != b.cursor || serial != b.serial || guard != b.guard || trace != b.trace || stores != b.stores)
            return false;
        for (unsigned k = 0; k < abi.x87_depth; ++k)
            if (std::memcmp(&abi.x87[k], &b.abi.x87[k], 10)) return false;
        for (const auto &[index, bytes] : c.memory.pages) {
            const auto base = index << 12;
            std::array<std::byte, 4096> left{}, right{};
            bank.read(base, std::span(left).first(extent(base, mode)));
            b.bank.read(base, std::span(right).first(extent(base, mode)));
            if (left != right) return false;
        }
        return true;
    }
};
} // namespace

int main(int argc, char **argv) try {
    if (argc != 3 || !native_collection_polygon::counts()) return 2;
    const bool direct = std::string_view(argv[2]) == "native";
    const auto cases = std::stoul(argv[1]);
    std::mt19937 rng(0x1f5fe0u);
    std::uint64_t writes{}, observed{}, guarded{}, faults{}, stops{}, admitted{}, direct_writes{};
    for (unsigned i = 0; i < cases; ++i) {
        const auto mode = Mode(i % unsigned(Mode::alias_transform));
        auto test = polygon_case(rng, i, mode);
        Trial a(test, mode, false, direct), b(test, mode, true, direct);
        if (!a.same(b, test, mode) || !a.fault.empty()) {
            std::fprintf(stderr, "Unexpected result in case %u mode %u at %x/%x\n", i, unsigned(mode), a.cursor, b.cursor);
            return 1;
        }
        admitted += b.admitted;
        if (b.admitted) direct_writes += a.serial;
        writes += a.serial;
        observed += a.stores.size();
        guarded += a.guard.size();
    }
    // A malformed ring or protected destination within the active collection
    // must take the original body before the first effect.
    unsigned invalid{};
    if (direct) {
        for (unsigned path = unsigned(Mode::alias_transform); path < unsigned(Mode::count); ++path) {
            const auto mode = Mode(path);
            for (unsigned i = 0; i < 64; ++i) {
                auto test = polygon_case(rng, i, mode);
                Trial a(test, mode, false, true), b(test, mode, true, true);
                if (!a.same(b, test, mode)) {
                    std::fprintf(stderr, "Fallback mismatch in case %u mode %u at %x/%x\n", i, path, a.cursor, b.cursor);
                    return 1;
                }
                faults += !a.fault.empty();
                ++invalid;
            }
        }
        const auto mode = Mode::guarded;
        auto test = polygon_case(rng, 0, mode);
        test.abi.gp[7] = transform;
        for (Word site : {0x1f5ffcu, 0x1f5fffu, 0x1f6006u, 0x1f600du, 0x1f600eu,
                          0x1f6013u, 0x1f6016u, 0x1f601cu, 0x1f6021u, 0x1f6027u,
                          0x1f6030u, 0x1f6038u, 0x1f6039u, 0x1f60d1u, 0x1f60fau,
                          0x1f6128u, 0x1f6147u, 0x1f614cu, 0x1f6151u, 0x1f6156u,
                          0x1f6169u, 0x1f6175u, 0x1f618du, 0x1f619au, 0x1f619du}) {
            Trial a(test, mode, false, true, site), b(test, mode, true, true, site);
            if (a.cursor != site || a.fault != "guarded polygon write" || !a.same(b, test, mode)) {
                std::fprintf(stderr, "Write prefix mismatch at %x\n", site);
                return 1;
            }
            ++stops;
        }
    }
    const auto &stats = *native_collection_polygon::counts();
    if (!observed || !guarded || admitted != stats.direct || direct_writes != stats.stores ||
        (direct && (!admitted || !faults || !stats.transformed || stats.transformed == admitted ||
                    !stats.invalid || !stats.guarded))) return 3;
    std::printf("{\"pairs\":%lu,\"direct\":%lu,\"transformed\":%lu,\"corners\":%lu,\"stores\":%lu,"
        "\"direct_stores\":%lu,\"observed\":%lu,\"guarded\":%lu,\"invalid_layout_or_policy\":%u,"
        "\"faults\":%lu,\"write_prefixes\":%lu}\n", cases, admitted, stats.transformed, stats.corners,
        writes, direct_writes, observed, guarded, invalid, faults, stops);
    return 0;
} catch (const std::exception &error) {
    std::fprintf(stderr, "Polygon fixture failed, %s\n", error.what());
    return 1;
}
