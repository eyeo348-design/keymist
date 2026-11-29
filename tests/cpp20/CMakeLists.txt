add_executable(keymist_cpp20_check
    cpp20_check.cpp
)

target_link_libraries(keymist_cpp20_check PRIVATE
    keymist_compile_options
    Threads::Threads
)

add_test(NAME cpp20_check COMMAND keymist_cpp20_check)
