cmake_minimum_required(VERSION 3.21)
project(LeoRadar VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Network Concurrent)

qt_add_executable(leoradar
    src/main.cpp
    src/mainwindow.cpp
    src/mainwindow.h
    src/scanner.cpp
    src/scanner.h
)

target_link_libraries(leoradar PRIVATE Qt6::Widgets Qt6::Network Qt6::Concurrent)
target_include_directories(leoradar PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

install(TARGETS leoradar RUNTIME DESTINATION bin)
install(FILES LICENSE DESTINATION .)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.4 REQUIRED COMPONENTS Test)

    add_executable(leoradar-tests
        tests/test_scanner.cpp
        src/scanner.cpp
        src/scanner.h
    )
    target_link_libraries(leoradar-tests PRIVATE Qt6::Test Qt6::Network)
    target_include_directories(leoradar-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

    add_test(NAME scanner-unit-tests COMMAND leoradar-tests)
    add_test(NAME app-starts COMMAND leoradar --version)
    set_tests_properties(app-starts PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION "LeoRadar"
    )
endif()

include(CPack)
set(CPACK_PACKAGE_NAME "LeoRadar")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Local network discovery tool")
set(CPACK_PACKAGE_VENDOR "YoungLionOrganization")
