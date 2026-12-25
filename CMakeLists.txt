cmake_minimum_required(VERSION 3.22)

project(madqt VERSION 0.1.0 LANGUAGES CXX)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "madqt is Linux-only.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Corrosion QUIET)
if(NOT Corrosion_FOUND)
    include(FetchContent)
    FetchContent_Declare(
        Corrosion
        GIT_REPOSITORY https://github.com/corrosion-rs/corrosion.git
        GIT_TAG 1499b14e4906a2890f5cee1547c8848db261753d
    )
    FetchContent_MakeAvailable(Corrosion)
endif()

find_package(QT NAMES Qt6 REQUIRED COMPONENTS Widgets WebEngineWidgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets WebEngineWidgets)

if(QT_VERSION_MAJOR EQUAL 6 AND COMMAND qt_standard_project_setup)
    qt_standard_project_setup()
endif()

corrosion_import_crate(
    MANIFEST_PATH rust/Cargo.toml
    PROFILE release
    LOCKED
)

corrosion_add_cxxbridge(madqt_rs
        CRATE madqt_markdown_rs
        REGEN_TARGET madqt_rust_regen
        FILES lib.rs
)

# Everything but main(), so tests can link the application code directly.
add_library(madqt_core OBJECT
    src/AppearanceDialog.cpp
    src/AppearanceDialog.h
    src/LinkPolicyWebPage.cpp
    src/LinkPolicyWebPage.h
    src/MainWindow.cpp
    src/MainWindow.h
    src/ManageThemesDialog.cpp
    src/ManageThemesDialog.h
    src/MarkdownAppearance.cpp
    src/MarkdownAppearance.h
    src/ResourceSchemeHandler.cpp
    src/ResourceSchemeHandler.h
    src/RustyMarkdown.cpp
    src/RustyMarkdown.h
    src/Theme.h
    src/ThemeManager.cpp
    src/ThemeManager.h
    src/TocPanel.cpp
    src/TocPanel.h
    resources/fonts.qrc
    resources/icons.qrc
    resources/scripts.qrc
)

add_executable(madqt src/main.cpp)

configure_file(src/Version.h.in "${CMAKE_CURRENT_BINARY_DIR}/generated/Version.h" @ONLY)

target_include_directories(madqt_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_BINARY_DIR}/generated"
)

target_link_libraries(madqt_core PUBLIC
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::WebEngineWidgets
    madqt_rs
    dl pthread m
)

target_link_libraries(madqt PRIVATE madqt_core)

target_compile_features(madqt_core PUBLIC cxx_std_20)

target_compile_options(madqt_core PUBLIC
    -Wall
    -Wextra
    -Wpedantic
)

include(GNUInstallDirs)

install(TARGETS madqt
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(FILES packaging/org.xeyes.madqt.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)

install(FILES packaging/org.xeyes.madqt.svg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
)

# Refresh the desktop database (mimeinfo.cache, for the text/markdown
# association) and the icon cache on real installs; packaging tools set
# DESTDIR and run these themselves.
install(CODE [[
    if("$ENV{DESTDIR}" STREQUAL "")
        find_program(UPDATE_DESKTOP_DATABASE update-desktop-database)
        if(UPDATE_DESKTOP_DATABASE)
            execute_process(COMMAND "${UPDATE_DESKTOP_DATABASE}" "${CMAKE_INSTALL_PREFIX}/share/applications")
        endif()
        find_program(GTK_UPDATE_ICON_CACHE gtk-update-icon-cache)
        if(GTK_UPDATE_ICON_CACHE)
            execute_process(COMMAND "${GTK_UPDATE_ICON_CACHE}" -q -t "${CMAKE_INSTALL_PREFIX}/share/icons/hicolor" ERROR_QUIET)
        endif()
    endif()
]])

include(CTest)
if(BUILD_TESTING)
    add_test(NAME relative-images
        COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/tests/relative-images.sh"
            "${CMAKE_CURRENT_BINARY_DIR}/relative-images-fixture"
            "${CMAKE_CURRENT_SOURCE_DIR}/demo/logo.svg"
            -- "$<TARGET_FILE:madqt>"
    )
    set_tests_properties(relative-images PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/relative-images-config"
        TIMEOUT 120
    )

    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Test)
    add_executable(outline-refresh-test tests/outline-refresh.cpp)
    target_link_libraries(outline-refresh-test PRIVATE madqt_core Qt${QT_VERSION_MAJOR}::Test)
    add_test(NAME outline-refresh COMMAND outline-refresh-test)
    set_tests_properties(outline-refresh PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/outline-refresh-config"
        TIMEOUT 120
    )
endif()

add_subdirectory(flatpak)
