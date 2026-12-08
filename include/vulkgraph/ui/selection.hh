#pragma once

#include <string>

namespace vulkgraph::ui {

enum class SelectionType {
  None,
  Mesh,
  UniformBuffer,
  Texture,
  Cubemap,
  Pass,
};

struct Selection {
  SelectionType type{SelectionType::None};
  std::string name{};
};

} // namespace vulkgraph::ui
