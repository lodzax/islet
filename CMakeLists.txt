cmake_minimum_required(VERSION 3.21)
project(islet VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.7 REQUIRED COMPONENTS Core Gui Quick DBus Network Sql)
find_package(LayerShellQt REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(DBUS1 REQUIRED IMPORTED_TARGET dbus-1)

qt_standard_project_setup(REQUIRES 6.7)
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

install(TARGETS islet RUNTIME DESTINATION bin)

target_compile_definitions(islet PRIVATE PROJECT_VERSION_STRING="${PROJECT_VERSION}")
