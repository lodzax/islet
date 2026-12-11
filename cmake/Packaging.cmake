# Binary packages for Debian/Ubuntu and Fedora:
#   cmake -B build -DCMAKE_INSTALL_PREFIX=/usr && cmake --build build
#   cd build && cpack -G DEB    (or -G RPM)
# Arch Linux uses packaging/arch/PKGBUILD instead. packaging/ci.sh drives all three.

set(CPACK_PACKAGE_NAME islet)
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_VENDOR "Lloyd Magora")
set(CPACK_PACKAGE_CONTACT "Lloyd Magora <35598651+lodzax@users.noreply.github.com>")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/lodzax/islet")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Dynamic Island style notch for KDE Plasma 6")
set(CPACK_PACKAGE_DESCRIPTION
    "Islet sits flush with the top edge of the screen and shows media, notifications, volume and brightness changes, charging, file transfers and downloads. Hovering it opens a calendar, a drag-and-drop file shelf and a webcam mirror.")
set(CPACK_RESOURCE_FILE_LICENSE "${PROJECT_SOURCE_DIR}/LICENSE")
# The desktop entry and service hard-code the configured bin dir, so package what was configured.
set(CPACK_PACKAGING_INSTALL_PREFIX "${CMAKE_INSTALL_PREFIX}")
set(CPACK_STRIP_FILES ON)

# Debian / Ubuntu. Library dependencies come from dpkg-shlibdeps; QML modules and the
# Wayland platform plugin are loaded at runtime, so they are listed by hand.
# FILE_NAME, SHLIBDEPS and RELEASE can be overridden with -D (packaging/ci.sh does).
if(NOT CPACK_DEBIAN_FILE_NAME)
    set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
endif()
if(NOT DEFINED CPACK_DEBIAN_PACKAGE_SHLIBDEPS)
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
endif()
set(CPACK_DEBIAN_PACKAGE_SECTION kde)
set(CPACK_DEBIAN_PACKAGE_DEPENDS
    "qt6-wayland, qml6-module-qtquick, qml6-module-qtquick-effects, qml6-module-qtquick-shapes, qml6-module-qtqml-workerscript, dbus")
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "qml6-module-qtmultimedia, kdeconnect")
if(NOT CPACK_DEBIAN_PACKAGE_RELEASE)
    set(CPACK_DEBIAN_PACKAGE_RELEASE 1)
endif()

# Fedora. Library dependencies are found automatically by rpmbuild.
set(CPACK_RPM_FILE_NAME RPM-DEFAULT)
set(CPACK_RPM_PACKAGE_LICENSE MIT)
set(CPACK_RPM_PACKAGE_URL "${CPACK_PACKAGE_HOMEPAGE_URL}")
set(CPACK_RPM_PACKAGE_RELEASE 1)
set(CPACK_RPM_PACKAGE_RELEASE_DIST ON)
set(CPACK_RPM_PACKAGE_REQUIRES "qt6-qtdeclarative, qt6-qtwayland, layer-shell-qt, dbus")
set(CPACK_RPM_PACKAGE_RECOMMENDS "qt6-qtmultimedia, kde-connect")
set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION
    /usr/share/applications /usr/share/licenses /usr/lib/systemd /usr/lib/systemd/user)

include(CPack)
