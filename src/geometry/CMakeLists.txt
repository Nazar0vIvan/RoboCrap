qt_add_library(RoboCrapGeometry STATIC
  include/geometry/boundedplane.h
  boundedplane.cpp
  include/geometry/boundedcylinder.h
  boundedcylinder.cpp
  include/geometry/nativechamferedge.h
  include/geometry/surfaceintersection.h
  surfaceintersection.cpp
  include/geometry/plane.h
  plane.cpp
  include/geometry/spherefit.h
  spherefit.cpp
  include/geometry/threeplanefit.h
  threeplanefit.cpp
  include/geometry/mathtypes.h
  include/geometry/searchprofile.h
  searchprofile.cpp
  include/geometry/planarcontacts.h
  include/geometry/utils.h
  utils.cpp
)
target_include_directories(RoboCrapGeometry PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${PROJECT_SOURCE_DIR}/libs/eigen-5.0.0
)
target_link_libraries(RoboCrapGeometry PUBLIC Qt6::Core)
