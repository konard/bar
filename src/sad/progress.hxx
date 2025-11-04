#pragma once

#include <atomic>
#include <chrono>
#include <concepts>
#include <cstdint>
#include <format>
#include <memory>
#include <string>

#include <fmt/format.h>
#include <indicators/indicators.hpp>

namespace fs = std::filesystem;
namespace chrono = std::chrono;
using namespace indicators;
using namespace option;

using std::chrono::steady_clock;
using order = std::memory_order;

constexpr auto format_bytes(uint64_t bytes) -> std::string {
  if (bytes < 1024)
    return fmt::format("{} B", bytes);
  double kb = bytes / 1024.0;
  if (kb < 1024.0)
    return fmt::format("{:.1f} KiB", kb);
  double mb = kb / 1024.0;
  if (mb < 1024.0)
    return fmt::format("{:.2f} MiB", mb);
  double gb = mb / 1024.0;
  return fmt::format("{:.2f} GiB", gb);
}

template <std::integral T>
struct seek {
  seek(T limit) : value_(0), limit_(limit), time_(std::chrono::steady_clock::now()) {}

  void inc(T inc = 1) { value_ = std::clamp(value_ + inc, T(0), limit_); }
  auto value() { return value_; }

  template <std::invocable<T> F>
  auto fmt(F&& format) -> std::string {
    auto width = limit_ == 0 ? 0 : int(std::log10(limit_)) + 1;
    return std::format("{:{}}/{}", format(value_), width, format(limit_));
  }
  auto fmt() -> std::string {
    return fmt([](T value) { return value; });
  };

  auto speed() const -> double {
    return static_cast<double>(value_) /
           chrono::duration<double>(steady_clock::now() - time_).count();
  }

 private:
  T value_;
  T limit_;
  chrono::steady_clock::time_point time_;
};

struct data_t {
  float bytes_{0};
  uint64_t files_{0};
  uint64_t total_{0};
};

struct Progress {
  Progress(uint64_t files, uint64_t bytes, uint8_t precision = 5)
      : files_(files), bytes_(bytes), precision_(precision) {
    show_console_cursor(false);

    bar_ = std::make_unique<ProgressBar>(
        BarWidth(35), ForegroundColor(Color::white), Fill("#"), Lead("#"), Remainder("."),
        FontStyles(std::vector<FontStyle>{FontStyle::bold}), MaxProgress(files));
  }

  ~Progress() { show_console_cursor(true); }

  void inc(uint64_t bytes) {
    files_.inc(1);
    bytes_.inc(bytes);
    requests_ += bytes;
    if (not bar_->is_completed() && (bytes_.value() / requests_) > precision_) {
      tick();
    }
  }

  void tick() {
    bar_->set_option(option::PrefixText(files_.fmt() + " "));
    bar_->set_option(
        option::PostfixText(fmt::format("{}/s", format_bytes(bytes_.speed()))));
    bar_->tick();
  }

 private:
  seek<uint64_t> files_;
  seek<uint64_t> bytes_;
  uint64_t requests_;
  uint64_t precision_;
  std::unique_ptr<ProgressBar> bar_;
};
