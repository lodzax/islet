cmake_minimum_required(VERSION 3.21)
project(islet VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Qt 6.9 for RectangularShadow; LayerShellQt 6.6 (Plasma 6.6) for setWantsToBeOnActiveScreen.
find_package(Qt6 6.9 REQUIRED COMPONENTS Core Gui Quick DBus Network Sql)
find_package(LayerShellQt 6.6 REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(DBUS1 REQUIRED IMPORTED_TARGET dbus-1)

qt_standard_project_setup(REQUIRES 6.9)
qt_policy(SET QTP0004 NEW)

qt_add_executable(islet
    src/main.cpp
    src/config.h src/config.cpp
    src/shell.h src/shell.cpp
    src/mpris.h src/mpris.cpp
    src/battery.h src/battery.cpp
    src/osd.h src/osd.cpp
    src/busmonitor.h src/busmonitor.cpp
    src/notifications.h src/notifications.cpp
    src/transfers.h src/transfers.cpp
    src/shelf.h src/shelf.cpp
    src/phones.h src/phones.cpp
    src/calendar.h src/calendar.cpp
    src/imageproviders.h src/imageproviders.cpp
)

qt_add_qml_module(islet
    URI Islet
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/Glyph.qml
        qml/RoundImage.qml
        qml/Bars.qml
        qml/BatteryIcon.qml
        qml/IconButton.qml
        qml/ModeView.qml
        qml/ProgressRing.qml
        qml/views/MediaCompact.qml
        qml/views/OsdView.qml
        qml/views/ChargingView.qml
        qml/views/NotificationView.qml
        qml/views/TrackPeek.qml
        qml/views/ExpandedView.qml
        qml/views/HomePage.qml
        qml/views/CalendarPage.qml
        qml/views/ShelfPage.qml
        qml/views/MirrorPage.qml
        qml/views/TransfersPage.qml
        qml/views/TransferCompact.qml
        qml/views/TransferDone.qml
)

target_link_libraries(islet PRIVATE
    Qt6::Core Qt6::Gui Qt6::Quick Qt6::DBus Qt6::Network Qt6::Sql
    LayerShellQt::Interface
    PkgConfig::DBUS1
)

target_compile_definitions(islet PRIVATE PROJECT_VERSION_STRING="${PROJECT_VERSION}")
# No libraries of our own, so the installed binary needs no RPATH.
set_target_properties(islet PROPERTIES INSTALL_RPATH "")

include(GNUInstallDirs)

# Install locations. Distribution packages use the defaults; install.sh points the
# service at ~/.config/systemd/user and skips the license file.
set(ISLET_SYSTEMD_USER_UNIT_DIR "lib/systemd/user" CACHE PATH
    "Where the systemd user unit goes (relative to the prefix, or absolute)")
set(ISLET_LICENSE_FILE "${CMAKE_INSTALL_DATADIR}/licenses/islet/LICENSE" CACHE STRING
    "Install path of the license file, relative to the prefix (empty: don't install it)")

install(TARGETS islet RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

set(BINDIR "${CMAKE_INSTALL_FULL_BINDIR}")
configure_file(packaging/islet.desktop islet.desktop @ONLY)
configure_file(packaging/islet.service islet.service @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/islet.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/islet.service DESTINATION ${ISLET_SYSTEMD_USER_UNIT_DIR})
if(ISLET_LICENSE_FILE)
    get_filename_component(_license_dir "${ISLET_LICENSE_FILE}" DIRECTORY)
    get_filename_component(_license_name "${ISLET_LICENSE_FILE}" NAME)
    install(FILES LICENSE DESTINATION ${_license_dir} RENAME ${_license_name})
endif()

include(cmake/Packaging.cmake)
