# ################ dependencies #################
# Qt/KDE
find_package(Qt6 REQUIRED CONFIG COMPONENTS Widgets)

# ################ configuration #################
configure_file(config-sbmcommon.h.cmake
               ${CMAKE_CURRENT_BINARY_DIR}/config-sbmcommon.h)

# ################ sbmstyle target #################
set(sierrabreezemoderncommon_LIB_SRCS sbmboxshadowrenderer.cpp)

add_library(sierrabreezemoderncommon6 ${sierrabreezemoderncommon_LIB_SRCS})

generate_export_header(sierrabreezemoderncommon6 BASE_NAME sbmcommon
                       EXPORT_FILE_NAME sbmcommon_export.h)

target_link_libraries(sierrabreezemoderncommon6 PUBLIC Qt6::Core Qt6::Gui)

set_target_properties(
  sierrabreezemoderncommon6 PROPERTIES VERSION ${PROJECT_VERSION}
                                         SOVERSION ${PROJECT_VERSION_MAJOR})

install(TARGETS sierrabreezemoderncommon6 ${INSTALL_TARGETS_DEFAULT_ARGS}
        LIBRARY NAMELINK_SKIP)
