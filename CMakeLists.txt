cmake_minimum_required(VERSION 3.21)
project(LeoRadar VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Network Concurrent)

function(leoradar_enable_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

# Keep discovery logic independent from the presentation layer.
add_library(leoradar_core STATIC
    src/scanner.cpp
    src/scanner.h
    src/icmp_probe.cpp
    src/icmp_probe.h
    src/device.cpp
    src/device.h
    src/neighbor_table.cpp
    src/neighbor_table.h
)
target_include_directories(leoradar_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(leoradar_core PUBLIC Qt6::Network)
if(WIN32)
    target_link_libraries(leoradar_core PUBLIC iphlpapi)
endif()
leoradar_enable_warnings(leoradar_core)

qt_add_executable(leoradar
    src/main.cpp
    src/mainwindow.cpp
    src/mainwindow.h
)
target_link_libraries(leoradar PRIVATE leoradar_core Qt6::Widgets Qt6::Concurrent)
leoradar_enable_warnings(leoradar)

install(TARGETS leoradar RUNTIME DESTINATION bin)
install(FILES LICENSE DESTINATION .)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.4 REQUIRED COMPONENTS Test)

    add_executable(leoradar-tests
        tests/test_scanner.cpp
    )
    target_link_libraries(leoradar-tests PRIVATE leoradar_core Qt6::Test)
    leoradar_enable_warnings(leoradar-tests)

    add_test(NAME scanner-unit-tests COMMAND leoradar-tests)
    set_tests_properties(scanner-unit-tests PROPERTIES TIMEOUT 20)

    add_test(NAME app-starts COMMAND leoradar --version)
    set_tests_properties(app-starts PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION "LeoRadar"
        TIMEOUT 10
    )
endif()

include(CPack)
set(CPACK_PACKAGE_NAME "LeoRadar")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Local network discovery tool")
set(CPACK_PACKAGE_VENDOR "YoungLionOrganization")
