# Standalone C++20 toolchain probe. It verifies language and library features
# and is intentionally not a GoogleTest suite: it is a build-environment check,
# not a unit test of Keymist behavior.

add_executable(keymist_cpp20_check
    cpp20_check.cpp
)

target_link_libraries(keymist_cpp20_check PRIVATE
    keymist_compile_options
    Threads::Threads
)

add_test(NAME cpp20_check COMMAND keymist_cpp20_check)
