#pragma once

#include <filesystem>
#include <random>
#include <ranges>

namespace fs = std::filesystem;
namespace view = std::ranges::views;

auto temp_name(size_t length = 12) -> std::string {
  static std::mt19937 rng{std::random_device{}()};

  constexpr std::string_view chars =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
  std::uniform_int_distribution<size_t> dist(0, chars.size() - 1);

  auto result = std::string();
  for (size_t i = 0; i < length; i++) {
    result.push_back(chars[dist(rng)]);
  }

  return result;
}

struct scoped_paths {
  explicit scoped_paths(fs::path path) : base_(std::move(path)) {}
  explicit scoped_paths(/* temp file */) {
    for (size_t i = 0; i < 32; i++) {  // try to avoid collisions
      base_ = temp_name();
      if (not fs::exists(base_)) {
        break;
      }
    }
  }

  scoped_paths(scoped_paths&&) = default;
  scoped_paths(const scoped_paths&) = delete;
  scoped_paths& operator=(const scoped_paths&) = delete;

  auto path(const fs::path& path, const bool dir = true) const -> fs::path {
    // FIXME: we allow path to be `.`/`..`
    auto temp = fs::temp_directory_path() / base_ / path;

    if (fs::exists(temp)) {
      throw std::logic_error("temp path collision in tests");
    }
    if (dir) {
      fs::create_directories(temp);
    }
    return temp;
  }

  auto file(const fs::path& path) const -> fs::path {
    return this->path(path, /* is dir */ false);
  }

  ~scoped_paths() { fs::remove_all(base_); }

 private:
  fs::path base_;
  std::error_code _ignore_ = {};
};