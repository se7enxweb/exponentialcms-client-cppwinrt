set(VCPKG_BUILD_TYPE release)   # header-only

vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO se7enxweb/exponentialcms-client-cppwinrt
    REF "v${VERSION}"
    SHA512 9a6869ed37d6a736821663b666f01f6fe8b548280f0608421ccec8db300d7685054d24b9e0951b4e089b9f8a060b93c05eb5f1415d2082a707baca41f40a87c7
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
