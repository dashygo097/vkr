#pragma once

#include <filesystem>
#include <toml++/toml.hpp>

namespace vulkgraph::util {

class Snapshot {
public:
  virtual ~Snapshot() = default;

  [[nodiscard]] auto load(const std::filesystem::path &path) -> bool;
  [[nodiscard]] auto save(const std::filesystem::path &path) const -> bool;

protected:
  [[nodiscard]] virtual auto toToml() const -> toml::table = 0;
  [[nodiscard]] virtual auto fromToml(const toml::table &data) -> bool = 0;
};

} // namespace vulkgraph::util
