#include "vulkgraph/util/toml.hh"
#include "vulkgraph/logger.hh"
#include <atomic>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <string>

namespace vulkgraph::util {

auto loadTomlFile(const std::filesystem::path &path)
    -> std::optional<toml::table> {
  try {
    return toml::parse_file(path.string());
  } catch (const toml::parse_error &error) {
    VULKGRAPH_UTIL_WARN("Failed to parse TOML file '{}': {}", path.string(),
                        error.description());
    return std::nullopt;
  }
}

auto saveTomlFile(const std::filesystem::path &path, const toml::table &data)
    -> bool {
  static std::atomic<uint64_t> sequence{0};
  auto staging = path;
  staging += ".tmp-" +
             std::to_string(
                 std::chrono::steady_clock::now().time_since_epoch().count()) +
             "-" +
             std::to_string(sequence.fetch_add(1, std::memory_order_relaxed));

  std::error_code error;
  if (!std::filesystem::create_directory(staging, error)) {
    VULKGRAPH_UTIL_WARN(
        "Failed to create staging directory for TOML file '{}': {}",
        path.string(), error ? error.message() : "directory exists");
    return false;
  }

  const auto temporary = staging / path.filename();
  std::ofstream file(temporary);
  file << data;
  file.close();
  bool saved = false;
  if (file) {
    std::filesystem::rename(temporary, path, error);
    saved = !error;
  }

  if (!saved) {
    VULKGRAPH_UTIL_WARN("Failed to save TOML file '{}': {}", path.string(),
                        error ? error.message() : "write failed");
  }

  std::error_code cleanupError;
  std::filesystem::remove(temporary, cleanupError);
  std::filesystem::remove(staging, cleanupError);
  return saved;
}

} // namespace vulkgraph::util
