#pragma once

#include <cstdint>
#include <istream>
#include <ostream>
#include <vector>
#include <system_error>
#include <expected>
#include "sys.hxx"

namespace bar::io {

using ios_base = std::ios_base;

inline auto generic_copy(std::istream& in, std::ostream& out,
                         std::size_t buffer_size = sys::default_buf) -> uint64_t {
  std::vector<char> buffer(buffer_size);
  uint64_t bytes = 0;

  while (true) {
    in.read(buffer.data(), buffer.size());

    if (auto bytes_read = in.gcount(); bytes_read > 0) {
      out.write(buffer.data(), bytes_read);
      if (!out) {
        throw ios_base::failure("Write operation failed during copy",
                                std::make_error_code(std::errc::io_error));
      }
      bytes += static_cast<uint64_t>(bytes_read);
    }

    if (in.eof()) {
      break;
    }

    if (in.fail()) {
      throw ios_base::failure("Read operation failed during copy",
                              std::make_error_code(std::errc::io_error));
    }
  }
  return bytes;
}

inline auto copy(std::istream& in, std::ostream& out) -> uint64_t {
#if defined(__linux__) || defined(__ANDROID__)
  return spec::kernel_copy(in, out);
#else
  return generic_copy(in, out);
#endif
}
}  // namespace bar::io
