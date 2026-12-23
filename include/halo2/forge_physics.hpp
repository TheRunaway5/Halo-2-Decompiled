#pragma once
#include <cstddef>
#include <cstdint>
#include <array>

namespace halo2 {
class SourceRuntimeMemory;
class CollisionWorld;

// Per-live-world extension of the TU1.5 structure collision shape. All
// addresses are tokens owned by that world's private runtime memory.
class ForgePhysics {
public:
  struct Hit {
    std::uint16_t instance, plane, surface;
  };
  void install(SourceRuntimeMemory &, const CollisionWorld &);
  Hit hit(std::size_t triangle) const;
  // The physics owner is synchronous. Other subsystems must always see
  // the resident BSP tables, especially first-person geometry streaming.
  class Binding {
  public:
    Binding(const ForgePhysics &, SourceRuntimeMemory &);
    ~Binding();
    Binding(const Binding &) = delete;
    Binding &operator=(const Binding &) = delete;
  private:
    std::array<std::byte *, 3> fields_{};
    std::array<std::uint32_t, 3> saved_{};
  };
private:
  std::uint32_t instances_{}, definitions_{};
  std::uint32_t storage_{}, first_instance_{};
  std::size_t count_{};
};
} // namespace halo2
