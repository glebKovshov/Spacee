cmake_minimum_required(VERSION 3.20)

project(
    Spacee
    VERSION 0.1.0
    LANGUAGES CXX
)

option(SPACEE_BUILD_APP "Build the Spacee bootstrap executable" ON)
option(SPACEE_USE_QT "Build Spacee with a Qt Widgets UI when Qt is available" ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(SPACEE_QT_WIDGETS_TARGET "")
set(SPACEE_QT_PACKAGE "")
set(SPACEE_QT_BIN_DIR "")

if(SPACEE_USE_QT)
    find_package(Qt6 QUIET COMPONENTS Widgets)
    if(Qt6_FOUND)
        set(SPACEE_QT_WIDGETS_TARGET Qt6::Widgets)
        set(SPACEE_QT_PACKAGE "Qt6")
        if(TARGET Qt6::qmake)
            get_target_property(SPACEE_QMAKE_EXECUTABLE Qt6::qmake IMPORTED_LOCATION)
            get_filename_component(SPACEE_QT_BIN_DIR "${SPACEE_QMAKE_EXECUTABLE}" DIRECTORY)
        endif()
    else()
        find_package(Qt5 QUIET COMPONENTS Widgets)
        if(Qt5_FOUND)
            set(SPACEE_QT_WIDGETS_TARGET Qt5::Widgets)
            set(SPACEE_QT_PACKAGE "Qt5")
            if(TARGET Qt5::qmake)
                get_target_property(SPACEE_QMAKE_EXECUTABLE Qt5::qmake IMPORTED_LOCATION)
                get_filename_component(SPACEE_QT_BIN_DIR "${SPACEE_QMAKE_EXECUTABLE}" DIRECTORY)
            endif()
        endif()
    endif()
endif()

if(SPACEE_QT_WIDGETS_TARGET AND SPACEE_QT_BIN_DIR)
    if(SPACEE_QT_BIN_DIR)
        file(TO_CMAKE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/qt" SPACEE_LOCAL_QT_ROOT)
        file(TO_CMAKE_PATH "${SPACEE_QT_BIN_DIR}" SPACEE_QT_BIN_DIR_NORMALIZED)
        string(FIND "${SPACEE_QT_BIN_DIR_NORMALIZED}" "${SPACEE_LOCAL_QT_ROOT}" SPACEE_LOCAL_QT_INDEX)

        if(SPACEE_LOCAL_QT_INDEX EQUAL 0)
            set(SPACEE_QT_CONF_PATH "${SPACEE_QT_BIN_DIR}/qt.conf")
            if(NOT EXISTS "${SPACEE_QT_CONF_PATH}")
                file(WRITE "${SPACEE_QT_CONF_PATH}" "[Paths]\nPrefix=..\n")
                message(STATUS "Spacee UI: created local Qt relocation config at ${SPACEE_QT_CONF_PATH}")
            endif()
        endif()
    endif()
endif()

if(WIN32 AND SPACEE_QT_WIDGETS_TARGET)
    find_program(SPACEE_WINDEPLOYQT_TOOL
        NAMES windeployqt
        HINTS
            "${SPACEE_QT_BIN_DIR}"
            "${CMAKE_CURRENT_SOURCE_DIR}/qt/5.9.9/msvc_64/bin"
        PATH_SUFFIXES bin
    )
elseif(APPLE AND SPACEE_QT_WIDGETS_TARGET)
    find_program(SPACEE_MACDEPLOYQT_TOOL
        NAMES macdeployqt
        HINTS
            "${SPACEE_QT_BIN_DIR}"
            "${CMAKE_CURRENT_SOURCE_DIR}/qt/5.9.9/clang_64/bin"
        PATH_SUFFIXES bin
    )
endif()

add_library(spacee_disk
    src/disk/DiskServiceFactory.cpp
    src/disk/OperationPlanner.cpp
    src/disk/OperationValidation.hpp
    src/disk/PlatformDiskService.hpp
    src/disk/VolumeLookup.hpp
)

target_include_directories(spacee_disk
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

if(WIN32)
    target_sources(spacee_disk PRIVATE src/disk/WindowsDiskService.cpp)
    target_compile_definitions(spacee_disk PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
elseif(APPLE)
    target_sources(spacee_disk PRIVATE src/disk/MacOSDiskService.cpp)
elseif(UNIX)
    target_sources(spacee_disk PRIVATE src/disk/LinuxDiskService.cpp)
else()
    target_sources(spacee_disk PRIVATE src/disk/UnsupportedDiskService.cpp)
endif()

add_library(spacee_ui
    src/ui/HeadlessUiHost.cpp
    src/ui/HeadlessUiHost.hpp
    src/ui/Theme.cpp
    src/ui/UiHostFactory.cpp
)

if(SPACEE_QT_WIDGETS_TARGET)
    target_sources(spacee_ui
        PRIVATE
            src/ui/qt/QtUiHost.cpp
            src/ui/qt/QtUiHost.hpp
    )
    target_link_libraries(spacee_ui PRIVATE ${SPACEE_QT_WIDGETS_TARGET})
    target_compile_definitions(spacee_ui PRIVATE SPACEE_WITH_QT)
    message(STATUS "Spacee UI: Qt Widgets enabled (${SPACEE_QT_PACKAGE})")
else()
    message(STATUS "Spacee UI: Qt not found, using headless UI host")
endif()

target_include_directories(spacee_ui
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

foreach(spacee_target IN ITEMS spacee_disk spacee_ui)
    if(MSVC)
        target_compile_options(${spacee_target} PRIVATE /W4)
    else()
        target_compile_options(${spacee_target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()

if(SPACEE_BUILD_APP)
    add_executable(spacee src/app/main.cpp)
    target_link_libraries(spacee PRIVATE spacee_disk spacee_ui)

    if(SPACEE_QT_WIDGETS_TARGET AND APPLE)
        set_target_properties(spacee PROPERTIES
            MACOSX_BUNDLE ON
            MACOSX_BUNDLE_BUNDLE_NAME "Spacee"
            MACOSX_BUNDLE_GUI_IDENTIFIER "dev.spacee.Spacee"
            MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
            MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        )
    endif()

    if(SPACEE_QT_WIDGETS_TARGET AND WIN32 AND TARGET Qt6::EntryPoint)
        set_target_properties(spacee PROPERTIES WIN32_EXECUTABLE ON)
        target_link_libraries(spacee PRIVATE Qt6::EntryPoint)
    elseif(SPACEE_QT_WIDGETS_TARGET AND WIN32 AND TARGET Qt5::WinMain)
        set_target_properties(spacee PROPERTIES WIN32_EXECUTABLE ON)
        target_link_libraries(spacee PRIVATE Qt5::WinMain)
    endif()

    if(SPACEE_WINDEPLOYQT_TOOL)
        add_custom_command(TARGET spacee POST_BUILD
            COMMAND
                "${CMAKE_COMMAND}" -E env "PATH=${SPACEE_QT_BIN_DIR}"
                "${SPACEE_WINDEPLOYQT_TOOL}"
                --force
                --no-translations
                --no-system-d3d-compiler
                "$<IF:$<CONFIG:Debug>,--debug,--release>"
                "$<TARGET_FILE:spacee>"
            COMMENT "Deploying Qt runtime with windeployqt"
            VERBATIM
        )
        message(STATUS "Spacee UI: windeployqt found at ${SPACEE_WINDEPLOYQT_TOOL}")
    elseif(SPACEE_QT_WIDGETS_TARGET AND WIN32)
        message(STATUS "Spacee UI: windeployqt not found, Qt runtime will not be copied after build")
    endif()

    if(SPACEE_MACDEPLOYQT_TOOL)
        add_custom_command(TARGET spacee POST_BUILD
            COMMAND
                "${CMAKE_COMMAND}" -E env "PATH=${SPACEE_QT_BIN_DIR}:$ENV{PATH}"
                "${SPACEE_MACDEPLOYQT_TOOL}"
                "$<TARGET_BUNDLE_DIR:spacee>"
                -verbose=1
            COMMENT "Deploying Qt runtime with macdeployqt"
            VERBATIM
        )
        message(STATUS "Spacee UI: macdeployqt found at ${SPACEE_MACDEPLOYQT_TOOL}")
    elseif(SPACEE_QT_WIDGETS_TARGET AND APPLE)
        message(STATUS "Spacee UI: macdeployqt not found, Qt frameworks will not be copied into the app bundle")
    endif()

    if(MSVC)
        target_compile_options(spacee PRIVATE /W4)
    else()
        target_compile_options(spacee PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()
