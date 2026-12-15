# SPDX-License-Identifier: GPL-3.0-or-later
# Forge3D Lumen: the companion app for colour pictures printed in see-through filaments, to
# hold up to the light. The same engine and shell as Forge3D; its own window, version and
# releases.

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

configure_file(BuildInfo.h.in ${CMAKE_CURRENT_BINARY_DIR}/generated/BuildInfo.h @ONLY)

add_executable(Lumen WIN32
    main.cpp
    LumenWindow.h
    LumenWindow.cpp
    SettingsPanel.h
    SettingsPanel.cpp
    lumen.qrc
)
# Forge3D Lumen.exe
set_target_properties(Lumen PROPERTIES OUTPUT_NAME "Forge3D Lumen")
if(WIN32)
    target_sources(Lumen PRIVATE Lumen.rc)
endif()

target_include_directories(Lumen PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}/generated
)
target_link_libraries(Lumen PRIVATE
    Forge3D::core
    Forge3D::view
    Forge3D::shell
    Qt6::Widgets
    Qt6::OpenGLWidgets
    Qt6::Network
)
