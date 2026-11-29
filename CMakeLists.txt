cmake_minimum_required(VERSION 3.16)
project(gxde-requ VERSION 1.0 LANGUAGES C CXX)

set(CMAKE_INCLUDE_CURRENT_DIR ON)

# Set up AUTOMOC and some sensible defaults for runtime execution
# When using Qt 6.3, you can replace the code block below with
# qt_standard_project_setup()
set(CMAKE_AUTOMOC ON)
include(GNUInstallDirs)

find_package(QT NAMES Qt6 REQUIRED COMPONENTS Core)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Gui)
find_package(Qt${QT_VERSION_MAJOR} OPTIONAL_COMPONENTS DBus Widgets)
find_package(LayerShellQt)
find_package(Dtk2widget REQUIRED)
find_package(Dtk6Core REQUIRED)

qt_add_executable(gxde-requ WIN32 MACOSX_BUNDLE
    src/main.cpp
    src/requ/requ.cpp
    src/requ/requ.h
    src/widget/widget.cpp
    src/widget/widget.h
)

target_compile_definitions(gxde-requ PRIVATE
    QT_DEPRECATED_WARNINGS
)

target_link_libraries(gxde-requ PRIVATE
    Qt::Core
    Qt::Gui
    ${Dtk2widget_LIBRARIES}
    Dtk6::Core
)

if(LINUX)
    target_link_libraries(gxde-requ PRIVATE
        Qt::DBus
    )
endif()

if((QT_VERSION_MAJOR GREATER 4))
    target_link_libraries(gxde-requ PRIVATE
        Qt::Widgets
    )
endif()

if(LayerShellQt_FOUND)
    target_link_libraries(gxde-requ PRIVATE
        LayerShellQt::Interface
    )
    target_compile_definitions(gxde-requ PRIVATE
        USE_LAYER_SHELL
    )
endif()

# 关闭屏幕用的 Wayland DPMS 小客户端（org_kde_kwin_dpms，flakewm/GXDE 支持）。
# 缺少 Wayland 开发文件时不构建，close_screen 会回退到其他方式。
find_program(WAYLAND_SCANNER NAMES wayland-scanner)
find_path(WAYLAND_CLIENT_INCLUDE_DIR NAMES wayland-client.h)
find_library(WAYLAND_CLIENT_LIBRARY NAMES wayland-client)

if(WAYLAND_SCANNER AND WAYLAND_CLIENT_INCLUDE_DIR AND WAYLAND_CLIENT_LIBRARY)
    set(DPMS_PROTOCOL ${CMAKE_CURRENT_SOURCE_DIR}/protocols/dpms.xml)
    set(DPMS_HEADER ${CMAKE_CURRENT_BINARY_DIR}/dpms-client-protocol.h)
    set(DPMS_SOURCE ${CMAKE_CURRENT_BINARY_DIR}/dpms-protocol.c)

    add_custom_command(
        OUTPUT ${DPMS_HEADER}
        COMMAND ${WAYLAND_SCANNER} client-header ${DPMS_PROTOCOL} ${DPMS_HEADER}
        DEPENDS ${DPMS_PROTOCOL}
        VERBATIM
    )
    add_custom_command(
        OUTPUT ${DPMS_SOURCE}
        COMMAND ${WAYLAND_SCANNER} private-code ${DPMS_PROTOCOL} ${DPMS_SOURCE}
        DEPENDS ${DPMS_PROTOCOL}
        VERBATIM
    )

    add_executable(wl-dpms
        libexec/wl-dpms.c
        ${DPMS_SOURCE}
        ${DPMS_HEADER}
    )
    set_target_properties(wl-dpms PROPERTIES AUTOMOC OFF)
    target_include_directories(wl-dpms PRIVATE
        ${CMAKE_CURRENT_BINARY_DIR}
        ${WAYLAND_CLIENT_INCLUDE_DIR}
    )
    target_link_libraries(wl-dpms PRIVATE ${WAYLAND_CLIENT_LIBRARY})

    install(TARGETS wl-dpms
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}/../libexec/gxde-requ/bin
    )
else()
    message(WARNING "wayland-scanner or libwayland-client not found; "
                    "close_screen will not be able to turn off the screen on Wayland")
endif()

install(FILES k9/gxde-requ.edging DESTINATION ${CMAKE_INSTALL_BINDIR}/../share/gxde-k9/edging)
install(FILES bin/gxde-requ-setter DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES
    libexec/close_screen
    libexec/close_window
    DESTINATION ${CMAKE_INSTALL_BINDIR}/../libexec/gxde-requ/bin
)


install(TARGETS gxde-requ
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
