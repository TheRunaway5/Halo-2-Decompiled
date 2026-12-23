#pragma once
#include "halo2/frontend.hpp"
namespace halo2 {
class ForgeEditor;
class ForgeOverlay {
public:
  ForgeOverlay(const Cache &, Mesh &);
  void draw(std::vector<Vertex> &, const ForgeEditor &, unsigned width, unsigned height) const;

private:
  RetailFont font_;
  unsigned solid_{}, text_{}, reticle_{};
};
} // namespace halo2
