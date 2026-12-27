# Configure deployment here; execute the same script after linking and installing.
# file(GET_RUNTIME_DEPENDENCIES) is available at our CMake 3.16 minimum.
if(NOT DEFINED ROBOCRAP_DEPLOY_CONFIG)
  function(robocrap_deploy_occt target occt_prefix)
    get_filename_component(compiler_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
    set(OCCT_RUNTIME_SEARCH_DIRS "${compiler_bin}" CACHE STRING
        "Additional directories containing OCCT third-party runtime DLLs")

    # STEP sources become BREP during the build. A changed BREP relinks the target,
    # which reruns the POST_BUILD deployment below; only BREP files are deployed.
    # Tools, fixtures and other STEP models in subfolders; BREP names must stay unique.
    file(GLOB_RECURSE cad_steps CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/resources/deploy/cad/*.stp")
    set(cad_generated "${CMAKE_BINARY_DIR}/generated/cad")
    file(MAKE_DIRECTORY "${cad_generated}")
    # The deployment below resolves the MinGW runtime through the same search directories.
    set(converter_dirs "${occt_prefix}/bin" ${OCCT_RUNTIME_SEARCH_DIRS})
    string(REPLACE ";" "|" converter_dirs "${converter_dirs}")
    set(cad_breps)
    foreach(cad_step IN LISTS cad_steps)
      get_filename_component(cad_name "${cad_step}" NAME_WLE)
      set(cad_brep "${cad_generated}/${cad_name}.brep")
      add_custom_command(OUTPUT "${cad_brep}"
        COMMAND "${CMAKE_COMMAND}"
          "-DCONVERTER=$<TARGET_FILE:cadstep2brep>"
          "-DSOURCE=${cad_step}"
          "-DOUTPUT=${cad_brep}"
          "-DRUNTIME_DIRS=${converter_dirs}"
          "-DOCCT_RESOURCES=${occt_prefix}/share/opencascade/resources"
          -P "${PROJECT_SOURCE_DIR}/cmake/ConvertStep.cmake"
        DEPENDS "${cad_step}" cadstep2brep "${PROJECT_SOURCE_DIR}/cmake/ConvertStep.cmake"
        COMMENT "Converting ${cad_name}.stp to BREP"
        VERBATIM
      )
      list(APPEND cad_breps "${cad_brep}")
    endforeach()
    add_custom_target(${target}_cad DEPENDS ${cad_breps})
    add_dependencies(${target} ${target}_cad)
    set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS ${cad_breps})

    set(deploy_config "${CMAKE_CURRENT_BINARY_DIR}/occt-deploy-$<CONFIG>.cmake")
    file(GENERATE OUTPUT "${deploy_config}" CONTENT
"set(occt_prefix [==[${occt_prefix}]==])
set(cad_source [==[${PROJECT_SOURCE_DIR}/resources/deploy/cad/robot/kr10]==])
set(cad_generated [==[${cad_generated}]==])
set(runtime_search [==[${OCCT_RUNTIME_SEARCH_DIRS}]==])
set(objdump [==[${CMAKE_OBJDUMP}]==])
set(runtime_roots
  [==[$<TARGET_FILE:TKernel>]==]
  [==[$<TARGET_FILE:TKMath>]==]
  [==[$<TARGET_FILE:TKG3d>]==]
  [==[$<TARGET_FILE:TKBRep>]==]
  [==[$<TARGET_FILE:TKService>]==]
  [==[$<TARGET_FILE:TKV3d>]==]
  [==[$<TARGET_FILE:TKOpenGl>]==]
  [==[$<TARGET_FILE:TKDESTEP>]==]
  [==[$<TARGET_FILE:TKBO>]==]
  [==[$<TARGET_FILE:TKPrim>]==]
  [==[$<TARGET_FILE:TKOffset>]==]
)
")
    set(deploy_script "${PROJECT_SOURCE_DIR}/cmake/DeployOcct.cmake")
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND "${CMAKE_COMMAND}"
        "-DROBOCRAP_DEPLOY_CONFIG=${deploy_config}"
        "-DROBOCRAP_DEPLOY_DEST=$<TARGET_FILE_DIR:${target}>"
        -P "${deploy_script}"
      COMMENT "Deploying OCCT libraries, resources, CAD assets and icons"
      VERBATIM
    )
    install(CODE "
      set(ROBOCRAP_DEPLOY_CONFIG \"${CMAKE_CURRENT_BINARY_DIR}/occt-deploy-\${CMAKE_INSTALL_CONFIG_NAME}.cmake\")
      set(ROBOCRAP_DEPLOY_DEST \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}\")
      include(\"${deploy_script}\")
    ")
  endfunction()
  return()
endif()

include("${ROBOCRAP_DEPLOY_CONFIG}")
if(NOT IS_DIRECTORY "${cad_source}" OR NOT IS_DIRECTORY "${cad_generated}"
   OR NOT IS_DIRECTORY "${occt_prefix}/share/opencascade/resources")
  message(FATAL_ERROR "The KR10 CAD, generated CAD or OCCT resource source directory is missing.")
endif()
if(NOT EXISTS "${objdump}")
  message(FATAL_ERROR "CMAKE_OBJDUMP must identify the selected MinGW kit's objdump for OCCT deployment.")
endif()

set(CMAKE_GET_RUNTIME_DEPENDENCIES_PLATFORM "windows+pe")
set(CMAKE_GET_RUNTIME_DEPENDENCIES_TOOL "objdump")
set(CMAKE_GET_RUNTIME_DEPENDENCIES_COMMAND "${objdump}")
file(GET_RUNTIME_DEPENDENCIES
  LIBRARIES ${runtime_roots}
  DIRECTORIES "${occt_prefix}/bin" ${runtime_search}
  RESOLVED_DEPENDENCIES_VAR resolved
  UNRESOLVED_DEPENDENCIES_VAR unresolved
  PRE_EXCLUDE_REGEXES "^[aA][pP][iI]-[mM][sS]-" "^[eE][xX][tT]-[mM][sS]-"
  POST_EXCLUDE_REGEXES "^[A-Za-z]:[/\\\\][Ww][Ii][Nn][Dd][Oo][Ww][Ss][/\\\\]"
)
if(unresolved)
  message(FATAL_ERROR "Missing OCCT runtime dependencies: ${unresolved}. Set OCCT_RUNTIME_SEARCH_DIRS to their locations.")
endif()

file(MAKE_DIRECTORY "${ROBOCRAP_DEPLOY_DEST}")
# Seed each build or installation once; subsequent deployments keep local endpoints.
if(NOT EXISTS "${ROBOCRAP_DEPLOY_DEST}/devices.json")
  configure_file("${CMAKE_CURRENT_LIST_DIR}/../resources/deploy/config/devices.json"
                 "${ROBOCRAP_DEPLOY_DEST}/devices.json" COPYONLY)
endif()
# Discover defaults only during deployment. Keep locally replaced icons on subsequent deployments.
set(icon_dest "${ROBOCRAP_DEPLOY_DEST}/resources/icons")
file(GLOB icons "${CMAKE_CURRENT_LIST_DIR}/../resources/deploy/icons/*.svg")
if(NOT icons)
  message(FATAL_ERROR "No SVG icons found in resources/deploy/icons.")
endif()
foreach(icon IN LISTS icons)
  get_filename_component(icon_name "${icon}" NAME)
  if(NOT EXISTS "${icon_dest}/${icon_name}")
    file(COPY "${icon}" DESTINATION "${icon_dest}")
  endif()
endforeach()
file(COPY ${runtime_roots} ${resolved} DESTINATION "${ROBOCRAP_DEPLOY_DEST}")
file(MAKE_DIRECTORY "${ROBOCRAP_DEPLOY_DEST}/resources/cad/kr10")
file(COPY "${cad_source}/" DESTINATION "${ROBOCRAP_DEPLOY_DEST}/resources/cad/kr10"
  FILES_MATCHING PATTERN "*.brep")
file(COPY "${cad_generated}/" DESTINATION "${ROBOCRAP_DEPLOY_DEST}/resources/cad"
  FILES_MATCHING PATTERN "*.brep")
file(MAKE_DIRECTORY "${ROBOCRAP_DEPLOY_DEST}/resources/occt")
file(COPY "${occt_prefix}/share/opencascade/resources/"
  DESTINATION "${ROBOCRAP_DEPLOY_DEST}/resources/occt")
file(COPY "${occt_prefix}/share/doc/opencascade/LICENSE_LGPL_21.txt"
  DESTINATION "${ROBOCRAP_DEPLOY_DEST}/licenses/occt")
