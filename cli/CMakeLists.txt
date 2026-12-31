add_executable(patternfab-cli main.cpp)
if(WIN32)
    target_sources(patternfab-cli PRIVATE ${PROJECT_SOURCE_DIR}/resources/windows/utf8.manifest)
endif()

target_link_libraries(patternfab-cli PRIVATE
    patternfab-core
)

vtk_module_autoinit(
    TARGETS patternfab-cli
    MODULES ${VTK_LIBRARIES}
)
