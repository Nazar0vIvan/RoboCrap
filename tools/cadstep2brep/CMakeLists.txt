# Convert bundled STEP assets to BREP during the build.
add_executable(cadstep2brep main.cpp)
target_include_directories(cadstep2brep PRIVATE "${PROJECT_SOURCE_DIR}/src/viewport/occt")
target_link_libraries(cadstep2brep PRIVATE TKernel TKBRep TKDESTEP)
