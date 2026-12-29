cmake_minimum_required(VERSION 3.22)

project(con-window)

add_executable(con-window sample.cpp console.hpp console.cpp)

target_compile_features(con-window PRIVATE cxx_std_17)

target_compile_options(con-window PRIVATE /W4 /wd4201 /wd4324)

target_link_options(con-window PRIVATE
    "$<$<NOT:$<CONFIG:Debug>>:/DEBUG>"
    "$<$<NOT:$<CONFIG:Debug>>:/OPT:REF>"
    "$<$<NOT:$<CONFIG:Debug>>:/OPT:ICF>"
)

set_target_properties(con-window PROPERTIES WIN32_EXECUTABLE true)
