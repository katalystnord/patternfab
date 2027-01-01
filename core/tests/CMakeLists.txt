add_executable(patternfab-core-tests-input test_pattern_input.cpp)
target_link_libraries(patternfab-core-tests-input PRIVATE
    patternfab-core
    ${VTK_LIBRARIES}
)
vtk_module_autoinit(
    TARGETS patternfab-core-tests-input
    MODULES ${VTK_LIBRARIES}
)
add_test(NAME patternfab-core-tests-input COMMAND patternfab-core-tests-input)

add_executable(patternfab-core-tests-constraints test_constraint_engine.cpp)
target_link_libraries(patternfab-core-tests-constraints PRIVATE
    patternfab-core
)
add_test(NAME patternfab-core-tests-constraints COMMAND patternfab-core-tests-constraints)

add_executable(patternfab-core-tests-svg test_svg_export.cpp)
target_link_libraries(patternfab-core-tests-svg PRIVATE
    patternfab-core
)
add_test(NAME patternfab-core-tests-svg COMMAND patternfab-core-tests-svg)

add_executable(patternfab-core-tests-dxf test_dxf_export.cpp)
target_link_libraries(patternfab-core-tests-dxf PRIVATE
    patternfab-core
)
add_test(NAME patternfab-core-tests-dxf COMMAND patternfab-core-tests-dxf)

add_executable(patternfab-core-tests-png test_png_export.cpp)
target_link_libraries(patternfab-core-tests-png PRIVATE
    patternfab-core
)
add_test(NAME patternfab-core-tests-png COMMAND patternfab-core-tests-png)

add_executable(patternfab-core-tests-stl test_stl_export.cpp)
target_link_libraries(patternfab-core-tests-stl PRIVATE
    patternfab-core
    ${VTK_LIBRARIES}
)
vtk_module_autoinit(
    TARGETS patternfab-core-tests-stl
    MODULES ${VTK_LIBRARIES}
)
add_test(NAME patternfab-core-tests-stl COMMAND patternfab-core-tests-stl)

add_executable(patternfab-core-tests-uncertainty test_uncertainty_engine.cpp)
target_link_libraries(patternfab-core-tests-uncertainty PRIVATE
    patternfab-core
)
add_test(NAME patternfab-core-tests-uncertainty COMMAND patternfab-core-tests-uncertainty)

add_executable(patternfab-core-tests-pipeline test_pipeline_integration.cpp)
target_link_libraries(patternfab-core-tests-pipeline PRIVATE
    patternfab-core
    ${VTK_LIBRARIES}
)
target_compile_definitions(patternfab-core-tests-pipeline PRIVATE
    PATTERNFAB_SAMPLE_PATTERN="${CMAKE_SOURCE_DIR}/examples/sample_pattern.json"
)
vtk_module_autoinit(
    TARGETS patternfab-core-tests-pipeline
    MODULES ${VTK_LIBRARIES}
)
add_test(NAME patternfab-core-tests-pipeline COMMAND patternfab-core-tests-pipeline)

add_executable(patternfab-core-tests-noise-floor-image test_noise_floor_image.cpp)
target_link_libraries(patternfab-core-tests-noise-floor-image PRIVATE
    patternfab-core
)
add_test(NAME patternfab-core-tests-noise-floor-image COMMAND patternfab-core-tests-noise-floor-image)

add_executable(patternfab-core-tests-integral-image test_integral_image.cpp)
target_link_libraries(patternfab-core-tests-integral-image PRIVATE
    patternfab-core
)
# core/src is not a public include directory: this header is internal to core,
# and the test reaches it directly rather than the arithmetic being promoted to
# the public API just to be testable.
target_include_directories(patternfab-core-tests-integral-image PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../src
)
add_test(NAME patternfab-core-tests-integral-image COMMAND patternfab-core-tests-integral-image)

add_executable(patternfab-core-tests-relief-field test_relief_field.cpp)
target_link_libraries(patternfab-core-tests-relief-field PRIVATE
    patternfab-core
)
target_include_directories(patternfab-core-tests-relief-field PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../src
)
add_test(NAME patternfab-core-tests-relief-field COMMAND patternfab-core-tests-relief-field)

add_executable(patternfab-core-tests-primitive-geometry test_primitive_geometry.cpp)
target_link_libraries(patternfab-core-tests-primitive-geometry PRIVATE
    patternfab-core
)
target_include_directories(patternfab-core-tests-primitive-geometry PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../src
)
add_test(NAME patternfab-core-tests-primitive-geometry COMMAND patternfab-core-tests-primitive-geometry)

add_executable(patternfab-core-tests-export-refusals test_export_refusals.cpp)
target_link_libraries(patternfab-core-tests-export-refusals PRIVATE
    patternfab-core
    ${VTK_LIBRARIES}
)
vtk_module_autoinit(
    TARGETS patternfab-core-tests-export-refusals
    MODULES ${VTK_LIBRARIES}
)
add_test(NAME patternfab-core-tests-export-refusals COMMAND patternfab-core-tests-export-refusals)

add_executable(patternfab-core-tests-calibration-board test_calibration_board.cpp)
target_link_libraries(patternfab-core-tests-calibration-board PRIVATE
    patternfab-core
)
target_include_directories(patternfab-core-tests-calibration-board PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../src
)
add_test(NAME patternfab-core-tests-calibration-board COMMAND patternfab-core-tests-calibration-board)

add_executable(patternfab-core-tests-marker-sheet test_marker_sheet.cpp)
target_link_libraries(patternfab-core-tests-marker-sheet PRIVATE
    patternfab-core
)
add_test(NAME patternfab-core-tests-marker-sheet COMMAND patternfab-core-tests-marker-sheet)

add_executable(patternfab-core-tests-measurement-goal test_measurement_goal.cpp)
target_link_libraries(patternfab-core-tests-measurement-goal PRIVATE
    patternfab-core
)
add_test(NAME patternfab-core-tests-measurement-goal COMMAND patternfab-core-tests-measurement-goal)
