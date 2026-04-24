# CMakeLists.txt dla testow jednostkowych
# ========================================
# Ten plik jest dolaczony przez glowny CMakeLists.txt przez add_subdirectory(tests)
# Tworzy osobny executable: JPO2026_tests (nie laczy sie z Qt Widgets ani main.cpp)

cmake_minimum_required(VERSION 3.16)

set(CMAKE_AUTOMOC ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Test)

add_definitions(-D_CRT_SECURE_NO_WARNINGS)

qt_add_executable(JPO2026_tests
    main_tests.cpp
    tst_gtfsparser.h
    tst_exceptions.h
    tst_ollamaclient.h
    # Testowane klasy (bez main.cpp i mainwindow – nie potrzebujemy GUI)
    ../GtfsParser.cpp
    ../GtfsParser.h
    ../OllamaClient.cpp
    ../OllamaClient.h
    ../Downloader.cpp
    ../Downloader.h
    ../AppException.h
    ../Utils.h
)

target_include_directories(JPO2026_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/..
)

target_link_libraries(JPO2026_tests PRIVATE Qt6::Test)

if(WIN32)
    target_link_libraries(JPO2026_tests PRIVATE urlmon wsock32 ws2_32)
endif()

# Rejestracja w CTest – pozwala uruchamiac testy poleceniem: ctest -V
add_test(NAME JPO2026Tests COMMAND JPO2026_tests)
