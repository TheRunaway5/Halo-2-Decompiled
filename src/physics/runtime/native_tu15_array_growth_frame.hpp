#pragma once

#include "physics/runtime/native_tu15_array_abi.hpp"
#include "physics/runtime/native_tu15_wake_world_frame.hpp"

namespace halo2::native_tu15_array_growth_frame {
using namespace native_tu15_wake_world_frame;

template<class ArrayFrame>
class CopyStorage final : public NativeTu15ArrayCopyStorage {
    ArrayFrame &frame_;

    void store(std::uint32_t pc, std::uint32_t address, std::uint32_t value, unsigned width) {
        w(frame_.state.memory, frame_.state.observe, frame_.site(pc), address, width, value);
        const auto step = std::uint32_t(copy_direction()) * width;
        frame_.gp[esi] += step;
        frame_.gp[edi] += step;
        --frame_.gp[ecx];
        frame_.at(pc);
    }

public:
    explicit CopyStorage(ArrayFrame &frame) : frame_(frame) {}

    std::uint32_t copy_word(std::uint32_t address) const override {
        return r(frame_.state.memory, address, 4);
    }
    std::uint8_t copy_byte(std::uint32_t address) const override {
        return std::uint8_t(r(frame_.state.memory, address, 1));
    }
    void copy_word(std::uint32_t address, std::uint32_t value) override {
        store(0x2e2e43u, address, value, 4);
    }
    void copy_byte(std::uint32_t address, std::uint8_t value) override {
        store(0x2e2e4au, address, value, 1);
    }
    std::int32_t copy_direction() const override {
        return (frame_.state.other_flags & 0x400u) ? -1 : 1;
    }
    void copy_words_complete(std::uint32_t) override {
        frame_.copy(0x2e2e45u, ecx, frame_.gp[eax]);
        frame_.at(0x2e2e47u);
        frame_.gp[ecx] = frame_.flags.logic(frame_.gp[ecx] & 3u, 4);
        frame_.at(0x2e2e4au);
    }
    void copy_complete() override {
        frame_.pop(0x2e2e4cu, edi);
        frame_.pop(0x2e2e4du, esi);
        frame_.ret(0x2e2e4eu);
        ++native_array_abi_detail::activity().copies;
    }
};

template<class ArrayFrame>
void copy_bytes(ArrayFrame &frame) {
    auto &g = frame.gp;
    g[ecx] = frame.read(0x2e2e30u, frame.sp + 12u);
    frame.push(0x2e2e34u, g[esi]);
    g[esi] = frame.read(0x2e2e35u, frame.sp + 12u);
    frame.copy(0x2e2e39u, eax, g[ecx]);
    frame.push(0x2e2e3bu, g[edi]);
    g[edi] = frame.read(0x2e2e3cu, frame.sp + 12u);
    frame.at(0x2e2e40u);
    g[ecx] = frame.flags.right(g[ecx], 2u, 4, false);
    frame.at(0x2e2e43u);

    CopyStorage storage(frame);
    native_tu15_copy_array_bytes(storage, g[edi], g[esi], g[eax]);
}

template<class State>
bool admitted(const State &state) {
    return state.image == SourcePhysicsContactImage::TitleUpdate15 &&
        !native_array_abi_detail::reference_mode();
}

template<class State>
bool copy(State &state, bool actual_pcs) {
    if (!admitted(state)) return false;
    Frame frame{state, nullptr, actual_pcs ? 0u : 0x3ad0u};
    copy_bytes(frame);
    return true;
}

template<class State, class Route>
bool grow(State &state, Route route, bool actual_pcs) {
    if (!admitted(state)) return false;
    Frame frame{state, route, actual_pcs ? 0u : 0x3ad0u};
    auto &g = frame.gp;
    auto &activity = native_array_abi_detail::activity();
    ++activity.growths;

    frame.push(0x2e3250u, g[ebx]);
    frame.push(0x2e3251u, g[ebp]);
    frame.push(0x2e3252u, g[esi]);
    g[esi] = frame.read(0x2e3253u, frame.sp + 16u);
    g[eax] = frame.read(0x2e3257u, g[esi] + 4u);
    frame.test(0x2e325au, g[eax]);
    frame.push(0x2e325cu, g[edi]);
    frame.copy(0x2e325du, ebp, g[eax] + g[eax]);
    frame.at(0x2e3260u);
    if (frame.flags.zf) frame.copy(0x2e3262u, ebp, 1u);

    g[ebx] = frame.read(0x2e3267u, frame.sp + 24u);
    g[ecx] = frame.read(0x2e326bu, 0x48c938u);
    g[eax] = frame.read(0x2e3271u, g[ecx]);
    frame.copy(0x2e3273u, edx, g[ebp]);
    frame.at(0x2e3275u);
    g[edx] = frame.flags.product(g[edx], g[ebx]);
    frame.push(0x2e3278u, 0x12u);
    frame.push(0x2e327au, g[edx]);
    const auto allocate = frame.read(0x2e327bu, g[eax] + 0x10u);
    state.push(frame.site(0x2e327bu), 0x2e327eu);
    ++activity.allocations;
    activity.last_owner = allocate;
    route(state, allocate, frame.site(0x2e327bu), false);

    g[ecx] = frame.read(0x2e327eu, g[esi]);
    frame.copy(0x2e3280u, edi, g[eax]);
    g[eax] = frame.read(0x2e3282u, g[esi] + 4u);
    frame.at(0x2e3285u);
    g[eax] = frame.flags.product(g[eax], g[ebx]);
    frame.push(0x2e3288u, g[eax]);
    frame.push(0x2e3289u, g[ecx]);
    frame.push(0x2e328au, g[edi]);
    frame.push(0x2e328bu, 0x2e3290u);
    copy_bytes(frame);

    g[eax] = frame.read(0x2e3290u, g[esi] + 8u);
    frame.at(0x2e3293u);
    g[esp] = frame.flags.plus(frame.sp, 12u, 4);
    frame.test(0x2e3296u, g[eax]);
    frame.at(0x2e3298u);
    if (!frame.flags.sf) {
        g[ecx] = frame.read(0x2e329au, 0x48c938u);
        g[edx] = frame.read(0x2e32a0u, g[ecx]);
        frame.at(0x2e32a2u);
        g[eax] = frame.flags.logic(g[eax] & 0x7fffffffu, 4);
        frame.at(0x2e32a7u);
        g[eax] = frame.flags.product(g[eax], g[ebx]);
        frame.push(0x2e32aau, 0x12u);
        frame.push(0x2e32acu, g[eax]);
        g[eax] = frame.read(0x2e32adu, g[esi]);
        frame.push(0x2e32afu, g[eax]);
        const auto release = frame.read(0x2e32b0u, g[edx] + 0x14u);
        state.push(frame.site(0x2e32b0u), 0x2e32b3u);
        ++activity.releases;
        activity.last_owner = release;
        route(state, release, frame.site(0x2e32b0u), false);
    }

    frame.write(0x2e32b3u, g[esi], g[edi]);
    frame.pop(0x2e32b5u, edi);
    frame.write(0x2e32b6u, g[esi] + 8u, g[ebp]);
    frame.pop(0x2e32b9u, esi);
    frame.pop(0x2e32bau, ebp);
    frame.pop(0x2e32bbu, ebx);
    frame.ret(0x2e32bcu);
    return true;
}
} // namespace halo2::native_tu15_array_growth_frame
