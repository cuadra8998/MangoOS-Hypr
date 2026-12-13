# SPDX-License-Identifier: GPL-3.0-or-later
# A drop-in org.kde.taskmanager, org.kde.pipewire and
# org.kde.mac.tahoe.launcher for Hyprland, so the MangoOS dock, Finder and
# System Settings build and run without Plasma or Tahoe.
cmake_minimum_required(VERSION 3.20)

project(mangoos-hypr-taskmodel VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.6 REQUIRED COMPONENTS Core Gui Qml Quick Network)
find_package(KF6Service REQUIRED)

qt_standard_project_setup(REQUIRES 6.6)

include(GNUInstallDirs)
set(QML_INSTALL_DIR "${CMAKE_INSTALL_LIBDIR}/qt6/qml")

# Qt generates <target>_qmltyperegistrations.cpp and includes each header that
# declares a QML_ELEMENT. Which form it writes that include in — "src/foo.h"
# or plain "foo.h" — varies by Qt version, so both the project root and src/
# go on the include path. Without this the generated file compiles with no
# declarations in scope and every registration fails to deduce its template
# argument.
set(_mangoos_includes
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

# Registered under Plasma's and Tahoe's own URIs on purpose: the apps'
# `import org.kde.taskmanager` and `import org.kde.mac.tahoe.launcher` then
# resolve here, and their QML needs no edits.
qt_add_qml_module(mangoostaskmanager
    URI org.kde.taskmanager
    VERSION 1.0
    PLUGIN_TARGET mangoostaskmanager
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/org/kde/taskmanager
    SOURCES
        src/hypripc.cpp
        src/hypripc.h
        src/tasksmodel.cpp
        src/tasksmodel.h
        src/desktopinfo.cpp
        src/desktopinfo.h
)

target_include_directories(mangoostaskmanager PRIVATE ${_mangoos_includes})
target_link_libraries(mangoostaskmanager PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Network
    KF6::Service
)

# The glass / input-mask component the apps instantiate as Native.ControlGlass.
qt_add_qml_module(mangoostahoelauncher
    URI org.kde.mac.tahoe.launcher
    VERSION 1.0
    PLUGIN_TARGET mangoostahoelauncher
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/org/kde/mac/tahoe/launcher
    SOURCES
        src/controlglass.cpp
        src/controlglass.h
)

target_include_directories(mangoostahoelauncher PRIVATE ${_mangoos_includes})
target_link_libraries(mangoostahoelauncher PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick
)

# A minimal org.kde.pipewire: PipeWireSourceItem exists so the dock's Loader
# resolves, and draws nothing until Hyprland's toplevel-export is wired up.
qt_add_qml_module(mangoospipewire
    URI org.kde.pipewire
    VERSION 1.0
    PLUGIN_TARGET mangoospipewire
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/org/kde/pipewire
    QML_FILES
        qml/PipeWireSourceItem.qml
)

target_link_libraries(mangoospipewire PRIVATE
    Qt6::Core Qt6::Qml Qt6::Quick
)

# qt_add_qml_module puts the plugin .so, qmldir, .qmltypes and any .qml for
# each module into its OUTPUT_DIRECTORY. Installing those directories wholesale
# keeps every file that belongs to a module together, instead of naming each
# generated artefact and breaking when Qt renames one.
install(DIRECTORY "${CMAKE_BINARY_DIR}/qml/"
        DESTINATION "${QML_INSTALL_DIR}")
