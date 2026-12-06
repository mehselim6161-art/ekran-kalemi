cmake_minimum_required(VERSION 3.20)
project(EkranKalemi VERSION 0.2.0 LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "Ekran Kalemi requires Windows.")
endif()

find_package(Qt6 6.8 REQUIRED COMPONENTS Widgets)
qt_standard_project_setup(REQUIRES 6.8)

qt_add_executable(EkranKalemi WIN32
    src/main.cpp
    src/canvas.cpp
    src/canvas.h
)
target_compile_features(EkranKalemi PRIVATE cxx_std_17)
target_compile_definitions(EkranKalemi PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(EkranKalemi PRIVATE Qt6::Widgets user32)

if(MSVC)
    target_compile_options(EkranKalemi PRIVATE /W4 /utf-8)
else()
    target_compile_options(EkranKalemi PRIVATE -Wall -Wextra -Wpedantic)
endif()

include(GNUInstallDirs)
install(TARGETS EkranKalemi RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
qt_generate_deploy_app_script(
    TARGET EkranKalemi
    OUTPUT_SCRIPT deploy_script
    NO_TRANSLATIONS
)
install(SCRIPT ${deploy_script})
