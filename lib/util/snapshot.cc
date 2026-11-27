#include "vkr/util/snapshot.hh"
#include "vkr/logger.hh"
#include "vkr/util/toml.hh"

namespace vkr::util {

auto Snapshot::load(const std::filesystem::path &path) -> bool {
  const auto data = loadTomlFile(path);
  if (!data) {
    return false;
  }
  if (!fromToml(*data)) {
    VKR_UTIL_WARN("Invalid snapshot data: {}", path.string());
    return false;
  }
  return true;
}

auto Snapshot::save(const std::filesystem::path &path) const -> bool {
  return saveTomlFile(path, toToml());
}

} // namespace vkr::util
