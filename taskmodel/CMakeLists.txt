# SPDX-License-Identifier: GPL-3.0-or-later
# A drop-in org.kde.taskmanager (and a stub org.kde.pipewire) for Hyprland,
# so the MangoOS dock builds and runs without Plasma.
cmake_minimum_required(VERSION 3.20)

project(mangoos-hypr-taskmodel VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.6 REQUIRED COMPONENTS Core Gui Qml Quick Network)
find_package(KF6Service REQUIRED)

qt_standard_project_setup(REQUIRES 6.6)

# Registered under Plasma's URI on purpose: the dock's `import
# org.kde.taskmanager` then resolves here, and its QML needs no edits.
qt_add_qml_module(mangoostaskmanager
    URI org.kde.taskmanager
    VERSION 1.0
    PLUGIN_TARGET mangoostaskmanager
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/org/kde/taskmanager
    SOURCES
        src/hypripc.cpp
        src/hypripc.h
        src/tasksmodel.cpp
        src/tasksmodel.h
        src/desktopinfo.cpp
        src/desktopinfo.h
)

# The glass/input-mask component the dock, Finder and System Settings all
# instantiate as Native.ControlGlass.
qt_add_qml_module(mangoostahoelauncher
    URI org.kde.mac.tahoe.launcher
    VERSION 1.0
    PLUGIN_TARGET mangoostahoelauncher
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/org/kde/mac/tahoe/launcher
    SOURCES
        src/controlglass.cpp
        src/controlglass.h
)

target_link_libraries(mangoostahoelauncher PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick
)

# TasksModel is registered by hand because it is a QAbstractItemModel whose
# enums the dock compares against (TaskManager.TasksModel.GroupApplications).
qt_target_qml_sources(mangoostaskmanager)

target_link_libraries(mangoostaskmanager PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Network
    KF6::Service
)

# A minimal org.kde.pipewire: PipeWireSourceItem exists so the dock's Loader
# resolves, and draws nothing until Hyprland's toplevel-export is wired up.
qt_add_qml_module(mangoospipewire
    URI org.kde.pipewire
    VERSION 1.0
    PLUGIN_TARGET mangoospipewire
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/org/kde/pipewire
    QML_FILES
        qml/PipeWireSourceItem.qml
)

include(GNUInstallDirs)
set(QML_INSTALL_DIR "${CMAKE_INSTALL_LIBDIR}/qt6/qml")

install(TARGETS mangoostaskmanager
        DESTINATION "${QML_INSTALL_DIR}/org/kde/taskmanager")
install(FILES "${CMAKE_BINARY_DIR}/org/kde/taskmanager/qmldir"
              "${CMAKE_BINARY_DIR}/org/kde/taskmanager/mangoostaskmanager.qmltypes"
        DESTINATION "${QML_INSTALL_DIR}/org/kde/taskmanager")

install(TARGETS mangoospipewire
        DESTINATION "${QML_INSTALL_DIR}/org/kde/pipewire")
install(DIRECTORY "${CMAKE_BINARY_DIR}/org/kde/pipewire/"
        DESTINATION "${QML_INSTALL_DIR}/org/kde/pipewire")

install(TARGETS mangoostahoelauncher
        DESTINATION "${QML_INSTALL_DIR}/org/kde/mac/tahoe/launcher")
install(DIRECTORY "${CMAKE_BINARY_DIR}/org/kde/mac/tahoe/launcher/"
        DESTINATION "${QML_INSTALL_DIR}/org/kde/mac/tahoe/launcher")
