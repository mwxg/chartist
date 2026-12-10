cmake_minimum_required(VERSION 3.24)

project(Chartist VERSION 1.0.0 LANGUAGES CXX)

find_package(Qt6 REQUIRED COMPONENTS Widgets Concurrent)
qt_standard_project_setup()

qt_add_executable(chartist WIN32 
    src/main.cpp
    src/mainwindow.cpp
    src/reconstruction.cpp
)

target_compile_features(chartist PRIVATE cxx_std_20)
target_link_libraries(chartist PRIVATE Qt6::Widgets Qt6::Concurrent)

if(WIN32)
    add_custom_command(TARGET chartist POST_BUILD
        COMMAND Qt6::windeployqt --no-translations --no-compiler-runtime
            "$<TARGET_FILE:chartist>"
        COMMENT "Copying Qt runtime files for local development"
        VERBATIM
    )
endif()
