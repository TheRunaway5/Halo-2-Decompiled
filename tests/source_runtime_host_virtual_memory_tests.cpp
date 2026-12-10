#include "halo2/source_runtime_host_virtual_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>

namespace {
void check(bool value, const char *message) {
  if (!value) throw std::runtime_error(message);
}
template <class F> void fails(F &&f) {
  bool failed = false;
  try { f(); } catch (const std::exception &) { failed = true; }
  check(failed, "Unsupported resource or inaccessible backing must stop");
}
}
int main() {
  try {
    halo2::SourceRuntimeMemory memory;
    {
      halo2::SourceRuntimeHostVirtualMemory vm(memory);
      const auto reservation = vm.allocate({0, 0, 0x100000, 0x2000, 4});
      check(!reservation.status && reservation.bytes == 0x100000,
            "Actual host reservation");
      fails([&] { memory.view(reservation.base, 1); });
      const auto committed = vm.allocate({reservation.base, 0, 0x1000, 0x1000, 4});
      check(committed.base == reservation.base && committed.bytes == 0x1000,
            "Commit retains reservation identity");
      const auto native = memory.native_address(committed.base, committed.bytes);
      check(native.value > 0xffffffffull &&
                memory.source_address(native, committed.bytes) == committed.base,
            "Committed source pages require their complete native64 address");
      check(std::ranges::all_of(memory.view(committed.base, committed.bytes),
                [](auto b) { return b == std::byte{}; }),
            "Actual anonymous first-page initial bytes");
      memory.mutable_view(committed.base, 1)[0] = std::byte{0x73};
      vm.allocate({committed.base, 0, 0x2000, 0x1000, 4});
      check(memory.view(committed.base, 1)[0] == std::byte{0x73},
            "Mixed old/new commitment must retain source writes");
      fails([&] { memory.view(committed.base + 0x2000, 1); });
      fails([&] { vm.allocate({committed.base, 0, 0, 0x1000, 4}); });
      fails([&] { vm.allocate({committed.base, 0, 0x10, 0x1000, 4}); });
      fails([&] { vm.allocate({committed.base + 0xff000, 0, 0x2000, 0x1000, 4}); });
      fails([&] { vm.release(committed.base, 0, 0x8000); });
      fails([&] { vm.release(committed.base + 0x1000, 0xff000, 0x8000); });
      // The memory owner can deny a topology change while another native
      // consumer retains this reservation. Rejection must keep the actual
      // platform mapping too, so a later source page commit remains usable.
      const auto before_rejection = memory.checkpoint();
      const auto ownership_before_rejection = vm.ownership_checkpoint();
      bool denied = false;
      source_runtime_register_topology_guard(memory, &denied,
          [&](auto address, auto bytes) {
            if (address == reservation.base && bytes == reservation.bytes) {
              denied = true;
              throw std::runtime_error("retained native reservation borrower");
            }
          });
      fails([&] { vm.release(reservation.base, reservation.bytes, 0x8000); });
      source_runtime_unregister_topology_guard(memory, &denied);
      check(denied && memory.checkpoint() == before_rejection &&
                vm.ownership_checkpoint() == ownership_before_rejection &&
                memory.native_address(committed.base, committed.bytes) == native,
            "Denied release changed source/native bytes or reservation ownership");
      vm.allocate({reservation.base + 0x2000, 0, 0x1000, 0x1000, 4});
      memory.mutable_view(reservation.base + 0x2010, 1)[0] = std::byte{0x65};
      check(memory.view(reservation.base + 0x2010, 1)[0] == std::byte{0x65} &&
                memory.view(native, 1)[0] == std::byte{0x73},
            "Denied release retired a live native mapping or existing source writes");

      const auto middle = reservation.base + 0x1000;
      const auto middle_native = memory.native_address(middle, 1);
      memory.mutable_view(middle, 1)[0] = std::byte{0x49};
      source_runtime_register_topology_guard(memory, &denied,
          [&](auto address, auto bytes) {
            if(address == middle && bytes == 0x1000)
              throw std::runtime_error("retained native page borrower");
          });
      fails([&] { vm.decommit(middle, 0x1000); });
      source_runtime_unregister_topology_guard(memory, &denied);
      check(vm.query(middle)->committed && memory.view(middle_native, 1)[0] == std::byte{0x49},
            "Denied decommit changed commitment or source bytes");

      const auto discarded = vm.decommit(middle + 0x18, 1);
      check(!discarded.status && discarded.base == middle && discarded.bytes == 0x1000,
            "Decommit returns the rounded source extent");
      const auto reserved = vm.query(middle + 0x18);
      check(reserved && !reserved->committed && reserved->reservation == reservation.base &&
                reserved->base == middle && reserved->bytes == 0x1000,
            "Decommit preserves the reservation and reports the exact hole");
      fails([&] { memory.view(middle, 1); });
      fails([&] { memory.view(middle_native, 1); });
      check(!memory.try_read_view(middle, 1) && !memory.try_write_extent(middle, 1),
            "Direct readers and writers must miss the retired page");
      check(!vm.decommit(middle, 0x1000).status && vm.decommit(0x1000, 0x1000).status == 0xc00000a0u &&
                vm.decommit(reservation.base + 0xff000, 0x2000).status == 0xc000001au,
            "Repeated, unowned and overrun decommit statuses differ");
      vm.allocate({middle, 0, 0x1000, 0x1000, 4});
      check(memory.native_address(middle, 1) == middle_native &&
                std::ranges::all_of(memory.view(middle, 0x1000), [](auto b) { return b == std::byte{}; }),
            "Direct recommit restores accessibility and zeroes the same retained page");
      check(!vm.decommit(middle, 0x1000).status, "Decommit the recommitted page before restore");
      {
        const auto saved = memory.checkpoint();
        const auto ownership = vm.ownership_checkpoint();
        halo2::SourceRuntimeMemory replacement;
        replacement.restore(saved);
        auto prepared = vm.prepare_ownership(ownership, saved, replacement);
        memory.swap_backing(replacement);
        check(vm.commit_ownership(std::move(prepared)), "Restore retained decommit hole");
      }
      vm.allocate({middle, 0, 0x1000, 0x1000, 4});
      check(std::ranges::all_of(memory.view(middle, 0x1000), [](auto b) { return b == std::byte{}; }) &&
                memory.view(reservation.base, 1)[0] == std::byte{0x73} &&
                memory.view(reservation.base + 0x2010, 1)[0] == std::byte{0x65},
            "Recommit zeroes discarded bytes and keeps both neighboring pages");
      vm.release(reservation.base, reservation.bytes, 0x8000);
      fails([&] { memory.view(committed.base, 1); });
      fails([&] { vm.allocate({committed.base, 0, 0x1000, 0x1000, 4}); });
      const auto retained = vm.allocate({0, 0, 0x10000, 0x2000, 4});
      vm.allocate({retained.base, 0, 0x1000, 0x1000, 4});
      check(!memory.view(retained.base, 1).empty(), "Second real reservation");
    }
    fails([&] { memory.view(0x10100000, 1); });
    {
      halo2::SourceRuntimeHostVirtualMemory vm(memory,0x30001000u);
      const auto before=vm.ownership_checkpoint();
      const auto reject=[](auto,auto) {throw std::runtime_error("retained borrower denied new commitment");};
      source_runtime_register_topology_guard(memory,&before,reject);
      fails([&] { vm.reserve_and_commit(0x3000); });
      source_runtime_unregister_topology_guard(memory,&before);
      check(vm.ownership_checkpoint()==before && !vm.query(0x30010000u),
            "Rejected fresh commitment published a bank or advanced the source base");
      const auto whole=vm.reserve_and_commit(0x3000);
      check(!whole.status && whole.base==0x30010000u && whole.bytes==0x3000 &&
                std::ranges::all_of(memory.view(whole.base,whole.bytes),[](auto byte){return byte==std::byte{};}),
            "Fresh commitment has an aligned source reservation and zero-filled pages");
      check(vm.release_reservation(whole.base+0x1000).status==0xc000009fu && vm.query(whole.base)->committed,
            "Whole release rejects a page inside a reservation");
      const auto released=vm.release_reservation(whole.base);
      check(!released.status && released.base==whole.base && released.bytes==whole.bytes && !vm.query(whole.base) &&
                vm.release_reservation(whole.base).status==0xc00000a0u,
            "Whole release retires the complete owned extent exactly once");
      fails([&] { memory.view(whole.base, 1); });
    }
    // A token collision must unwind the real reservation without replacing
    // an unrelated source owner or admitting a commit into that owner's bank.
    const std::array marker{std::byte{0x19}};
    memory.mount(0x20000000, marker, halo2::SourceRuntimeMemory::Access::ReadWrite,
                  "existing unrelated owner");
    halo2::SourceRuntimeHostVirtualMemory collision(memory, 0x20000000);
    fails([&] { collision.allocate({0, 0, 0x10000, 0x2000, 4}); });
    check(memory.view(0x20000000, 1)[0] == marker[0], "Collision preserves its owner");
    std::cout << "Real reservation/commit/decommit/restore/recommit/release and source visibility pass\n";
  } catch (const std::exception &e) { std::cerr << e.what() << '\n'; return 1; }
}
