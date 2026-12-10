#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_cache_signature_initialization_tu15 {

// 21B4E0 records the source map path and begins a signature only for a path
// selected by the original path table provider.
template<class State, class Dispatch>
class SignatureInitialization {
public:
    SignatureInitialization(State &state, Dispatch &dispatch) : state_(state), dispatch_(dispatch) {}

    void run() {
        push(0x21b4e0u, 0x104u);
        push(0x21b4e5u, gp()[esi]);
        push(0x21b4e6u, map_name);
        store(0x21b4ebu, signature_failed, 0);
        call(0x21b4f2u, 0x32a4e0u, 0x21b4f7u);
        continue_after_copy();
    }

    void continue_after_copy() {
        mark(0x21b4f7u);
        gp()[esp] = flags().plus(gp()[esp], 12, 4);
        push(0x21b4fau, gp()[esi]);
        store(0x21b4fbu, map_name + 0x103u, 0);
        call(0x21b502u, 0x21b7b0u, 0x21b507u);
        continue_after_path_lookup();
    }

    void continue_after_path_lookup() {
        mark(0x21b507u);
        flags().logic(gp()[eax] & 0xffu, 1);
        store(0x21b509u, uses_signature, gp()[eax], 1);
        mark(0x21b50eu);
        if (flags().zf) {
            publish_initialized();
            return;
        }

        push(0x21b510u, 4);
        call(0x21b512u, 0x2e07e5u, 0x21b517u);
        continue_after_signature_begin();
    }

    void continue_after_signature_begin() {
        mark(0x21b517u);
        flags().minus(gp()[eax], 0xffffffffu, 4);
        store(0x21b51au, signature_handle, gp()[eax], 4);
        mark(0x21b51fu);
        if (!flags().zf) {
            publish_initialized();
            return;
        }

        mark(0x21b521u);
        state_.set(eax, 1, 1, 0);
        store(0x21b523u, signature_failed, gp()[eax], 1);
        store(0x21b528u, initialized, gp()[eax], 1);
        finish(0x21b52du);
    }

private:
    using Word = std::uint32_t;
    enum Register : unsigned { eax = 0, esp = 4, esi = 6 };
    static constexpr Word map_name = 0x47c610u;
    static constexpr Word signature_handle = 0x47c728u;
    static constexpr Word uses_signature = 0x47c72cu;
    static constexpr Word initialized = 0x47c72du;
    static constexpr Word signature_failed = 0x47c72eu;
    State &state_;
    Dispatch &dispatch_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    void mark(Word site) { state_.instruction_literal(site); }

    void store(Word site, Word address, Word value, unsigned width = 1) {
        mark(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, width, value);
    }

    void push(Word site, Word value) {
        mark(site);
        state_.push(site, value);
    }

    void call(Word site, Word target, Word resume) {
        push(site, resume);
        dispatch_(state_, target, site);
    }

    void finish(Word site) {
        mark(site);
        state_.pop();
    }

    void publish_initialized() {
        store(0x21b52eu, initialized, 1);
        finish(0x21b535u);
    }
};

} // namespace halo2::native_campaign_cache_signature_initialization_tu15
