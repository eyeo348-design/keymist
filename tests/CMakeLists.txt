# Automated checks belong here.
#
# tests/cpp20 verifies the C++20 toolchain and does not depend on Qt. tests/core
# covers the Qt-independent foundations. tests/app covers the Qt-independent
# application lifecycle state machine. Future module tests belong in
# tests/<module>/ and are added here when that module has behavior worth
# testing.

# std::jthread and std::thread require the platform thread library on Linux.
# Threads::Threads is empty on Windows, so this stays portable.
find_package(Threads REQUIRED)

add_subdirectory(cpp20)
add_subdirectory(core)
add_subdirectory(app)
