add_executable(patternfab-gui
    src/main.cpp
    src/BoardWindow.cpp
    src/BoardWindow.h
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
)

target_link_libraries(patternfab-gui PRIVATE
    patternfab-core
    Qt6::Widgets
    Qt6::Svg
    Qt6::OpenGLWidgets
    VTK::GUISupportQt
    VTK::RenderingOpenGL2
)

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
)
target_include_directories(patternfab-gui-tests-board PRIVATE src)
target_link_libraries(patternfab-gui-tests-board PRIVATE patternfab-core Qt6::Widgets Qt6::Svg)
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
)
target_include_directories(patternfab-gui-tests-markers PRIVATE src)
target_link_libraries(patternfab-gui-tests-markers PRIVATE patternfab-core Qt6::Widgets Qt6::Svg)
add_test(NAME patternfab-gui-tests-markers COMMAND patternfab-gui-tests-markers)
set_tests_properties(patternfab-gui-tests-markers PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
