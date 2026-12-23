#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_frame_impact.hpp"

using namespace update_service_harness;

// Exercise the live notification order. A failed creation cannot emit a
// completion and an exception from either observer must preserve its ABI.
namespace halo2 {
std::optional<SourceProjectileContactCapture> source_begin_projectile_contact_effect_tu15(
    SourcePhysicsContactMemory &, Word frame, Word sp, Word site) {
    log_call(mix(mix(frame, sp), site));
    if (policy % 64 == 29) throw std::runtime_error("Contact capture interrupted");
    if (policy % 64 == 30) return {};
    return SourceProjectileContactCapture{.effect = sp};
}
void source_complete_projectile_contact_effect_tu15(
    SourcePhysicsContactMemory &, const SourceProjectileContactCapture &capture, Word instance) {
    log_call(mix(capture.effect, instance));
    if (policy % 64 == 28) throw std::runtime_error("Contact completion interrupted");
}
}

namespace {
constexpr Word hit = input + 0x100, vector_at = input + 0x200, motion = input + 0x240;
constexpr Word response = row + 0x100, random_state = pool + 0x20;
unsigned cleanup(Word target) {
    switch (target) {
    case 0x1027d0: return 28;
    case 0xda0d0: return 24;
    case 0x102560: return 16;
    case 0x186ed0: case 0xb27f0: return 12;
    case 0x1024c0: case 0x148e20: return 8;
    case 0xd8bb0: case 0x179230: case 0x18b480: case 0xbbbc0: case 0x18cdd0: return 4;
    case 0xbe1c0: case 0x100fd0: case 0x11f7e0: case 0x122b60: case 0xffa30: case 0x18bbc0: return 0;
    default: throw std::logic_error("Unknown source child");
    }
}
struct Provider {
    WorldState &s;
    Word target, sp, ret;
    Provider(WorldState &state, Word code)
        : s(state), target(code), sp(s.gp[4]), ret(r(s.memory, sp)) {
        // A hardware x87 phase can import its host status into State, while
        // a scalar phase keeps exception bits on the host. Compare exactly
        // the merged status and live lanes that cross the call boundary.
        auto caller = s;
        caller.fp.status = s.fp.word();
        auto hash = mix(entry_hash(caller, target), ret);
        for (Word n = 0; n < caller.fp.count; ++n) {
            const auto *p = reinterpret_cast<const unsigned char *>(&caller.fp.lanes[n]);
            for (Word i = 0; i < 10; ++i) hash = mix(hash, p[i]);
        }
        for (Word i = 1; i <= cleanup(target) / 4; ++i) hash = mix(hash, arg(i));
        log_call(hash);
        w(s.memory, s.observe, ret, scratch, 4, target);
        if (policy % 64 == 31) throw std::runtime_error("Service child interrupted");
    }
    Word arg(Word n) const { return r(s.memory, sp + 4 * n); }
    void put(Word dest, Word value, Word width = 4) const {
        w(s.memory, s.observe, target, dest, width, value);
    }
    void finish() const {
        s.gp[1] = ret;
        s.gp[2] = s.flags.logic(target, 4);
        s.gp[4] += 4 + cleanup(target);
    }
};
void event_child(WorldState &s, Word target) {
    if (target == 0x30bd0) return native_tu15_projectile_normalize_vector::normalize(s);
    Provider child(s, target);
    const Word k = policy % 64;
    switch (target) {
    case 0xd8bb0: child.put(s.gp[2] + 4, 0x21); break;
    case 0xda0d0:
        child.put(child.arg(1) + 0x78, u(0.75f));
        child.put(child.arg(1) + 0x7c, k + 38, 2);
        break;
    case 0x18b480: s.gp[0] = k % 2; break;
    case 0x1024c0: s.gp[0] = response; break;
    case 0x11f7e0: s.xmm[0] = _mm_set_ss(2.f); break;
    case 0x1027d0: {
        const Word requests[]{s.gp[1], s.gp[2], s.gp[7], child.arg(5), child.arg(6), child.arg(7)};
        for (unsigned i = 0; i < 6; ++i)
            child.put(requests[i], k % 4 == 0 || (i != 1 && i != 4) ? 0xa1000 + i : none);
        break;
    }
    case 0x18bbc0: s.gp[0] = k; break;
    case 0x18cdd0:
        for (Word off = 0; off <= 88; off += 4) log_call(r(s.memory, s.gp[0] + off));
        break;
    case 0x179230: child.put(s.gp[0], child.arg(1)); break;
    case 0x148e20: child.put(s.gp[0] + 4, u(.125f)); break;
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word pc, bool tail) {
    log_call(mix(pc, target | Word(tail) << 31));
    event_child(s, target);
}
void required_owner(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &edge,
                    SourcePhysicsContactRuntimeAbi &abi, const SourcePhysicsContactRecordObserver &observe) {
    const Word site = edge.instruction;
    if (edge.tail || edge.target != 0x178e30 || !(site == 0x10098f || site == 0x100a19 || site == 0x100c1c))
        throw std::logic_error("Unknown required service");
    auto &sp = abi.gp[4];
    const Word record = r(m, sp + 4);
    auto hash = mix(site, record);
    for (Word off = 0; off < 96; off += 4) hash = mix(hash, r(m, record + off));
    log_call(hash);
    w(m, observe, r(m, sp), scratch, 4, edge.target);
    if (policy % 64 == 27) throw std::runtime_error("Required service interrupted");
    abi.gp[0] = policy % 5 ? other_id : none;
    sp += 8;
}

#include "impact_fixture.inc"

Case fixture(unsigned n, std::mt19937 &rng, std::mt19937_64 &rng64) {
    auto c = initial(n, rng);
    auto &m = c.memory;
    auto &g = c.abi.gp;
    const Word k = n % 64, sp = g[4];
    const bool attach = k == 1 || k == 13 || k == 47;
    const Word type = attach || k == 3 ? 4 : k == 4 ? 1 : k % 5;
    const Word mode = k >= 2 && k <= 4 ? 2 : k % 8;
    const Word velocity = k == 25 ? 0x21010ffa : vector_at;
    if (n < 64) c.abi.x87_depth = 0;
    c.abi.eflags &= ~1024u;
    if (k == 39) c.abi.eflags |= 1024u;
    g[0] = velocity;
    for (Word i = 0; i < 0x120; i += 4) m.put(sp - 0x240 + i, rng());
    m.put(sp + 8, hit);
    m.put(sp + 12, k == 41 ? hit + 12 : output);
    m.put(sp + 16, k == 45 ? velocity : motion);
    m.put(sp + 20, k & 1);
    m.put(output, 0);
    for (Word i = 0; i < std::size(routes); ++i) m.put(0x100d04 + 4*i, routes[i]);
    for (auto [address, bits] : constants) m.put(address, bits);
    m.put(0x4f3218, globals);
    m.put(globals + 12, attach ? 4 : k == 17 ? 5 : 2, 1);
    m.put(0x474d04, map); m.put(0x474d10, map + 16); m.put(0x474d1c, map + 32);
    m.put(map, 0); m.put(map + 16, u(1.f)); m.put(map + 32, u(.5f));
    m.put(0x4f3cd8, random_state); m.put(random_state, rng());
    m.put(0x48a0b0, k == 21 ? 37 : 0xffff, 2);

    m.put(hit, type);
    m.put(hit + 8, u(1.f)); m.put(hit + 12, u(3.f)); m.put(hit + 16, u(2.f));
    m.put(hit + 0x1c, owner_id); m.put(hit + 0x20, 91);
    m.put(hit + 0x24, 37, 2);
    m.put(hit + 0x28, 0); m.put(hit + 0x2c, 0); m.put(hit + 0x30, u(1.f));
    m.put(hit + 0x40, k == 0 || k == 16 ? none : other_id);
    m.put(hit + 0x46, 19, 2);
    m.put(hit + 0x58, k % 3 ? 8 : 0, 1);
    m.put(velocity, 0); m.put(velocity + 4, 0); m.put(velocity + 8, k == 8 ? 0 : u(-1.f));
    m.put(motion, u(.625f)); m.put(motion + 4, u(.875f)); m.put(motion + 8, u(-.375f));
    m.put(unit + 0x64, u(.25f)); m.put(unit + 0x68, u(.75f)); m.put(unit + 0x6c, u(2.f));
    m.put(unit + 0xb8, k == 0 ? other_id : none);
    m.put(unit + 0xd4, k == 47 ? none : owner_id);
    m.put(unit + 0x12c, k % 7 ? 0x10u : 0);
    m.put(unit + 0x168, u(.5f)); m.put(unit + 0x170, u(12.f)); m.put(unit + 0x188, u(1.5f));
    m.put(other + 0xf0, u(2.f)); m.put(other + 0x10a, k == 1 ? 0 : 4, 1);
    m.put(other_tag + 0x38, owner_id);
    m.put(row + 0x60, 1); m.put(row + 0x64, owner);
    m.put(owner + 0xcc, 13, 2);
    m.put(tag + 0xbc, k % 2 ? 0x10 : 0);
    m.put(tag + 0xd8, !k || k % 2 ? 0 : u(1.f));
    m.put(tag + 0xdc, u(.375f));
    m.put(tag + 0xec, 0x601); m.put(tag + 0x144, k == 18 ? none : 0x602);
    m.put(tag + 0x14c, k == 24 ? none : 0x603);
    m.put(response + 2, mode, 2); m.put(response + 0x14, (mode + 1) % 7, 2);
    m.put(response + 0x18, k >= 32 && k < 45 ? u(.75f) : 0);
    m.put(response + 0x34, k % 3, 2);
    m.put(response + 0x38, k % 2 ? u(.75f) : 0);
    m.put(response + 0x3c, k % 3 ? u(.125f) : 0);
    m.put(response + 0x48, u(.375f)); m.put(response + 0x50, u(.625f));
    m.put(response + 0x54, u(1.25f));
    if (k >= 32 && k <= 44) {
        m.put(response + 0x20, u(5.f)); m.put(response + 0x28, u(5.f));
        m.put(response + 0x16, k % 4, 2);
    }
    if (n >= 64) {
        if (n % 5 == 0) m.put(velocity + 4, special_float(rng64));
        if (n % 11 == 0) m.put(hit + 0x28, special_float(rng64));
        if (n % 13 == 0) m.put(response + 0x48, special_float(rng64));
        if (n % 17 == 0) m.put(unit + 0x188, special_float(rng64));
        if (n % 19 == 0) m.put(unit + 0x170, special_float(rng64));
        if (n % 23 == 0) m.put(tag + 0xd8, special_float(rng64));
        if (n % 29 == 0) m.put(0x100d04 + 4*mode, 0xbaad);
        if (n % 31 == 0) m.put(0x100d20 + 4*mode, 0xbaad);
        if (n % 37 == 0) m.denied_write = sp - 0x228 + 0x64;
    }
    return c;
}

struct Counts {
    std::uint64_t cases{}, authentic{}, complete{}, borrowed{}, interrupted{}, rejected{}, faulted{};
    std::uint64_t required{}, rotated{}, repeated{}, terminal{}, material{}, attached{}, refusals{};
    std::set<Word> activated, sites;
} count;

void identical(const Case &c, const Bank &a, const Bank &b, const Result &expected, const Result &actual,
               const char *source) {
    if (expected.fault == actual.fault && expected.stores == actual.stores && expected.calls == actual.calls &&
        expected.cursor == actual.cursor && same_abi(expected.abi, actual.abi) && expected.mxcsr == actual.mxcsr &&
        expected.instructions == actual.instructions && a.same(b) && (b.ordinary || a.events == b.events)) return;
    std::fprintf(stderr, "%s mismatch n=%u direct=%u stop=%zu reject=%x activate=%x '%s'/'%s' "
        "cursor=%x/%x status=%x/%x mxcsr=%x/%x flags=%x/%x stores=%zu/%zu calls=%zu/%zu events=%zu/%zu\n",
        source, c.policy, b.ordinary, b.reject, c.reject_after_store_pc, c.activate_trace_at_store,
        expected.fault.c_str(), actual.fault.c_str(), expected.cursor, actual.cursor, expected.abi.x87_status,
        actual.abi.x87_status, expected.mxcsr, actual.mxcsr, expected.abi.eflags, actual.abi.eflags,
        expected.stores.size(), actual.stores.size(), expected.calls.size(), actual.calls.size(),
        a.events.size(), b.events.size());
    for (Word i = 0; i < 8; ++i) {
        if (expected.abi.gp[i] != actual.abi.gp[i])
            std::fprintf(stderr, "r%u %x/%x\n", i, expected.abi.gp[i], actual.abi.gp[i]);
        if (expected.abi.xmm[i] != actual.abi.xmm[i])
            std::fprintf(stderr, "x%u %x/%x\n", i, expected.abi.xmm[i][0], actual.abi.xmm[i][0]);
    }
    for (unsigned i = 0; i < std::min(expected.stores.size(), actual.stores.size()); ++i)
        if (expected.stores[i] != actual.stores[i]) {
            std::fprintf(stderr, "store %u pc=%x/%x\n", i, expected.stores[i].instruction, actual.stores[i].instruction);
            break;
        }
    for (unsigned i = 0; i < std::min(expected.calls.size(), actual.calls.size()); ++i)
        if (expected.calls[i] != actual.calls[i]) {
            std::fprintf(stderr, "call %u %llx/%llx\n", i, (unsigned long long)expected.calls[i],
                         (unsigned long long)actual.calls[i]);
            break;
        }
    std::fprintf(stderr, "abi %d memory %d events %d calls %d\n", same_abi(expected.abi, actual.abi),
                 a.same(b), a.events == b.events, actual.calls == expected.calls);
    throw std::runtime_error("Contact owner mismatch");
}

void compare_case(const Case &c, const Bank &a, const Result &expected, bool direct, bool reference = false) {
    Bank b(c, direct, a.reject);
    const auto actual = execute<WorldState>(b, c, true, installed::run, retained::run_ffa60, required_owner);
    if (actual.fault.empty() && actual.admitted == (reference || c.full_observation))
        throw std::runtime_error("Wrong contact admission");
    identical(c, a, b, expected, actual, "retained");
    ++count.cases;
    count.borrowed += b.views;
    if (reference || c.full_observation) ++count.refusals;
    if (!expected.fault.empty()) ++count.faulted;
    else ++count.complete;
}

void suite(unsigned cases, bool reference) {
    std::mt19937 rng(0xffa60);
    std::mt19937_64 rng64(0xffa60);
    for (unsigned n = 0; n < cases; ++n) {
        auto c = fixture(n, rng, rng64);
        // Admission is evaluated before the first stack write. On the
        // reference run request a trace there so the shared driver accepts
        // every retained callback, including the per-iteration MOVSD hook.
        if (reference) c.activate_trace_at_store = 0xffa6f;
        Bank a(c, false, 0);
        auto baseline = [&](Bank &m) {
            return execute<WorldState>(m, c, false, installed::run, retained::run_ffa60, required_owner);
        };
        const auto expected = baseline(a);
        if (n < 26 && !expected.fault.empty())
            throw std::runtime_error("Incomplete contact fixture " + std::to_string(n) + " " + expected.fault);
        compare_case(c, a, expected, false, reference);
        compare_case(c, a, expected, true, reference);
        if (reference) continue;
        if (expected.fault.empty()) {
            Bank auth(c, false, 0);
            const auto raw = execute<WorldState>(auth, c, false, installed::run, canonical::run_ffa60, required_owner);
            identical(c, a, auth, expected, raw, "canonical");
            ++count.authentic;
        }
        if (n >= 64) continue;
        std::set<Word> stores;
        for (const auto &event : expected.stores) {
            const Word pc = event.instruction;
            stores.insert(pc);
            count.sites.insert(pc);
            count.required += pc == 0x100994 || pc == 0x100a1e || pc == 0x100c21;
            count.terminal += pc == 0x100c21;
            count.rotated += pc == 0x100530;
            count.material += pc == 0xffd5b;
            count.repeated += pc == 0x100ad6;
            count.attached += pc == 0x100cf6;
        }
        if (n < 16) {
            for (unsigned i = 1; i <= a.events.size(); ++i) {
                Bank left(c, false, i);
                const auto fault = baseline(left);
                if (fault.fault.empty()) throw std::runtime_error("No injected access fault");
                compare_case(c, left, fault, false);
                ++count.interrupted;
            }
            for (auto pc : stores) {
                c.reject_after_store_pc = pc;
                Bank left(c, false, 0);
                const auto fault = baseline(left);
                if (fault.fault.empty()) throw std::runtime_error("No injected observer fault");
                compare_case(c, left, fault, true);
                ++count.rejected;
            }
            c.reject_after_store_pc = 0;
        }
        for (auto after : returns) {
            const Word activation = (after == 0xffe2c || after == 0x10024a || after == 0x100550) ? after - 5 : after;
            if (!stores.contains(activation) || count.activated.contains(after)) continue;
            c.activate_trace_at_store = activation;
            Bank left(c, false, 0);
            const auto observed = baseline(left);
            if (observed.instructions.empty()) throw std::runtime_error("Inactive child return");
            compare_case(c, left, observed, true);
            count.activated.insert(after);
        }
        c.activate_trace_at_store = 0;
        c.full_observation = true;
        Bank left(c, false, 0);
        const auto observed = baseline(left);
        compare_case(c, left, observed, false);
    }
}
}

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const bool reference = std::string(argv[2]) == "reference";
    if (reference) setenv("HALO2_REFERENCE_FRAME_IMPACT", "1", 1);
    suite(std::stoul(argv[1]), reference);
    std::printf("{\"cases\":%llu,\"canonical\":%llu,\"completed\":%llu,\"views\":%llu,"
                "\"interrupted\":%llu,\"rejected\":%llu,\"faults\":%llu,\"refusals\":%llu,"
                "\"activated\":%zu,\"stores\":%zu,\"rotations\":%llu,\"required\":%llu,"
                "\"terminal\":%llu,\"material\":%llu,\"attached\":%llu,\"repeats\":%llu,\"remapped\":%u}\n",
                (unsigned long long)count.cases, (unsigned long long)count.authentic,
                (unsigned long long)count.complete, (unsigned long long)count.borrowed,
                (unsigned long long)count.interrupted, (unsigned long long)count.rejected,
                (unsigned long long)count.faulted, (unsigned long long)count.refusals, count.activated.size(),
                count.sites.size(), (unsigned long long)count.rotated, (unsigned long long)count.required,
                (unsigned long long)count.terminal, (unsigned long long)count.material,
                (unsigned long long)count.attached, (unsigned long long)count.repeated, remapped_pages);
    if (reference) return count.refusals == count.cases ? 0 : 1;
    for (auto pc : returns)
        if (!count.activated.contains(pc)) std::fprintf(stderr, "Missing child %x\n", pc);
    return count.activated.size() == std::size(returns) && count.borrowed && count.interrupted &&
           count.rejected && count.required && count.terminal && count.material && count.attached &&
           count.repeated && count.rotated ? 0 : 1;
}
