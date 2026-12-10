#include "halo2/native_campaign_checkpoint_signing_heap_tu15.hpp"

#include "campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "campaign/native_campaign_cache_signature_lifecycle_tu15.hpp"
#include "halo2/detail/physics_scalar_memory.hpp"
#include "halo2/physics_platform_call.hpp"
#include "halo2/source_heap_growth_tu15.hpp"
#include "halo2/source_process_heap_platform.hpp"
#include "halo2/source_runtime_image.hpp"
#include "halo2/source_scene_device_constructor_tu15.hpp"

#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace {
using namespace halo2;
using physics_step_detail::r;
using physics_step_detail::w;
using Frame = native_campaign_ai_behavior_score_detail::Frame;
using Word = std::uint32_t;
using Json = nlohmann::json;

constexpr Word stack_bank = 0x1000000u;
constexpr Word stack = stack_bank + 0xf000u;
constexpr Word tls = stack_bank + 0x4000u;
constexpr Word heap_base = 0x9000000u;
constexpr Word original_join = 0x3000000u;
constexpr auto image = SourcePhysicsContactImage::TitleUpdate15;
constexpr SourcePhysicsFactoryFloatingPoint controls{0x027fu, 0x1f80u};

void require(bool condition, const char *message) {
    if (!condition) throw std::runtime_error(message);
}

void put(SourcePhysicsContactMemory &memory, Word address, Word value) {
    w(memory, {}, 0, address, 4u, value);
}

SourcePhysicsWorldRuntimeAbi caller() {
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = {0x9a03452au, 0x2ae8c031u, 0xe0302213u, 0x305ec0aau, stack,
        0xda0234abu, 0x60584cd3u, 0x7a504a0du};
    abi.eflags = 0x202u;
    abi.fs_base = tls;
    abi.floating_point = controls;
    return abi;
}

struct Fixture {
    SourceRuntimeMemory memory;
    SourceRuntimeHostVirtualMemory virtual_memory;
    PhysicsPlatformLocks locks;
    PhysicsPlatformLockServices no_contention;
    SourcePhysicsWorldRuntimeServices backend, routed;
    NativeRuntimeAddress owner;
    unsigned reached = 0;

    explicit Fixture(const std::filesystem::path &xbe)
        : memory(load_source_runtime_image(xbe, image)), virtual_memory(memory, 0x08000000u),
          no_contention{[] { return 1u; }, [](auto) { throw std::runtime_error("unexpected heap contention"); },
              [](auto) { throw std::runtime_error("unexpected heap wake"); }} {
        memory.mount(stack_bank, std::vector<std::byte>(0x10000), SourceRuntimeMemory::Access::ReadWrite, "test stack and TLS");
        memory.mount(heap_base, std::vector<std::byte>(0x10000), SourceRuntimeMemory::Access::ReadWrite, "test process heap");
        put(memory, tls, UINT32_MAX);
        put(memory, tls + 0x20u, stack_bank + 0x4000u);
        put(memory, 0x48c920u, 0u);
        const Word parameters = stack_bank + 0x5000u;
        put(memory, parameters, 0x30u);
        put(memory, parameters + 0x1cu, 0x10000u);
        put(memory, parameters + 0x20u, 0x10000u);
        put(memory, parameters + 0x24u, 0x2dd524u);
        put(memory, stack, original_join);
        const Word args[]{1u, heap_base, 0x10000u, 0x10000u, 0u, parameters};
        for (unsigned i = 0; i < std::size(args); ++i) put(memory, stack + 4u + i * 4u, args[i]);
        auto abi = caller();
        SourcePhysicsContactRuntimeServices constructor;
        constructor.required_owner = [](auto &, const auto &call, auto &, const auto &) {
            throw std::runtime_error("Unexpected source heap constructor child " + std::to_string(call.instruction) +
                " -> " + std::to_string(call.target));
        };
        source_run_process_heap_with_native_platform(memory, 0x2da83au, abi, image, controls, constructor, virtual_memory, locks,
            no_contention);
        require(abi.gp[0] == heap_base && abi.gp[4] == stack + 28u, "source-backed heap constructor differed");
        put(memory, 0x56ee28u, abi.gp[0]);
        owner = memory.native_address(abi.gp[0], 0x1000u);

        // Use the same existing source-backed allocation and release bodies
        // as the live process, with the real retained memory and lock owner.
        auto services = std::make_shared<SourcePhysicsWorldRuntimeServices>();
        services->required_owner = [this, weak = std::weak_ptr(services)](auto &bank, const auto &call, auto &next, const auto &observe) {
            if (source_try_native_physics_lock_call(bank, call, next, image, locks, no_contention)) return;
            if (auto current = weak.lock()) {
                if (source_heap_growth_tu15_owns_entry(call.target)) {
                    source_run_heap_growth_tu15(bank, call.target, next, controls, *current, observe);
                    return;
                }
                if ((call.instruction == 0x2dee90u && call.target == 0x32a6e4u) ||
                    (call.instruction == 0x2df05fu && call.target == 0x32a71fu)) {
                    source_run_physics_world_with_native_platform(bank, call.target - 0x3b70u, next, image, controls,
                        *current, locks, no_contention, observe);
                    return;
                }
            }
            throw std::runtime_error("unexpected source heap child " + std::to_string(call.instruction) +
                " -> " + std::to_string(call.target));
        };
        backend.required_owner = [this, services](auto &bank, const auto &call, auto &next, const auto &observe) {
            ++reached;
            if (call.target == 0x2de70eu)
                source_run_physics_world_with_native_platform(bank, 0x2dac5eu, next, image, controls, *services, locks,
                    no_contention, observe);
            else if (call.target == 0x2dee89u)
                source_run_scene_device_constructor_tu15(bank, call.target, next, controls, *services, observe);
            else
                throw std::runtime_error("different terminal process heap owner");
        };
        routed.required_owner = [this](auto &bank, const auto &call, auto &next, const auto &observe) {
            require(native_campaign_checkpoint_signing_heap_tu15(memory, owner, bank, call, next, backend, observe),
                "original signing heap did not admit its observed call");
        };
    }

    Word tagged(bool allocate, Word argument) {
        auto abi = caller();
        put(memory, stack, original_join);
        put(memory, stack + 4u, argument);
        put(memory, stack + 8u, 0x24830000u);
        physics_step_detail::FpScope fp(controls);
        const SourcePhysicsContactRecordObserver quiet;
        Frame frame(memory, quiet, routed, image);
        frame.load(abi);
        auto dispatch = [](Frame &state, Word target, Word site) { state.required(site, target, false); };
        native_campaign_cache_signature_lifecycle_tu15::SignatureLifecycle lifecycle(frame, dispatch);
        if (allocate) lifecycle.allocate_tagged();
        else lifecycle.free_tagged();
        const auto result = frame.save();
        require(result.gp[4] == stack + 12u, "tagged signing heap did not return its whole frame");
        for (auto index : {3u, 5u, 6u, 7u})
            require(result.gp[index] == abi.gp[index], "tagged signing heap changed a nonvolatile register");
        return result.gp[0];
    }

    void check_block(Word address, const Json &expected) {
        const auto header = address - 0x10u;
        const auto segment_id = r(memory, header + 4u, 1u);
        const auto segment = r(memory, heap_base + 0x60u + segment_id * 4u, 4u);
        require(r(memory, header, 2u) == expected.at("header_units") &&
            r(memory, header + 5u, 1u) == expected.at("busy_flags") &&
            r(memory, header + 6u, 1u) == expected.at("unused") && segment_id == expected.at("segment") &&
            segment - heap_base == expected.at("segment_relative_offset"),
            "signing allocation disagreed with the original block and segment metadata");
    }

    void negative_frames(Word live, Word freed) {
        const auto reject = [&](auto fault) {
            const auto saved = reached;
            bool refused = false;
            try { fault(); }
            catch (const std::exception &) { refused = true; }
            require(refused && saved == reached, "invalid signing frame reached the process heap");
        };
        const auto prepare = [&](Word continuation, Word base, Word flags, Word argument) {
            put(memory, stack, continuation);
            put(memory, stack + 4u, base);
            put(memory, stack + 8u, flags);
            put(memory, stack + 12u, argument);
            return caller();
        };
        const auto submit = [&](const SourcePhysicsContactRuntimeCall &call, auto &abi) {
            return native_campaign_checkpoint_signing_heap_tu15(memory, owner, memory, call, abi, backend);
        };
        const SourcePhysicsContactRuntimeCall alloc{0x2db434u, 0x2de70eu, false};
        const SourcePhysicsContactRuntimeCall free{0x2db448u, 0x2dee89u, false};
        auto abi = prepare(0x2db439u, heap_base, 0u, 0x7cu);
        require(!submit({0x3323b1u, 0x2de70eu, false}, abi), "ordinary heap call was intercepted");
        reject([&] { auto changed = prepare(0x2db439u, heap_base, 0u, 0x7bu); submit(alloc, changed); });
        reject([&] { auto changed = prepare(0x2db439u, heap_base, 1u, 0x7cu); submit(alloc, changed); });
        reject([&] { auto changed = prepare(0x2db435u, heap_base, 0u, 0x7cu); submit(alloc, changed); });
        reject([&] { auto changed = prepare(0x2db439u, heap_base + 4u, 0u, 0x7cu); submit(alloc, changed); });
        reject([&] { auto changed = prepare(0x2db439u, heap_base, 0u, 0x7cu); submit({alloc.instruction, alloc.target, true}, changed); });
        reject([&] { auto changed = prepare(0x2db44du, heap_base, 0u, freed); submit(free, changed); });
        reject([&] { auto changed = prepare(0x2db44du, heap_base, 0u, live + 1u); submit(free, changed); });
        reject([&] {
            auto changed = prepare(0x2db439u, heap_base, 0u, 0x7cu);
            SourceRuntimeMemory different;
            native_campaign_checkpoint_signing_heap_tu15(memory, owner, different, alloc, changed, backend);
        });
    }
};
} // namespace

int main(int argc, char **argv) try {
    require(argc == 3, "supply the local original and the test's portable metadata");
    std::ifstream stream(argv[2]);
    const auto metadata = Json::parse(stream);
    Fixture fixture(argv[1]);
    const auto first = fixture.tagged(true, 0x7cu);
    const auto second = fixture.tagged(true, 0x7cu);
    require(first == metadata.at("first") && second == metadata.at("second") && first != second,
        "source-backed heap allocation addresses differ from the matching original constructor");
    fixture.check_block(first, metadata.at("first_metadata"));
    fixture.check_block(second, metadata.at("second_metadata"));
    const auto payload = std::vector<std::byte>(0x7cu, std::byte{0x4e});
    fixture.memory.write(second, payload);
    require(fixture.tagged(false, first) == 0u, "first signing heap block did not retire");
    fixture.negative_frames(second, first);
    require(fixture.tagged(true, 0x7cu) == first, "real process heap did not reuse the released block");
    require(std::ranges::equal(fixture.memory.view(second, payload.size()), payload), "one signature modified its live neighbor");
    require(fixture.tagged(false, second) == 0u && fixture.tagged(false, first) == 0u && fixture.reached == 6u,
        "signing process heap did not retire both live contexts");
    std::cout << "6 original signing allocation/release frames, 8 rejected frames, retained source heap reuse\n";
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
