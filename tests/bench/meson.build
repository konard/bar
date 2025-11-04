bench_inc = include_directories('../../../include')
bench_src = files(
  '../main.cxx',
)

cli = executable('cli',
  bench_src,
  'commands.cxx',
  dependencies: test_dep,
  include_directories: test_inc,
)

benchmark('cli', cli,
  workdir: meson.project_source_root())
