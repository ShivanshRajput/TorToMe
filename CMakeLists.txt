cmake_minimum_required(VERSION 3.16)
project(tor_to_me VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(POLICY CMP0167)
    cmake_policy(SET CMP0167 NEW)
endif()

# Boost (program_options) — kept for v0.2
find_package(Boost REQUIRED COMPONENTS program_options)

# libtorrent-rasterbar via pkg-config
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBTORRENT REQUIRED libtorrent-rasterbar)

# Threads
find_package(Threads REQUIRED)

add_executable(tor_to_me
    src/main.cpp
    src/config.cpp
    src/app_config.cpp
    src/notify.cpp
    src/terminal_input.cpp
    src/torrent_engine.cpp
    src/ui.cpp
    ui/display.cpp
    ui/file_selector.cpp
    ui/progress_bar.cpp
    ui/peer_table.cpp
)

target_include_directories(tor_to_me
    PRIVATE
        ${CMAKE_SOURCE_DIR}/src
        ${CMAKE_SOURCE_DIR}/ui
        ${LIBTORRENT_INCLUDE_DIRS}
        ${Boost_INCLUDE_DIRS}
)

target_link_directories(tor_to_me PRIVATE ${LIBTORRENT_LIBRARY_DIRS})

target_link_libraries(tor_to_me
    PRIVATE
        Boost::program_options
        ${LIBTORRENT_LIBRARIES}
        Threads::Threads
)

install(TARGETS tor_to_me RUNTIME DESTINATION bin)
