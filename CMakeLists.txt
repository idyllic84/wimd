cmake_minimum_required(VERSION 3.24)
project(wimd VERSION 0.1.0 LANGUAGES C CXX)

if(NOT WIN32 OR NOT MSVC)
    message(FATAL_ERROR "wimd requires Windows and an MSVC-compatible toolchain.")
endif()

include(CTest)
include(FetchContent)
option(WIMD_DEV_BUILD "Distinguish local builds from the registered release" OFF)
option(WIMD_MERMAID "Build the offline Mermaid helper with Cargo" ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_compile_options($<$<COMPILE_LANGUAGE:C,CXX>:/utf-8>)

# Use only the parser and entity lookup, not the HTML renderer or CLI.
FetchContent_Declare(md4c
    URL https://codeload.github.com/mity/md4c/tar.gz/refs/tags/release-0.5.3
    URL_HASH SHA256=353c346f376b87c954a13f3415ede2d51264cc61dc5abcd38ff1d2aa0d059b9e
    SOURCE_SUBDIR unused)
FetchContent_MakeAvailable(md4c)

add_library(wimd_reader STATIC
    src/app/reader.cpp
    src/app/reading_bar.cpp
    src/app/navigation.cpp
    src/render/rtf.cpp
    src/render/diagram.cpp
    ${md4c_SOURCE_DIR}/src/md4c.c
    ${md4c_SOURCE_DIR}/src/entity.c)
target_compile_features(wimd_reader PUBLIC cxx_std_17)
target_compile_definitions(wimd_reader PUBLIC UNICODE _UNICODE NOMINMAX)
target_include_directories(wimd_reader PUBLIC src/app src/render PRIVATE ${md4c_SOURCE_DIR}/src)
target_link_libraries(wimd_reader PRIVATE comdlg32 shell32 ole32 oleaut32 windowscodecs shlwapi advapi32 dwmapi)

if(WIMD_DEV_BUILD)
    set(reader_name wimd-dev)
    set(package_dir ".")
else()
    set(reader_name "wimd-${PROJECT_VERSION}")
    set(package_dir "v${PROJECT_VERSION}")
endif()

enable_language(RC)
configure_file(assets/wimd.ico wimd.ico COPYONLY)
configure_file(src/app/version.rc.in version.rc @ONLY)
set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/version.rc" PROPERTIES
    OBJECT_DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/wimd.ico")
add_executable(wimd WIN32 src/app/main.cpp "${CMAKE_CURRENT_BINARY_DIR}/version.rc")
target_link_libraries(wimd PRIVATE wimd_reader)
set_target_properties(wimd PROPERTIES OUTPUT_NAME "${reader_name}")
install(TARGETS wimd RUNTIME DESTINATION "${package_dir}")
install(FILES "${md4c_SOURCE_DIR}/LICENSE.md" DESTINATION "${package_dir}/licenses" RENAME MD4C.md)

if(WIMD_MERMAID)
    find_program(CARGO cargo REQUIRED)
    set(helper "${CMAKE_CURRENT_BINARY_DIR}/cargo/release/wimd-mermaid.exe")
    add_custom_target(wimd_mermaid
        COMMAND "${CARGO}" build --release --locked
            --manifest-path "${CMAKE_CURRENT_SOURCE_DIR}/tools/mermaid/Cargo.toml"
            --target-dir "${CMAKE_CURRENT_BINARY_DIR}/cargo"
        BYPRODUCTS "${helper}"
        VERBATIM)
    add_dependencies(wimd wimd_mermaid)
    add_custom_command(TARGET wimd_mermaid POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:wimd>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${helper}" "$<TARGET_FILE_DIR:wimd>"
        VERBATIM)
    install(PROGRAMS "${helper}" DESTINATION "${package_dir}")
endif()

if(BUILD_TESTING)
    add_executable(wimd_smoke WIN32 tests/reader_smoke.cpp)
    target_link_libraries(wimd_smoke PRIVATE wimd_reader)
    target_compile_definitions(wimd_smoke PRIVATE EXPECTED_DIAGRAMS=$<IF:$<BOOL:${WIMD_MERMAID}>,2,0>)
    add_dependencies(wimd_smoke wimd)
    add_test(NAME reader COMMAND wimd_smoke "${CMAKE_CURRENT_SOURCE_DIR}/examples/中文 sample.md")
    set_tests_properties(reader PROPERTIES TIMEOUT 45)
endif()
