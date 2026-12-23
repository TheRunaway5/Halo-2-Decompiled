#pragma once
#include <cstdlib>
#include <string_view>

namespace halo2 {
// Only the disposable two-client tests need these observations. Never log
// authentication material, HTTP bodies, room tokens or account snapshots.
inline bool theater_diagnostics() {
  static const bool enabled=[] {
    const auto *scratch=std::getenv("HALO2_TEST_SCRATCH");
    const auto *flag=std::getenv("H2_THEATER_DIAGNOSTICS");
    return scratch && *scratch && flag && std::string_view(flag)=="1";
  }();
  return enabled;
}
}
