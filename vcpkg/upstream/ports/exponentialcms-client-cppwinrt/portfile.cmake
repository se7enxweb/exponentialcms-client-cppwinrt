set(VCPKG_BUILD_TYPE release)   # header-only

vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO se7enxweb/exponentialcms-client-cppwinrt
    REF "v${VERSION}"
    SHA512 0
    HEAD_REF main
)

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        -DEXP_BUILD_EXAMPLES=OFF
        -DEXP_BUILD_TESTS=OFF
)
vcpkg_cmake_install()
vcpkg_cmake_config_fixup(CONFIG_PATH share/exponentialcms-client-cppwinrt)

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE-MIT" "${SOURCE_PATH}/LICENSE-LGPL-2.1-or-later"
                                  "${SOURCE_PATH}/LICENSE-GPL-2.0-or-later")
file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/usage" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}")
