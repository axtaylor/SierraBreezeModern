cmake_minimum_required(VERSION 3.16)

project(SierraBreezeModern)
set(PROJECT_VERSION "2.1.1")
set(PROJECT_VERSION_MAJOR 0)

include(WriteBasicConfigVersionFile)
include(FeatureSummary)

set(QT_MAJOR_VERSION 6)
set(QT_MIN_VERSION "6.6.0")
set(KF6_MIN_VERSION "6.0.0")
set(KDE_COMPILERSETTINGS_LEVEL "5.82")

find_package(ECM ${KF6_MIN_VERSION} REQUIRED NO_MODULE)

set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${CMAKE_SOURCE_DIR}/cmake/Modules")

set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} ${ECM_MODULE_PATH}
                      ${ECM_KDE_MODULE_DIR} ${CMAKE_SOURCE_DIR}/cmake)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(ECMInstallIcons)
include(KDEInstallDirs6)
option(BUILD_TESTING "Build the decoration tests" OFF)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(GenerateExportHeader)
include(KDEClangFormat)
# include(GtkUpdateIconCache)

find_package(KDecoration3 REQUIRED)

# Older KDecoration3 releases cannot ask KWin to clip client corners.
include(CheckCXXSourceCompiles)
set(CMAKE_REQUIRED_LIBRARIES KDecoration3::KDecoration)
check_cxx_source_compiles("
  #include <KDecoration3/Decoration>
  struct Probe : KDecoration3::Decoration {
      using KDecoration3::Decoration::setBorderRadius;
  };
  int main() { return 0; }
" SBM_HAVE_BORDER_RADIUS)
unset(CMAKE_REQUIRED_LIBRARIES)

if(NOT WIN32 AND NOT APPLE)
  find_package(KF6KCMUtils ${KF6_MIN_VERSION})
  set_package_properties(
    KF6KCMUtils PROPERTIES
    TYPE REQUIRED
    DESCRIPTION "Helps create configuration modules"
    PURPOSE
      "KCMUtils used for the configuration modules or the decoration and Qt Style"
  )
endif()

add_definitions(-DTRANSLATION_DOMAIN="sierrabreezemodern")

find_package(
  KF6 ${KF6_MIN_VERSION} REQUIRED COMPONENTS Config IconThemes CoreAddons GuiAddons
                                             ConfigWidgets WindowSystem I18n)
find_package(Qt${QT_MAJOR_VERSION} ${QT_MIN_VERSION} CONFIG REQUIRED
             COMPONENTS Widgets DBus)

# XCB
find_package(XCB COMPONENTS XCB)
set_package_properties(
  XCB PROPERTIES
  DESCRIPTION "X protocol C-language Binding"
  URL "https://xcb.freedesktop.org/"
  TYPE OPTIONAL
  PURPOSE "Required to pass style properties to native Windows on X11 Platform")

if(UNIX AND NOT APPLE)

  set(SBM_HAVE_X11 ${XCB_XCB_FOUND})

else()

  set(SBM_HAVE_X11 FALSE)

endif()

# ################ configuration #################
configure_file(config-sbm.h.cmake
               ${CMAKE_CURRENT_BINARY_DIR}/config-sbm.h)

# ################ includes #################
add_subdirectory(libsbmcommon)

# ################ decoration target #################
# plugin classes
set(sierrabreezemodern_SRCS
    sbmbutton.cpp sbmdecoration.cpp sbmexceptionlist.cpp
    sbmsettingsprovider.cpp sbmsizegrip.cpp)

kconfig_add_kcfg_files(sierrabreezemodern_SRCS sbmsettings.kcfgc)

# The settings UI is provided by the separate module in config/.
add_library(sierrabreezemodern MODULE ${sierrabreezemodern_SRCS})

target_link_libraries(
  sierrabreezemodern
  PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets
          sierrabreezemoderncommon6
          KDecoration3::KDecoration
          KF6::IconThemes
          KF6::ConfigCore
          KF6::CoreAddons
          KF6::GuiAddons
          KF6::ConfigGui)

if(SBM_HAVE_X11)
  if(NOT TARGET Qt6::GuiPrivate)
    find_package(Qt6 REQUIRED COMPONENTS GuiPrivate)
  endif()
  target_link_libraries(sierrabreezemodern PRIVATE Qt6::GuiPrivate XCB::XCB)
endif()

install(TARGETS sierrabreezemodern
        DESTINATION ${KDE_INSTALL_PLUGINDIR}/${KDECORATION_PLUGIN_DIR})
kcmutils_generate_desktop_file(sierrabreezemodern)


add_subdirectory(config)

if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
