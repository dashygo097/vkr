#pragma once

#include <filesystem>
#include <optional>
#include <toml++/toml.hpp>

namespace vulkgraph::util {

[[nodiscard]] auto loadTomlFile(const std::filesystem::path &path)
    -> std::optional<toml::table>;

[[nodiscard]] auto saveTomlFile(const std::filesystem::path &path,
                                const toml::table &data) -> bool;

} // namespace vulkgraph::util
