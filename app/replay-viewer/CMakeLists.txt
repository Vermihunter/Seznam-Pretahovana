find_package(PkgConfig REQUIRED)
pkg_check_modules(GTKMM REQUIRED IMPORTED_TARGET gtkmm-3.0>=3.24)
find_program(GLIB_COMPILE_RESOURCES glib-compile-resources REQUIRED)

set(resources "${CMAKE_CURRENT_BINARY_DIR}/replay-resources.c")
add_custom_command(
    OUTPUT "${resources}"
    COMMAND "${GLIB_COMPILE_RESOURCES}" replay.gresource.xml
            --generate-source --target "${resources}"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    DEPENDS replay.gresource.xml replay-window.ui replay-page.ui catalog-page.ui collection-row.ui open-game.ui
    VERBATIM)

add_executable(replay-viewer main.cpp catalog_page.cpp board_view.cpp "${resources}")
target_link_libraries(replay-viewer PRIVATE pretahovana_replay PkgConfig::GTKMM)
