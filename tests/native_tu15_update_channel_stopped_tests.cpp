#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_channel_stopped.hpp"
using namespace update_service_harness;

namespace {
#include "channel_stopped.inc"

Word trace_target(Word, Word) { return 0; }
Case fixture(Word, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    const Word byte = n % 32 < 4 ? 0x41000fff : input + n % 15;
    c.abi.gp[0] = byte - 0x11;
    c.memory.put(byte, n / 2, 1);
    c.memory.put(byte + 1, n < 512 ? n % 2 : rng(), 1);
    if (n % 32 < 2) c.memory.drop(byte);
    if (n % 32 == 2) c.memory.drop(byte + 1);
    if (n % 32 == 3) c.memory.drop(c.abi.gp[4]);
    return c;
}
} // namespace
int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    check(0xe8d50, owner_e8d50::original::run_e8d50, owner_e8d50::candidate::run_e8d50,
          run.cases, run.reference, fixture, trace_target, 256);
    return report(0, run.reference) ? 0 : 1;
}
