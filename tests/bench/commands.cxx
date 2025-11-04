#include <catch2/catch_all.hpp>

#include <filesystem>
#include <fstream>
#include <vector>
#include <string>

#include "../src/cmd.hxx"
#include "../utils.hxx"

namespace fs = std::filesystem;
namespace io = bar::io;

void fill_directory(const fs::path& dir, size_t files, size_t size) {
  auto content = std::string('#', size);
  for (size_t i = 0; i < files; ++i) {
    std::ofstream(dir / fmt::format("small_{}.txt", i)) << content;
  }
}

constexpr size_t small_files = 128;

TEST_CASE("128 small files", "[cli]") {
  auto paths = scoped_paths();

  const auto dir = paths.path("bench");
  fill_directory(dir, small_files, 1024);

  const auto input = paths.file("ar.bar");
  const auto output = paths.file("out");

  const auto make_bench = [&](config_t config) {
    BENCHMARK(fmt::format("a[sad={}]", config.sad)) {
      add_t args;
      args.archive = input;
      args.inputs.push_back(dir);
      add(config, args);
    };
    BENCHMARK(fmt::format("x[sad={}]", config.sad)) {
      extract_t args;
      args.archive = input;
      args.output = output;
      extract(config, args);
    };
  };

  make_bench({.sad = false});
  make_bench({.sad = true});
}

struct null_t : std::streambuf {
  int overflow(int c) override { return c; }
  std::streamsize xsputn(const char*, std::streamsize n) override { return n; }
};

TEST_CASE("in-place", "[memory]") {
  const auto data = std::vector(128 * 1024, '#');

  BENCHMARK("bottle: 1024x128KiB streams") {
    std::stringstream archive;
    bar::bottle b(archive);

    for (size_t i = 0; i < 1024; i++) {
      std::stringstream input(std::string(data.begin(), data.end()));
      b.write_entry(bar::header_t{.data = data.size()}, "mem/virt", input);
    }
    return archive.str();
  };

  std::string archive_data;
  {
    std::stringstream archive;
    bar::bottle b(archive);
    for (size_t i = 0; i < 1024; i++) {
      std::stringstream input(std::string(data.begin(), data.end()));
      b.write_entry(bar::header_t{.data = data.size()}, "mem/virt", input);
    }
    archive_data = archive.str();
  }

  auto buf = null_t();
  std::ostream null(&buf);

  BENCHMARK("opener: 1024x128KiB streams") {
    std::stringstream archive_stream(archive_data);
    bar::opener op(archive_stream);

    uint64_t unpacked = 0;
    while (auto entry_opt = op.next_entry()) {
      auto buf = io::substream_streambuf(archive_stream.rdbuf(), entry_opt->size());
      std::istream input(&buf);

      unpacked += io::copy(input, null);
    }
    return unpacked;
  };
}
