cmake_minimum_required(VERSION 3.22)
project(obs-universal-plugin-manager VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
option(OUPM_TESTS "Compila i test" OFF)

find_package(libobs REQUIRED)
find_package(obs-frontend-api REQUIRED)
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)

add_library(oupm-lib STATIC
  src/core/config.cpp src/core/adapters.cpp src/core/registry.cpp
  src/ui/property_panel.cpp src/ui/manager_widget.cpp)
target_link_libraries(oupm-lib PUBLIC OBS::libobs OBS::obs-frontend-api Qt6::Core Qt6::Gui Qt6::Widgets)
if(MSVC)
  target_compile_options(oupm-lib PUBLIC /utf-8 /W3)
endif()

add_library(${PROJECT_NAME} MODULE src/plugin.cpp)
target_link_libraries(${PROJECT_NAME} PRIVATE oupm-lib)
set_target_properties(${PROJECT_NAME} PROPERTIES PREFIX "")

# Layout OBS 33: plugins/<nome>/<nome>.dll + data/
install(TARGETS ${PROJECT_NAME} LIBRARY DESTINATION ${PROJECT_NAME})
install(DIRECTORY data DESTINATION ${PROJECT_NAME})

if(OUPM_TESTS)
  enable_testing()
  foreach(mod test empty)
    add_library(oupm-${mod}-plugin MODULE)
    set_target_properties(oupm-${mod}-plugin PROPERTIES PREFIX "")
    target_link_libraries(oupm-${mod}-plugin PRIVATE OBS::libobs)
  endforeach()
  target_sources(oupm-test-plugin PRIVATE tests/test_plugin.cpp)
  file(WRITE ${CMAKE_BINARY_DIR}/empty.cpp
    "#include <obs-module.h>\nOBS_DECLARE_MODULE()\nbool obs_module_load(void){return true;}\n")
  target_sources(oupm-empty-plugin PRIVATE ${CMAKE_BINARY_DIR}/empty.cpp)
  add_executable(oupm-tests tests/test_core.cpp)
  target_link_libraries(oupm-tests PRIVATE oupm-lib)
  target_compile_definitions(oupm-tests PRIVATE
    TEST_PLUGIN="$<TARGET_FILE:oupm-test-plugin>" EMPTY_PLUGIN="$<TARGET_FILE:oupm-empty-plugin>")
  add_dependencies(oupm-tests oupm-test-plugin oupm-empty-plugin)
  add_test(NAME core COMMAND oupm-tests)
  set_tests_properties(core PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
