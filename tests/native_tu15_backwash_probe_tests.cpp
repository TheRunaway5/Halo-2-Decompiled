#include "native_tu15_movement_differential.hpp"
#include "gameplay/units/native_tu15_backwash_probe.hpp"

using namespace frame_misc_harness;
using namespace movement_differential;

namespace {
constexpr Word scene = 0x10100000, leaves = scene + 0x200, clusters = scene + 0x300;
constexpr Word rows = scene + 0x500, definitions = scene + 0x800, mask_rows = scene + 0xc00;
constexpr Word list = scene + 0xd00, links = scene + 0xd40, heads = scene + 0xe00;
constexpr Word link_data = scene + 0xf00, base = scene + 0x1000, headers = base + 0x100;
constexpr Word models = base + 0x200, definition = base + 0x400, object = base + 0x800;
constexpr Word bsp = scene + 0x2000, nodes = bsp + 0x100, plane = bsp + 0x140;
constexpr Word center = bsp + 0x300, queue = bsp + 0x600, absent = 0xffffffff;
constexpr Word one = 0x3f800000, two = 0x40000000, half = 0x3f000000;
constexpr Word handle = 0xabc10000, sibling = 0xabc20001, nested = 0xabc30002;
constexpr Word masks[]{0, 1, 4, 8, 13, 12, 5, 9, 12, 13, 8, 4, 0x1008, 12, 13, 13};
constexpr Word atypical[]{0x7fc00001, 0xffc01234, 0x7f800001, 0xff800002, 0x7f800000,
                          0xff800000, 0x80000000, 1, 0x807fffff, 0x00800000, 0x3f800001, 0x7f7fffff};
std::set<Word> observed;
void (*linked_child)(WorldState&, Word){};

// Observe each real entry ABI and let the service mutate registers, the
// result list, counters or the observation mode at the original boundary.
void child(WorldState& s, Word target, Word pc = 0) {
    if (linked_child) return linked_child(s, target);
    auto& g = s.gp;
    const auto sp = g[4];
    const Word after = r(s.memory, sp, 4);
    log_call(mix(mix(entry_hash(s, target), after), pc));
    returns.insert(after);
    if (after == reject_child) {
        s.flags.minus(7, 11, 4);
        g[1] = 0x16df20;
        throw std::runtime_error("Sphere child rejected");
    }
    const auto k = policy % 24;
    auto write = [&](Word at, Word value, unsigned width = 4) {
        w(s.memory, s.observe, target, at, width, value);
    };
    auto read = [&](Word at) { return Word(r(s.memory, at, 4)); };
    Word cleanup{}, value = 0x5555aa01;
    switch (target) {
    case 0x32a660:
        // A scripted large stack probe only in this differential. Physical
        // replay below runs the linked TU1.5 probe and verifies its stores.
        g[4] = sp + 4 - g[0];
        g[0] = after;
        s.flags.logic(0, 4);
        if (after == trace_after) activate_trace();
        return;
    case 0x16b810: cleanup = 4; value = k != 0; break;
    case 0x144090:
        for (Word i = 0; i < 52; i += 4) write(g[0] + i, read(g[1] + i));
        if (k == 11) s.xmm[6] = _mm_set_ss(-1.25f);
        if (policy >= 48 && k == 12) write(g[0] + 4, 0x7fc0beef);
        break;
    case 0x186e30: value = mask_rows + k; break;
    case 0x1e60c0: {
        cleanup = 8;
        value = k != 2;
        const Word count = k == 1 || k == 3 ? 0 : k == 10 ? absent : k == 11 ? 1 : 4;
        write(g[6] + 0xc0c, count);
        write(g[6] + 0xc10, 0);
        write(g[6] + 0xc14, 1);
        write(g[6] + 0xc18, absent);
        write(g[6] + 0xc1c, 0);
        break;
    }
    case 0x24edb0:
        cleanup = 20;
        if (k % 4 != 0) write(g[3] + (k % 3) * 2, 1, 2);
        break;
    case 0x16cf00:
        cleanup = 24;
        if (k % 3 == 0) write(read(sp + 24) + 2, 4, 2);
        if (k == 4) write(0x4f44ec, 19);
        if (k == 13) write(clusters + 152, 0);
        if (k == 15) write(0x4f3ce4, 40);
        break;
    case 0x16d0e0:
        cleanup = 36;
        if (k % 3 == 1) write(read(sp + 36) + 4, 2, 2);
        if (k == 8) write(0x4eabcc, 29);
        if (k == 9) write(0x4eabb4, links + 0x50);
        break;
    case 0x16b870: cleanup = 8; value = k != 0; break;
    case 0xe1b40:
        cleanup = 8;
        write(read(sp + 4), half);
        write(read(sp + 8), two);
        write(g[1], 0x7fc01234);
        write(g[1] + 4, half);
        write(g[1] + 8, one);
        break;
    case 0x1f7e00: cleanup = 4; value = k != 1; break;
    case 0x1f84f0: cleanup = 24; break;
    case 0x24dfb0: cleanup = 20; break;
    default: throw std::logic_error("Unknown sphere child");
    }
    g[0] = value;
    g[1] ^= after;
    g[2] ^= target;
    s.xmm[0] = _mm_set_ss(-2.0f);
    s.flags.logic(target, 4);
    s.pop();
    g[4] += cleanup;
    if (after == trace_after) activate_trace();
}

void dispatch(WorldState& s, Word target, Word site, bool tail) {
    if (tail) throw std::logic_error("Unexpected sphere tail dispatch");
    child(s, target, site);
}
#include "probe.inc"

Case fixture(std::mt19937& random, Word entry, unsigned n) {
    Case c;
    auto& m = c.memory;
    const Word k = n % 24;
    const Word sp = 0x20004000 + (n % 4 == 2 ? 0xffd : 0x7c0);
    random_abi(random, c, sp);
    c.policy = n;
    c.on_observed_instruction = [](Word pc) { observed.insert(pc); };
    for (Word at = sp - 0x3000; at <= sp + 48; at += 64) m.put(at, random());
    for (Word at = sp - 128; at <= sp + 44; at += 4) m.put(at, random());
    m.put(0x46a0d0, one);
    m.put(0x46a4b0, 0x3d800000);
    m.put(0x474c24, k == 6 ? 0xffff : 1, 2);
    m.put(0x4ecc10, bsp);
    m.put(0x4ecc18, scene);
    m.put(0x4ecbd0, base);
    m.put(0x4eabb0, heads);
    m.put(0x4eabb4, links);
    m.put(0x4f0414, models);
    m.put(0x4f9b50, mask_rows);
    for (const Word counter : {0x4f3ce4u, 0x4f44ecu, 0x4eabccu}) {
        const Word seed = k == 5 ? absent : k == 6 ? 0x7fffffff : 5;
        m.put(counter, seed);
        for (unsigned i = 0; i < 3; ++i) m.put(counter + 4 + i * 4, k == 8 ? seed + 1 : seed);
    }

    const Word point = n % 4 == 2 ? bsp + 0xffa : center;
    const Word output = n % 5 == 1 ? bsp + 0x1ffd : queue;
    const Word special = atypical[(n / 3) % std::size(atypical)];
    const bool unusual = n >= 24 && n % 3 == 0;
    const Word radius = unusual ? special : n % 7 == 1 ? half : one;
    auto arg = [&](Word offset, Word v) { m.put(sp + offset, v); };
    arg(4, masks[n % std::size(masks)]);
    arg(8, point);
    arg(12, radius);
    arg(16, n % 3 == 1 ? 0 : half);
    arg(20, two);
    arg(24, absent);
    arg(28, absent);
    arg(32, output);
    if (entry == 0x16cf00) {
        c.abi.gp[1] = k % 3 == 1;
        arg(24, output);
    } else if (entry == 0x16d0e0) {
        arg(4, handle);
        arg(8, 0x1fff0 | (k == 6 ? 0x20000 : 0));
        arg(12, point);
        arg(16, radius);
        arg(20, half);
        arg(24, two);
        arg(28, absent);
        arg(32, absent);
        arg(36, output);
    }
    m.put(point, k == 5 ? 0x41000000 : k == 6 ? two : 0);
    m.put(point + 4, 0);
    m.put(point + 8, 0);
    m.put(output, 0);
    m.put(output + 4, 0);
    m.put(output + 0x2008, 0);
    m.put(output + 0x2200, 0);
    m.put(scene + 48, leaves);
    m.put(scene + 160, clusters);
    m.put(scene + 0x13c, definitions);
    m.put(scene + 0x144, rows);
    m.put(scene + 0xc4, 0);
    m.put(leaves, 0, 2);
    m.put(leaves + 8, 1, 2);
    m.put(clusters + 152, k == 6 ? 0 : 3);
    m.put(clusters + 156, list);
    m.put(clusters + 176 + 152, k == 7 ? absent : 1);
    m.put(clusters + 176 + 156, list + 2);
    m.put(list, 0, 2);
    m.put(list + 2, 1, 2);
    m.put(list + 4, 0, 2);
    for (const Word row : {rows, rows + 88}) {
        m.put(row, k % 3 == 1 ? two : one);
        m.put(row + 4, one);
        m.put(row + 20, one);
        m.put(row + 36, one);
        m.put(row + 52, 0, 2);
        m.put(row + 60, unusual ? 0xffc05555 : 0);
        m.put(row + 72, unusual ? 0xffc06666 : one);
    }
    m.put(definitions + 152, k == 0 ? 0 : 1);
    m.put(definitions + 156, mask_rows);
    m.put(mask_rows + 4, k == 4 ? 16 : 0, 1);
    for (const Word tree : {bsp, definitions + 112}) {
        m.put(tree + 4, nodes);
        m.put(tree + 12, plane);
        m.put(tree + 20, leaves);
    }
    // The two empty leaves force both the repeated and new cluster paths.
    m.put(nodes, 0, 2);
    m.put(nodes + 2, 0x800000, 3);
    m.put(nodes + 5, k % 3 ? 0x800001 : 0xffffff, 3);
    m.put(plane + 8, one);
    m.put(heads, k == 7 ? absent : 0x87650000);
    m.put(heads + 4, 0x88880001);
    for (const Word table : {links, links + 0x50}) {
        m.put(table + 36, 12);
        m.put(table + 68, link_data);
    }
    m.put(link_data + 4, handle);
    m.put(link_data + 8, 0x87650001);
    m.put(link_data + 16, k == 12 ? absent : k == 13 ? handle : sibling);
    m.put(link_data + 20, k == 14 ? 0x87650002 : absent);
    m.put(link_data + 28, nested);
    m.put(link_data + 32, absent);
    m.put(base + 68, headers);
    m.put(models + 8, definition);
    m.put(definition + 56, absent);
    m.put(definition + 0x264, 3);
    m.put(definition + 0x270, half);
    for (Word i = 0; i < std::size(type_table); ++i) m.put(0x16d27c + i, type_table[i], 1);
    for (Word i = 0; i < 3; ++i) {
        const Word obj = object + i * 0x200;
        m.put(headers + 12 * i + 2, k == 0 ? 16 : 0, 1);
        m.put(headers + 12 * i + 3, 0, 1);
        m.put(headers + 12 * i + 8, obj);
        m.put(obj + 12, i == 0 && k % 5 == 3 ? sibling : absent);
        m.put(obj + 16, i == 0 && k % 3 == 2 ? nested : absent);
        m.put(obj + 20, absent);
        m.put(obj + 64, unusual ? 0x7fc0abba : 0);
        m.put(obj + 76, unusual ? 0xffc0abcd : one);
        m.put(obj + 0xaa, i ? 2 : k == 7 ? 0xff : k % 3, 1);
    }
    if (n >= 48) {
        if (k == 2) c.abi.x87_depth = 8;
        if (k == 3) m.put(0x16d27c, 0x16d0e0);
        if (k == 7) m.put(0x16d27c, 0x12345678);
        if (k == 8) m.denied_write = sp - 4;
        if (k == 9) m.drop(0x4ecc18);
        if (k == 10) m.drop(0x46a0d0);
        if (k == 11) m.put(point + 4, random());
        if (k == 12) m.put(rows, 0x7fc0abba);
        if (k == 14) m.put(rows + 4, 0xffc0abba);
    }
    return c;
}

constexpr Word entries[]{0x16cf00, 0x16d0e0, 0x16d2a0};
struct Owner {
    void (*reference)(WorldState&);
    bool (*candidate)(WorldState&);
    const std::set<Word>& sites;
};
Owner owner(Word entry) {
    switch (entry) {
    case 0x16cf00: return {reference_16cf00, candidate_16cf00, expected_16cf00};
    case 0x16d0e0: return {reference_16d0e0, candidate_16d0e0, expected_16d0e0};
    case 0x16d2a0: return {reference_16d2a0, candidate_16d2a0, expected_16d2a0};
    default: throw std::logic_error("Missing probe entry");
    }
}
} // namespace

#ifdef HALO2_SPHERE_PROBE_REPLAY
#include "native_tu15_backwash_probe_replay.hpp"
#else
// One record is ordinary while its peer has to go through read(). A
// provider can replace the first record's page during that foreign read.
struct Rebind : Bank {
    Word trigger, victim;
    std::shared_ptr<std::array<std::byte, 4096>> detached;
    Rebind(const Memory& source, Word at, Word page) : Bank(source, Storage::pages), trigger(at), victim(page) {
        (*index->blocks[trigger >> 22])[(trigger >> 12) & 1023].bytes = nullptr;
    }
    void read(Word at, std::span<std::byte> out) const override {
        Bank::read(at, out);
        if (at != trigger || detached) return;
        auto& self = *const_cast<Rebind*>(this);
        auto& page = self.pages.at(victim >> 12);
        self.detached = page;
        page = std::make_shared<std::array<std::byte, 4096>>(*page);
        (*index->blocks[victim >> 22])[(victim >> 12) & 1023].bytes = page->data();
        self.detached->fill(std::byte{0x7f});
    }
};

bool replace_peer(Word entry, bool read_point) {
    std::mt19937 rng(0x16d140);
    const auto c = fixture(rng, entry, 4);
    const Word sphere = entry == 0x16cf00 ? rows + 88 + 60 : object + 64;
    const Word trigger = (read_point ? center : sphere) + (entry == 0x16cf00 ? 8 : 0);
    const Word victim = read_point ? sphere : center;
    Rebind left(c.memory, trigger, victim), right(c.memory, trigger, victim);
    const auto& [reference, candidate, unused] = owner(entry);
    const auto a = execute(left, c, false, candidate, reference);
    const auto b = execute(right, c, true, candidate, reference);
    return left.detached && right.detached && a.fault.empty() && match(entry, 4, a, left, b, right);
}

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    const unsigned cases = std::stoul(argv[1]);
    set_mode(argv[2], "HALO2_VERIFY_SPHERE_PROBES");
    std::mt19937 random(0x16d2a0);
    for (const auto entry : entries) {
        const unsigned rebinds = entry == 0x16d2a0 ? 0 : 2;
        if (rebinds && (!replace_peer(entry, true) || !replace_peer(entry, false))) return 1;
        const auto& [reference, candidate, expected] = owner(entry);
        observed.clear();
        TotalsByKind t;
        for (unsigned n = 0; n < cases; ++n) {
            auto c = fixture(random, entry, n);
            if (!check(entry, n, c, t, reference, candidate, 24)) return 1;
        }
        if (!t.read_faults || !t.write_faults || !t.observer_faults || !t.child_faults)
            throw std::logic_error("Missing sphere fault checks");
        if (!census_mode && (observed != expected || t.instruction_fallbacks != 24)) {
            for (Word pc : expected)
                if (!observed.contains(pc)) std::fprintf(stderr, "Missing %x in %x\n", pc, entry);
            return 1;
        }
        std::printf(R"({"entry":"%x","compared":%llu,"faults":%llu,"ordered_accesses":%u,)"
                    R"("stores":%llu,"children":%llu,"read_faults":%u,"write_faults":%u,)"
                    R"("observer_faults":%u,"child_faults":%u,"direct_pages":%u,"views":%u,)"
                    R"("instruction_fallbacks":%u,"resume_sites":%zu,"sites":%zu,"rebinds":%u})" "\n",
                    entry, (unsigned long long)t.total.compared, (unsigned long long)t.total.faults,
                    t.ordered_accesses, (unsigned long long)t.total.stores, (unsigned long long)t.total.children,
                    t.read_faults, t.write_faults, t.observer_faults, t.child_faults, t.fast_pages, t.views,
                    t.instruction_fallbacks, t.resumed.size(), observed.size(), rebinds);
    }
}
#endif
