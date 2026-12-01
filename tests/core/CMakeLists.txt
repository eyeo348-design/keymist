add_executable(keymist_core_logging_test
    logging_test.cpp
)

target_link_libraries(keymist_core_logging_test PRIVATE
    keymist_core
    keymist_compile_options
    Threads::Threads
)

add_test(NAME core_logging COMMAND keymist_core_logging_test)

add_executable(keymist_core_errors_test
    error_test.cpp
)

target_link_libraries(keymist_core_errors_test PRIVATE
    keymist_core
    keymist_compile_options
    Threads::Threads
)

add_test(NAME core_errors COMMAND keymist_core_errors_test)
