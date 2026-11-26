cmake_minimum_required(VERSION 3.21)

file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/../VERSION" ISLAMIC_LIBRARY_VERSION LIMIT_COUNT 1)
string(STRIP "${ISLAMIC_LIBRARY_VERSION}" ISLAMIC_LIBRARY_VERSION)
project(islamic-library-ui VERSION ${ISLAMIC_LIBRARY_VERSION} LANGUAGES CXX)

include(CTest)
include(GNUInstallDirs)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets)
find_program(CARGO_EXECUTABLE cargo REQUIRED)

set(PROJECT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")
set(CORE_TARGET_DIR "${CMAKE_BINARY_DIR}/cargo")

if(CMAKE_BUILD_TYPE MATCHES "^(Release|RelWithDebInfo|MinSizeRel)$")
    set(CARGO_PROFILE "release")
    set(CARGO_PROFILE_FLAG "--release")
else()
    set(CARGO_PROFILE "debug")
    set(CARGO_PROFILE_FLAG "")
endif()

set(CORE_LIB
    "${CORE_TARGET_DIR}/${CARGO_PROFILE}/${CMAKE_SHARED_LIBRARY_PREFIX}islamic_library_core${CMAKE_SHARED_LIBRARY_SUFFIX}")

file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS
    "${PROJECT_ROOT}/crates/core/src/*.rs")

add_custom_command(
    OUTPUT "${CORE_LIB}"
    COMMAND "${CARGO_EXECUTABLE}" build -p islamic-library-core ${CARGO_PROFILE_FLAG}
            --manifest-path "${PROJECT_ROOT}/Cargo.toml"
            --target-dir "${CORE_TARGET_DIR}"
    DEPENDS
        ${CORE_SOURCES}
        "${PROJECT_ROOT}/Cargo.toml"
        "${PROJECT_ROOT}/Cargo.lock"
        "${PROJECT_ROOT}/crates/core/Cargo.toml"
    WORKING_DIRECTORY "${PROJECT_ROOT}"
    COMMENT "Building Rust islamic-library-core (${CARGO_PROFILE})"
    VERBATIM)
add_custom_target(islamic_core ALL DEPENDS "${CORE_LIB}")

set(UI_SOURCES
    src/main.cpp
    src/Common.cpp
    src/Common.h
    src/Core.cpp
    src/Core.h
    src/DataStore.cpp
    src/DataStore.h
    src/Navigation.h
    src/MainWindow.cpp
    src/MainWindow.h
    src/Sidebar.cpp
    src/Sidebar.h
    src/quran/QuranView.cpp
    src/quran/QuranView.h
    src/hadith/HadithView.cpp
    src/hadith/HadithView.h
    src/reader/ReaderDelegate.cpp
    src/reader/ReaderDelegate.h
    src/reader/ReaderDetailPage.cpp
    src/reader/ReaderDetailPage.h
    src/reader/ReaderModel.cpp
    src/reader/ReaderModel.h
    src/namaz/NamazView.cpp
    src/namaz/NamazView.h
    src/namaz/StepPlayer.cpp
    src/namaz/StepPlayer.h
)

list(REMOVE_ITEM UI_SOURCES src/main.cpp)
add_library(islamic-ui STATIC ${UI_SOURCES})
add_dependencies(islamic-ui islamic_core)
target_include_directories(islamic-ui PUBLIC src)
target_compile_definitions(islamic-ui PUBLIC
    ISLAMIC_LIBRARY_VERSION="${PROJECT_VERSION}"
    ISLAMIC_LIBRARY_SOURCE_DIR="${PROJECT_ROOT}")
target_link_libraries(islamic-ui PUBLIC Qt6::Widgets "${CORE_LIB}")

file(GLOB_RECURSE NAMAZ_IMAGE_FILES CONFIGURE_DEPENDS
    "${PROJECT_ROOT}/assets/images/namaz/*.png")

add_executable(islamic-library src/main.cpp)
target_link_libraries(islamic-library PRIVATE islamic-ui)
qt_add_resources(islamic-library "app_icon"
    PREFIX "/assets"
    BASE "${PROJECT_ROOT}/assets"
    FILES "${PROJECT_ROOT}/assets/app.png")
qt_add_resources(islamic-library "namaz_images"
    PREFIX "/assets/namaz"
    BASE "${PROJECT_ROOT}/assets/images/namaz"
    FILES ${NAMAZ_IMAGE_FILES})

set_target_properties(islamic-library PROPERTIES
    OUTPUT_NAME islamic-library
    BUILD_RPATH "${CORE_TARGET_DIR}/${CARGO_PROFILE};$ORIGIN/../lib"
    INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}")

install(TARGETS islamic-library RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
install(FILES "${CORE_LIB}" DESTINATION "${CMAKE_INSTALL_LIBDIR}")
install(DIRECTORY "${PROJECT_ROOT}/assets/data/"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/islamic-library/data")
install(FILES
    "${PROJECT_ROOT}/packaging/io.github.ikhlasulov.IslamicLibrary.desktop"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
install(FILES
    "${PROJECT_ROOT}/packaging/io.github.ikhlasulov.IslamicLibrary.metainfo.xml"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/metainfo")
foreach(size IN ITEMS 16 22 24 32 48 64 96 128 192 256 512)
    install(FILES
        "${PROJECT_ROOT}/packaging/icons/io.github.ikhlasulov.IslamicLibrary-${size}.png"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps"
        RENAME io.github.ikhlasulov.IslamicLibrary.png)
endforeach()
install(FILES "${PROJECT_ROOT}/LICENSE"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/islamic-library")

if(BUILD_TESTING)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Test)
    add_executable(islamic-library-tests
        tests/tst_library.cpp
        src/Common.cpp
        src/Common.h
        src/Core.cpp
        src/Core.h
        src/DataStore.cpp
        src/DataStore.h)
    add_dependencies(islamic-library-tests islamic_core)
    target_include_directories(islamic-library-tests PRIVATE src)
    target_compile_definitions(islamic-library-tests PRIVATE
        ISLAMIC_LIBRARY_SOURCE_DIR="${PROJECT_ROOT}")
    target_link_libraries(islamic-library-tests PRIVATE
        Qt6::Widgets Qt6::Test "${CORE_LIB}")
    set_target_properties(islamic-library-tests PROPERTIES
        BUILD_RPATH "${CORE_TARGET_DIR}/${CARGO_PROFILE};$ORIGIN/../lib")
    add_test(NAME islamic-library-tests COMMAND islamic-library-tests)
    set_tests_properties(islamic-library-tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;ISLAMIC_LIBRARY_DATA_DIR=${PROJECT_ROOT}/assets/data")

    add_executable(islamic-library-ui-tests tests/tst_ui.cpp)
    target_link_libraries(islamic-library-ui-tests PRIVATE islamic-ui Qt6::Test)
    qt_add_resources(islamic-library-ui-tests "test_app_icon"
        PREFIX "/assets"
        BASE "${PROJECT_ROOT}/assets"
        FILES "${PROJECT_ROOT}/assets/app.png")
    qt_add_resources(islamic-library-ui-tests "test_namaz_images"
        PREFIX "/assets/namaz"
        BASE "${PROJECT_ROOT}/assets/images/namaz"
        FILES ${NAMAZ_IMAGE_FILES})
    set_target_properties(islamic-library-ui-tests PROPERTIES
        BUILD_RPATH "${CORE_TARGET_DIR}/${CARGO_PROFILE};$ORIGIN/../lib")
    add_test(NAME islamic-library-ui-tests COMMAND islamic-library-ui-tests)
    set_tests_properties(islamic-library-ui-tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;ISLAMIC_LIBRARY_DATA_DIR=${PROJECT_ROOT}/assets/data;ISLAMIC_LIBRARY_CONFIG_DIR=${CMAKE_BINARY_DIR}/test-config")
endif()
