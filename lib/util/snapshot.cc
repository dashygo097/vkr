#include "vulkgraph/util/snapshot.hh"
#include "vulkgraph/logger.hh"
#include "vulkgraph/util/toml.hh"

namespace vulkgraph::util {

auto Snapshot::load(const std::filesystem::path &path) -> bool {
  const auto data = loadTomlFile(path);
  if (!data) {
    return false;
  }
  if (!fromToml(*data)) {
    VULKGRAPH_UTIL_WARN("Invalid snapshot data: {}", path.string());
    return false;
  }
  return true;
}

auto Snapshot::save(const std::filesystem::path &path) const -> bool {
  return saveTomlFile(path, toToml());
}

} // namespace vulkgraph::util
