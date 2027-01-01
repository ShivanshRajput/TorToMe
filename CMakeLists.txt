cmake_minimum_required(VERSION 3.16)
project(tor_to_me VERSION 0.3.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(POLICY CMP0167)
    cmake_policy(SET CMP0167 NEW)
endif()

# Boost (program_options) — kept for v0.2
find_package(Boost REQUIRED COMPONENTS program_options)

# Threads
find_package(Threads REQUIRED)

# libtorrent-rasterbar: prefer official CMake config (works on Linux, macOS, Windows/vcpkg),
# fall back to pkg-config if unavailable.
find_package(LibtorrentRasterbar CONFIG QUIET)
if(NOT (LibtorrentRasterbar_FOUND AND TARGET LibtorrentRasterbar::torrent-rasterbar))
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(LIBTORRENT REQUIRED libtorrent-rasterbar)
endif()

add_executable(tor_to_me
    src/main.cpp
    src/config.cpp
    src/notify.cpp
    src/terminal_input.cpp
    src/terminal_size.cpp
    src/torrent_engine.cpp
    src/ui.cpp
    ui/display.cpp
    ui/file_selector.cpp
    ui/progress_bar.cpp
    ui/peer_table.cpp
    ui/piece_map.cpp
)

target_include_directories(tor_to_me
    PRIVATE
        ${CMAKE_SOURCE_DIR}/src
        ${CMAKE_SOURCE_DIR}/ui
)

if(LibtorrentRasterbar_FOUND AND TARGET LibtorrentRasterbar::torrent-rasterbar)
    target_link_libraries(tor_to_me
        PRIVATE
            Boost::program_options
            LibtorrentRasterbar::torrent-rasterbar
            Threads::Threads
    )
else()
    target_include_directories(tor_to_me PRIVATE ${LIBTORRENT_INCLUDE_DIRS})
    target_link_directories(tor_to_me PRIVATE ${LIBTORRENT_LIBRARY_DIRS})
    target_link_libraries(tor_to_me
        PRIVATE
            Boost::program_options
            ${LIBTORRENT_LIBRARIES}
            Threads::Threads
    )
endif()

target_compile_definitions(tor_to_me PRIVATE TOR_TO_ME_VERSION="${PROJECT_VERSION}")

if(WIN32)
    target_compile_definitions(tor_to_me PRIVATE _WIN32_WINNT=0x0A00 WIN32_LEAN_AND_MEAN NOMINMAX)
endif()
if(MSVC)
    target_compile_options(tor_to_me PRIVATE /utf-8)
    configure_file(packaging/windows/version.rc.in version.rc @ONLY)
    target_sources(tor_to_me PRIVATE packaging/windows/tor_to_me.manifest ${CMAKE_CURRENT_BINARY_DIR}/version.rc)
    # Ship the Visual C++ runtime next to the app, as many PCs do not have it
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION bin)
    include(InstallRequiredSystemLibraries)
endif()

# Developer tool: try piece map styles with made-up data (not installed)
option(BUILD_PIECE_MAP_DEMO "Build the piece map style demo" OFF)
if(BUILD_PIECE_MAP_DEMO)
    add_executable(piece_map_demo tools/piece_map_demo.cpp
        ui/display.cpp ui/peer_table.cpp ui/piece_map.cpp ui/progress_bar.cpp
        src/config.cpp src/terminal_input.cpp src/terminal_size.cpp)
    target_include_directories(piece_map_demo PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/ui)
endif()

install(TARGETS tor_to_me RUNTIME DESTINATION bin)
install(FILES README.md LICENCE.md THIRD_PARTY_LICENSES.md DESTINATION share/doc/tor_to_me)
if(UNIX AND NOT APPLE)
    # App menu entry and logo
    install(FILES packaging/linux/tor_to_me.desktop DESTINATION share/applications)
    foreach(size 16 24 32 48 64 128 256 512)
        install(FILES assets/icons/${size}.png
            DESTINATION share/icons/hicolor/${size}x${size}/apps RENAME tor_to_me.png)
    endforeach()
endif()

# Packaging (CPack): DEB (Debian/Ubuntu), RPM (Fedora/RHEL), TGZ, ZIP
set(CPACK_PACKAGE_NAME "tor_to_me")
set(CPACK_PACKAGE_VENDOR "ShivanshRajput")
set(CPACK_PACKAGE_CONTACT "ShivanshRajput <https://github.com/ShivanshRajput/TorToMe>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Lightweight interactive terminal BitTorrent client")
set(CPACK_PACKAGE_DESCRIPTION "tor_to_me is a lightweight, interactive C++17 terminal BitTorrent client built with libtorrent-rasterbar featuring magnet & .torrent support, selective multi-file download UI, fast-resume, ETA/peer table, live keyboard controls, and desktop notifications.")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/ShivanshRajput/TorToMe")
set(CPACK_PACKAGE_VERSION_MAJOR "${PROJECT_VERSION_MAJOR}")
set(CPACK_PACKAGE_VERSION_MINOR "${PROJECT_VERSION_MINOR}")
set(CPACK_PACKAGE_VERSION_PATCH "${PROJECT_VERSION_PATCH}")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_SOURCE_DIR}/LICENCE.md")

if(UNIX AND NOT APPLE)
    set(CPACK_GENERATOR "DEB;TGZ")
    # Debian / Ubuntu
    set(CPACK_DEBIAN_PACKAGE_NAME "tor-to-me") # Debian does not allow underscores
    set(CPACK_DEBIAN_PACKAGE_SECTION "net")
    set(CPACK_DEBIAN_PACKAGE_PRIORITY "optional")
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
    set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "libnotify-bin")
    # Fedora / RHEL (invoke with: cpack -G RPM)
    set(CPACK_RPM_PACKAGE_LICENSE "MIT")
    set(CPACK_RPM_PACKAGE_GROUP "Applications/Internet")
    set(CPACK_RPM_PACKAGE_AUTOREQ ON)
    set(CPACK_RPM_FILE_NAME RPM-DEFAULT)
    # Shared folders that belong to the system, not to this package
    set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION /usr/share/applications /usr/share/icons /usr/share/icons/hicolor)
    foreach(size 16 24 32 48 64 128 256 512)
        list(APPEND CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION
            /usr/share/icons/hicolor/${size}x${size} /usr/share/icons/hicolor/${size}x${size}/apps)
    endforeach()
elseif(WIN32)
    set(CPACK_GENERATOR "ZIP")
else()
    set(CPACK_GENERATOR "TGZ")
endif()

include(CPack)
