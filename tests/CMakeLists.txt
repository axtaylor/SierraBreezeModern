find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Test)

set(test_sources decorationtest.cpp ../sbmexceptionlist.cpp)
kconfig_add_kcfg_files(test_sources ../sbmsettings.kcfgc)

add_executable(decorationtest ${test_sources})
target_include_directories(decorationtest PRIVATE ${PROJECT_SOURCE_DIR} ${PROJECT_BINARY_DIR})
target_link_libraries(decorationtest PRIVATE Qt6::Test Qt6::Widgets
                      KF6::ConfigCore KF6::CoreAddons KF6::KCMUtils)
add_dependencies(decorationtest kcm_sierrabreezemoderndecoration)
target_compile_definitions(decorationtest PRIVATE
    KCM_PATH="$<TARGET_FILE:kcm_sierrabreezemoderndecoration>")
add_test(NAME decorationtest COMMAND decorationtest)

find_package(Qt6Qml QUIET)
if(TARGET Qt6::Qml)
  target_link_libraries(decorationtest PRIVATE Qt6::Qml KDecoration3::KDecoration)
  add_dependencies(decorationtest sierrabreezemodern)
  target_compile_definitions(decorationtest PRIVATE
      DECORATION_PATH="$<TARGET_FILE:sierrabreezemodern>")
endif()
