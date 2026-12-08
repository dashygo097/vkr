#pragma once

#include "vulkgraph/pipeline/vertex_input.hh"
#include "vulkgraph/util/obj_loader.hh"
#include <cstddef>
#include <map>
#include <type_traits>
#include <vector>

namespace vulkgraph::scene {

enum class VertexSemantic {
  Position,
  Color,
  Normal,
  TexCoord,
};

struct VertexImportDesc {
  pipe::VertexInputDesc input{};
  std::map<uint32_t, VertexSemantic> attributes{};

  auto attribute(VertexSemantic semantic, uint32_t location)
      -> VertexImportDesc & {
    attributes.insert_or_assign(location, semantic);
    return *this;
  }
};

class VertexImporter {
public:
  void update(const VertexImportDesc &desc);

  template <typename VertexType>
  [[nodiscard]] auto pack(const std::vector<util::ObjVertex> &source) const
      -> std::vector<VertexType> {
    static_assert(std::is_standard_layout_v<VertexType>,
                  "Imported vertex data must have a standard layout");
    static_assert(std::is_trivially_copyable_v<VertexType>,
                  "Imported vertex data must be trivially copyable");
    static_assert(std::is_default_constructible_v<VertexType>,
                  "Imported vertices must support value initialization");

    std::vector<VertexType> vertices(source.size());
    pack(source, reinterpret_cast<std::byte *>(vertices.data()),
         sizeof(VertexType));
    return vertices;
  }

private:
  // components
  VertexImportDesc desc_{};
  size_t stride_{0};

  // helpers
  void pack(const std::vector<util::ObjVertex> &source, std::byte *destination,
            size_t stride) const;
};

} // namespace vulkgraph::scene
