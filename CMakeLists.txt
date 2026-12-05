cmake_minimum_required(VERSION 3.20)
project(EkranKalemi VERSION 0.1.0 LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "Ekran Kalemi requires Windows.")
endif()
enable_language(RC)

add_executable(EkranKalemi WIN32
    src/main.cpp
    src/canvas.cpp
    src/app.rc
)
target_include_directories(EkranKalemi PRIVATE src)
target_compile_features(EkranKalemi PRIVATE cxx_std_17)
target_compile_definitions(EkranKalemi PRIVATE
    UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN
    WINVER=0x0A00 _WIN32_WINNT=0x0A00
)
target_link_libraries(EkranKalemi PRIVATE gdiplus gdi32 user32)

if(MSVC)
    target_compile_options(EkranKalemi PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/W4;/utf-8>")
    target_link_options(EkranKalemi PRIVATE /MANIFEST:NO)
else()
    target_compile_options(EkranKalemi PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Wpedantic>")
    target_link_options(EkranKalemi PRIVATE -municode -static)
endif()
