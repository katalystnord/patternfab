cmake_minimum_required(VERSION 3.21)
project(PatternFab VERSION 0.4.0 LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# The GUI is optional, and that is not a preference -- it is the only way to
# build at all on a distribution whose VTK links GUISupportQt against Qt5.
# patternfab-core and patternfab-cli need no Qt widgets and no VTK-Qt bridge,
# so they stay buildable everywhere; only the window needs the two to agree.
option(PATTERNFAB_BUILD_GUI "Build the patternfab-gui application" ON)

# ⚑ ADDRESS AND UNDEFINED-BEHAVIOUR SANITIZERS, for the class no assertion can
# reach. A read or write one element past the end of a vector returns whatever
# sits there and changes nothing downstream: no test can see it, and the
# mutation sweep of 2026-09-11 left fourteen of exactly that shape standing with
# a note beside each saying no case was coming. This catches the access itself
# rather than its consequences, which is the only thing that closes them.
#
# ⚑ LEAK DETECTION IS OFF, deliberately. Qt holds singletons and caches alive to
# exit by design, and LeakSanitizer reports that housekeeping at a volume that
# buries anything of ours. The target class is memory ERRORS - out-of-bounds,
# use-after-free, undefined arithmetic - which ASan and UBSan report exactly.
# (The OpenCorr fork has no Qt, so its own run keeps leaks ON and found a real
# one in the first minute.)
#
# Off by default and built into its own directory: the instrumentation changes
# the object code, so producing the binaries anyone runs and checking them are
# different jobs.
option(PATTERNFAB_SANITIZE "Build with address and undefined-behaviour sanitizers (see tools/sanitize.sh)" OFF)
if(PATTERNFAB_SANITIZE)
    # -fno-sanitize-recover is what makes this a test rather than a log: without
    # it UBSan prints a diagnostic, carries on, and the suite stays green while
    # telling the truth where nobody reads it.
    add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all
                        -fno-omit-frame-pointer -g -O1)
    add_link_options(-fsanitize=address,undefined)
endif()

if(MSVC)  # M_PI, and std::min not a macro
    add_compile_definitions(_USE_MATH_DEFINES NOMINMAX)
    add_compile_options(/utf-8)
endif()

# Gui (QPainter) and Svg (QSvgGenerator) are what core itself needs. Widgets
# and OpenGLWidgets are the window's alone -- OpenGLWidgets because
# QVTKOpenGLNativeWidget derives from QOpenGLWidget.
find_package(Qt6 REQUIRED COMPONENTS Gui Svg)
if(PATTERNFAB_BUILD_GUI)
    find_package(Qt6 REQUIRED COMPONENTS Widgets OpenGLWidgets)
endif()

set(PATTERNFAB_VTK_COMPONENTS
    CommonCore CommonDataModel RenderingCore RenderingOpenGL2
    IOImage ImagingMorphological
    FiltersModeling IOGeometry
)
# GUISupportQt + RenderingOpenGL2 drive the in-window VTK 3D relief preview
# (Phase 5.2). This was excluded through Phase 0-5.1 because Ubuntu's VTK 9.1
# built GUISupportQt against Qt5; on 26.04's VTK 9.5 it is built against Qt6,
# so the embedding path is now available.
if(PATTERNFAB_BUILD_GUI)
    list(APPEND PATTERNFAB_VTK_COMPONENTS GUISupportQt)
endif()

find_package(VTK REQUIRED COMPONENTS ${PATTERNFAB_VTK_COMPONENTS})

# Say which Qt this VTK was built against, in one sentence, BEFORE CMake says
# it in ten. VTK::GUISupportQt carries INTERFACE_QT_MAJOR_VERSION as a
# compatibility-required property, so a Qt5-built one against our Qt6::Gui
# fails at GENERATE time -- after "Configuring done", with nine repetitions of
# "The INTERFACE_QT_MAJOR_VERSION property of Qt6::Gui does not match" and no
# mention of VTK, Qt5, or what to do about it. That is what CI reported for
# every run on ubuntu-latest (24.04, VTK 9.1).
if(PATTERNFAB_BUILD_GUI)
    get_target_property(_pf_vtk_qt_major VTK::GUISupportQt INTERFACE_QT_MAJOR_VERSION)
    if(_pf_vtk_qt_major AND NOT _pf_vtk_qt_major STREQUAL "6")
        message(FATAL_ERROR
            "This VTK's GUISupportQt is built against Qt${_pf_vtk_qt_major}, "
            "but PatternFab is a Qt6 application, and one process cannot hold "
            "both. Ubuntu 24.04 and older ship such a VTK; 26.04's VTK 9.5 is "
            "built against Qt6.\n"
            "Build without the window instead: "
            "cmake -B build -S . -DPATTERNFAB_BUILD_GUI=OFF\n"
            "patternfab-core, patternfab-cli and the whole test suite build "
            "and run fine that way.")
    endif()
endif()

find_package(nlohmann_json REQUIRED)

find_library(DIME_LIBRARY NAMES dime dime0s)  # dime0s: its static library on Windows
find_path(DIME_INCLUDE_DIR NAMES dime/Base.h)
if(NOT DIME_LIBRARY OR NOT DIME_INCLUDE_DIR)
    message(FATAL_ERROR "dime library not found - install libdime-dev")
endif()
add_library(dime::dime UNKNOWN IMPORTED)
set_target_properties(dime::dime PROPERTIES
    IMPORTED_LOCATION "${DIME_LIBRARY}"
    INTERFACE_INCLUDE_DIRECTORIES "${DIME_INCLUDE_DIR}"
)
if(WIN32)  # tools/build-dime.sh makes it a static library, and its headers ask which it is
    set_property(TARGET dime::dime PROPERTY INTERFACE_COMPILE_DEFINITIONS DIME_NOT_DLL)
endif()

# Testing is enabled at the TOP level deliberately. Called from core/ instead,
# as it was, CTest writes its test list only under build/core, and `ctest` run
# from the build root -- which is where everyone runs it -- answers "No tests
# were found" while eight passing test executables sit one directory down.
enable_testing()

add_subdirectory(core)
add_subdirectory(cli)
if(PATTERNFAB_BUILD_GUI)
    add_subdirectory(gui)
endif()

# What an installed PatternFab is: the two programs, and what a desktop needs to offer the window.
# With PATTERNFAB_INSTALL_RUNTIME (Windows, macOS) everything they load comes along, and
# cmake/Packaging.cmake makes the installer, the .zip and the disk image of it.
include(GNUInstallDirs)
option(PATTERNFAB_INSTALL_RUNTIME "Windows and macOS: install every library and Qt plugin the programs need" OFF)
set(PATTERNFAB_RUNTIME_DIRS "" CACHE STRING "Windows: folders the programs' DLLs are found in, for PATTERNFAB_INSTALL_RUNTIME")
if((WIN32 OR APPLE) AND PATTERNFAB_INSTALL_RUNTIME)
    set(pf_doc_dir share/doc/patternfab)
    set(pf_program_dir bin)
    if(APPLE)
        set(pf_program_dir MacOS)
    endif()
    install(TARGETS patternfab-cli patternfab-gui RUNTIME_DEPENDENCY_SET pf_runtime
            RUNTIME DESTINATION ${pf_program_dir})
    install(FILES examples/sample_pattern.json DESTINATION share/patternfab/examples)
    install(FILES LICENSE NOTICE README.md DESTINATION ${pf_doc_dir})
    install(DIRECTORY licenses/ DESTINATION ${pf_doc_dir}/licenses)
    install(FILES resources/icons/paraview/Copyright.txt DESTINATION ${pf_doc_dir}
            RENAME ParaView-icons-BSD-3-Clause.txt)
    include(cmake/Packaging.cmake)
    return()
endif()
install(TARGETS patternfab-cli RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES examples/sample_pattern.json DESTINATION ${CMAKE_INSTALL_DATADIR}/patternfab/examples)
install(FILES LICENSE README.md DESTINATION ${CMAKE_INSTALL_DOCDIR})
if(PATTERNFAB_BUILD_GUI)
    install(TARGETS patternfab-gui RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(FILES packaging/patternfab.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES packaging/patternfab.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
    # The tools' icons are ParaView's, compiled in; its license asks for its notice to go along.
    install(FILES resources/icons/paraview/Copyright.txt resources/icons/README.md
            DESTINATION ${CMAKE_INSTALL_DOCDIR}/icons)
endif()
