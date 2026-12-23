#include "native_tu15_observed_frame_cases.hpp"
#include "physics/runtime/native_tu15_live_hull_updates.hpp"

namespace {
using namespace frame_misc_harness;
using Word = std::uint32_t;
constexpr Word stack = 0x60080800u, hull = 0x62000000u, buffer = 0x63000000u;
constexpr Word object = 0x64000000u, receiver = 0x65000000u, matrix = 0x66000000u;
constexpr Word vtable = 0x67000000u, allocator = 0x68000000u;
constexpr Word markers = 0x69000000u, fs = 0x70000000u;

void child(WorldState &s, Word target, Word arguments) {
    auto hash = entry_hash(s, target);
    for (Word i = 0; i <= arguments; i += 4) hash = mix(hash, r(s.memory, s.gp[4] + i, 4));
    log_call(hash);
    if (policy == ~0u) throw std::runtime_error("Stopped at child");
    s.pop();
    s.gp[4] += arguments;
    s.gp[0] = target ^ policy;
    s.gp[2] ^= policy;
    s.flags.logic(s.gp[0], 4);
}

void run_3149b0(WorldState &s) {
    child(s, 0x3149b0, 8);
    // Exercise a child that promotes the inline array, including wraparound
    // arithmetic for the free size. This is a boundary differential only.
    if (policy & 1) {
        w(s.memory, s.observe, 0x3149b0, s.gp[4] + 8, 4, buffer);
        w(s.memory, s.observe, 0x3149b0, s.gp[4] + 16, 4, policy & 2 ? 0x7fffffffu : 200);
    }
}
void run_314cb0(WorldState &s) {
    child(s, 0x314cb0, 16);
    if (policy & 4) w(s.memory, s.observe, 0x314cb0, s.gp[4] + 16, 4, 0);
}
void run_313bb0(WorldState &s) {
    auto h = entry_hash(s, 0x313bb0);
    for (Word i = 0; i <= 0x50; i += 4) h = mix(h, r(s.memory, s.gp[1] + i, 4));
    log_call(h);
    child(s, 0x313bb0, 4);
    if (policy & 8) w(s.memory, s.observe, 0x313bb0, 0x48c974, 4, markers);
}

void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::logic_error("Unexpected tail dispatch");
    if (target == 0xa01000 && (site == 0x314f67 || site == 0x313a3a ||
                              site == 0x313a69 || site == 0x313a92)) {
        child(s, target, 12);
        if (site == 0x313a3a && (policy & 8))
            w(s.memory, s.observe, target, hull + 0x1b8, 4, 50);
    } else if (target == 0xa02000 && site == 0x306ef4) {
        const Word result = r(s.memory, s.gp[4] + 4, 4);
        child(s, target, 12);
        w(s.memory, s.observe, target, result, 1, policy & 1);
        s.gp[0] = result;
    } else if (target == 0xa03000 && site == 0x306f48) {
        child(s, target, 8);
    } else if (target == 0xa04000 && site == 0x31c7f3) {
        const auto bounds = r(s.memory, s.gp[4] + 12, 4);
        child(s, target, 12);
        for (Word i = 0; i < 32; i += 4)
            w(s.memory, s.observe, target, bounds + i, 4, policy ^ (i + 1));
    } else if (target == 0xa05000 && site == 0x31fbef) {
        const auto arg = r(s.memory, s.gp[4] + 4, 4);
        log_call(r(s.memory, arg, 4));
        child(s, target, 20);
        w(s.memory, s.observe, target, s.gp[4] + 0x20, 4, policy & 1);
        w(s.memory, s.observe, target, s.gp[4] + 12, 4, policy & 2);
    } else if (target == 0x3177e0 && (site == 0x31fb91 || site == 0x31fbac)) {
        child(s, target, 4);
    } else if (target == 0x317870 && (site == 0x31fc66 || site == 0x31fc77)) {
        child(s, target, 0);
    } else if (target == 0x37cbf0 && (site == 0x31fc08 || site == 0x31fc17)) {
        log_call(r(s.memory, s.gp[4] + 4, 4));
        log_call(r(s.memory, s.gp[4] + 8, 4));
        child(s, target, 0);
    } else if (target == 0x37c960 && site == 0x31fc50) {
        child(s, target, 20);
    } else if (target == 0x2e44d0 && site == 0x2e8c54) {
        child(s, target, 8);
    } else if (target == 0xa06000 && site == 0x2e8c85) {
        child(s, target, 12);
    } else throw std::logic_error("Unexpected method");
}

#include "observed.inc"

template<Word Site> Word setup(Case &c, std::mt19937 &rng, Word n) {
    const Word top = stack + n % 16;
    random_abi(rng, c, top);
    c.full_observation = true;
    c.policy = n >= 128 && n % 31 == 1 ? ~0u : n;
    auto &m = c.memory;
    auto &g = c.abi.gp;
    for (Word at = stack - 512; at < stack + 96; at += 4) m.put(at, rng());
    m.put(0x48c938, allocator);
    m.put(allocator, vtable);
    m.put(vtable + 20, 0xa01000);
    for (Word i = 0; i < 96; i += 4) m.put(matrix + i, rng());
    if constexpr (Site == 0x314ed0) {
        g[1] = hull;
        Word index = rng();
        m.put(hull + 0x2104, index);
        m.put(hull + 0x2100, buffer - 32 * index);
        for (Word i = 0; i < 32; i += 4) m.put(buffer + i, rng());
        m.put(top + 12, n % 7 ? matrix : buffer);
        return n % 2 ? buffer : matrix;
    } else if constexpr (Site == 0x3139f0) {
        c.abi.fs_base = fs;
        m.put(fs, rng());
        g[1] = hull;
        Word i{};
        for (Word offset : {0x2100u, 0x1b0u, 8u}) {
            m.put(hull + offset, rng());
            m.put(hull + offset + 8, (rng() & 0x7fffffffu) | (((n >> i++) & 1) << 31));
        }
        return n % 3 ? fs : vtable;
    } else if constexpr (Site == 0x314710) {
        m.put(top + 12, matrix);
        m.put(0x48c974, markers);
        m.put(0x48c978, markers + 12 * (n % 3));
        for (Word i = 0; i < 24; i += 4) m.put(markers + i, rng());
        if (n < 128 || n % 5) c.timestamp_counter = [n] {
            log_call(0x31472e);
            if (n >= 128 && !(n % 7)) throw std::runtime_error("Clock failed");
            return 0xa1b2c3d400000000ull | n;
        };
        return n % 2 ? markers : matrix;
    } else if constexpr (Site == 0x31c7a0 || Site == 0x31fb60 || Site == 0x31fa20) {
        const Word owner = Site == 0x31fb60 && n == 4 ? 0xfffffff4u : object;
        const Word list = owner + 0x3c;
        const Word count = n % 10;
        m.put(list, buffer);
        m.put(list + 4, n % 29 ? count : ~0u);
        for (Word i = 0; i < count; ++i)
            m.put(buffer + 4 * i, (n >> (i % 6)) & 1 ? rng() | 1u : 0u);
        if constexpr (Site == 0x31fa20) {
            g[0] = list;
            return n % 3 ? buffer : list;
        }
        c.abi.fs_base = fs;
        m.put(fs, rng());
        g[1] = owner;
        m.put(owner + 8, Site == 0x31fb60 && n % 11 == 0 ? 0 : hull);
        m.put(hull + 0x238, rng());
        m.put(hull + 0x138, rng());
        m.put(hull + 0xd0, n & 4 ? rng() : 0);
        m.put(hull + 0xcc, receiver);
        m.put(hull + 0xc4, receiver);
        m.put(receiver + 8, rng());
        m.put(receiver, vtable);
        m.put(vtable + 20, 0xa05000);
        if constexpr (Site == 0x31c7a0) {
            m.put(vtable + 24, 0xa04000);
            m.put(owner + 12, receiver);
            for (Word i = 0; i < 80; i += 4) m.put(owner + 0x70 + i, rng());
            m.put(top + 4, n % 5 ? matrix : owner + 0x70);
        }
        return n % 3 == 0 ? fs : (n % 3 == 1 ? hull : buffer);
    } else if constexpr (Site == 0x2e8b40) {
        g[1] = object;
        m.put(top + 4, n % 3 ? buffer : object + 16);
        m.put(top + 8, hull);
        m.put(hull + 4, rng());
        m.put(hull + 8, matrix);
        m.put(object + 12, receiver);
        m.put(receiver, vtable);
        m.put(vtable + 36, 0xa06000);
        for (Word i = 0; i < 64; i += 4) {
            m.put(object + 16 + i, rng());
            m.put(buffer + i, rng());
        }
        return n % 2 ? matrix : object;
    } else if constexpr (Site == 0x2e7e20 || Site == 0x2e7ff0) {
        m.put(0x46a0e8, 0);
        m.put(0x46a25c, 0x35800000);
        for (Word i = 0; i < 64; i += 4) m.put(buffer + i, rng());
        for (Word i = 0; i < 4; ++i) m.put(top + 4 * (i + 1), matrix + 16 * i);
        const auto set = [&](Word i, float x, float y, float z) {
            const auto at = matrix + 16 * i;
            m.put(at, u(x));
            m.put(at + 4, u(y));
            m.put(at + 8, u(z));
        };
        if constexpr (Site == 0x2e7ff0) {
            m.put(top + 16, n % 5 ? buffer : matrix + 16);
            if (n % 6) {
                set(0, float(int(n % 7) - 2), 1, 0);
                set(1, 0, 0, 0);
                set(2, n % 8 ? 3.0f : 0.0f, 0, 0);
            }
        } else {
            if (n % 7) {
                set(0, -2, 1, 0);
                set(1, 1, 0, 0);
                set(2, 1, 3, 1);
                set(3, n % 3 ? 1.0f : 0.0f, n % 2 ? 1.0f : 0.0f, 0);
            }
            m.put(top + 20, buffer);
            m.put(top + 24, n % 4 ? buffer + 4 : matrix + 32);
            m.put(top + 28, n % 5 ? buffer + 8 : buffer + 4);
            m.put(top + 32, n % 6 ? buffer + 16 : matrix + 48);
            m.put(top + 36, n % 3 ? buffer + 32 : buffer + 16);
        }
        if (n >= 128 && n % 17 == 0) c.abi.x87_depth = 7 + n % 2;
        return n % 3 ? matrix : 0x46a0e8;
    } else if constexpr (Site == 0x3122f0) {
        // All six projection paths, plus arbitrary packed input, a weight
        // that overwrites the determinant and a saved-frame-pointer alias.
        constexpr int edges[][3] = {{0,4,0},{0,4,1},{0,1,4},{2,0,3},{1,0,4},{1,1,1}};
        const auto shape = n % 7;
        const bool random = shape == 6;
        const Word aligned = (top - 4) & ~15u;
        for (Word offset : {0u, 4u, 8u}) m.put(buffer + offset, rng());
        m.put(0x46a0d0, 0x3f800000);
        m.put(0x46a0e8, 0);
        m.put(top + 4, matrix);
        m.put(top + 8, matrix + 16);
        m.put(top + 12, matrix + 32);
        m.put(top + 16, matrix + 48);
        m.put(top + 20, n % 9 == 0 ? aligned - 12 : (n % 9 == 1 ? top - 12 : buffer));
        if (!random) {
            for (Word i = 0; i < 3; ++i) {
                const Word p = matrix + 16 * (i + 1);
                m.put(p, u(float(edges[shape][i])));
                m.put(p + 4, u(!shape && i == 2 ? 3.0f : 0.0f));
                m.put(p + 8, 0);
                m.put(p + 12, n % 2 ? 0x7fc12345u : 0x80000000u);
            }
        }
        if (n >= 128 && n % 19 == 0) c.abi.x87_depth = 8;
        return n % 2 ? 0x46a0d0 : matrix;
    } else if constexpr (Site == 0x306ed0) {
        g[1] = object;
        m.put(object, vtable);
        m.put(vtable + 32, 0xa02000);
        m.put(receiver, vtable);
        m.put(receiver + 4, rng());
        m.put(vtable, 0xa03000);
        m.put(object + 8, matrix);
        m.put(top + 8, object);
        m.put(top + 12, receiver);
        return n % 2 ? receiver : matrix;
    }
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    const auto count = std::stoul(argv[1]);
    Totals totals;
    std::set<Word> sites;
    exercise_observed(count, totals, true, live::run_314710, live::update_314710,
                      setup<0x314710>, 0x314710, {}, &sites);
    exercise_observed(count, totals, true, live::run_314ed0, live::update_314ed0,
                      setup<0x314ed0>, 0x314ed0, {}, &sites);
    exercise_observed(count, totals, true, live::run_3139f0, live::update_3139f0,
                      setup<0x3139f0>, 0x3139f0, {}, &sites);
    exercise_observed(count, totals, true, live::run_306ed0, live::update_306ed0,
                      setup<0x306ed0>, 0x306ed0, {}, &sites);
    exercise_observed(count, totals, true, live::run_31fa20, live::update_31fa20,
                      setup<0x31fa20>, 0x31fa20, {}, &sites);
    exercise_observed(count, totals, true, live::run_31fb60, live::update_31fb60,
                      setup<0x31fb60>, 0x31fb60, {}, &sites);
    exercise_observed(count, totals, true, live::run_31c7a0, live::update_31c7a0,
                      setup<0x31c7a0>, 0x31c7a0, {}, &sites);
    exercise_observed(count, totals, true, live::run_2e8b40, live::update_2e8b40,
                      setup<0x2e8b40>, 0x2e8b40, {}, &sites);
    exercise_observed(count, totals, true, live::run_3122f0, live::update_3122f0,
                      setup<0x3122f0>, 0x3122f0, {}, &sites);
    exercise_observed(count, totals, true, live::run_2e7ff0, live::update_2e7ff0,
                      setup<0x2e7ff0>, 0x2e7ff0, {}, &sites);
    exercise_observed(count, totals, true, live::run_2e7e20, live::update_2e7e20,
                      setup<0x2e7e20>, 0x2e7e20, {}, &sites);
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared, unsigned(sites.size()), (unsigned long long)totals.faults,
                (unsigned long long)totals.stores, (unsigned long long)totals.children);
}
