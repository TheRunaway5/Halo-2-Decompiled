#pragma once
#include "native_tu15_update_query_harness.hpp"

namespace update_service_harness {
using namespace update_query_harness;
constexpr Word top = 0x22000900, table = 0x21001020, rows = 0x21002030, unit = 0x21003300,
    other = 0x21004300, owner = 0x21005300, tag_table = 0x21006080, tag = 0x21007300,
    other_tag = 0x21008300, row = 0x21009300, scratch = 0x2100a300, output = 0x2100b300,
    input = 0x2100c300, globals = 0x2100d300, pool = 0x2100e300, map = 0x2100f300;
constexpr Word unit_id = 0x12340001, other_id = 0x43210002, owner_id = 0x54320003, none = 0xffffffff;

inline Case initial(unsigned n, std::mt19937 &rng) {
    Case c;
    const Word sp = top + n % 16;
    random_abi(rng, c, sp);
    c.policy = n;
    auto &m = c.memory;
    for (Word i = 0; i < 0x160; i += 4) m.put(sp - 0x120 + i, rng());
    m.put(sp + 4, unit_id);
    m.put(0x4ecbd0, table);
    m.put(table + 0x44, rows);
    m.put(rows + 20, unit);
    m.put(rows + 32, other);
    m.put(rows + 44, owner);
    m.put(unit, unit_id);
    m.put(other, other_id);
    m.put(owner, owner_id);
    m.put(0x4f0414, tag_table);
    m.put(tag_table + 24, tag);
    m.put(tag_table + 40, other_tag);
    m.put(tag_table + 56, row);
    m.put(scratch, 0);
    return c;
}

// The mock at each source call checks its input ABI, touches every
// argument and writes a marker at the actual return PC. An activated
// observer must resume there with the exact live registers.
struct Child {
    WorldState &s;
    Word target, sp, ret, arguments, k;
    explicit Child(WorldState &state, Word code, Word bytes)
        : s(state), target(code), sp(s.gp[4]), ret(r(s.memory, sp)), arguments(bytes), k(policy % 32) {
        auto hash = mix(entry_hash(s, target), ret);
        for (Word i = 4; i <= arguments; i += 4) hash = mix(hash, r(s.memory, sp + i));
        log_call(hash);
        w(s.memory, s.observe, ret, scratch, 4, target);
        if (k == 31) throw std::runtime_error("Service child interrupted");
    }
    Word arg(Word n) const { return r(s.memory, sp + 4*n); }
    void put(Word address, Word bits, unsigned width = 4) const {
        w(s.memory, s.observe, target, address, width, bits);
    }
    void finish() const {
        s.gp[1] = ret;
        s.gp[2] = s.flags.logic(target, 4);
        s.gp[4] += 4 + arguments;
    }
};

struct Run {
    unsigned cases;
    bool reference;
    explicit Run(char **argv) : cases(unsigned(std::stoul(argv[1]))), reference(std::string(argv[2]) == "reference") {
        if (reference) setenv("HALO2_REFERENCE_UPDATE_COMMON", "1", 1);
        set_mode(argv[2], "HALO2_VERIFY_UPDATE_COMMON");
    }
    template<class Body, class Candidate, class Fixture, class Targets>
    void compare(Word pc, Body body, Candidate candidate, Fixture fixture, Targets targets,
                 const SourcePhysicsContactRuntimeServices::RequiredOwner &required = {}) const {
        check(pc, body, candidate, cases, reference, fixture, targets, 32, false, required);
    }
};
} // namespace update_service_harness
