#include "native_tu15_movement_differential.hpp"
#include "map_headers.inc"
#ifdef HALO2_MAP_ROUTES_ORIGINAL
#include <nlohmann/json.hpp>
#endif
#include "halo2/source_projectile_effect_observer.hpp"

using namespace frame_misc_harness;
using namespace movement_differential;

namespace halo2 {
std::optional<SourceProjectileContactCapture> source_begin_projectile_contact_effect_tu15(
    SourcePhysicsContactMemory &, Word frame, Word sp, Word site) {
    log_call(mix(mix(frame, sp), site));
    if (policy >= 16 && policy % 64 == 29) throw std::runtime_error("Contact capture interrupted");
    if (policy % 64 == 30) return {};
    return SourceProjectileContactCapture{.effect = sp};
}
void source_complete_projectile_contact_effect_tu15(
    SourcePhysicsContactMemory &, const SourceProjectileContactCapture &capture, Word instance) {
    log_call(mix(capture.effect, instance));
    if (policy >= 16 && policy % 64 == 28) throw std::runtime_error("Contact completion interrupted");
}
}
namespace {
constexpr Word stack = 0x2000ac00, records = 0x10000000, slot = records + 0x4e0;
constexpr Word tags = 0x10010000, definition = 0x10020000, input = 0x10030020;
constexpr Word dest = 0x10040100, timer = 0x10050000, table = 0x10060000;
constexpr Word names = 0x10070000, handle = 0x8baa0003, none = 0xffffffff;
std::set<Word> observed;
#ifdef HALO2_MAP_ROUTES_ORIGINAL
Word physical_stop{};
bool physical_candidate(WorldState&, Word);
#endif

void child(WorldState& s, Word target, Word pc = 0) {
#ifdef HALO2_MAP_ROUTES_ORIGINAL
    if (physical_stop) {
        if (target == 0x325d70 || target == 0x176a10) {
            if (!physical_candidate(s, target)) throw std::runtime_error("Map record link refused");
            return;
        }
        physical_stop = target;
        throw std::runtime_error("End of map prefix");
    }
#endif
    auto& g = s.gp;
    const auto after = r(s.memory, g[4], 4);
    returns.insert(after);
    log_call(mix(mix(entry_hash(s, target), after), pc));
    if (after == reject_child) {
        g[2] = 0xfccd1c0;
        s.flags.minus(4, 8, 4);
        throw std::runtime_error("Interrupted map child");
    }
    Word cleanup{}, value = 0xace00000;
    const auto k = policy % 16;
    auto write = [&](Word at, Word v, unsigned width = 4) {
        w(s.memory, s.observe, target, at, width, v);
    };
    switch (target) {
    case 0x32bde4:
        value = k == 4 || k == 5 ? 0 : 1;
        if (k == 8) write(g[6] + 130, 0, 1);
        if (k == 9) write(g[5] - 8, 2);
        break;
    case 0x25abde: cleanup = 12; value = slot; break;
    case 0x1425a0: if (k == 8) write(0x50eecc, records + 4); break;
    case 0x32a8ed: case 0x33a4a6: break;
    case 0x11f440: value = k & 3; break;
    case 0x1a9ee0: value = input; break;
    case 0x1a9f60: cleanup = 4; break;
    case 0x142f40: cleanup = 12; break;
    case 0x176a10: case 0x325d70:
        if (k == 1) g[6] = dest + 4;
        break;
    case 0x16e8a0:
        if (k == 5) write(g[7], none);
        break;
    case 0x179230: cleanup = 4; write(g[0], g[1]); break;
    case 0x1798e0: cleanup = 16; write(g[2], policy); break;
    case 0x178e30: cleanup = 4; break;
    case 0x2f0f10:
        cleanup = 16;
        if (k == 7) write(slot, names);
        else write(table + 4, k & 3);
        break;
    case 0x1ce080: case 0x1ce0b0: case 0x2f30f0: break;
    case 0x123400: {
        cleanup = 8;
        const auto array = r(s.memory, g[4] + 8, 4);
        const Word count = k == 4 ? 0 : 3;
        write(array + 4, count);
        if (k & 1) {
            write(array, dest);
            write(array + 8, 24);
        }
        const auto values = r(s.memory, array, 4);
        for (Word i = 0; i < count; ++i) write(values + 4 * i, i);
        break;
    }
    case 0x186e70: value = k == 6 ? 0 : 1; break;
    case 0x186ed0: case 0x123500: cleanup = 12; break;
    case 0x2f0df0: cleanup = pc == 0x2f1ce3 ? 8 : 16; value = dest; break;
    case 0x2e44d0: cleanup = 8; break;
    case 0x124400: value = dest; cleanup = 8; break;
    case 0x124410: cleanup = 16; break;
    case 0x124420:
        if (k == 9) write(0x48c974, timer + 20);
        cleanup = 4;
        break;
    case 0xb8050: {
        cleanup = 24;
        const auto args = r(s.memory, g[4] + 20, 4);
        log_call(mix(args, r(s.memory, args + 4, 4)));
        break;
    }
    case 0xbcee0: {
        cleanup = 4;
        const auto iterator = r(s.memory, g[4] + 4, 4);
        value = after == 0x10c34b && k != 6 ? slot : 0;
        write(iterator + 8, handle);
        break;
    }
    case 0x10ca30:
        s.xmm[0] = _mm_set_ss(-1.f);
        s.xmm[1] = _mm_set_ss(5.f);
        if (k == 11) write(slot + 0x13c, none);
        break;
    case 0xb9390: break;
    case 0xb7e50: cleanup = 8; break;
    default: throw std::logic_error("Unexpected map child");
    }
    g[0] = value;
    g[1] = target ^ policy;
    if (target != 0x16e8a0) g[2] = after ^ value;
    s.flags.logic(target, 4);
    s.pop();
    g[4] += cleanup;
    if (after == trace_after) activate_trace();
}

void dispatch(WorldState& s, Word target, Word site, bool tail) {
    if (tail) throw std::logic_error("Unexpected map tail call");
    child(s, target, site);
}

void required(SourcePhysicsContactMemory& memory, const SourcePhysicsContactRuntimeCall& call,
              SourcePhysicsContactRuntimeAbi& abi, const SourcePhysicsContactRecordObserver& observe) {
    if (call.instruction != 0x179520 || call.target != 0x178e30 || call.tail)
        throw std::logic_error("Incorrect map effect service");
    SourcePhysicsWorldRuntimeServices services;
    WorldState state{memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    try { child(state, call.target, call.instruction); }
    catch (...) { abi = state.save(); throw; }
    abi = state.save();
}

#include "map_bodies.inc"

unsigned limit(Word) { return 16; }

Case fixture(std::mt19937& rng, unsigned n, Word entry) {
    Case c;
    random_abi(rng, c, stack);
    c.policy = n;
    c.on_observed_instruction = [](Word pc) { observed.insert(pc); };
    auto& m = c.memory;
    auto& g = c.abi.gp;
    const auto k = n % 16;
    for (Word i = 0; i <= 0x34; i += 4) m.put(stack + i, rng());
    switch (entry) {
    case 0x25abde: {
        const auto first = k == 12 ? records + 0xfe0 : slot;
        m.put(stack + 4, first);
        m.put(stack + 8, k == 2 ? 0 : input);
        m.put(stack + 12, k == 3 ? 0 : input + 4);
        for (Word i = 0; i != 4; ++i) {
            const auto base = first + i * 0x88;
            m.put(base, k == 10 ? 0x7fffffff : k == 11 ? 4 - i : rng());
            m.put(base + 130, k == 0 && i == 2 ? 0 : 1, 1);
            m.put(base + 132, k != 1, 1);
            m.put(base + 133, k == 6, 1);
            m.put(base + 134, k == 4 ? 1 : k == 5 ? 2 : rng(), 2);
        }
        break;
    }
    case 0x25a9af:
        g[0] = k == 1 ? none : 1;
        m.put(0x50eecc, records);
        m.put(0x51df54, timer);
        m.put(timer + 8, rng());
        m.put(records + 0x1385, k == 6 ? 255 : rng(), 1);
        m.put(stack + 4, input);
        m.put(stack + 8, input + 4);
        m.put(stack + 12, k == 2 ? 1 : rng());
        m.put(slot + 130, k & 1, 1);
        m.put(slot + 134, k == 3 ? 65535 : rng(), 2);
        break;
    case 0x1425a0:
        g[7] = k == 0 ? input : dest;
        g[6] = k == 4 ? 63 : k;
        g[1] = input;
        m.put(g[7], rng());
        break;
    case 0x1a9ee0:
        g[0] = k == 2 ? none : k == 3 ? 0x7fffffff : 0;
        g[1] = k == 4 ? none : k;
        g[2] = table;
        g[7] = handle + (k & 3);
        m.put(table, names);
        m.put(table + 4, input);
        m.put(table + 8, k == 6 ? 0 : 3);
        for (Word i = 0; i < 3; ++i) {
            m.put(names + 8 * i, handle + i);
            m.put(names + 8 * i + 4, rng());
        }
        break;
    case 0x1a9d90:
        g[0] = k == 2 ? none : handle;
        m.put(0x48c750, k & 1 ? none : k & 3);
        m.put(0x4f0414, tags);
        m.put(0x4ecc1c, table);
        m.put(tags + 3 * 16 + 8, definition);
        m.put(definition + 16 + 4 * (k & 3), rng());
        break;
    case 0x1a9f60:
        g[2] = table;
        g[6] = k == 4 ? stack - 512 : dest;
        m.put(table + 24, k != 3, 1);
        m.put(dest, rng());
        break;
    case 0x142f40: {
        constexpr Word encoded[]{0x41, 0xc2, 0xa2, 0xe2, 0x82, 0xac, 0xf0, 0x90, 0x80, 0x80,
                                 0x80, 0xf8, 0xff, 0xc3, 0x7a, 0xe1, 0x80, 0x7e, 0xf0, 0};
        m.put(stack + 4, input);
        m.put(stack + 8, k == 10 ? input - 16 : dest);
        m.put(stack + 12, k == 4 ? none : k == 1 ? 0 : k == 2 ? 1 : 32);
        m.put(dest, rng());
        Word pos{};
        for (auto value : encoded) {
            if (n >= limit(entry) && pos < 18 && k != 10) value = rng() & 255;
            m.put(input + pos++, k ? value : 0, 1);
        }
        break;
    }
    case 0x176a10: case 0x31e430: case 0x31e560: case 0x31e590: case 0x325d70: case 0x31e330:
        g[1] = slot;
        m.put(stack + 4, k == 1 ? slot + 0x48 : k == 2 ? slot + 0x50 : k == 3 ? stack : dest);
        m.put(slot + 8, rng());
        for (Word i = 0; i < 5; ++i) {
            m.put(slot + 0x50 + 4 * i, rng());
            m.put(dest + 4 * i, rng());
        }
        break;
    case 0x22b720:
        g[1] = slot;
        m.put(slot + 8, records);
        m.put(records + 0x1c, handle);
        m.put(0x4f0414, tags);
        m.put(tags + 3 * 16 + 8, definition);
        m.put(definition + 0x24, rng());
        break;
    case 0x17f710:
        g[0] = handle;
        m.put(0x4f7214, table);
        m.put(table + 0x44, records);
        m.put(0x4f7210, names);
        m.put(names + 0x44, definition);
        m.put(definition + 0x38 * 3 + 0x34, k & 1 ? none : handle + 1);
        m.put(definition + 0x38 * 4 + 0x34, none);
        for (Word i = 0; i < 4; ++i)
            m.put(records + 3 * 0x48 + 0x38 + 4 * i, k & (1 << i) ? handle : none);
        break;
    case 0x179470:
        m.put(stack + 4, k == 0 ? none : handle);
        m.put(stack + 8, k & 1);
        g[6] = k == 1 ? 0 : input;
        g[3] = dest;
        for (Word i = 0; i < 12; i += 4) {
            m.put(input + i, rng());
            m.put(dest + i, rng());
        }
        break;
    case 0x2f1a50:
        m.put(stack + 16, slot);
        m.put(slot, table);
        m.put(table, input);
        m.put(table + 4, k == 9 ? 2 : 0);
        m.put(names, dest);
        m.put(names + 4, 3);
        for (Word i = 0; i < 16; i += 4) m.put(0x461960 + i, 0x80000000);
        for (Word i = 0; i < 144; i += 4) {
            m.put(input + i, rng());
            m.put(dest + i, rng());
        }
        break;
    case 0x1454d0:
        m.put(stack + 4, definition);
        m.put(stack + 8, k == 0 ? none : k & 3);
        m.put(stack + 12, input);
        m.put(stack + 16, k == 3 ? input : k == 7 ? input + 4 : dest);
        for (Word i = 0; i < 52; i += 4) {
            m.put(definition + i, k == 2 ? 0x3f800000 : rng());
            m.put(input + i, rng());
            m.put(dest + i, rng());
        }
        break;
    case 0x1870c0:
        // The decal adapter requires an observation-only cursor or no
        // observer. Normal fixtures exercise all post-commit failures.
        c.without_store_observer = census_mode;
        m.put(stack + 4, input);
        m.put(0x4f9b50, slot);
        m.put(slot, k != 0, 1);
        m.put(0x4f0414, tags);
        m.put(input, handle);
        m.put(tags + 3 * 16 + 8, definition);
        m.put(definition + 4, k == 5 ? u(-1.f) : u(2.f));
        m.put(definition + 32, k & 1 ? 0 : u(1.f));
        m.put(definition + 36, k == 1 ? 0 : u(-1.f));
        for (Word i = 0; i < 12; i += 4) m.put(input + 48 + i, rng());
        m.put(0x502088, k == 2 ? 0 : table);
        m.put(0x48c938, table);
        m.put(table, names);
        m.put(names + 40, 0x123400);
        m.put(names + 20, 0x123500);
        m.put(0x4ecc18, timer);
        m.put(timer + 0x210, records);
        for (Word i = 0; i < 3; ++i) {
            m.put(records + i * 32, k + i, 2);
            m.put(records + i * 32 + 2, i + 1, 2);
            m.put(records + i * 32 + 4, rng());
        }
        m.put(dest, 0);
        break;
    case 0x2f1cc0:
        c.without_store_observer = census_mode;
        c.abi.fs_base = tags;
        m.put(tags, rng());
        m.put(0x48c938, table);
        m.put(table, names);
        m.put(names + 16, k == 5 ? 0x2f0df0 : 0x124400);
        m.put(dest, rng());
        break;
    case 0x2f6f40:
        c.without_store_observer = census_mode;
        g[1] = slot;
        m.put(slot + 12, table);
        m.put(stack + 4, input);
        m.put(input, definition);
        m.put(input + 4, rng());
        m.put(input + 8, k == 2 ? stack - 128 : records);
        for (Word i = 0; i < 32; i += 4) m.put(records + i, rng());
        m.put(definition + 12, rng());
        m.put(table, names);
        m.put(names + 4, 0x124410);
        break;
    case 0x2f9b30:
        c.without_store_observer = census_mode;
        c.timestamp_counter = [n]() -> std::uint64_t {
            log_call(0x2f9b52);
            if (n >= 16 && n % 41 == 0) throw std::runtime_error("Interrupted map timestamp");
            return 0x7766554433221100ull + n;
        };
        if (n >= 16 && n % 37 == 0) c.timestamp_counter = {};
        if (n >= 16 && n % 47 == 0) c.abi.x87_depth = 8;
        m.put(stack + 4, input);
        m.put(stack + 8, dest);
        m.put(stack + 12, definition);
        m.put(stack + 16, table);
        m.put(input, slot);
        m.put(input + 8, tags);
        m.put(dest, slot + 16);
        m.put(dest + 8, tags + 128);
        m.put(slot + 12, u(2.f));
        m.put(slot + 28, u(0.5f));
        m.put(definition + 8, u(k == 3 ? -1.f : 1.f));
        m.put(0x48c974, timer);
        m.put(0x48c978, timer + (k == 1 ? 0 : k == 2 ? 12 : 36));
        m.put(timer, rng());
        m.put(table, names);
        m.put(names + 4, 0x124420);
        m.put(0x46a0e8, 0);
        m.put(0x46a0d0, u(1.f));
        for (Word i = 0; i < 16; i += 4) {
            m.put(tags + 80 + i, n >= limit(entry) && k & 1 ? rng() : 0);
            m.put(tags + 208 + i, n >= limit(entry) && k & 2 ? rng() : 0);
            m.put(0x46e400 + i, i == 0 ? u(1.f) : 0);
        }
        if (n < limit(entry)) m.put(tags + 80, k == 5 ? 0 : k == 6 ? u(12.f) : k == 7 ? 0x7fc00011 : u(1.f));
        break;
    case 0xb2610:
        g[0] = handle;
        g[1] = k == 9 ? stack - 24 : input;
        g[2] = k & 1 ? none : rng();
        g[7] = k & 2 ? 0 : dest;
        m.put(0x4f3218, table);
        m.put(table + 12, k == 0 ? 4 : k == 1 ? 3 : k == 2 ? 6 : k == 3 ? 255 : 5, 1);
        m.put(0x4ecbd0, names);
        m.put(names + 0x44, records);
        m.put(records + 3 * 12 + 8, slot);
        m.put(slot + 0xd4, k == 4 ? none : handle);
        m.put(0x474c24, rng(), 2);
        m.put(0x4db638, rng());
        for (Word i = 0; i < 12; i += 4) {
            m.put(input + i, rng());
            m.put(dest + i, rng());
        }
        break;
    case 0x10c290:
        m.put(stack + 4, k == 0 ? none : handle);
        m.put(stack + 8, k == 1 ? u(0.5f) : k == 2 ? u(-0.5f) : k == 3 ? u(1.5f) :
            k == 4 ? 0x7fc00001 : k == 5 ? 0x7fa00002 : k == 7 ? 0 : n >= 16 ? rng() : u(0.25f));
        m.put(0x46a0d0, u(1.f));
        m.put(0x4ecbf8, names);
        m.put(names + 0x44, table);
        m.put(table + 3 * 12 + 4, u(0.5f));
        m.put(table + 3 * 12 + 2, k == 8 ? 3 : k == 9 ? 1 : 0, 2);
        m.put(0x4ecbd0, names + 0x100);
        m.put(names + 0x144, records);
        m.put(records + 3 * 12 + 8, slot);
        m.put(slot + 0xd4, k == 12 ? none : handle);
        m.put(slot, handle);
        m.put(slot + 0x130, k == 10 ? none : handle);
        m.put(slot + 0x13c, k == 13 ? none : handle);
        m.put(0x4f0414, tags);
        m.put(tags + 3 * 16 + 8, definition);
        m.put(definition + 0x100, rng());
        m.put(definition + 0x108, rng());
        break;
    default: throw std::logic_error("Missing map fixture");
    }
    if (n >= limit(entry)) {
        if (n % 17 == 0) m.drop(definition);
        if (n % 23 == 0) m.drop(slot);
        if (n % 29 == 0) m.drop(input);
        if (n % 31 == 0) m.drop(table);
        if (n % 43 == 0) m.denied_write = stack - 4;
    }
    return c;
}

template<class Original, class Candidate>
bool compare_route(Word entry, unsigned n, Case& c, TotalsByKind& t, Original original, Candidate candidate) {
    if (!check(entry, n, c, t, original, candidate, limit(entry), 0)) return false;
    if (!n && c.without_store_observer) {
        SourcePhysicsContactRecordObserver observer = [](const auto&) {};
        SourcePhysicsWorldRuntimeServices services;
        services.instruction = [](Word) {};
        WorldState traced{c.memory, observer, services, SourcePhysicsContactImage::TitleUpdate15};
        traced.load(c.abi);
        if (candidate(traced)) throw std::runtime_error("Unregistered map observer accepted");
    }
    if (!n && !census_mode && entry == 0x2f9b30) {
        for (Word after : {0x2f9b54u, 0x2f9c78u}) {
            for (unsigned change = 0; change < 3; ++change) {
                Bank left(c.memory), right(c.memory);
                const auto a = switch_trace(left, c, original, candidate, false, after, change);
                const auto b = switch_trace(right, c, original, candidate, true, after, change);
                if (!match(entry, n, a, left, b, right) || a.instructions.empty() ||
                    a.instructions.front() != after) return false;
            }
            t.resumed.insert(after);
        }
    }
    return true;
}

bool check_entry(Word entry, unsigned n, Case& c, TotalsByKind& t) {
    switch (entry) {
#include "map_cases.inc"
    default: throw std::logic_error("Missing map comparison");
    }
}
std::set<Word> coverage(Word entry) {
    switch (entry) {
#include "map_coverage.inc"
    default: throw std::logic_error("Unknown map coverage");
    }
}
#ifdef HALO2_MAP_ROUTES_ORIGINAL
using Json = nlohmann::json;

// Execute the candidate on private pages. Never provide expected results to
// the original image. An unlinked callee is a terminal comparison boundary.
bool physical_candidate(WorldState& s, Word entry) {
    switch (entry) {
#include "map_candidates.inc"
    default: throw std::logic_error("Unexpected physical map entry");
    }
}

std::string hex_bytes(std::span<const std::byte> data) {
    constexpr char digits[] = "0123456789abcdef";
    std::string out;
    out.reserve(data.size() * 2);
    for (const auto byte : data) {
        const auto value = std::to_integer<unsigned>(byte);
        out.push_back(digits[value >> 4]);
        out.push_back(digits[value & 15]);
    }
    return out;
}

Json controls(const SourcePhysicsWorldRuntimeAbi& abi) {
    return Json::array({abi.floating_point->x87_control_word, abi.x87_status, abi.floating_point->mxcsr});
}

Json banks(const Memory& memory, const char* field) {
    auto encoded = Json::array();
    for (const auto& [page, bytes] : memory.pages)
        encoded.push_back(Json{{"address", page << 12}, {field, hex_bytes(*bytes)}});
    return encoded;
}

void emit_physical(std::span<const Word> entries) {
    constexpr Word stop = 0x63000000;
    Word id{};
    for (const auto entry : entries) {
        std::mt19937 rng(entry);
        for (unsigned n = 0; n < 16; ++n) {
            auto c = fixture(rng, n, entry);
            auto& m = c.memory;
            m.put(stack, stop);
            if (entry == 0x2f1cc0) {
                // The private i386 caller installs an FS selector here.
                c.abi.fs_base = 0x20120008;
                m.put(c.abi.fs_base, m.get(tags));
            }
            // The differential also tests writes to the return address.
            // Keep the hardware return inside the private reference image.
            if ((entry == 0x31e560 || entry == 0x31e330) && m.get(stack + 4) == stack)
                m.put(stack + 4, stack + 4);
            // An exhausted timer buffer takes the original path without
            // sampling the host TSC. Exercise both reads in the differential.
            if (entry == 0x2f9b30) m.put(0x48c978, timer);
            const auto& in = c.abi;
            physical_stop = stop;
            Bank fast(m, Storage::pages);
            auto attempt = [&](WorldState& s) { return physical_candidate(s, entry); };
            const auto out = execute(fast, c, true, attempt, [](WorldState&) {}, required);
            if ((physical_stop == stop && (!out.admitted || !out.fault.empty())) ||
                (physical_stop != stop && out.fault != "End of map prefix")) {
                std::fprintf(stderr, "Map physical candidate stopped at %x case %u (%s)\n",
                             entry, n, out.fault.c_str());
                throw std::runtime_error("Incomplete physical map comparison");
            }
            if (out.abi.x87_depth != in.x87_depth) throw std::runtime_error("Unexpected x87 depth");
            auto live = Json::array();
            for (Word i = 0; i < in.x87_depth; ++i) {
                if (std::memcmp(&in.x87[i], &out.abi.x87[i], 10))
                    throw std::runtime_error("Changed live x87 value");
                live.push_back(hex_bytes(std::as_bytes(std::span(&in.x87[i], 1)).first(10)));
            }
            auto writes = Json::array();
            for (const auto& w : out.stores)
                writes.push_back(Json{{"instruction", w.instruction}, {"address", w.address},
                                      {"before", hex_bytes(w.before)}, {"written", hex_bytes(w.written)}});
            Json result{{"stopped_at", physical_stop}, {"boundary_gp", out.abi.gp},
                        {"boundary_eflags", out.abi.eflags}, {"boundary_xmm", out.abi.xmm},
                        {"after_fp", controls(out.abi)}, {"banks", banks(fast, "after")}, {"writes", writes}};
            Json row{{"id", id++}, {"name", "map_" + std::to_string(entry) + "_" + std::to_string(n)},
                     {"entry", entry}, {"stop_pc", stop}, {"strict_writes", true}, {"max_steps", 10000},
                     {"gp", in.gp}, {"eflags", in.eflags}, {"xmm", in.xmm},
                     {"live_x87", live}, {"before_fp", controls(in)},
                     {"matrix", m.get(stack + 4)}, {"source", m.get(stack + 8)},
                     {"banks", banks(m, "before")}, {"candidate", result}};
            std::puts(row.dump().c_str());
        }
    }
}
#endif
} // namespace

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    const auto requested = unsigned(std::stoul(argv[1]));
    const std::string mode = argv[2];
    set_mode(mode, "HALO2_VERIFY_FRAME_MAP");
    required_child = required;
    std::mt19937 rng(0x1a9ee0);
    constexpr Word entries[]{
#include "map_entries.inc"
    };
#ifdef HALO2_MAP_ROUTES_ORIGINAL
    if (mode == "physical") {
        emit_physical(entries);
        return 0;
    }
#endif
    for (const auto entry : entries) {
        const auto cases = std::max(requested, limit(entry));
        observed.clear();
        TotalsByKind t;
        for (unsigned n = 0; n < cases; ++n) {
            auto c = fixture(rng, n, entry);
            if (!check_entry(entry, n, c, t)) return 1;
        }
        if (!t.read_faults || (!census_mode && !t.instruction_fallbacks)) {
            std::fprintf(stderr, "Missing memory or trace path at %x\n", entry);
            return 1;
        }
        std::printf(R"({"entry":"%x","cases":%u,"compared":%llu,"faults":%llu,"ordered_accesses":%u,)"
                    R"("stores":%llu,"children":%llu,"read_faults":%u,"write_faults":%u,)"
                    R"("observer_faults":%u,"child_faults":%u,"direct_pages":%u,"views":%u,)"
                    R"("instruction_fallbacks":%u,"resume_sites":%zu,"sites":%zu})" "\n",
                    entry, cases, (unsigned long long)t.total.compared, (unsigned long long)t.total.faults,
                    t.ordered_accesses, (unsigned long long)t.total.stores, (unsigned long long)t.total.children,
                    t.read_faults, t.write_faults, t.observer_faults, t.child_faults, t.fast_pages, t.views,
                    t.instruction_fallbacks, t.resumed.size(), observed.size());
        if (!census_mode) {
            auto expected = coverage(entry);
            // JA after CMP ECX, UINT32_MAX has no possible input.
            if (entry == 0x142f40) {
                expected.erase(0x143048);
                expected.erase(0x14304c);
            }
            if (expected != observed) {
                for (auto pc : expected) if (!observed.contains(pc))
                    std::fprintf(stderr, "Map entry %x missed %x\n", entry, pc);
                return 1;
            }
        }
    }
}
