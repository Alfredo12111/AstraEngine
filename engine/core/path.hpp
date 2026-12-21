#pragma once
#include <filesystem>
#include <string>
namespace astra::paths {
// UTF-8 at the CLI, JSON and ImGui boundaries. Retain native paths for file I/O.
inline std::filesystem::path asPath(const std::string& s){
    return std::filesystem::path(std::u8string_view(reinterpret_cast<const char8_t*>(s.data()),s.size()));
}
inline std::string utf8(const std::filesystem::path& file){
    auto u=file.generic_u8string();return std::string(reinterpret_cast<const char*>(u.data()),u.size());
}
}
