#pragma once
#include "rendering/effects/native_tu15_particle_curve_kernel.hpp"
#include <array>
#include <stdexcept>
#include <thread>

namespace halo2::particle_curve_fixture {
using Services = native_particle_curve::Services;
using Word = native_particle_curve::Word;
using Abi = SourcePhysicsWorldRuntimeAbi;

struct Required {
    const Services *services;
    void operator()(SourcePhysicsContactMemory &, const SourcePhysicsContactRuntimeCall &,
                    Abi &, const SourcePhysicsContactRecordObserver &) const {
        throw std::runtime_error("Unplanned particle property dispatch");
    }
    static bool matches(const Services::RequiredOwner &fn, const void *owner) noexcept {
        const auto *required = fn.target<Required>();
        return required && required->services == owner;
    }
};

struct Environment {
    Services services;
    std::array<Word, 3> sites{0x38846eu, 0x21f590u, 0x33b595u};
    bool tracing{};

    explicit Environment(Word &pc) {
        services.instruction = [&pc](Word site) { pc = site; };
        services.instruction_cursor = {&pc, &tracing, nullptr, sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true};
        services.required_owner = Required{&services};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          &services, &Required::matches};
    }
    Environment(const Environment &) = delete;
    Environment &operator=(const Environment &) = delete;
};
} // namespace halo2::particle_curve_fixture
