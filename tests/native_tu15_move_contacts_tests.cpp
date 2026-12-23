#include "native_tu15_movement_differential.hpp"
#include "physics/runtime/native_tu15_move_contacts.hpp"

using namespace frame_misc_harness;
using namespace movement_differential;
namespace {
constexpr Word stack = 0x2000ac00, table = 0x10010000, rows = 0x10020000, datum = 0x10030007;
constexpr Word clock_base = 0x10040000, tags = 0x10050000, definition = 0x10060000;
constexpr Word globals = 0x10070000, settings = 0x10080000, axis = 0x10090080, plane = 0x100a0090;
constexpr Word block = 0x100b0200, header = 0x100c0410, list = 0x100d03a0, support = 0x100e0140;
constexpr Word sound = 0x100f0120, effects = 0x10100380, target_row = 0x10110040;
constexpr Word handle = 0x81060005, tag = 0x82000009, none = 0xffffffff;
constexpr Word one = 0x3f800000, half = 0x3f000000, two = 0x40000000;
constexpr Word selected(Word literal, SourcePhysicsContactImage) { return literal; }

// Record the original ABI at each child and apply a scripted return. Each
// service may change memory and volatile registers. Its cleanup count is
// determined by the called routine, independently of the native bridge.
void child(WorldState& s, Word target, Word site = 0) {
    auto& g = s.gp;
    const Word after = r(s.memory, g[4], 4);
    returns.insert(after);
    log_call(mix(mix(entry_hash(s, target), after), site));
    const auto k = policy % 16;
    const auto write = [&](Word at, Word value, unsigned width = 4) {
        w(s.memory, s.observe, target, at, width, value);
    };
    const auto vector = [&](Word at) {
        write(at, k == 10 ? 0 : half);
        write(at + 4, k == 10 ? 0 : one);
        write(at + 8, k == 10 ? 0 : k == 15 ? 0x7fc00123 : two);
    };
    if (after == reject_child) {
        g[1] = 0x26262626;
        s.flags.minus(1, 5, 4);
        throw std::runtime_error("Interrupted contact child");
    }
    Word result = 0xfade0000, cleanup = 0;
    switch (target) {
    case 0xe65a0: result |= k == 0; break;
    case 0x10eeb0: cleanup = 12; result |= k & 1; vector(r(s.memory, g[4] + 8)); break;
    case 0xbc200: cleanup = 4; vector(g[1]); break;
    case 0x1fd820: result |= k != 3; break;
    case 0xe72e0: cleanup = 12; break;
    case 0xe7d30: break;
    case 0xb9770: cleanup = 4; break;
    case 0x1cd6a0: cleanup = 8; if (k == 10) vector(g[3]); break;
    case 0xbbbc0: cleanup = 4; break;
    case 0xb9390: case 0xbda50: break;
    case 0xbad60: cleanup = 12; result |= k % 3 != 0; vector(g[4] + 0xa4); break;
    case 0xbbe00: vector(g[6]); break;
    case 0x11e850: cleanup = 4; result |= k & 1; write(r(s.memory, g[4]+4), 4, 2); break;
    case 0xbac00: cleanup = 4; result = support; break;
    case 0x16c620: cleanup = 24; result |= k != 6; break;
    case 0x18af70: cleanup = 32; break;
    case 0x18b1d0:
        cleanup = 48;
        for (unsigned i = 0; i < 3; ++i) {
            if (k & (1u << i)) write(g[4] + 0x44 + 4*i, tag + i);
            if (k & (4u << i)) write(g[4] + 0x5c + 4*i, tag + i);
        }
        break;
    case 0x179470: cleanup = 12; break;
    case 0x18bbc0: result = 0xbeef; break;
    case 0x18c1f0: cleanup = 12; break;
    case 0x18fe80: result = k < 2 ? 0 : header; break;
    case 0x18ff60: result = k == 0 ? 0 : settings; break;
    case 0x1902e0:
        cleanup = 12;
        write(r(s.memory, g[4] + 8), k == 2, 1);
        write(r(s.memory, g[4] + 12), k == 3 ? none : 3);
        break;
    case 0x18c3e0: cleanup = 4; break;
    case 0x18cdd0: cleanup = 4; break;
    case 0x18c090: cleanup = 8; break;
    case 0x18c130: cleanup = 24; break;
    case 0x228220: cleanup = 4; result = header; break;
    case 0x223b20: cleanup = 4; result = k == 2 ? none : handle; break;
    case 0x224740:
        cleanup = 8;
        write(r(s.memory, g[4] + 8), block);
        result |= k >= 5;
        break;
    case 0x16e6a0: result = k == 6 ? none : handle; break;
    case 0x224670: break;
    case 0x129740: cleanup = 12; result |= k != 1 && k != 11; break;
    case 0x1299d0: cleanup = 4; result = k == 2 || k == 12; break;
    case 0x128b10: cleanup = 16; result = k == 13 ? none : handle + 31; break;
    case 0x224040: cleanup = 8; break;
    case 0x224700: break;
    default: throw std::logic_error("Unexpected contact child");
    }
    g[0] = result;
    g[1] = target ^ policy;
    g[2] = target == 0x16e6a0 ? table : after ^ result;
    s.flags.logic(target, 4);
    s.pop();
    g[4] += cleanup;
    if (after == trace_after) activate_trace();
}
void dispatch(WorldState& s, Word target, Word site, bool tail) {
    if (tail) throw std::logic_error("Unexpected tail call");
    child(s, target, site);
}
void required(SourcePhysicsContactMemory& memory, const SourcePhysicsContactRuntimeCall& call,
              SourcePhysicsContactRuntimeAbi& abi, const SourcePhysicsContactRecordObserver& observe) {
    if (call.instruction != 0x18cefc || call.target != 0x223b20 || call.tail)
        throw std::logic_error("Incorrect contact required edge");
    SourcePhysicsWorldRuntimeServices services;
    WorldState state{memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    try { child(state, call.target, call.instruction); }
    catch (...) { abi = state.save(); throw; }
    abi = state.save();
}

#include "move_contacts_bodies.inc"

Case fixture(std::mt19937& rng, unsigned n, Word entry) {
    Case c;
    random_abi(rng, c, stack);
    c.policy = n;
    auto& m = c.memory;
    auto& g = c.abi.gp;
    const auto k = n % 16;
    const auto object = n % 7 == 5 ? datum + 0xce0 : datum;
    m.put(stack, rng());
    m.put(stack + 4, handle);
    m.put(stack + 8, tag);
    m.put(stack + 12, one);
    m.put(0x4ecbd0, table);
    m.put(table + 0x44, rows);
    m.put(rows + 5 * 12 + 8, object);
    m.put(0x51df54, clock_base);
    m.put(clock_base + 2, 30, 2);
    m.put(clock_base + 8, 70);
    m.put(0x4f0414, tags);
    m.put(tags + 9 * 16 + 8, definition);
    m.put(tags + 10 * 16 + 8, settings);
    m.put(object, tag);
    m.put(0x46a0d0, one);
    m.put(0x46a0ec, 0x3a800000);
    m.put(0x46a0e8, 0);
    m.put(0x46a178, half);
    m.put(0x46a180, 0x3a83126f);
    m.put(0x46a18c, half);
    m.put(0x46a458, half);
    m.put(0x474d04, axis);
    m.put(0x474d08, axis + 12);
    m.put(0x474ce8, axis + 24);
    m.put(0x474d10, axis);
    m.put(0x474d1c, axis + 12);
    m.put(0x4ecc1c, globals);
    m.put(0x4f2c50, plane);
    m.put(0x4f9b58, effects);
    m.put(effects + 0x20, k & 1 ? 80 : 200);
    m.put(effects + 0x24, k & 1 ? 200 : 80);
    m.put(0x52d670, table);
    for (unsigned i = 0; i < 12; ++i) m.put(axis + 4*i, i & 1 ? one : half);
    m.put(settings, rng());
    if (entry == 0xe6880 || entry == 0xe7d30) {
        g[0] = g[1] = handle;
        m.put(definition + 0x1fc, k == 5 ? 0x43000000 : half);
        m.put(definition + 0x200, k == 6 ? 0 : one);
        m.put(definition + 0x204, k == 4 ? two : 0);
        m.put(definition + 0x208, k == 9 ? two : one);
        m.put(definition + 0x20c, k == 7 ? half : two);
        c.abi.xmm[2][0] = k == 1 ? 0xbf800000 : k == 2 ? 0 : k == 15 ? 0x7fc00001 : k & 1 ? half : one;
        m.put(object + 0x348, k % 3 ? 0x85 : 0xc5, 1);
    } else if (entry == 0xe6cc0) {
        m.put(object + 0x12a, k == 4 ? 0xfffc : 0x18, 2);
        m.put(object + 0x348, 0x84, 1);
        m.put(object + 0x34c, k == 1, 2);
        m.put(object + 0x13c, k & 1 ? handle : none);
        m.put(object + 0x12c, k % 3 == 2 ? none : handle);
        m.put(object + 0x94, k == 3 ? 0xa00003e : k == 6 ? 0xd00003f : 0);
        m.put(object + 0x7c, one);
        m.put(object + 0x80, half);
        m.put(object + 0x84, k == 15 ? 0x7fc001ab : k & 1 ? 0 : one);
        m.put(object + 0x2e4, half);
        m.put(definition + 0x1f8, k & 1 ? one : 0);
        m.put(globals + 0x134, settings);
        m.put(settings + 0x7c, half);
    } else if (entry == 0xe72e0) {
        g[2] = k & 1 ? 1 : 4;
        m.put(object + 0x3dc, k != 0, 1);
        m.put(definition + 0x58, k == 1 ? none : tag);
        m.put(definition + 0x2f8, 3);
        m.put(definition + 0x2fc, list);
        m.put(list + 4, rng());
        m.put(object + 0xc0, k & 1 ? 0x40 : 0, 1);
        m.put(object + 0x44c, 7, 2);
        m.put(object + 0x14, k == 2 ? handle : none);
        m.put(definition + 0x38, tag + 1);
        m.put(settings + 0x78, k == 4 ? 0 : 3);
        m.put(settings + 0x7c, list);
        m.put(list + 0x5c, k == 8 ? 0x60005ba : 0);
        m.put(support + 0x28, half);
        m.put(support + 0x2c, half);
        m.put(support + 0x30, one);
        m.put(0x48b874, two);
    } else if (entry == 0x18af70) {
        g[0] = axis;
        g[1] = axis + 12;
        m.put(0x48a0b0, rng(), 2);
        m.put(stack + 0x1c, axis);
        m.put(stack + 0x20, one);
    } else if (entry == 0x224740) {
        m.put(stack + 4, k == 0 || k == 2 ? none : handle);
        m.put(stack + 8, target_row);
        m.put(target_row, rng());
        m.put(header + 0x2c, k == 2 ? 0 : k == 3 ? none : 3);
        m.put(header + 0x30, k == 4 ? 0 : block);
        m.put(settings + 0x2c, 1);
        m.put(block + 8, k == 5 ? none : k == 6 ? 0 : 1);
    } else if (entry == 0x18c1f0) {
        g[3] = axis;
        m.put(stack + 4, k == 0 ? none : handle);
        m.put(definition, k == 1 ? 4 : 0, 1);
        m.put(globals + 0xc0, 1);
        m.put(globals + 0xc4, settings);
        m.put(settings + 0x14, k == 5 || k == 3 ? none : tag);
        const auto listener = plane + 3 * 72;
        m.put(listener + 0x8e, k != 4, 1);
        m.put(listener + 0xa0, k == 6 ? 0 : k == 7 ? two : k == 15 ? 0x7fc0023a : half);
        m.put(listener + 0xa4, one);
        m.put(listener + 0xa8, half);
        m.put(listener + 0xb8, k == 8 ? 0x40800000 : 0);
        m.put(listener + 0xbc, one);
        m.put(listener + 0xc0, half);
        m.put(axis, k == 9 ? 0x40800000 : half);
    } else if (entry == 0x18c3e0) {
        g[2] = k % 3 ? axis : stack - 0x50;
    } else if (entry == 0x18cdd0) {
        if (n < 16) c.abi.eflags &= ~0x400u;
        g[0] = sound;
        m.put(stack + 4, k == 0 ? none : tag);
        m.put(sound, k == 8 ? 0x04000000 : k == 10 ? 0x800 : rng());
        m.put(sound + 0x44, k & 1 ? none : 1);
        m.put(sound + 0x48, k & 2 ? none : 1);
        m.put(sound + 0x4c, k & 4 ? 0 : 3);
        m.put(sound + 0x50, k & 1 ? axis : 0);
        m.put(sound + 0x54, k & 2 ? list : 0);
        m.put(list, k == 7 ? 0xff01 : k == 6 ? 0x11ff : 0x0280, 2);
        m.put(definition + 1, k & 1, 1);
        m.put(definition + 2, 0xf0, 1);
        m.put(definition + 16, 125);
        m.put(header + 10, k % 3 ? 0x80 : 0, 1);
        m.put(header + 8, k == 3 ? 2 : k == 4 ? 4 : 6, 2);
    } else if (entry == 0x223b20) {
        g[0] = sound;
        m.put(sound, k & 1 ? 0x100 : 0);
        m.put(sound + 0x98, tag);
        m.put(block + 8, k == 5 ? 0 : 1);
        m.put(header + 8, k & 1, 1);
        m.put(plane + 0x78, k == 0 ? 0 : k == 7 ? 0x010100 : k == 8 ? 0x10001 :
              k == 9 ? 0x101 : 0x10101);
    } else throw std::logic_error("Unexpected fixture");
    if (n >= 16) {
        if (entry == 0xe6880) {
            c.abi.xmm[2][0] = rng();
            for (Word off = 0x1fc; off <= 0x20c; off += 4) m.put(definition + off, rng());
        }
        if (entry == 0xe6cc0 || entry == 0xe72e0) {
            m.put(object + 0x7c, rng());
            m.put(object + 0x80, rng());
            m.put(object + 0x84, rng());
            m.put(definition + 0x1f8, rng());
        }
        m.put(clock_base + 2, rng(), 2);
        if (n % 19 == 0) m.drop(definition);
        if (n % 23 == 0) m.drop(axis);
        if (n % 29 == 0) m.drop(clock_base);
        if (n % 31 == 0) m.drop(rows);
        if (n % 37 == 0) m.drop(globals);
        if (n % 43 == 0) m.denied_write = stack - 12;
    }
    return c;
}
bool check_entry(Word entry, unsigned n, Case& c, TotalsByKind& t) {
    switch (entry) {
#include "move_contacts_cases.inc"
    default: throw std::logic_error("Unknown contact test entry");
    }
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    const auto cases = unsigned(std::stoul(argv[1]));
    const std::string mode = argv[2];
    set_mode(mode, "HALO2_VERIFY_MOVE_CONTACTS");
    required_child = required;
    std::mt19937 rng(0xe6cc0);
    for (Word entry : {0x18af70u, 0x224740u, 0xe6880u, 0xe6cc0u, 0xe72e0u, 0xe7d30u,
                       0x18c1f0u, 0x18c3e0u, 0x18cdd0u, 0x223b20u}) {
        TotalsByKind t;
        for (unsigned i = 0; i < cases; ++i) {
            auto c = fixture(rng, i, entry);
            if (!check_entry(entry, i, c, t)) return 1;
        }
        if (!t.read_faults || !t.write_faults || !t.observer_faults || (entry != 0xe6880 && !t.child_faults) ||
            (!census_mode && !t.instruction_fallbacks)) return 1;
        std::printf(R"({"entry":"%x","cases":%u,"compared":%llu,"faults":%llu,"ordered_accesses":%u,)"
                    R"("stores":%llu,"children":%llu,"read_faults":%u,"write_faults":%u,)"
                    R"("observer_faults":%u,"child_faults":%u,"direct_pages":%u,"views":%u,)"
                    R"("instruction_fallbacks":%u,"resume_sites":%zu})" "\n",
                    entry, cases, (unsigned long long)t.total.compared, (unsigned long long)t.total.faults,
                    t.ordered_accesses, (unsigned long long)t.total.stores, (unsigned long long)t.total.children,
                    t.read_faults, t.write_faults, t.observer_faults, t.child_faults, t.fast_pages, t.views,
                    t.instruction_fallbacks, t.resumed.size());
    }
}
