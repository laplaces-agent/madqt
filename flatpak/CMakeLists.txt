configure_file(
    org.xeyes.madqt.yml.in
    org.xeyes.madqt.yml
    @ONLY
)
configure_file(cargo-sources.json cargo-sources.json COPYONLY)

find_program(FLATPAK_BUILDER flatpak-builder)
if(FLATPAK_BUILDER)
    add_custom_target(flatpak
        COMMAND ${FLATPAK_BUILDER}
            --user --install --force-clean
            --state-dir=${CMAKE_CURRENT_BINARY_DIR}/.flatpak-builder
            ${CMAKE_CURRENT_BINARY_DIR}/flatpak-build
            ${CMAKE_CURRENT_BINARY_DIR}/org.xeyes.madqt.yml
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        COMMENT "Building and installing Flatpak (org.xeyes.madqt)"
        VERBATIM
    )
    add_custom_target(flatpak-bundle
        COMMAND sh ${CMAKE_SOURCE_DIR}/flatpak/build-bundle.sh
            -w ${CMAKE_CURRENT_BINARY_DIR}/release
            -o ${CMAKE_BINARY_DIR}/madqt-${PROJECT_VERSION}.flatpak
        COMMENT "Building the distributable Flatpak bundle"
        VERBATIM
    )
else()
    message(STATUS "flatpak-builder not found — 'flatpak' target unavailable")
endif()
