# Automated checks belong here. The initial check verifies the C++20
# toolchain and does not depend on Qt.

# std::jthread and std::thread require the platform thread library on Linux.
# Threads::Threads is empty on Windows, so this stays portable.
find_package(Threads REQUIRED)

add_subdirectory(cpp20)
