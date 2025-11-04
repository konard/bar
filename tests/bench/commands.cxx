#include <catch2/catch_all.hpp>

#include <filesystem>
#include <fstream>
#include <vector>
#include <string>

#include "../src/cmd.hxx"
#include "header.hxx"
#include "io/copy.hxx"

namespace fs = std::filesystem;
namespace io = bar::io;

void create_test_directory(const fs::path& dir, size_t files, size_t size) {
  fs::remove_all(dir);
  fs::create_directories(dir / "subdir");

  auto content = std::string('#', size);
  for (size_t i = 0; i < files; ++i) {
    std::ofstream(dir / ("small_" + std::to_string(i) + ".txt")) << content;
  }
}

constexpr size_t small_files = 128;

// TEST_CASE("128 small files", "[cli]") {
//   const fs::path test_dir = fs::temp_directory_path() / "bar_benchmark_dir";
//   const fs::path archive_path = fs::temp_directory_path() / "benchmark.bar";
//   const fs::path extract_path = fs::temp_directory_path() / "bar_benchmark_extract";

//   create_test_directory(test_dir, small_files, 128);

//   // TODO !try to avoid repitiion
//   {
//     config_t config{.sad = false};

//     BENCHMARK("add") {
//       add_t args;
//       args.archive = archive_path;
//       args.inputs.push_back(test_dir);
//       add(config, args);
//     };

//     BENCHMARK("extract") {
//       extract_t args;
//       args.archive = archive_path;
//       args.output = extract_path;
//       extract(config, args);
//     };
//   }

//   {
//     config_t config{.sad = true};

//     BENCHMARK("add[sad]") {
//       add_t args;
//       args.archive = archive_path;
//       args.inputs.push_back(test_dir);
//       add(config, args);
//     };

//     BENCHMARK("extract[sad]") {
//       extract_t args;
//       args.archive = archive_path;
//       args.output = extract_path;
//       extract(config, args);
//     };
//   }

//   fs::remove_all(test_dir);
//   fs::remove(archive_path);
//   fs::remove_all(extract_path);
// }

TEST_CASE("in-place", "[benchmark][memory]") {
  const size_t data_size = 128 * 1024;
  const std::vector<char> data(data_size, '#');

  BENCHMARK("bottle: 1024x128KiB streams") {
    std::stringstream archive;
    bar::bottle b(archive);

    for (size_t i = 0; i < 1024; i++) {
      std::stringstream input(std::string(data.begin(), data.end()));
      b.write_entry(bar::header_t{.data = data_size}, "mem/virt", input);
    }
    return archive.str();
  };

  std::string archive_data;
  {
    std::stringstream archive;
    bar::bottle b(archive);
    for (size_t i = 0; i < 1024; i++) {
      std::stringstream input(std::string(data.begin(), data.end()));
      b.write_entry(bar::header_t{.data = data_size}, "mem/virt", input);
    }
    archive_data = archive.str();
  }

  struct null_streambuf : std::streambuf {
    int overflow(int c) override { return c; }
    std::streamsize xsputn(const char*, std::streamsize n) override { return n; }
  };
  null_streambuf black_hole_buf;
  std::ostream black_hole(&black_hole_buf);

  BENCHMARK("opener: 1024x128KiB streams") {
    std::stringstream archive_stream(archive_data);
    bar::opener op(archive_stream);

    uint64_t total_unpacked = 0;
    while (auto entry_opt = op.next_entry()) {
      io::substream_streambuf limited_buf(archive_stream.rdbuf(), entry_opt->size());
      std::istream limited_stream(&limited_buf);
      io::copy(limited_stream, black_hole);
    }
    return total_unpacked;
  };
}
