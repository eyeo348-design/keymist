add_executable(keymist_app_lifecycle_test
    lifecycle_test.cpp
)

target_link_libraries(keymist_app_lifecycle_test PRIVATE
    keymist_lifecycle
    keymist_compile_options
    Threads::Threads
)

add_test(NAME app_lifecycle COMMAND keymist_app_lifecycle_test)
