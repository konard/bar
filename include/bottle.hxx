#pragma once

#include <cstdint>
#include <filesystem>
#include <mutex>
#include <memory>
#include <sstream>
#include <vector>
#include <type_traits>
#include <sys/stat.h>
#include <fork_union.hpp>
#include "header.hxx"
#include "entry.hxx"
#include "sys.hxx"

namespace fs = std::filesystem;
namespace chrono = std::chrono;

namespace bar {

class bottle {
  std::ostream& output_;
  size_t num_threads_;
  std::unique_ptr<ashvardanian::fork_union::basic_pool_t> pool_;
  std::mutex output_mutex_;  // Protect output stream

 public:
  explicit bottle(std::ostream& output, size_t num_threads = 1)
    : output_(output), num_threads_(num_threads) {
    output_.write(reinterpret_cast<const char*>(&BAR), sizeof(BAR));

    // Initialize thread pool if parallel mode is requested
    if (num_threads_ > 1) {
      pool_ = std::make_unique<ashvardanian::fork_union::basic_pool_t>();
      if (!pool_->try_spawn(num_threads_)) {
        // Fall back to single-threaded mode
        num_threads_ = 1;
        pool_.reset();
      }
    }
  }

  auto write_file(const fs::path& full_path, const fs::path& rel_path) -> bool {
    std::string path_str = rel_path.generic_string();

    if (path_str.size() > entry::MAX_NAME)
      return false;

    header_t header;

    header.path = path_str.size();
    header.data = 0;
    header.flags = header_flags::NONE;

#if defined(__linux__) || defined(__APPLE__)  // posix
    struct stat st;
    if (stat(full_path.c_str(), &st) != 0)
      return false;

    header.mode = st.st_mode;
    header.mtime = st.st_mtime;

    if (S_ISDIR(st.st_mode)) {
      header.type = entry_type::dir;
    } else if (S_ISREG(st.st_mode)) {
      header.type = entry_type::reg;
      header.data = st.st_size;
    } else {
      return false;  // todo! impl symlinks
    }
#else
    auto status = fs::symlink_status(full_path);
    header.mode = static_cast<uint32_t>(status.permissions());

    auto mtime = fs::last_write_time(full_path);
    header.mtime =
        chrono::duration_cast<chrono::seconds>(mtime.time_since_epoch()).count();

    if (fs::is_directory(status))
      header.type = entry_type::dir;
    else if (fs::is_regular_file(status)) {
      header.type = entry_type::reg;
      header.data = fs::file_size(full_path);
    } else
      return false;  // todo! impl symlinks
#endif

    header::repr buf;
    sys::write_header(&buf, header);

    output_.write(reinterpret_cast<const char*>(&buf), sizeof(buf));
    output_.write(path_str.data(), header.path);
    if (header.type == entry_type::reg && header.data > 0) {
      std::ifstream in(full_path, std::ios::binary);
      output_ << in.rdbuf();
    }
    return true;
  }

 private:
  // Collect all file paths that need to be archived
  std::vector<std::pair<fs::path, fs::path>> collect_paths(const fs::path& path) {
    std::vector<std::pair<fs::path, fs::path>> paths;
    const auto base = path.parent_path();

    if (fs::is_directory(path)) {
      paths.emplace_back(path, fs::relative(path, base));
      for (const auto& entry : fs::recursive_directory_iterator(path)) {
        paths.emplace_back(entry.path(), fs::relative(entry.path(), base));
      }
    } else {
      paths.emplace_back(path, path.filename());
    }

    return paths;
  }

  // Serialize a single file entry to a buffer
  std::optional<std::string> serialize_file(const fs::path& full_path, const fs::path& rel_path) {
    std::string path_str = rel_path.generic_string();

    if (path_str.size() > entry::MAX_NAME)
      return std::nullopt;

    header_t header;

    header.path = path_str.size();
    header.data = 0;
    header.flags = header_flags::NONE;

#if defined(__linux__) || defined(__APPLE__)  // posix
    struct stat st;
    if (stat(full_path.c_str(), &st) != 0)
      return std::nullopt;

    header.mode = st.st_mode;
    header.mtime = st.st_mtime;

    if (S_ISDIR(st.st_mode)) {
      header.type = entry_type::dir;
    } else if (S_ISREG(st.st_mode)) {
      header.type = entry_type::reg;
      header.data = st.st_size;
    } else {
      return std::nullopt;  // todo! impl symlinks
    }
#else
    auto status = fs::symlink_status(full_path);
    header.mode = static_cast<uint32_t>(status.permissions());

    auto mtime = fs::last_write_time(full_path);
    header.mtime =
        chrono::duration_cast<chrono::seconds>(mtime.time_since_epoch()).count();

    if (fs::is_directory(status))
      header.type = entry_type::dir;
    else if (fs::is_regular_file(status)) {
      header.type = entry_type::reg;
      header.data = fs::file_size(full_path);
    } else
      return std::nullopt;  // todo! impl symlinks
#endif

    std::ostringstream buffer;

    header::repr buf;
    sys::write_header(&buf, header);

    buffer.write(reinterpret_cast<const char*>(&buf), sizeof(buf));
    buffer.write(path_str.data(), header.path);

    if (header.type == entry_type::reg && header.data > 0) {
      std::ifstream in(full_path, std::ios::binary);
      buffer << in.rdbuf();
    }

    return buffer.str();
  }

 public:
  void append(const fs::path& path) {
    auto paths = collect_paths(path);

    if (pool_ && paths.size() > 1) {
      // Parallel mode: serialize files in parallel, write sequentially
      std::vector<std::string> serialized_data(paths.size());

      pool_->for_n_dynamic(paths.size(), [&](auto prong) noexcept {
        size_t idx;
        if constexpr (std::is_integral_v<decltype(prong)>) {
          idx = prong;
        } else {
          idx = prong.task;
        }
        const auto& [full_path, rel_path] = paths[idx];

        try {
          if (auto result = serialize_file(full_path, rel_path)) {
            serialized_data[idx] = std::move(*result);
          }
        } catch (...) {
          // Silently ignore errors in noexcept context
        }
      });

      // Write all serialized data to output sequentially
      for (const auto& data : serialized_data) {
        if (!data.empty()) {
          output_.write(data.data(), data.size());
        }
      }
    } else {
      // Single-threaded mode
      for (const auto& [full_path, rel_path] : paths) {
        write_file(full_path, rel_path);
      }
    }
  }
};

}  // namespace bar
