add_executable(patternfab-gui
    src/main.cpp
    src/BoardWindow.cpp
    src/BoardWindow.h
    src/PlanWindow.cpp
    src/PlanWindow.h
    src/MarkerWindow.cpp
    src/MarkerWindow.h
    src/MainWindow.cpp
    src/MainWindow.h
    src/PreviewWidget.cpp
    src/PreviewWidget.h
    src/ReliefPreviewWidget.cpp
    src/ReliefPreviewWidget.h
    src/NoiseFloorWidget.cpp
    src/NoiseFloorWidget.h
    src/NoteLabel.h
    src/Look.cpp
    src/Look.h
    src/NextStep.cpp
    src/NextStep.h
    patternfab.qrc
    ${CMAKE_SOURCE_DIR}/resources/icons/icons.qrc
)

target_link_libraries(patternfab-gui PRIVATE
    patternfab-core
    Qt6::Widgets
    Qt6::Svg
    Qt6::OpenGLWidgets
    VTK::GUISupportQt
    VTK::RenderingOpenGL2
)

# On Windows and the Mac the program is what a user sees in a folder: PatternFab, with its icon,
# no console beside it, and UTF-8 for its file names.
if(WIN32 OR APPLE)
    set_target_properties(patternfab-gui PROPERTIES OUTPUT_NAME PatternFab)
endif()
if(WIN32)
    set_target_properties(patternfab-gui PROPERTIES WIN32_EXECUTABLE TRUE)
    target_sources(patternfab-gui PRIVATE ${PROJECT_SOURCE_DIR}/resources/windows/patternfab.rc
                                          ${PROJECT_SOURCE_DIR}/resources/windows/utf8.manifest)
endif()

vtk_module_autoinit(
    TARGETS patternfab-gui
    MODULES ${VTK_LIBRARIES}
)

# The board window alone, on Qt's offscreen platform: it has no OpenGL in it.
add_executable(patternfab-gui-tests-board
    tests/test_board_window.cpp
    src/BoardWindow.cpp
    src/BoardWindow.h
    src/PreviewWidget.cpp
    src/PreviewWidget.h
    src/NoteLabel.h
    src/Look.cpp
    src/Look.h
)
target_include_directories(patternfab-gui-tests-board PRIVATE src)
target_link_libraries(patternfab-gui-tests-board PRIVATE patternfab-core Qt6::Widgets Qt6::Svg VTK::RenderingCore)
add_test(NAME patternfab-gui-tests-board COMMAND patternfab-gui-tests-board)
set_tests_properties(patternfab-gui-tests-board PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# And the code marker window, on Qt's offscreen platform: it has no OpenGL in it.
add_executable(patternfab-gui-tests-markers
    tests/test_marker_window.cpp
    src/MarkerWindow.cpp
    src/MarkerWindow.h
    src/PreviewWidget.cpp
    src/PreviewWidget.h
    src/NoteLabel.h
    src/Look.cpp
    src/Look.h
)
target_include_directories(patternfab-gui-tests-markers PRIVATE src)
target_link_libraries(patternfab-gui-tests-markers PRIVATE patternfab-core Qt6::Widgets Qt6::Svg VTK::RenderingCore)
add_test(NAME patternfab-gui-tests-markers COMMAND patternfab-gui-tests-markers)
set_tests_properties(patternfab-gui-tests-markers PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# The planning window, likewise.
add_executable(patternfab-gui-tests-plan
    tests/test_plan_window.cpp
    src/PlanWindow.cpp
    src/PlanWindow.h
    src/PreviewWidget.cpp
    src/PreviewWidget.h
    src/NoteLabel.h
    src/Look.cpp
    src/Look.h
)
target_include_directories(patternfab-gui-tests-plan PRIVATE src)
target_link_libraries(patternfab-gui-tests-plan PRIVATE patternfab-core Qt6::Widgets Qt6::Svg VTK::RenderingCore)
add_test(NAME patternfab-gui-tests-plan COMMAND patternfab-gui-tests-plan)
set_tests_properties(patternfab-gui-tests-plan PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(patternfab-gui-tests-next-step tests/test_next_step.cpp src/NextStep.cpp src/NextStep.h)
target_include_directories(patternfab-gui-tests-next-step PRIVATE src)
target_link_libraries(patternfab-gui-tests-next-step PRIVATE Qt6::Core)
add_test(NAME patternfab-gui-tests-next-step COMMAND patternfab-gui-tests-next-step)

# The main window itself. It holds an OpenGL view, which Qt's offscreen platform
# cannot show, so it runs on a screen of its own and never on the developer's.
find_program(PATTERNFAB_XVFB xvfb-run)
if(PATTERNFAB_XVFB)
    get_target_property(_pf_gui_sources patternfab-gui SOURCES)
    list(FILTER _pf_gui_sources EXCLUDE REGEX "src/main.cpp|resources/windows")
    add_executable(patternfab-gui-tests-window tests/test_main_window.cpp ${_pf_gui_sources})
    target_include_directories(patternfab-gui-tests-window PRIVATE src)
    target_compile_definitions(patternfab-gui-tests-window PRIVATE
        PATTERNFAB_EXAMPLE="${CMAKE_SOURCE_DIR}/examples/sample_pattern.json")
    target_link_libraries(patternfab-gui-tests-window PRIVATE
        patternfab-core Qt6::Widgets Qt6::Svg Qt6::OpenGLWidgets VTK::GUISupportQt VTK::RenderingOpenGL2)
    vtk_module_autoinit(TARGETS patternfab-gui-tests-window MODULES ${VTK_LIBRARIES})
    add_test(NAME patternfab-gui-tests-window COMMAND ${PATTERNFAB_XVFB} -a -s "-screen 0 1600x1000x24"
        $<TARGET_FILE:patternfab-gui-tests-window>)
    set_tests_properties(patternfab-gui-tests-window PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=xcb;LIBGL_ALWAYS_SOFTWARE=1;WAYLAND_DISPLAY=")
else()
    message(WARNING "xvfb-run is not installed: the main window goes untested.")
endif()
