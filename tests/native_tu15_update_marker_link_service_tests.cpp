#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_marker_link_service.hpp"

using namespace update_service_harness;
namespace {
template<auto Body>
decltype(auto) observe_link(WorldState &s) {
    SourceObjectAttachmentBindingTu15 observer(s.memory, [&](const auto &link) {
        auto hash = mix(link.parent, link.parent_marker);
        hash = mix(mix(hash, link.child), link.child_marker);
        log_call(mix(mix(hash, link.caller_return), s.gp[4]));
        if (policy % 32 == 30) throw std::runtime_error("Attachment listener interrupted");
    });
    return Body(s);
}
void action_child(WorldState &s, Word target) {
    Word bytes = target == 0xba7e0 ? 4 : target == 0xbb300 ? 8 :
                 target == 0xbad60 || target == 0xbb3e0 ? 12 : target == 0xb9460 ? 36 : 0;
    Child child(s, target, bytes);
    auto &g = s.gp;
    const auto k = child.k;
    if (target == 0xb9330 && k == 10) child.put(other + 4, 0);
    if (target == 0xbad60) {
        child.put(g[3], child.arg(1) ^ child.arg(2));
        if (k == 11 && child.ret == 0xbaf80) child.put(g[3] - 8, 0x7fc12345);
    }
    if (target == 0x144090) {
        if (k == 12) child.put(g[0], 0x3f800000);
        if (k == 13) child.put(g[0] + 4, 0x7f812345);
    }
    if (target == 0xbb200 && k == 14) child.put(g[6], 0);
    if (target == 0xbb3e0 && k == 15) child.put(child.sp + 344, 0x5a5a0000);
    if (target == 0xbb300 && k == 16) child.put(child.sp + 344, owner_id);
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "marker_link_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_baf10[]{0xbaf41, 0xbaf51, 0xbaf6e, 0xbaf80, 0xbaf9b, 0xbafb0, 0xbb1b7, 0xbb1d2, 0xbb1e5};
    if (pc == 0xbaf10 && n < std::size(sites_baf10)) return sites_baf10[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[0] = k == 4 || k == 16 || k % 5 == 3 ? 777 : k & 1 ? none : 0;
    m.put(sp + 12, other_id);
    m.put(0x46a0d0, 0x3f800000);
    m.put(other + 4, k == 18 ? 0 : 256);
    const Word base = sp - 328;
    for (Word i = 16; i < 216; i += 4) m.put(base + i, special_float(fp_rng));
    if (k == 17) m.drop(0x46a0d0);
    if (k == 19) m.denied_write = base + 84;
    if (k == 20) m.drop(other);
    if (k == 21) m.denied_write = base + 92;
    if (k == 22) m.denied_write = base + 68;
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0xbaf10, observe_link<owner_baf10::original::run_baf10>,
                observe_link<owner_baf10::candidate::run_baf10>, fixture, trace_target);
    return report(9, run.reference) ? 0 : 1;
}
