cmake_minimum_required(VERSION 3.24)
project(hausverwaltung VERSION 1.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.10 REQUIRED COMPONENTS Core Gui Network Qml QmlCore Quick QuickTemplates2 Sql Test)
qt_standard_project_setup(REQUIRES 6.10)

if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra)
endif()

# Fremder Code (MIT-Lizenz), unverändert übernommen: https://github.com/nayuki/QR-Code-generator
add_library(qrcodegen STATIC third_party/qrcodegen/qrcodegen.hpp third_party/qrcodegen/qrcodegen.cpp)
target_include_directories(qrcodegen SYSTEM PUBLIC third_party/qrcodegen)

add_subdirectory(src/core)
add_subdirectory(src/app)

enable_testing()
add_subdirectory(tests)

if(WIN32)
    configure_file(installer/setup.iss.in "${CMAKE_BINARY_DIR}/setup.iss" @ONLY)
endif()
