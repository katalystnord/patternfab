// Somewhere a test may write, on every system.
#pragma once
#include <filesystem>
#include <string>
inline std::string tempPath(const std::string &name) {
    return (std::filesystem::temp_directory_path() / name).string();
}
