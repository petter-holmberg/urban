#pragma once

#include <cstdio>
#include <filesystem>
#include <memory>
#include <limits>
#include <span>
#include <vector>

namespace urban {
using File = std::unique_ptr<FILE, decltype(&std::fclose)>;

const std::filesystem::path& asset_directory();
const std::filesystem::path& user_directory();
File open_file(const std::filesystem::path& path, const wchar_t* mode);
std::vector<char> read_binary_file(const std::filesystem::path& path,
    size_t max_size = std::numeric_limits<size_t>::max());
void write_binary_file(const std::filesystem::path& path, std::span<const char> bytes);
bool read_user_file(const char* name, void* data, size_t size);
void write_user_file(const char* name, const void* data, size_t size);

// Unwind all game loops when the user closes the native window.
struct WindowClosed {};
}
