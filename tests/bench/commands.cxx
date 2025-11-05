#include <catch2/catch_all.hpp>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>

#include "../src/cmd.hxx"
#include "../utils.hxx"
#include "catch2/catch_test_macros.hpp"

namespace fs = std::filesystem;
namespace io = bar::io;

void fill_directory(const fs::path& dir, size_t files, size_t size) {
  auto content = std::string('#', size);
  for (size_t i = 0; i < files; ++i) {
    std::ofstream(dir / fmt::format("small_{}.txt", i)) << content;
  }
}

TEST_CASE("cli", "[cli]") {
  constexpr auto files = 128;

  auto paths = scoped_paths();

  const auto dir = paths.path("bench");
  fill_directory(dir, files, 1024 * 1024);

  const auto input = paths.file("ar.bar");
  const auto output = paths.file("out");

  const auto make_bench = [&](config_t config) {
    BENCHMARK(fmt::format("a[sad={}]: 128x1024KiB files", config.sad)) {
      add_t args;
      args.archive = input;
      args.inputs.push_back(dir);
      add(config, args);
    };
    BENCHMARK(fmt::format("x[sad={}]: 128x1024KiB files", config.sad)) {
      extract_t args;
      args.archive = input;
      args.output = output;
      extract(config, args);
    };
  };

  make_bench({.sad = false});
  make_bench({.sad = true});
}

struct sinkbuf : std::streambuf {
  std::string& target;
  sinkbuf(std::string& str) : target(str) {}

  std::streamsize xsputn(const char* s, std::streamsize n) override {
    target.append(s, n);
    return n;
  }
};

class svbuf : public std::streambuf {
 public:
  svbuf(std::string_view data) {
    char* start = const_cast<char*>(data.data());
    char* end = start + data.size();
    setg(start, start, end);
  }
};

TEST_CASE("streams", "[memory]") {
  constexpr auto files = 128;

  const auto data = std::string(1024 * 1024, '#');
  const auto predicted_size = 2 * files * data.size();  // estimated archive size

  const auto pack_bottle = [&]() {
    std::string output;
    output.reserve(predicted_size);

    auto sink_buf = sinkbuf(output);
    std::ostream sink(&sink_buf);

    std::stringstream input(data);
    bar::bottle b(sink);

    for (size_t i = 0; i < files; i++) {
      input.clear();
      input.seekg(0);
      b.write_entry(bar::header_t{.data = data.size()}, "mem/virt", input);
    }
    return output;
  };

  BENCHMARK("bottle: 128x1024KiB streams") {
    return pack_bottle();
  };

  std::string packed = pack_bottle();
  {
    std::stringstream archive(packed);
    bar::opener op(archive);

    size_t entries = 0;
    while (auto entry_opt = op.next_entry()) {
      CHECK(entry_opt->size() == data.size());
      op.skip(*entry_opt);
      entries += 1;
    }
    CHECK(entries == files);
  }

  BENCHMARK("opener: 128x1024KiB streams") {
    std::string output;
    output.reserve(predicted_size);

    auto sink_buf = sinkbuf(output);
    std::ostream sink(&sink_buf);

    auto source_buf = svbuf(packed);
    std::istream archive(&source_buf);
    bar::opener op(archive);

    while (auto entry_opt = op.next_entry()) {
      auto buf = io::substream_streambuf(archive.rdbuf(), entry_opt->size());
      std::istream input(&buf);
      io::copy(input, sink);
    }
    return output;
  };
}
