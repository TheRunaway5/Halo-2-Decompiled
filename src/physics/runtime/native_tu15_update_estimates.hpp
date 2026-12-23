#pragma once
#include "physics/runtime/native_tu15_update_common.hpp"

namespace halo2::native_update_common::actions {
// Reciprocal-square-root results belong to the external service. In
// verification mode feed this execution's results to the replay, without
// invoking the host service twice or replacing its implementation.
template<std::size_t Size>
struct Estimates {
    struct Copy { Word pc, input, value, mxcsr; std::uint16_t exceptions; };
    std::array<Copy, Size> values;
    unsigned recorded{}, consumed{};
    Word replay(Word pc, Word input) {
        if (consumed == recorded || values[consumed].pc != pc || values[consumed].input != input)
            throw std::logic_error("TU1.5 reciprocal-square-root estimate replay differs");
        const auto &value = values[consumed++];
        _mm_setcsr(value.mxcsr);
        physics_contact_runtime_detail::source_load_x87_exception_flags(value.exceptions);
        return value.value;
    }
    template<Word Entry, class State, class Service>
    void invoke(moves::Frame<State> &frame, Service &service, Word pc, unsigned dest) {
        frame.position(pc);
        auto &s = frame.s;
        const Word input = fp::u(_mm_cvtss_f32(s.xmm[0]));
        const Word result = service(s, input);
        if (frame.trace) {
            if (recorded == Size) throw std::logic_error("Extra TU1.5 reciprocal-square-root estimate");
            values[recorded++] = {pc, input, result, _mm_getcsr(),
                physics_contact_runtime_detail::source_x87_exception_flags()};
        }
        s.xmm[dest] = _mm_move_ss(s.xmm[dest], _mm_castsi128_ps(_mm_cvtsi32_si128(fp::si(result))));
        if (!admitted<Entry>(s, frame.cursor)) throw moves::Resume{pc + 4};
    }
};
} // namespace halo2::native_update_common::actions
