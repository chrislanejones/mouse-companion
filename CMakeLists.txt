cmake_minimum_required(VERSION 3.22)
project(mouse-companion VERSION 0.6.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

include(GNUInstallDirs)
find_package(Qt6 6.6 REQUIRED COMPONENTS Widgets DBus Test)
find_package(KF6GlobalAccel REQUIRED)
find_package(KF6GuiAddons 6.12 REQUIRED)
find_package(KF6Config REQUIRED)
find_package(KF6ColorScheme 6.6 REQUIRED)
find_package(PlasmaWaylandProtocols REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(WaylandClient REQUIRED IMPORTED_TARGET wayland-client)
pkg_check_modules(Xkb REQUIRED IMPORTED_TARGET xkbcommon)
find_program(WAYLAND_SCANNER wayland-scanner REQUIRED)

set(FAKE_INPUT ${PLASMA_WAYLAND_PROTOCOLS_DIR}/fake-input.xml)
add_custom_command(
  OUTPUT fake-input-client.h fake-input.c
  COMMAND ${WAYLAND_SCANNER} client-header ${FAKE_INPUT} fake-input-client.h
  COMMAND ${WAYLAND_SCANNER} private-code ${FAKE_INPUT} fake-input.c
  DEPENDS ${FAKE_INPUT})

add_library(companion STATIC
  src/awake.cpp src/emoji.cpp src/history.cpp src/keyboard.cpp src/kwin.cpp src/ocr.cpp
  src/pictures.cpp src/workspaces.cpp src/remaps.cpp
  fake-input.c fake-input-client.h)
target_include_directories(companion PUBLIC src ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(companion PUBLIC
  Qt6::Widgets Qt6::DBus KF6::GuiAddons KF6::ConfigCore PkgConfig::WaylandClient PkgConfig::Xkb)
target_compile_options(companion PUBLIC $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra>)

add_executable(mouse-companion
  src/main.cpp src/app.cpp src/popup.cpp src/clipboardpage.cpp
  src/gridpage.cpp src/emojipage.cpp src/accentspage.cpp
  src/zonespage.cpp src/textpage.cpp src/settingspage.cpp
  src/workspacespage.cpp src/toolspage.cpp src/ruler.cpp src/resizedialog.cpp
  src/keysdialog.cpp data/resources.qrc)
target_link_libraries(mouse-companion PRIVATE companion KF6::GlobalAccel KF6::ColorScheme)

enable_testing()
add_executable(unit tests/unit.cpp data/resources.qrc)
target_link_libraries(unit PRIVATE companion Qt6::Test)
add_test(NAME unit COMMAND unit -platform offscreen)

set(BIN ${CMAKE_INSTALL_FULL_BINDIR}/mouse-companion)
configure_file(data/mouse-companion.desktop.in mouse-companion.desktop @ONLY)
configure_file(data/mouse-companion-ocr.desktop.in mouse-companion-ocr.desktop @ONLY)
configure_file(data/mouse-companion-resize.desktop.in mouse-companion-resize.desktop @ONLY)
install(TARGETS mouse-companion)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/mouse-companion.desktop
  DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
# Dolphin ignores right-click menu files that are not executable.
install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/mouse-companion-ocr.desktop
    ${CMAKE_CURRENT_BINARY_DIR}/mouse-companion-resize.desktop
  DESTINATION ${CMAKE_INSTALL_DATADIR}/kio/servicemenus)
install(FILES data/mouse-companion.svg
  DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
