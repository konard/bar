#pragma once

#include <cstdint>
#include <istream>
#include <cstring>
#include <vector>
#include <fstream>
#include "entry.hxx"
#include "sys.hxx"

#include "io/copy.hxx"
#include "io/stream.hxx"

namespace bar {

using ios = std::ios;

class opener {
  std::istream& input_;

 public:
  explicit opener(std::istream& in) : input_(in) {
    std::array<uint8_t, 4> magic;
    input_.read(reinterpret_cast<char*>(&magic), sizeof(magic));
    if (input_.gcount() != sizeof(magic) || magic != BAR) {
      throw std::runtime_error("invalid bar archive: bad magic");
    }
  }

  auto next_entry() -> std::optional<entry> {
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

  void unpack(const entry& entry, const fs::path& path) {
    unpack(entry, path, [](const fs::path&, uint64_t) {});
  }

  template <entry_visitor F>
  void unpack(const entry& entry, const fs::path& base, F&& visitor) {
    auto path = base / entry.path();
    if (entry.is_dir()) {
      fs::create_directories(path);
    } else if (entry.is_reg()) {
      fs::create_directories(path.parent_path());
      std::ofstream output(path, ios::binary);

      uint64_t bytes = 0;
      if (auto buf = io::substream_streambuf(input_.rdbuf(), entry.size());
          entry.size() > 0) {
        std::istream input(&buf);
        bytes = io::copy(input, output);
      }
      visitor(path, bytes);  // TODO !should we touch directories?
    }

    fs::permissions(path, entry.perms());
  }

  void skip(const entry& entry) {
    if (entry.is_reg() && entry.size() > 0) {
      input_.seekg(entry.size(), ios::cur);
    }
  }
};

}  // namespace bar
