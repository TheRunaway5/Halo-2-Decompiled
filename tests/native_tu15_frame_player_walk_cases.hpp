#pragma once

#include "physics/runtime/native_tu15_frame_player_walk_kernel.hpp"

// These cases use the original 1A8E50, 1A8F10 and 16EA60 functions
// extracted for native_tu15_frame_slots_tests by the production binder.
namespace slot_test::players {
namespace walk = native_frame_player_walk;
constexpr std::array<Word, 18> sites{
    0x15bf5c, 0x15bfaa, 0x15ec12, 0x15eca5, 0x1658d1, 0x165983,
    0x15ea6c, 0x15eb82, 0x164778, 0x164862, 0x1a6850, 0x1a686c,
    0x1a68b8, 0x1a68e1, 0x1a697e, 0x1a6a28, 0x1a6ab1, 0x1a6b4e};
enum class Mode {
    normal, header_alias, bitmap_alias, record_alias, wrapped, large, short_row, invalid_index,
    traced, service, callback, observer, guarded, interrupted, serial, anchor, invalid_owner,
    changed, wrong_image, mmx, wrong_site, wrong_target, other_owner, x87, other_flags, count
};

Result run(unsigned index, Word seed, Mode mode, bool candidate, bool enabled, bool samples) {
    const Word site = sites.at(index);
    const bool linked = index >= 6;
    const Word target = linked ? 0x1a8f10 : 0x1a8e50;
    const Word top = stack + 0x300, iterator = top + 0x10;
    const Word array = mode == Mode::header_alias ? top - 0x40 : pool;
    const Word bitmap = mode == Mode::bitmap_alias ? top - 12 : arena + 512;
    const Word records = mode == Mode::record_alias ? top - 8 :
                         mode == Mode::wrapped ? 0xfffffff0u : rows;
    const Word stride = mode == Mode::short_row ? 2 : 64;
    const Word maximum = mode == Mode::large ? 17 : 16;
    std::mt19937 random(seed * 29 + index);
    SourceRuntimeMemory bank;
    bank.mount(arena, std::vector<std::byte>(4096), Access::ReadWrite, "players");
    bank.mount(stack, std::vector<std::byte>(4096), Access::ReadWrite, "caller");
    auto put = [&](Word address, Word value) {bank.write(address, std::as_bytes(std::span(&value, 1)));};
    const Word limit = mode != Mode::normal ? 16 : (seed % 4 ? random() % 17 : 16);
    const Word start = mode == Mode::invalid_index ? 0xfffffffe : mode == Mode::normal && seed % 3 ?
                       Word(random() % 17) : 0xffffffffu;
    put(iterator, random());
    put(iterator + 4, array);
    put(iterator + 8, random());
    put(iterator + 12, start);
    put(array + 0x20, maximum);
    put(array + 0x24, stride);
    put(array + 0x38, limit);
    put(array + 0x44, records);
    put(array + 0x48, bitmap);
    put(bitmap, mode != Mode::normal || seed % 4 == 0 ? 0xffffffffu : seed % 11 ? random() : 0);
    for (Word n = 0; n < 16; ++n) {
        const bool skip = mode != Mode::normal || seed % 12 == 0 || (random() & 1);
        put(rows + 64*n, (random() & 0xffffu) | (skip ? 0x20000 : 0));
        put(rows + 64*n + 0x2c, skip ? 0xffffffffu : 0u);
    }

    Result result{};
    slots::Services services;
    services.required_owner = [](auto &, const auto &, auto &, const auto &) {};
    services.instruction = [&](Word pc) { result.cursor = pc; };
    bool tracing = mode == Mode::traced;
    const std::array hooks{mode == Mode::service ? 0x1a8e50u : 0x38846eu, 0x21f590u, 0x33b595u};
    services.instruction_cursor = {&result.cursor, &tracing, nullptr, hooks,
                                    std::this_thread::get_id(), &services.instruction.target_type(), true, true};
    SourcePhysicsContactRecordObserver observer;
    if (mode == Mode::observer)
        observer = [&](const auto &event) { result.events.push_back(event); };
    State s(bank, observer, services, mode == Mode::wrong_image ?
            SourcePhysicsContactImage::MapPack11 : SourcePhysicsContactImage::TitleUpdate15);
    SourcePhysicsWorldRuntimeAbi abi{};
    for (auto &reg : abi.gp) reg = random();
    abi.gp[4] = top;
    abi.gp[6] = iterator;
    abi.eflags = 0x602u | (random() & 0x8d5u);
    if (mode == Mode::mmx) abi.active_mmx.emplace();
    s.load(abi);
    if (mode == Mode::x87) s.fp.count = 1;
    if (mode == Mode::other_flags) s.other_flags |= 0x40;
    if (mode == Mode::callback) services.instruction = [&](Word pc) { result.cursor = pc; };
    for (auto &x : s.xmm) x = _mm_castsi128_ps(_mm_set1_epi32(int(random())));
    const auto fail = [&](Word, std::size_t) {
        if (++result.calls == seed + 1) throw std::runtime_error("player write stop");
    };
    if (mode == Mode::guarded) source_runtime_register_write_guard(bank, &fail, fail);
    if (mode == Mode::interrupted) source_runtime_register_write_observer(bank, &fail, fail);
    SourceRuntimeWriteSerial serial(bank, SourceRuntimeWriteSerial::Visibility::CallBoundary);
    std::optional<SourceRuntimeWriteSerial> extra;
    if (mode == Mode::serial) extra.emplace(bank);
    const walk::Owner owner{bank, serial, &mode, result.cursor, stack, top + 0x100,
        [](const void *context, Word, std::size_t) noexcept {
            return *static_cast<const Mode *>(context) != Mode::anchor;
        }};
    const auto valid = [](const void *context, const walk::Owner &, const slots::Services &live) noexcept {
        return *static_cast<const Mode *>(context) != Mode::invalid_owner && !!live.required_owner;
    };
    slots::Services other;
    if (mode == Mode::changed) services.required_owner = {};
    std::vector<std::pair<Word,Word>> writes;
    const bool output = candidate && samples && mode == Mode::normal && enabled;
    if (output) {
        const walk::Request q{linked ? walk::Filter::linked : walk::Filter::active,
                              iterator, top, site + 5, s.gp[3], s.gp[5], s.gp[7]};
        walk::Advance plan;
        require(plan.prepare(owner, q), "player fixture not admitted");
        plan.publish(q, [&](Word address, Word value) {writes.emplace_back(address, value);});
        std::cout << "player " << site << ' ' << abi.eflags;
        for (auto v : abi.gp) std::cout << ' ' << v;
        for (auto at : {arena, stack}) {
            const auto view = bank.view(at, 4096);
            for (Word offset = 0; offset < view.size(); offset += 4) {
                const Word value = walk::load<Word>(view, offset);
                if (value) std::cout << ' ' << at + offset << ' ' << value;
            }
        }
        std::cout << " 0";
    }
    bool direct = false;
    try {
        if (candidate) {
            walk::Scope scope(owner, mode == Mode::other_owner ? other : services, &mode, valid);
            direct = walk::advance(s, s.gp, s.flags, &result.cursor,
                                   mode == Mode::wrong_site ? site + 1 : site,
                                   mode == Mode::wrong_target ? (linked ? 0x1a8e50u : 0x1a8f10u) : target);
        }
        if (!direct) {
            s.services.instruction(site);
            s.push(site, site + 5);
            if (linked) source::run_1a8f10(s);
            else source::run_1a8e50(s);
        }
    } catch (const std::exception &e) { result.error = e.what(); }
    if (mode == Mode::guarded) source_runtime_unregister_write_guard(bank, &fail);
    if (mode == Mode::interrupted) source_runtime_unregister_write_observer(bank, &fail);
    if (direct != (candidate && enabled && mode == Mode::normal)) {
        std::cerr << index << " mode=" << int(mode) << " seed=" << seed << " direct=" << direct << '\n';
        throw std::logic_error("player admission");
    }
    require(!walk::Provider::current, "player provider leaked");
    result.regs = Snapshot::capture(s);
    result.memory = bank.checkpoint();
    result.writes = serial.load();
    if (output) {
        std::cout << ' ' << s.save().eflags;
        for (auto v : s.gp) std::cout << ' ' << v;
        for (auto [address,value] : writes) std::cout << ' ' << address << ' ' << value;
        std::cout << '\n';
    }
    return result;
}

void check(bool enabled, bool samples) {
    unsigned comparisons = 0, interrupted = 0, direct = 0;
    auto compare = [&](unsigned index, Word seed, Mode mode) {
        const auto a = run(index, seed, mode, false, enabled, false);
        const auto b = run(index, seed, mode, true, enabled, samples);
        if (!a.regs.same(b.regs) || a.cursor != b.cursor || a.memory != b.memory ||
            a.writes != b.writes || a.error != b.error || a.calls != b.calls || a.events != b.events ||
            (mode == Mode::normal && !a.error.empty())) {
            std::cerr << "player " << index << " seed=" << seed << " mode=" << int(mode)
                      << " cursor=" << a.cursor << '/' << b.cursor << " regs=" << a.regs.same(b.regs)
                      << " events=" << a.writes << '/' << b.writes << " error=" << b.error << '\n';
            throw std::logic_error("player walk diverged");
        }
        ++comparisons;
        interrupted += !a.error.empty();
        direct += mode == Mode::normal && enabled;
    };
    for (unsigned i = 0; i < sites.size(); ++i) {
        for (Word seed = 0; seed < (samples ? 32u : 96u); ++seed) compare(i, seed, Mode::normal);
        for (unsigned m = 1; m < unsigned(Mode::count); ++m) compare(i, 0, Mode(m));
    }
    // Full tables of skipped players cover all 59 ordered stores. Both
    // guards and observers may stop the walk on any one of them.
    for (unsigned i : {0u, 6u}) for (Word stop = 1; stop < 59; ++stop) {
        compare(i, stop, Mode::guarded);
        compare(i, stop, Mode::interrupted);
    }
    const auto &counts = *walk::metrics();
    require(counts.direct == direct && counts.linked + counts.active == direct &&
            counts.stores == 8 * direct + 2 * counts.scans + counts.saved + 3 * counts.skipped,
            "player counters differ");
    std::cerr << "player comparisons=" << comparisons << " direct=" << direct
              << " exceptions=" << interrupted << '\n';
}
} // namespace slot_test::players
