#pragma once

#include <cstdint>
#include <istream>
#include <cstring>
#include <vector>
#include <mutex>
#include <memory>
#include <type_traits>
#include <fork_union.hpp>
#include "entry.hxx"
#include "sys.hxx"

namespace bar {

class opener {
  std::istream& input_;
  size_t num_threads_;
  std::unique_ptr<ashvardanian::fork_union::basic_pool_t> pool_;
  std::mutex input_mutex_;  // Protect sequential reading

 public:
  explicit opener(std::istream& in, size_t num_threads = 1)
    : input_(in), num_threads_(num_threads) {
    std::array<uint8_t, 4> magic;
    input_.read(reinterpret_cast<char*>(&magic), sizeof(magic));
    if (input_.gcount() != sizeof(magic) || magic != BAR) {
      throw std::runtime_error("invalid bar archive: bad magic");
    }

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

  std::optional<entry> next_entry() {
    header::repr buf;
    if (!input_.read(reinterpret_cast<char*>(&buf), sizeof(buf))) {
      return std::nullopt;
    }
    header_t header = sys::read_header(&buf);

    std::string path(header.path, '\0');
    if (!input_.read(path.data(), path.size())) {
      return std::nullopt;
    }
    return entry(fs::path(path), header);
  }

  // Structure to hold entry data for parallel processing
  struct entry_data {
    entry entry_info;
    std::vector<char> data;
  };

  void unpack(const entry& entry, const fs::path& dest_dir) {
    auto full_path = dest_dir / entry.path();
    if (entry.is_dir()) {
      fs::create_directories(full_path);
    } else if (entry.is_reg()) {
      fs::create_directories(full_path.parent_path());
      std::ofstream out(full_path, std::ios::binary);
      if (entry.size() > 0) {
        std::vector<char> buf(65536);
        for (uint64_t rem = entry.size(); rem > 0;) {
          input_.read(buf.data(), std::min<uint64_t>(rem, buf.size()));
          if (const auto n = input_.gcount()) {
            out.write(buf.data(), n);
            rem -= n;
          } else {
            break;
          }
        }
      }
    }

    fs::permissions(full_path, entry.perms());
  }

  // Parallel extraction: read all entries, then write in parallel
  void extract_all(const fs::path& dest_dir) {
    std::vector<entry_data> entries;

    // Phase 1: Sequential read of all entries
    while (auto entry_opt = next_entry()) {
      entry_data data{*entry_opt, {}};

      // Read file content if it's a regular file
      if (entry_opt->is_reg() && entry_opt->size() > 0) {
        data.data.resize(entry_opt->size());
        input_.read(data.data.data(), data.data.size());
      }

      entries.push_back(std::move(data));
    }

    // Phase 2: Parallel write
    if (pool_ && entries.size() > 1) {
      // Use parallel extraction
      pool_->for_n_dynamic(entries.size(), [&](auto prong) noexcept {
        size_t idx;
        if constexpr (std::is_integral_v<decltype(prong)>) {
          idx = prong;
        } else {
          idx = prong.task;
        }
        const auto& ed = entries[idx];
        auto full_path = dest_dir / ed.entry_info.path();

        try {
          if (ed.entry_info.is_dir()) {
            fs::create_directories(full_path);
          } else if (ed.entry_info.is_reg()) {
            fs::create_directories(full_path.parent_path());
            std::ofstream out(full_path, std::ios::binary);
            if (!ed.data.empty()) {
              out.write(ed.data.data(), ed.data.size());
            }
          }

          fs::permissions(full_path, ed.entry_info.perms());
        } catch (...) {
          // Silently ignore errors in noexcept context
        }
      });
    } else {
      // Single-threaded fallback
      for (const auto& ed : entries) {
        auto full_path = dest_dir / ed.entry_info.path();

        if (ed.entry_info.is_dir()) {
          fs::create_directories(full_path);
        } else if (ed.entry_info.is_reg()) {
          fs::create_directories(full_path.parent_path());
          std::ofstream out(full_path, std::ios::binary);
          if (!ed.data.empty()) {
            out.write(ed.data.data(), ed.data.size());
          }
        }

        fs::permissions(full_path, ed.entry_info.perms());
      }
    }
  }

  void skip(const entry& entry) {
    if (entry.size() > 0) {
      input_.seekg(entry.size(), std::ios::cur);
    }
  }
};

}  // namespace bar
