add_executable(keymist_core_logging_test
    logging_test.cpp
)

target_link_libraries(keymist_core_logging_test PRIVATE
    keymist_core
    keymist_compile_options
    Threads::Threads
)

add_test(NAME core_logging COMMAND keymist_core_logging_test)
