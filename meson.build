project(
    'bar', 'cpp',
    version: '0.0.0',
    meson_version: '>= 0.59.0',
    default_options : [
        'cpp_std=c++23',
        'buildtype=release',
        'default_library=static'
    ],
)

compiler = meson.get_compiler('cpp')

cpp_args = []
cpp_link_args = []

if get_option('libcxx')
    cpp_args += ['-stdlib=libc++']
    cpp_link_args += ['-stdlib=libc++', '-lc++abi']
endif

# Add ForkUnion dependency
fork_union_dep = dependency('fork_union',
    required: false,
    fallback: ['fork_union', 'fork_union_dep'])

if not fork_union_dep.found()
    # If not found, try to use it as a header-only library from subprojects
    fork_union_proj = subproject('fork_union', required: false)
    if fork_union_proj.found()
        fork_union_dep = fork_union_proj.get_variable('fork_union_dep')
    else
        # Use system include if available, or download it
        warning('ForkUnion not found, will need to be provided manually')
        fork_union_dep = declare_dependency(include_directories: include_directories('extern/fork_union/include'))
    endif
endif

inc_dirs = ['include']

src_files = files(
    'src/main.cxx',
)
executable(
    'bar',
    [src_files],
    include_directories: inc_dirs,
    dependencies: [fork_union_dep],
    cpp_args: cpp_args,
    link_args: cpp_link_args,
)
