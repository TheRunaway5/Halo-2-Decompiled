#include "gameplay/weapons/native_tu15_frame_effect_reset_kernel.hpp"
#include "gameplay/weapons/native_tu15_frame_weapon_dispatch_kernel.hpp"
#include "halo2/native_weapon_effect_dispatch_tu15.hpp"
#include "halo2/source_runtime_host_physical_memory.hpp"
#include <iostream>
#include <random>
#include <set>
#include <string>

namespace {
using namespace halo2;
using namespace native_frame_effect_reset;
namespace birth = native_frame_effect_creation;
namespace requests = native_frame_effect_requests;
using Serial = SourceRuntimeWriteSerial;
using Access = SourceRuntimeMemory::Access;
constexpr Word pool = 0x20200100, rows = pool + 0x200, effect = rows + 0x190;
constexpr Word tags = pool + 0x500, definition = pool + 0x600, events = pool + 0x700;
constexpr Word request = pool + 0x800, attachment = pool + 0x900, direction = pool + 0xa00;
constexpr Word options = pool + 0xb00, directory = pool + 0xc00, objects = pool + 0xd00;
constexpr Word object = pool + 0xe00, model = pool + 0xf00, top = 0x600ee000;
constexpr Word handle = 0xa3210001, tag = 0x81230002, actor = 0xcafe0003, invalid = ~Word{};
constexpr Word missing = 0x12345000;
constexpr Word players = pool + 0x1200, player_rows = pool + 0x1300, item = pool + 0x1700;
constexpr Word item_data = pool + 0x1800, cameras = pool + 0x1c00, category = pool + 0x1f00;
constexpr Word entries[]{0x178e30, 0x17afb0, 0x17a1a0, 0x17b0d0, 0x17b960, 0x17e5e0,
                         0x179610, 0x1791c0, 0x18be50, 0x18be00, 0xcabc0,
                         0x106f90, 0x108a70, 0x17dff0, 0x18c4b0};
enum class Policy { ordinary, nested, direct, borrowed, nested_borrowed, observe, trace, replace, mmx,
                    short_stack, guard, watched, registered, watched_row, missing_field, bad_address,
                    interrupt, trace_after, replace_after, guard_after, observed_after,
                    trace_reset, stop_reset };

void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
bool same(const Abi& a, const Abi& b) {
    return a.gp == b.gp && a.xmm == b.xmm && a.eflags == b.eflags && a.fs_base == b.fs_base &&
           a.x87 == b.x87 && a.x87_depth == b.x87_depth && a.x87_status == b.x87_status &&
           a.floating_point->mxcsr == b.floating_point->mxcsr &&
           a.floating_point->x87_control_word == b.floating_point->x87_control_word &&
           bool(a.active_mmx) == bool(b.active_mmx);
}
struct Call {
    Word pc, target;
    Abi abi;
    std::uint64_t serial;
    friend bool operator==(const Call& a, const Call& b) {
        return a.pc == b.pc && a.target == b.target && a.serial == b.serial && same(a.abi, b.abi);
    }
};
struct Result {
    Abi abi{};
    Word pc{};
    std::uint64_t serial{};
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Call> calls;
    std::vector<Word> trace;
    std::vector<SourcePhysicsContactRecordStore> stores;
    std::vector<std::pair<Word, std::size_t>> watched;
    std::vector<std::pair<NativeWeaponZoomResetTu15, std::uint64_t>> zoom;
    std::string fault;
    SourceWeaponEffectPresentation inner, outer;
};

std::set<Word> called, continued;
unsigned comparisons{}, faults{}, captures{};
birth::Counts direct_stats;
requests::Counts request_stats;
Word direct_state(const void* context, Creation entry, SourcePhysicsContactMemory& bank,
                  Abi& abi, const Services& services, const Observer& observer, Direct direct) {
    // Exercise the actual nested child functions from the public dispatcher
    // without granting a fabricated World identity to the fixture services.
    const auto& owner = *static_cast<const Owner*>(context);
    check(&owner.bank == &bank, "Wrong nested bank");
    return birth::execute(owner, entry, abi, services, observer, direct, &direct_stats);
}
Word direct_request(const void* context, Request entry, SourcePhysicsContactMemory& bank,
                    Abi& abi, const Services& services, const Observer& observer, Direct direct, Zoom* zoom) {
    const auto& owner = *static_cast<const Owner*>(context);
    check(&owner.bank == &bank, "Wrong nested request bank");
    return requests::execute(owner, entry, abi, services, observer, direct, zoom, &request_stats);
}
bool direct_local(const void* context, SourcePhysicsContactMemory& bank, Integer registers,
                  const Services& services, const Observer& observer) {
    const auto& owner = *static_cast<const Owner*>(context);
    check(&owner.bank == &bank, "Wrong local sound bank");
    return requests::local(owner, registers, services, observer);
}
struct Fixture {
    Word entry, seed;
    Policy policy;
    Word site;
    mutable Word probes{};
    bool watches(Word at, std::size_t) const {
        if (policy == Policy::watched) return true;
        if (policy == Policy::watched_row && (at == effect || at == effect + 2 ||
            at == object + 0x240 || at == cameras + 0x42))
            return ++probes == site;
        return false;
    }
    Result run(bool candidate) const {
        probes = 0;
        SourceRuntimeMemory bank;
        std::mt19937 rng(seed ^ entry);
        Result result;
        Abi& a = result.abi;
        const Word path = seed % 32;
        const bool nested = policy == Policy::nested || policy == Policy::direct ||
                            policy == Policy::nested_borrowed;
        const bool colors = policy == Policy::borrowed || policy == Policy::nested_borrowed ||
                            policy == Policy::watched_row;
        auto put = [&](Word at, auto value) { bank.write(at, std::as_bytes(std::span(&value, 1))); };
        auto mount = [&](Word at, std::size_t n) {
            bank.mount(at, std::vector<std::byte>(n, std::byte{0x5a}), Access::ReadWrite, "effect fixture");
        };
        auto global = [&](Word at, Word value) { mount(at, 4); put(at, value); };
        mount(pool - 0x100, 0x3000);
        mount(top - 0x200, 0x400);
        global(0x4f720c, pool);
        global(0x4f0414, tags);
        global(0x4f3218, options);
        global(0x4ecbd0, directory);
        global(0x51df7c, path == 5 ? 0 : 1);
        global(0x51df78, rng());
        global(0x474c70, attachment);
        global(0x474d1c, direction);
        global(0x474d10, attachment);
        global(0x4f54f4, players);
        global(0x4f9b54, cameras);
        global(0x4ecc1c, category);
        global(0x46a0d0, 0x3f800000);
        put(pool + 0x24, Word{0x190});
        put(pool + 0x38, Word{2});
        put(pool + 0x44, rows);
        put(effect, std::uint16_t(handle >> 16));
        put(effect + 2, std::uint16_t(rng()));
        put(effect + 4, tag);
        put(effect + 8, path == 4 ? actor : invalid);
        put(effect + 0x48, invalid);
        put(effect + 0x58, invalid);
        put(effect + 0xfc, invalid);
        put(tags + 2 * 16 + 8, definition);
        put(tags + 4 * 16 + 8, model);
        put(definition, Word((path & 4) | (path & 8) | (path & 16) | (path & 2)));
        put(definition + 0x14, path == 9 ? 0u : 1u);
        put(definition + 0x18, events);
        put(definition + 0x20, path == 2 ? invalid : tag);
        put(definition + 0x24, std::uint16_t(path == 3 ? 0xffff : path == 8 ? 0xfffe : 1));
        put(events + 8, Word{0x3f800000});
        put(events + 12, Word{0x3f800000});
        put(options + 8, path == 1 ? 0u : 2u);
        put(directory + 0x44, objects);
        put(objects + 12 * 3 + 8, object);
        put(object, Word{4});
        put(model + 2, std::uint16_t(path & 1 ? 0x2000 : 0));
        put(request, Word(path & 7));
        put(request + 4, tag);
        put(request + 8, path == 14 ? invalid : actor);
        put(request + 0x48, path == 8 ? 0 : attachment);
        put(request + 0x4c, path == 7 ? 0 : direction);
        put(request + 0x50, path == 6 ? 0 : attachment);
        for (Word i = 0; i < 3; ++i) {
            put(attachment + 4 * i, Word(rng()));
            put(direction + 4 * i, Word(rng()));
        }
        for (auto& v : a.gp) v = rng();
        for (auto& row : a.xmm) for (auto& v : row) v = rng();
        a.gp[4] = top;
        a.eflags = (rng() & 0xcd5) | 2;
        a.fs_base = rng();
        a.x87_depth = seed % 9;
        a.x87_status = rng() & 0x7f00;
        for (auto& f : a.x87) f = rng();
        a.floating_point = SourcePhysicsFactoryFloatingPoint{0x37f, 0x1f80u | ((seed & 3) << 13)};
        if (policy == Policy::mmx) a.active_mmx.emplace();
        put(top, Word{0x1234});
        put(top + 4, Word(rng()));
        const bool bad = policy == Policy::bad_address;
        switch (entry) {
        case 0x106f90:
        case 0x108a70:
            a.x87_depth = 0;
            a.gp[0] = entry == 0x106f90 ? actor : tag;
            a.gp[1] = actor;
            put(top + 4, handle);
            put(top + 8, Word(rng()));
            put(top + 12, Word(rng()));
            put(tags + 2 * 16, Word{0x65666665});
            put(objects + 12 * 3 + 2, std::uint8_t(path & 16));
            put(object + 4, std::uint8_t((path >> 1) & 1));
            put(object + 0x14, path & 4 ? invalid : handle);
            put(object + 0x12c, std::uint8_t((path >> 3) & 1));
            put(object + 0x154, Word(rng()));
            put(model + 0x38, path & 8 ? tag : invalid);
            if (bad) put(directory + 0x44, missing);
            if (policy == Policy::missing_field) put(0x4f0414, missing);
            break;
        case 0x17dff0:
            a.x87_depth = 0;
            a.gp[7] = path == 1 ? invalid : path == 2 ? handle + 1 :
                      path == 3 ? handle ^ 0x80000000u : handle;
            put(top + 4, path == 4 ? actor : tag);
            if (path == 5) put(effect, std::uint16_t{});
            if (path == 6) put(pool + 0x38, invalid);
            if (bad) put(pool + 0x44, missing);
            if (policy == Policy::missing_field) put(0x4f720c, missing);
            break;
        case 0x18c4b0:
            a.x87_depth = 0;
            break;
        case 0x179610:
            a.gp[2] = actor;
            a.gp[3] = bad ? missing : path & 1 ? 0 : attachment;
            // A backward REP leaves the optional control pointer untouched.
            put(top - 0x54, Word{0});
            put(top + 4, tag);
            put(top + 8, Word(rng()));
            put(top + 12, attachment);
            put(top + 16, direction);
            put(attachment, tag);
            put(attachment + 4, actor);
            break;
        case 0x1791c0:
            a.gp[0] = bad ? missing : path == 1 ? top - 8 : path == 2 ? direction : effect;
            a.gp[1] = policy == Policy::missing_field ? missing : path == 3 ? effect - 4 : attachment;
            break;
        case 0x18be50:
        case 0x18be00:
            a.gp[3] = path == 1 ? invalid : tag;
            a.gp[2] = a.gp[3];
            a.gp[1] = path == 2 ? invalid : actor;
            put(top + 4, a.gp[1]);
            put(top + 8, direction);
            put(top + 12, Word(rng()));
            put(definition, Word(path == 0 ? 0 : 0x40));
            put(objects + 12 * 3 + 3, std::uint8_t(path == 3 ? 34 : path == 4 ? 2 : path));
            if (bad) put(tags + 2 * 16 + 8, missing);
            break;
        case 0xcabc0:
            a.gp[0] = actor;
            put(top + 4, Word(path & 1));
            put(players + 0x44, player_rows);
            put(player_rows + 0x21c + 0x28, std::uint16_t(path == 4 ? 0xffff : 0));
            put(object + 0x13c, path == 2 ? invalid : handle);
            put(object + 0x212, std::uint8_t(path == 5 ? 255 : 0));
            put(object + 0x218, path == 6 ? invalid : tag);
            put(object + 0x240, std::uint8_t(path == 7 ? 255 : path));
            put(objects + 12 * 2 + 8, item);
            put(item, Word{5});
            put(tags + 5 * 16 + 8, item_data);
            put(item_data + 0x278, path == 10 ? invalid : tag);
            put(category + 0x134, definition);
            put(definition + 0xd0, path == 11 ? invalid : tag);
            if (bad) put(directory + 0x44, missing);
            if (policy == Policy::missing_field) put(0x4f9b54, missing);
            break;
        case 0x178e30:
            put(top + 4, bad ? missing : request);
            if (policy == Policy::missing_field) put(request + 0x50, missing);
            break;
        case 0x17afb0:
            a.gp[0] = path == 0 ? invalid : tag;
            put(top + 4, bad ? missing : path == 2 ? 0 : path == 3 ? effect + 0x48 : attachment);
            put(top + 8, (path == 4 || path == 10) ? 0u : 1u);
            if (policy == Policy::missing_field) put(tags + 2 * 16 + 8, missing);
            break;
        case 0x17a1a0:
            put(top + 4, bad ? invalid : handle);
            if (policy == Policy::missing_field) put(tags + 2 * 16 + 8, missing);
            break;
        case 0x17b0d0:
            a.gp[0] = effect;
            a.gp[1] = bad ? missing : path == 0 ? 0 : path == 1 ? effect + 0x20 : attachment;
            a.gp[2] = policy == Policy::missing_field ? missing : path == 0 ? 0 :
                      path == 1 ? effect + 0x38 : direction;
            break;
        case 0x17b960: a.gp[0] = bad ? missing : path == 2 ? top - 0x110 : effect; break;
        case 0x17e5e0: a.gp[1] = bad ? missing : path == 2 ? top : effect + 0x7c; break;
        }

        Serial serial(bank, Serial::Visibility::CallBoundary);
        Observer observe;
        if (policy == Policy::observe) observe = [&](const auto& store) { result.stores.push_back(store); };
        bool trace = policy == Policy::trace;
        bool registered{}, guarded{};
        auto watch = [&](Word at, std::size_t bytes) { result.watched.emplace_back(at, bytes); };
        auto install_guard = [&] {
            source_runtime_register_write_guard(bank, &guarded, watch);
            guarded = true;
        };
        if (policy == Policy::guard) install_guard();
        if (policy == Policy::registered) {
            source_runtime_register_write_observer(bank, &registered, watch);
            registered = true;
        }
        Services services;
        unsigned instructions{};
        auto cursor = [&](Word pc) {
            if (candidate && !instructions) continued.insert(pc);
            ++instructions;
            result.pc = pc;
            if (trace) result.trace.push_back(pc);
        };
        constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
        services.instruction = cursor;
        services.instruction_cursor = {&result.pc, &trace, nullptr, sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true};
        if (policy == Policy::replace) services.instruction = [&](Word pc) { cursor(pc); };
        services.required_owner = [&](auto& memory, const auto& call, Abi& abi, const auto& observer) {
            check(&bank == &memory && &a == &abi, "Incorrect creation service ABI");
            const auto target = call.target;
            const auto pc = call.instruction;
            check(result.pc == pc, "Incorrect callback cursor");
            called.insert(pc);
            if (call.tail) {
                check(target == 0x18c4b0 && pc == 0xcad2c && abi.gp[4] == top, "Incorrect sound tail");
                result.calls.push_back({pc, target, abi, serial.load()});
                abi.gp[2] = 0xa123;
                if (policy == Policy::interrupt && pc == site) throw std::runtime_error("Sound tail");
                abi.gp[4] += 8;
                return;
            }
            if (nested && native_weapon_effect_dispatch_tu15_owns_entry(target) &&
                (target == 0x17afb0 || target == 0x17b0d0 || target == 0x17e5e0 ||
                 target == 0x17a1a0 || target == 0x17b960 || target == 0x17b130 ||
                 target == 0x1791c0 || target == 0x18be00 || target == 0x178e30 ||
                 target == 0x17dff0)) {
                if (target == 0x178e30) result.calls.push_back({pc, target, abi, serial.load()});
                native_weapon_effect_dispatch_tu15_run(memory, target, abi, services, observer);
                return;
            }
            result.calls.push_back({pc, target, abi, serial.load()});
            auto& gp = abi.gp;
            Word after{};
            bank.read(gp[4], std::as_writable_bytes(std::span(&after, 1)));
            check(after == pc + 5, "Incorrect return address");
            if (policy == Policy::interrupt && pc == site) {
                gp[0] = 0xbad123;
                throw std::runtime_error("Stopped creation service");
            }
            Word value = 0xface0000, bytes{};
            switch (target) {
            case 0x17dff0:
                bytes = 4;
                value |= path & 1;
                if (path & 2) {
                    // Refresh can replace both saved registers and parameters.
                    put(gp[4] + 8, Word(rng()));
                    put(gp[4] + 32, Word(rng()));
                    gp[5] = Word(rng());
                }
                break;
            case 0x179610: bytes = 16; value = handle; break;
            case 0x18cdd0: bytes = 4; break;
            case 0xbbe00:
                for (Word i = 0; i < 3; ++i) put(gp[6] + 4 * i, Word(rng()));
                value = gp[6];
                break;
            case 0x1791c0: value = gp[0]; break;
            case 0x178e30: bytes = 4; value = handle; break;
            case 0x18c090: bytes = 8; break;
            case 0x18be00: value |= path & 1; break;
            case 0x18c130: bytes = 24; break;
            case 0x106040: value |= (path >> 1) & 1; break;
            case 0x1790a0: value |= path != 0; break;
            case 0x17afb0: bytes = 8; value = path == 2 ? invalid : handle; break;
            case 0x165b00: value |= path != 8; break;
            case 0x169112: bytes = 4; value = path == 3 ? invalid : tag; break;
            case 0xbcdf0: bytes = 4; value = path == 7 || (path == 3 && pc == 0xcabe1) ? 0 : object; break;
            case 0x169151: bytes = 4; value |= path != 11; break;
            case 0x17b0d0: bytes = 4; break;
            case 0x178de0: value |= path != 13; break;
            case 0x17e5e0: break;
            case 0x17b1f0: bytes = 16; break;
            case 0x17b880: break;
            case 0x17e460: bytes = 8; break;
            case 0x17a1a0:
                bytes = 4;
                put(effect + 2, std::uint16_t((path & 1) * 2 + ((path & 2) << 8)));
                break;
            case 0x17c6e0: bytes = 4; break;
            case 0x16e940: value = path == 4 ? 0 : effect; break;
            case 0x16e6a0:
                value = path == 1 || path == 5 || ((path == 6 || path == 7) && pc == 0x17b000)
                        ? invalid : handle;
                break;
            case 0x17aef0: value |= path != 7; break;
            case 0x17b960: abi.xmm[0][0] = rng(); break;
            case 0x17b130: if (path == 10) put(effect + 8, actor); break;
            case 0x17dce0: bytes = 12; value = path == 5 ? 0 : attachment; break;
            case 0x18d540: bytes = 4; value = tag; break;
            default: throw std::logic_error("Unexpected creation child");
            }
            gp[0] = value;
            gp[1] = ~pc;
            gp[2] = target;
            gp[4] += 4 + bytes;
            abi.eflags ^= 0x8d5;
            if (pc != site) return;
            if (policy == Policy::trace_after) trace = true;
            if (policy == Policy::replace_after) {
                trace = true;
                services.instruction = [&](Word next) { cursor(next); };
            }
            if (policy == Policy::guard_after) install_guard();
            if (policy == Policy::observed_after)
                observe = [&](const auto& store) { result.stores.push_back(store); };
        };
        const Owner owner{bank, serial, this, result.pc, top - (policy == Policy::short_stack ? 4u : 0x200u),
                          top + 0x200, [](const void* context, Word at, std::size_t n) noexcept {
            return !static_cast<const Fixture*>(context)->watches(at, n);
        }};
        const auto invoke = [&](const Observer& observer) {
            try {
                native_weapon_effect_dispatch_tu15_run(bank, entry, a, services, observer,
                    [&](const NativeWeaponZoomResetTu15& decision) {
                        check(result.pc == 0xcac96, "Reset cursor");
                        result.zoom.emplace_back(decision, serial.load());
                        if (policy == Policy::trace_reset) trace = true;
                        if (policy == Policy::stop_reset) throw std::runtime_error("Reset callback");
                    });
            } catch (const std::out_of_range& error) {
                result.fault = error.what();
            } catch (const std::logic_error&) {
                throw;
            } catch (const std::exception& error) {
                result.fault = error.what();
            }
        };
        const Word before = _mm_getcsr();
        {
            std::optional<Scope> binding;
            std::optional<native_frame_weapon::Scope> dispatch;
            if (candidate) dispatch.emplace(owner,services);
            if (candidate) binding.emplace(owner);
            Provider adapter{};
            if (candidate && policy == Policy::direct) {
                adapter = {&owner, [](const void*, Entry, SourcePhysicsContactMemory&, Abi&, const Services&,
                                      const Observer&, bool*) { return false; }, direct_state, direct_request, direct_local};
                Provider::current = &adapter;
            }
            if (colors) {
                NativeWeaponEffectBirthColorCollector parent(result.outer, observe);
                auto parent_borrow = parent.borrow();
                NativeWeaponEffectBirthColorCollector collector(result.inner, parent.observer());
                auto child_borrow = collector.borrow();
                invoke(collector.observer());
            } else invoke(observe);
        }
        check(!Provider::current && _mm_getcsr() == before, "Leaked creation scope or MXCSR");
        check(!native_frame_weapon::Provider::current, "Leaked weapon dispatch scope");
        if (guarded) source_runtime_unregister_write_guard(bank, &guarded);
        if (registered) source_runtime_unregister_write_observer(bank, &registered);
        if (candidate && policy == Policy::ordinary) check(!instructions, "Unexpected literal fallback");
        if (candidate && policy == Policy::trace_after && !result.trace.empty())
            check(result.trace.front() == site + 5, "Incorrect trace continuation");
        result.memory = bank.checkpoint();
        result.serial = serial.load();
        return result;
    }
    void compare() const {
        const auto original = run(false);
        const auto native = run(true);
        try {
            check(original.pc == native.pc, "Final cursor");
            check(original.fault == native.fault, "Exception");
            check(original.calls == native.calls, "Child ABI or order");
            check(original.trace == native.trace, "Trace continuation");
            check(original.stores == native.stores, "Store observer");
            check(original.watched == native.watched, "Write guard or registry observer");
            check(original.zoom == native.zoom, "Zoom publication");
            check(original.serial == native.serial, "Store serial");
            check(same(original.abi, native.abi), "Return ABI");
            check(original.memory == native.memory, "Committed bank");
            auto color = [](const auto& left, const auto& right) {
                return left.colors_observed == right.colors_observed && left.colors.a == right.colors.a &&
                       left.colors.b == right.colors.b;
            };
            check(color(original.inner, native.inner) && color(original.outer, native.outer),
                  "Birth collector order");
            if (policy == Policy::ordinary || policy == Policy::direct || policy == Policy::nested ||
                policy == Policy::nested_borrowed) check(original.fault.empty(), "Unexpected fixture failure");
        } catch (...) {
            std::cerr << "entry " << std::hex << entry << " site " << site << " seed " << std::dec << seed
                      << " policy " << int(policy) << " pc " << std::hex << original.pc << "/" << native.pc
                      << " err " << original.fault << "/" << native.fault << '\n';
            throw;
        }
        ++comparisons;
        faults += !original.fault.empty();
        captures += original.inner.colors_observed && original.outer.colors_observed;
    }
};
// The live effect row may be in the host physical allocator while the
// caller's frame stays in normal RAM. Protect either page of a split row
// independently. A rejected publication must leave both ranges untouched.
void physical_restart() {
    namespace weapon = native_frame_weapon;
    SourceRuntimeMemory bank;
    SourceRuntimeHostPhysicalMemory pages(bank);
    const Word page = pages.allocate({0x2000, 0x2d89000, 0x2d8afff, 4096, 4});
    check(page == 0x82d89000u, "Missing physical effect rows");
    const Word row = page + 0xffe;
    bank.mount(top - 16, std::vector<std::byte>(24), Access::ReadWrite, "effect stack");
    bank.mount(0x4f720c, std::vector<std::byte>(4), Access::ReadWrite, "effect table");
    bank.mount(pool, std::vector<std::byte>(72), Access::ReadWrite, "effect pool");
    const auto put = [&](Word at, Word value) { bank.write(at, std::as_bytes(std::span(&value,1))); };
    put(0x4f720c, pool);
    put(pool + 36, 0x190);
    put(pool + 56, 2);
    put(pool + 68, row - 0x190);
    put(row, (handle >> 16) | 0x7fff0000u);
    put(row + 4, tag);
    put(top + 4, tag);
    Serial serial(bank, Serial::Visibility::CallBoundary);
    Word cursor = 0;
    const Owner owner{bank,serial,&cursor,cursor,top - 16,top + 8,
        [](const void*, Word, std::size_t) noexcept { return true; }};
    Abi abi{};
    abi.gp = {actor, 0, 0, tag, top, 0, actor, handle};
    const auto saved = abi.gp;
    const auto run = [&] { return weapon::Frame{owner,abi,nullptr}.refresh(); };
    pages.protect(page + 4096, 4096, 2);
    const auto before = bank.checkpoint();
    const auto writes = serial.load();
    check(run() == weapon::Next::declined && !cursor && serial.load() == writes &&
          abi.gp == saved && before == bank.checkpoint(), "Protected effect restart modified the frame");
    pages.protect(page + 4096, 4096, 4);
    pages.protect(page, 4096, 2);
    const auto old_serial = serial.load();
    check(run() == weapon::Next::restart && cursor == 0x17e046 && abi.gp[6] == row &&
          abi.gp[4] == top - 16 && serial.load() == old_serial + 5 &&
          bank.view(row + 2, 1)[0] == std::byte{0xbf}, "Writable physical restart refused");
    const std::array expected{0x17e04bu,handle,actor,tag};
    check(!std::memcmp(bank.view(top - 16,16).data(), expected.data(), 16), "Physical restart residue");
    pages.protect(page, 4096, 4);
}

// The selected-location caller can supply its node and weapon directly.
// Compare both channel slots and the missing-slot result. The deepest
// save belongs to the two-channel search inside the address calculation.
void location_arguments() {
    namespace weapon = native_frame_weapon;
    constexpr Word table = 0x40010000;
    for (Word user = 0; user != 4; ++user)
        for (Word slot = 0; slot != 3; ++slot)
            for (Word node : {0u, 13u, 32767u, 32768u, 65535u}) {
                SourceRuntimeMemory bank;
                auto put = [&](Word at, Word value) {
                    bank.mount(at, std::vector<std::byte>(4), Access::ReadWrite, "weapon field");
                    bank.write(at, std::as_bytes(std::span(&value, 1)));
                };
                bank.mount(top - 28, std::vector<std::byte>(28), Access::ReadWrite, "stack residue");
                put(0x4f6498,table);
                put(object + 0x48, actor);
                put(table + 0x20cc * user + 16,slot == 0 ? actor : tag);
                put(table + 0x20cc * user + 16 + 0x1010,slot == 1 ? actor : tag);
                Serial serial(bank, Serial::Visibility::CallBoundary);
                Word cursor = 0;
                const Owner owner{bank,serial,&cursor,cursor,top - 28,top,
                    [](const void*, Word, std::size_t) noexcept { return true; }};
                Abi abi{};
                abi.gp = {user,node,object,tag,top,handle,actor,invalid};
                auto expected = abi.gp;
                const Word offset = slot == 2 ? Word(-0x1010) : 0x1010 * slot;
                weapon::Flags flags{};
                expected[1] = flags.plus(table + 52 * Word(std::int16_t(node)), offset, 4);
                expected[0] = user * 0x20cc + expected[1] + 0x314;
                expected[2] = slot;
                const Word saved = abi.eflags = 0x2da3;
                auto run = [&] { return weapon::Frame{owner,abi,nullptr}.location(); };
                abi.gp[2] = top - 0x48 - 4;
                check(run() == weapon::Next::declined && !cursor && !serial.load(), "Aliased weapon input");
                abi.gp[2] = missing;
                check(run() == weapon::Next::declined && !cursor && !serial.load(), "Missing weapon input");
                abi.gp[2] = object;
                check(run() == weapon::Next::done && cursor == 0x1693a8, "Weapon channel return");
                check(abi.gp == expected && abi.eflags == ((saved & ~0x8d5u) | flags.bits()),
                      "Channel address or arithmetic");
                std::array<Word,7> residue;
                bank.read(top - 28, std::as_writable_bytes(std::span(residue)));
                check(serial.load() == 7 &&
                      residue == std::array{user, 0x169384u, actor, actor, 0x17ddf4u, actor, node},
                      "Weapon slot lookup residue");
            }
}
} // namespace

int main() {
    location_arguments();
    physical_restart();
    for (const auto entry : entries) {
        for (unsigned n = 0; n < 256; ++n) Fixture{entry, n, Policy::ordinary, 0}.compare();
        for (auto mode : {Policy::borrowed, Policy::trace, Policy::observe, Policy::replace, Policy::guard,
                          Policy::watched, Policy::registered, Policy::mmx, Policy::short_stack,
                          Policy::missing_field, Policy::bad_address})
            for (unsigned n = 0; n < 16; ++n) Fixture{entry, n, mode, 0}.compare();
    }
    for (auto entry : {0x178e30u, 0x17afb0u, 0x17a1a0u, 0x179610u, 0x18be50u, 0xcabc0u,
                       0x108a70u, 0x17dff0u, 0x18c4b0u}) {
        for (auto mode : {Policy::direct, Policy::nested, Policy::nested_borrowed})
            for (unsigned n = 0; n < 64; ++n) Fixture{entry, n, mode, 0}.compare();
        for (Word probe = 1; probe <= 5; ++probe)
            Fixture{entry, 11, Policy::watched_row, probe}.compare();
        for (unsigned n = 0; n < 32; ++n) {
            const auto sample = Fixture{entry, n, Policy::ordinary, 0}.run(false);
            for (const auto& call : sample.calls)
                for (auto mode : {Policy::trace_after, Policy::replace_after, Policy::observed_after,
                                  Policy::guard_after, Policy::interrupt})
                    Fixture{entry, n, mode, call.pc}.compare();
        }
    }
    for (unsigned n = 0; n < 32; ++n) {
        Fixture{0xcabc0, n, Policy::trace_reset, 0}.compare();
        Fixture{0xcabc0, n, Policy::stop_reset, 0}.compare();
        Fixture{0xcabc0, 0, Policy::watched_row, 1 + n % 2}.compare();
    }
    constexpr Word sites[]{0x178e47, 0x178e61, 0x178eba, 0x178f0e, 0x178f19, 0x178f30, 0x178f9f,
                           0x178fb6, 0x178fc9, 0x178fe4, 0x178fee, 0x179012, 0x17902a, 0x179063,
                           0x17907a, 0x17b000, 0x17b018, 0x17b023, 0x17b078, 0x17b0c1, 0x17a1df,
                           0x17a20f, 0x17a21c, 0x1796a9, 0x1796b4, 0x1796e5, 0x18be69, 0x18be72,
                           0x18be98, 0xcabe1, 0xcabfc, 0xcac5b, 0x108afa, 0x108b17, 0x17e046, 0x18c4eb};
    for (auto site : sites) check(called.contains(site) && continued.contains(site + 5),
                                   "Untested creation continuation");
    constexpr Word fields[]{0x178ead, 0x17a1d7, 0x17b04e, 0x17b0a9, 0x17b0af, 0xcac80,
                            0xcac9c, 0xcacae, 0xcad31};
    for (Word pc : fields)
        check(continued.contains(pc), "Untested protected field resumption");
    check(captures && direct_stats.direct && direct_stats.routed && direct_stats.stores &&
          request_stats.direct && request_stats.routed && request_stats.stores && called.contains(0xcad2c),
          "Missing direct calls or birth captures");
    std::cout << comparisons << " TU1.5 effect creation comparisons, " << faults << " faults, "
              << captures << " nested color captures, " << direct_stats.direct + request_stats.direct
              << " direct children, " << std::size(sites) << " child continuations and "
              << std::size(fields) << " field and observer resumptions\n";
}
