#pragma once

#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_tu15_impact_presentation_queries {
namespace detail {

enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };

template<class State>
class Query {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::xmm) &xmm_ = state_.xmm;
    decltype(State::flags) &flags_ = state_.flags;
    static constexpr std::uint32_t none = 0xffffffffu;

    void mark(std::uint32_t pc) {
        if (state_.services.instruction) state_.services.instruction(pc);
    }
    std::uint32_t read(std::uint32_t address, unsigned bytes = 4) {
        return physics_step_detail::r(state_.memory, address, bytes);
    }
    __m128 scalar(std::uint32_t address) {
        return _mm_set_ss(physics_step_detail::f(read(address)));
    }
    void push(std::uint32_t pc, std::uint32_t value) {
        mark(pc);
        native_two_bone_solve::push_word(state_, pc, value);
    }
    static __m128 add(__m128 destination, __m128 source) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        asm volatile("addss %1,%0" : "+x"(destination) : "x"(source));
        return destination;
#else
        return _mm_add_ss(destination, source);
#endif
    }

    void enter_proximity() {
        push(0x1755b0u, gp_[ebx]);
        mark(0x1755b1u); gp_[ebx] = read(0x4f54f0u);
        push(0x1755b7u, gp_[ebp]);
        push(0x1755b8u, gp_[esi]);
        mark(0x1755b9u); xmm_[3] = xmm_[0];
        mark(0x1755bcu); gp_[edx] = flags_.logic(none, 4);
        mark(0x1755bfu); xmm_[3] = native_tu15_leaves::ordered_mul_ss(xmm_[3], xmm_[0]);
        mark(0x1755c3u); gp_[ecx] = flags_.logic(0, 4);
        mark(0x1755c5u); gp_[esi] = gp_[ebx] + 0xcu;
    }

    void first_local_view() {
        do {
            mark(0x1755c8u); flags_.minus(read(gp_[esi]), none, 4);
            mark(0x1755cbu);
            if (!flags_.zf) {
                mark(0x1755d8u); gp_[edx] = gp_[ecx];
                return;
            }
            mark(0x1755cdu); gp_[ecx] = flags_.increment(gp_[ecx], 4, false);
            mark(0x1755ceu); gp_[esi] = flags_.plus(gp_[esi], 4u, 4);
            mark(0x1755d1u); flags_.minus(gp_[ecx], 4, 4);
            mark(0x1755d4u);
        } while (flags_.sf != flags_.of);
        mark(0x1755d6u);
    }

    void select_camera() {
        mark(0x1755f0u); gp_[ecx] = flags_.logic(0, 4);
        mark(0x1755f2u); flags_.minus(gp_[edx], none, 4);
        mark(0x1755f5u);
        if (flags_.zf) return;
        mark(0x1755f7u); flags_.minus(state_.reg(ebp, 2, 0), 0xffffu, 2);
        mark(0x1755fbu);
        if (flags_.zf) return;
        mark(0x1755fdu); gp_[ecx] = gp_[edx];
        mark(0x1755ffu); gp_[ecx] = flags_.product(gp_[ecx], 0x358u);
        mark(0x175605u); gp_[ecx] = flags_.plus(gp_[ecx], 0x4f655cu, 4);
    }

    bool camera_in_range() {
        using native_tu15_leaves::ordered_mul_ss;
        mark(0x17560bu); flags_.minus(gp_[eax], 1, 4);
        mark(0x17560eu); xmm_[2] = scalar(gp_[ecx] + 8u);
        mark(0x175613u); xmm_[2] = _mm_sub_ss(xmm_[2], scalar(gp_[edi] + 8u));
        mark(0x175618u); xmm_[0] = scalar(gp_[ecx]);
        mark(0x17561cu); xmm_[0] = _mm_sub_ss(xmm_[0], scalar(gp_[edi]));
        mark(0x175620u); xmm_[1] = scalar(gp_[ecx] + 4u);
        mark(0x175625u); xmm_[1] = _mm_sub_ss(xmm_[1], scalar(gp_[edi] + 4u));
        mark(0x17562au); xmm_[4] = xmm_[2];
        mark(0x17562du); xmm_[4] = ordered_mul_ss(xmm_[4], xmm_[2]);
        mark(0x175631u); xmm_[0] = ordered_mul_ss(xmm_[0], xmm_[0]);
        mark(0x175635u); xmm_[2] = xmm_[1];
        mark(0x175638u); xmm_[0] = add(xmm_[0], xmm_[4]);
        mark(0x17563cu); xmm_[2] = ordered_mul_ss(xmm_[2], xmm_[1]);
        mark(0x175640u); xmm_[0] = add(xmm_[0], xmm_[2]);
        mark(0x175644u);
        if (flags_.zf) {
            mark(0x175646u); xmm_[1] = scalar(gp_[ecx] + 0x50u);
            mark(0x17564bu); xmm_[2] = xmm_[1];
            mark(0x17564eu); xmm_[2] = ordered_mul_ss(xmm_[2], xmm_[1]);
            mark(0x175652u); xmm_[2] = ordered_mul_ss(xmm_[2], xmm_[0]);
            mark(0x175656u); xmm_[0] = xmm_[2];
        }
        mark(0x175659u); flags_.scalar_compare(xmm_[3], xmm_[0], false);
        mark(0x17565cu);
        return !flags_.cf && !flags_.zf;
    }

    void scan_next_view() {
        mark(0x17565eu); gp_[esi] = flags_.logic(none, 4);
        mark(0x175661u); flags_.minus(gp_[edx], none, 4);
        mark(0x175664u);
        if (flags_.zf) {
            mark(0x175666u); gp_[ecx] = flags_.logic(0, 4);
            mark(0x175668u);
        } else {
            mark(0x17566au); gp_[ecx] = gp_[edx] + 1u;
        }
        mark(0x17566du); flags_.minus(gp_[ecx], 4, 4);
        mark(0x175670u);
        if (flags_.sf == flags_.of) return;

        mark(0x175672u); gp_[edx] = gp_[ebx] + 0xcu + gp_[ecx] * 4u;
        do {
            mark(0x175676u); flags_.minus(read(gp_[edx]), none, 4);
            mark(0x175679u);
            if (!flags_.zf) {
                mark(0x175686u); gp_[esi] = gp_[ecx];
                return;
            }
            mark(0x17567bu); gp_[ecx] = flags_.increment(gp_[ecx], 4, false);
            mark(0x17567cu); gp_[edx] = flags_.plus(gp_[edx], 4u, 4);
            mark(0x17567fu); flags_.minus(gp_[ecx], 4, 4);
            mark(0x175682u);
        } while (flags_.sf != flags_.of);
        mark(0x175684u);
    }

    void return_proximity(bool near) {
        if (near) {
            mark(0x175699u); gp_[esi] = state_.pop();
            mark(0x17569au); gp_[ebp] = state_.pop();
            mark(0x17569bu); state_.set(eax, 1, 1, 0);
            mark(0x17569du); gp_[ebx] = state_.pop();
            mark(0x17569eu); state_.pop();
        } else {
            mark(0x175693u); gp_[esi] = state_.pop();
            mark(0x175694u); gp_[ebp] = state_.pop();
            mark(0x175695u); state_.set(eax, flags_.logic(0, 1), 1, 0);
            mark(0x175697u); gp_[ebx] = state_.pop();
            mark(0x175698u); state_.pop();
        }
    }

public:
    explicit Query(State &state) : state_(state) {}

    void proximity() {
        enter_proximity();
        first_local_view();
        mark(0x1755dau); flags_.minus(gp_[edx], none, 4);
        mark(0x1755ddu);
        if (!flags_.zf) {
            mark(0x1755e3u); state_.set(ebp, read(0x474c24u, 2), 2, 0);
            mark(0x1755eau);
            do {
                select_camera();
                if (camera_in_range()) {
                    return_proximity(true);
                    return;
                }
                scan_next_view();
                mark(0x175688u); flags_.minus(gp_[esi], none, 4);
                mark(0x17568bu); gp_[edx] = gp_[esi];
                mark(0x17568du);
            } while (!flags_.zf);
        }
        return_proximity(false);
    }

    void radius() {
        mark(0x18b160u); flags_.minus(gp_[eax], 20, 4);
        mark(0x18b163u); xmm_[0] = scalar(0x46a110u);
        mark(0x18b16bu);
        std::uint32_t resume = 0x18b19eu;
        if (flags_.cf || flags_.zf) {
            mark(0x18b16du); gp_[eax] = read(0x18b1b4u + gp_[eax], 1);
            mark(0x18b174u);
            switch (const auto site = read(0x18b1a0u + gp_[eax] * 4u)) {
            case 0x18b17bu: mark(site); xmm_[0] = scalar(0x46a1a8u); resume = 0x18b183u; break;
            case 0x18b184u: mark(site); xmm_[0] = scalar(0x46a108u); resume = 0x18b18cu; break;
            case 0x18b18du: mark(site); xmm_[0] = scalar(0x46a1a4u); resume = 0x18b195u; break;
            case 0x18b196u: mark(site); xmm_[0] = scalar(0x46a118u); break;
            case 0x18b19eu: break;
            default: throw std::runtime_error("Required TU1.5 environment dispatch target unavailable");
            }
        }
        mark(resume); state_.pop();
    }
};

} // namespace detail

template<class State>
void proximity(State &state) { detail::Query<State>{state}.proximity(); }

template<class State>
void radius(State &state) { detail::Query<State>{state}.radius(); }

} // namespace halo2::native_tu15_impact_presentation_queries
