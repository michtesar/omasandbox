cmake_minimum_required(VERSION 3.21)
project(omasandbox VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 DBus Multimedia Svg OpenGL Test)
find_library(EGL_LIBRARY EGL REQUIRED)

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB omasandbox_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM omasandbox_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(omasandbox_core STATIC ${omasandbox_sources})
target_include_directories(omasandbox_core PUBLIC src)
target_link_libraries(omasandbox_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus
  Qt6::Multimedia Qt6::OpenGL ${EGL_LIBRARY})
target_compile_definitions(omasandbox_core PUBLIC OMASANDBOX_VERSION="${PROJECT_VERSION}")
target_compile_options(omasandbox_core PUBLIC -Wall -Wextra)

add_executable(omasandbox src/main.cpp src/resources.qrc)
target_link_libraries(omasandbox PRIVATE omasandbox_core)

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
add_executable(omasandbox_tests tests/omasandbox_tests.cpp src/resources.qrc)
target_link_libraries(omasandbox_tests PRIVATE omasandbox_core Qt6::Test)
add_test(NAME omasandbox_tests COMMAND omasandbox_tests)
set_tests_properties(omasandbox_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
add_test(NAME elements COMMAND omasandbox check)
add_test(NAME translations COMMAND ${CMAKE_SOURCE_DIR}/scripts/i18n-sync.py --check)

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS omasandbox RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/omasandbox.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/omasandbox.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/omasandbox)
