set(sbmdecoration_config_SRCS
    ../sbmexceptionlist.cpp
    sbmconfigwidget.cpp
    sbmdetectwidget.cpp
    sbmexceptiondialog.cpp
    sbmexceptionlistwidget.cpp
    sbmexceptionmodel.cpp
    sbmitemmodel.cpp)
ki18n_wrap_ui(
  sbmdecoration_config_SRCS ui/sbmconfigurationui.ui
  ui/sbmexceptiondialog.ui ui/sbmexceptionlistwidget.ui)

kcoreaddons_add_plugin(
  kcm_sierrabreezemoderndecoration SOURCES kcm_sierrabreezemoderndecoration.cpp
  ${sbmdecoration_config_SRCS} INSTALL_NAMESPACE
  "${KDECORATION_KCM_PLUGIN_DIR}")
kconfig_add_kcfg_files(kcm_sierrabreezemoderndecoration
                       ../sbmsettings.kcfgc)
target_include_directories(kcm_sierrabreezemoderndecoration
                           PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/)
target_link_libraries(
  kcm_sierrabreezemoderndecoration
  PUBLIC Qt6::Core Qt6::Gui Qt6::DBus
  PRIVATE KF6::ConfigCore KF6::CoreAddons KF6::GuiAddons KF6::I18n
          KF6::KCMUtils KF6::WindowSystem)
if(SBM_HAVE_X11)
  target_link_libraries(kcm_sierrabreezemoderndecoration
                        PUBLIC Qt6::GuiPrivate XCB::XCB)
endif()
kcmutils_generate_desktop_file(kcm_sierrabreezemoderndecoration)
