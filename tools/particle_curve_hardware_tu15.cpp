// Host side of validate_native_particle_curve_tu15.py. This fixture must
// complete every sample through both the typed 250004 and flock paths.
#include "native_tu15_particle_curve_fixture.hpp"
#include "rendering/effects/native_tu15_particle_swarm_step_flocking.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <vector>

namespace {
using namespace halo2;
namespace sample = native_particle_curve;
using particle_curve_fixture::Abi;
using sample::State;
using sample::Word;
using Addresses = std::array<Word, 11>;
static_assert(std::endian::native == std::endian::little);

template <class T> void read_one(T &v) {
    if (fread(&v, sizeof(v), 1, stdin) != 1)
        std::abort();
}
template <class T> void output(const T &v) {
    if (fwrite(&v, sizeof(v), 1, stdout) != 1)
        std::abort();
}
} // namespace

int main(int argc, char **argv) {
    const bool flock = argc == 2 && std::string_view(argv[1]) == "--flock";
    if (argc != 1 && !flock) return 1;
    Word runs;
    Addresses targets;
    read_one(runs);
    read_one(targets);
    if (!runs || runs > 4096)
        return 1;
    for (Word run = 0; run < runs; ++run) {
        constexpr Word data = 0x1020000, stack = 0x1060000;
        std::array<std::byte, 1024> context;
        std::array<std::byte, 256> frame;
        Abi a{};
        Word cw, mxcsr;
        read_one(a.gp);
        read_one(a.xmm);
        read_one(a.eflags);
        read_one(cw);
        read_one(mxcsr);
        read_one(context);
        read_one(frame);
        a.floating_point = SourcePhysicsFactoryFloatingPoint{std::uint16_t(cw), mxcsr};
        SourceRuntimeMemory memory;
        constexpr auto rw = SourceRuntimeMemory::Access::ReadWrite;
        memory.mount(data, {context.begin(), context.end()}, rw, "properties");
        memory.mount(stack, {frame.begin(), frame.end()}, rw, "stack");
        memory.mount(sample::function::one_address, std::vector<std::byte>(4), rw, "unit");
        memory.mount(sample::function::jump_table, std::vector<std::byte>(44), rw, "jump table");
        constexpr Word one = 0x3f800000;
        memory.write(sample::function::one_address, std::as_bytes(std::span(&one, 1)));
        memory.write(sample::function::jump_table, std::as_bytes(std::span(targets)));
        Word pc = 0;
        particle_curve_fixture::Environment env(pc);
        auto &services = env.services;
        SourcePhysicsContactRecordObserver observer;
        State s(memory, observer, services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(a);
        SourceRuntimeWriteSerial serial(memory, SourceRuntimeWriteSerial::Visibility::CallBoundary);
        const sample::Owner owner{memory,
                                  serial,
                                  &a,
                                  pc,
                                  stack,
                                  stack + 256,
                                  [](const void *, Word, std::size_t) noexcept {return true; }};
        sample::Scope scope(owner, services);
        auto dispatch = [](State &, Word, Word) { std::abort(); };
        if (flock) {
            // Hardware starts at property entry. Execute its caller's CALL
            // as well, writing the very same return address already in the
            // i386 input. Count this extra store separately in the verifier.
            if (a.gp[4] - stack > frame.size() - sizeof(Word)) return 1;
            Word next;
            std::memcpy(&next, frame.data() + (a.gp[4] - stack), sizeof(next));
            auto unused = [](State &) { std::abort(); };
            native_particle_swarm_step_flocking_detail::Adapter caller(
                s, &pc, static_cast<native_object_tick_detail::Trace<State> *>(nullptr),
                dispatch, unused, unused, unused, unused);
            caller.load();
            caller.gp[4] += 4;
            caller.call_24ffe0(next - 5, next, 0x24ffe0u);
        } else {
            native_particle_property_detail::Adapter<State, decltype(dispatch)> parent(s, &pc, nullptr, dispatch);
            parent.load();
            parent.run();
        }
        const Abi result = s.save();
        output(result.gp);
        output(result.xmm);
        output(result.eflags);
        output(Word(result.floating_point->x87_control_word));
        output(result.floating_point->mxcsr);
        output(Word(result.x87_status));
        output(Word(result.x87_depth));
        output(Word(serial.load()));
        output(pc);
        memory.read(data, context);
        memory.read(stack, frame);
        output(context);
        output(frame);
    }
    return std::ferror(stdout) || std::fgetc(stdin) != EOF;
}
