#include "halo2/death_startup_runtime.hpp"
#include "halo2/detail/native_crt_image.hpp"
#include "gameplay/units/death_world_runtime_entries.hpp"
#include <stdexcept>

namespace halo2 {
void source_run_death_startup_bodies_1_1(
    SourcePhysicsContactMemory &, std::uint32_t, SourceUnitAnimationRuntimeAbi &,
    SourcePhysicsFactoryFloatingPoint, const SourceUnitAnimationRuntimeServices &,
    const SourcePhysicsContactRecordObserver &);

bool source_death_startup_owns_entry_1_1(std::uint32_t entry) {
  constexpr std::array crt_entries{0x32d117u,0x32b270u,0x32b675u,0x2d7952u,0x2d81a6u,
      0x3271b4u,0x3271d6u,0x32726au,0x32ec13u,0x32ec21u,0x326b74u,0x326bafu,
      0x32b322u,0x329047u,0x328f22u,0x328fbdu,0x328fc2u,0x328feeu,0x32e860u,0x32e8dbu,
      0x32b365u,0x32b3b7u,0x32a878u,0x32a92cu,0x32a92eu,0x32a93cu,0x32e6f8u,0x2d84d7u,
      0x338289u,0x328ef4u,0x328e97u,0x328201u,0x3281b5u,0x32b336u,0x32b388u,
      0x32824au,0x328247u,0x32c5deu,
      0x32cf51u,0x32de3bu,0x32c543u,0x32c4c2u,0x32cb88u,0x32cb47u,0x32cc28u,0x32cafeu,
      0x32cfd5u,0x32cfd8u,0x32ded6u,0x32ded9u,0x32c5b7u,0x32c5bau,0x32cc1cu,0x32cc1fu,
      0x2d8af0u,0x2d837au,0x2d817eu,0x2d81d4u,0x32b67eu,0x32b687u,
      0x32c8bcu,0x32cc4au,0x32cd1du,0x32cd23u,0x32cdbdu,0x32cdc6u,0x2d876eu,0x32ef16u,0x32cab8u,
      0x32dd1eu,0x32dd90u,0x32de14u,0x32de17u,0x2d8b90u,0x32e8e4u,0x32eb7au,0x32ebbfu,
      0x326d7du,0x32da9cu,0x32f977u,0x32fa5du,0x330237u};
  return death_world_runtime_entries::contains(death_world_runtime_entries::startup, entry) ||
      death_world_runtime_entries::contains(crt_entries, entry);
}

void source_run_death_startup_1_1(
    SourcePhysicsContactMemory &memory, std::uint32_t entry,
    SourceUnitAnimationRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourceDeathWorldSchedulerServices &services,
    const SourcePhysicsContactRecordObserver &observe) {
  if (!source_death_startup_owns_entry_1_1(entry))
    throw std::runtime_error("Required original death startup entry unavailable");
  auto native = services.runtime;
  native.timestamp_counter = services.timestamp_counter;
  native.required_owner = [&](auto &m, const auto &call, auto &state, const auto &o) {
    const bool retained_startup_open = call.target == 0x2d8b90u && call.instruction &&
        (call.instruction != 0x32ea9au || call.tail);
    if (source_death_startup_owns_entry_1_1(call.target) && !retained_startup_open)
      source_run_death_startup_bodies_1_1(m, call.target, state,
          state.floating_point.value_or(fp), native, o);
    else if (!native_crt_image::mappack11_table_heap_call(call.instruction, call.target) &&
             source_death_object_phases_owns_entry_1_1(call.target)) {
      auto joined = services;
      joined.runtime = native;
      source_run_death_object_phases_1_1(m, call.target, state,
          state.floating_point.value_or(fp), joined, o);
    } else {
      if (!services.runtime.required_owner)
        throw std::runtime_error("Required original death startup resource owner unavailable");
      services.runtime.required_owner(m, call, state, o);
    }
  };
  native.required_owner(memory, {0, entry, false}, abi, observe);
}
} // namespace halo2
