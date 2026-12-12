qt_add_library(RoboCrapDevices STATIC
  abstractdevice.cpp
  fts/ftsdevice.cpp
  include/devices/abstractdevice.h
  include/devices/fts/ftsdevice.h
  include/devices/fts/rdtmessage.h
  include/devices/plc/plcdevice.h
  include/devices/plc/plcmessagemanager.h
  include/devices/recordclock.h
  include/devices/rsi/rsidevice.h
  plc/plcdevice.cpp
  plc/plcmessagemanager.cpp
  rsi/rsidevice.cpp
)
target_include_directories(RoboCrapDevices
  PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
)
# Geometry supplies V6d for the public RSI correction stream.
target_link_libraries(RoboCrapDevices PUBLIC RoboCrapGeometry Qt6::Network)
# Winsock setsockopt(SO_LINGER): Qt has no linger option for the PLC reset close.
target_link_libraries(RoboCrapDevices PRIVATE ws2_32)
qt_extract_metatypes(RoboCrapDevices)
