#pragma once

#include <streambuf>
#include <istream>
#include <vector>
#include <algorithm>
#include "../sys.hxx"

namespace bar::io {

class substream_streambuf : public std::streambuf {
  std::streambuf* source_buf_;
  std::vector<char> buf_;
  uint64_t rem_bytes_;

 public:
  substream_streambuf(std::streambuf* source, uint64_t limit,
                      size_t buffer_size = sys::default_buf)
      : source_buf_(source), buf_(buffer_size), rem_bytes_(limit) {}

 protected:
  int_type underflow() override {
    if (rem_bytes_ == 0)
      return traits_type::eof();

    auto to_read = std::min<uint64_t>(rem_bytes_, buf_.size());
    auto read = source_buf_->sgetn(buf_.data(), to_read);

    if (read == 0)
      return traits_type::eof();

    rem_bytes_ -= read;
    setg(buf_.data(), buf_.data(), buf_.data() + read);
    return traits_type::to_int_type(*gptr());
  }
};

}  // namespace bar::io
