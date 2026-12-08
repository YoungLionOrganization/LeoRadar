cmake_minimum_required(VERSION 3.21)
project(LeoRadar VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Network Concurrent Svg OPTIONAL_COMPONENTS OpenGLWidgets)
option(LEORADAR_OPENGL_VIEWPORT "Enable optional OpenGL topology viewport" ON)
function(leoradar_enable_topology_gpu target)
    if(LEORADAR_OPENGL_VIEWPORT AND TARGET Qt6::OpenGLWidgets)
        target_link_libraries(${target} PRIVATE Qt6::OpenGLWidgets)
        target_compile_definitions(${target} PRIVATE LEORADAR_HAS_OPENGL_VIEWPORT=1)
    endif()
endfunction()
include(GNUInstallDirs)
option(LEORADAR_DEPLOY_QT "Bundle Qt runtime for Windows/macOS release archives" OFF)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/releases/release.json" LEORADAR_RELEASE_METADATA)
string(JSON LEORADAR_RELEASE_VERSION GET "${LEORADAR_RELEASE_METADATA}" version)
string(JSON LEORADAR_RELEASE_TAG GET "${LEORADAR_RELEASE_METADATA}" tag)
if(NOT LEORADAR_RELEASE_VERSION STREQUAL PROJECT_VERSION)
    message(FATAL_ERROR "CMake and release.json versions differ")
endif()
string(REGEX REPLACE "^v" "" LEORADAR_DISPLAY_VERSION "${LEORADAR_RELEASE_TAG}")

function(leoradar_enable_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

# Keep discovery logic independent from the presentation layer.
add_library(leoradar_core STATIC
    src/core/scanner.cpp
    src/core/scanner.h
    src/discovery/icmp_probe.cpp
    src/discovery/icmp_probe.h
    src/discovery/active_arp_probe.cpp
    src/discovery/active_arp_probe.h
    src/discovery/local_service_discovery.cpp
    src/discovery/local_service_discovery.h
    src/core/device.cpp
    src/core/device.h
    src/core/live_scan_cycle.cpp
    src/core/live_scan_cycle.h
    src/core/desktop_status.cpp
    src/core/desktop_status.h
    src/core/oui_database.cpp
    src/core/oui_database.h
    src/core/network_map.cpp
    src/core/network_map.h
    src/core/network_topology.cpp
    src/core/network_topology.h
    src/core/physical_map.cpp
    src/core/physical_map.h
    src/core/physical_location.cpp
    src/core/physical_location.h
    src/core/scan_history.cpp
    src/core/scan_history.h
    src/platform/neighbor_table.cpp
    src/platform/neighbor_table.h
    src/platform/network_interface_discovery.cpp
    src/platform/network_interface_discovery.h
)
target_include_directories(leoradar_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src/core
    ${CMAKE_CURRENT_SOURCE_DIR}/src/discovery
    ${CMAKE_CURRENT_SOURCE_DIR}/src/platform
)
target_link_libraries(leoradar_core PUBLIC Qt6::Network)
if(WIN32)
    target_link_libraries(leoradar_core PUBLIC iphlpapi)
endif()
leoradar_enable_warnings(leoradar_core)

qt_add_executable(leoradar
    src/app/main.cpp
    src/application/scan_controller.cpp
    src/application/scan_controller.h
    src/application/discovery_service.cpp
    src/application/discovery_service.h
    src/application/device_inventory_service.cpp
    src/application/device_inventory_service.h
    src/application/live_monitoring_controller.cpp
    src/application/live_monitoring_controller.h
    src/ui/language_manager.cpp
    src/ui/language_manager.h
    src/ui/mainwindow.cpp
    src/ui/mainwindow.h
    src/ui/shell/navigation_rail.cpp
    src/ui/shell/navigation_rail.h
    src/ui/shell/status_footer.cpp
    src/ui/shell/status_footer.h
    src/ui/shell/network_toolbar.cpp
    src/ui/shell/network_toolbar.h
    src/ui/pages/overview_page.cpp
    src/ui/pages/overview_page.h
    src/ui/pages/scanner_page.cpp
    src/ui/pages/scanner_page.h
    src/ui/pages/devices_page.cpp
    src/ui/pages/devices_page.h
    src/ui/pages/network_map_page.cpp
    src/ui/pages/network_map_page.h
    src/ui/pages/history_page.cpp
    src/ui/pages/history_page.h
    src/ui/pages/workspace_page.cpp
    src/ui/pages/workspace_page.h
    src/ui/widgets/live_topology_view.cpp
    src/ui/widgets/live_topology_view.h
    src/ui/widgets/live_device_list_view.cpp
    src/ui/widgets/live_device_list_view.h
    src/ui/widgets/metric_card.cpp
    src/ui/widgets/metric_card.h
    src/ui/widgets/placeholder_page.cpp
    src/ui/widgets/placeholder_page.h
    src/ui/device_filter_proxy_model.cpp
    src/ui/device_filter_proxy_model.h
    src/ui/device_details_widget.cpp
    src/ui/device_details_widget.h
    src/ui/design_tokens.cpp
    src/ui/design_tokens.h
    src/ui/theme/theme_manager.cpp
    src/ui/theme/theme_manager.h
    resources/leoradar.qrc
    resources/younglion.qrc
    src/ui/widgets/younglion_icons.h
    src/ui/widgets/motion.h
)
target_include_directories(leoradar PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ui
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/theme
)
target_link_libraries(leoradar PRIVATE leoradar_core Qt6::Widgets Qt6::Concurrent Qt6::Svg)
leoradar_enable_topology_gpu(leoradar)
leoradar_enable_warnings(leoradar)

target_compile_definitions(leoradar PRIVATE LEORADAR_VERSION="${LEORADAR_DISPLAY_VERSION}")
if(APPLE)
    set_target_properties(leoradar PROPERTIES MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_GUI_IDENTIFIER xyz.younglion.leoradar
        MACOSX_BUNDLE_BUNDLE_NAME LeoRadar
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}")
endif()
install(TARGETS leoradar BUNDLE DESTINATION . RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
option(LEORADAR_NATIVE_PACKAGES "Use distribution package install layout" OFF)
if(LEORADAR_NATIVE_PACKAGES)
    install(FILES LICENSE docs/installation.md DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/leoradar)
    install(FILES resources/younglion/LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/leoradar RENAME LICENSE-YoungLionAssets)
else()
    install(FILES LICENSE docs/installation.md DESTINATION .)
    install(FILES resources/younglion/LICENSE DESTINATION . RENAME LICENSE-YoungLionAssets)
endif()
install(FILES tools/location_collect.py DESTINATION share/leoradar/tools)
if(UNIX AND NOT APPLE)
    install(PROGRAMS desktop/widgets/leoradar-widget-status desktop/widgets/leoradar-desktop-widget DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(DIRECTORY desktop/widgets/ DESTINATION ${CMAKE_INSTALL_DATADIR}/leoradar/widgets
        USE_SOURCE_PERMISSIONS PATTERN "tests" EXCLUDE PATTERN "__pycache__" EXCLUDE)
    install(FILES packaging/linux/xyz.younglion.leoradar.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES packaging/linux/xyz.younglion.leoradar.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
    install(FILES resources/icons/leoradar.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
        RENAME xyz.younglion.leoradar.svg)
endif()
if(LEORADAR_DEPLOY_QT AND (WIN32 OR APPLE))
    if(Qt6_VERSION VERSION_LESS 6.5)
        message(FATAL_ERROR "Release deployment requires Qt >= 6.5")
    endif()
    set(LEORADAR_QT_NOTICE_DIR "" CACHE PATH "License texts from the verified Qt source distribution")
    if(NOT IS_DIRECTORY "${LEORADAR_QT_NOTICE_DIR}")
        message(FATAL_ERROR "Qt deployment requires the verified Qt license directory")
    endif()
    install(DIRECTORY "${LEORADAR_QT_NOTICE_DIR}/" DESTINATION qt-licenses)
    install(FILES docs/third-party-notices.md DESTINATION .)
    if(WIN32)
        qt_generate_deploy_app_script(TARGET leoradar OUTPUT_SCRIPT deploy_script NO_COMPILER_RUNTIME
            DEPLOY_TOOL_OPTIONS --no-opengl-sw --no-system-d3d-compiler)
    else()
        qt_generate_deploy_app_script(TARGET leoradar OUTPUT_SCRIPT deploy_script NO_COMPILER_RUNTIME)
    endif()
    install(SCRIPT "${deploy_script}")
endif()

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.4 REQUIRED COMPONENTS Test)

    add_executable(leoradar-desktop-status-tests tests/unit/test_desktop_status.cpp)
    target_link_libraries(leoradar-desktop-status-tests PRIVATE leoradar_core Qt6::Test)
    leoradar_enable_warnings(leoradar-desktop-status-tests)
    add_test(NAME desktop-status-tests COMMAND leoradar-desktop-status-tests)

    add_executable(leoradar-live-scan-tests tests/unit/test_live_scan_cycle.cpp)
    target_link_libraries(leoradar-live-scan-tests PRIVATE leoradar_core Qt6::Test)
    leoradar_enable_warnings(leoradar-live-scan-tests)
    add_test(NAME live-scan-cycle-tests COMMAND leoradar-live-scan-tests)

    add_executable(leoradar-service-tests tests/unit/test_local_service_discovery.cpp)
    target_link_libraries(leoradar-service-tests PRIVATE leoradar_core Qt6::Test)
    leoradar_enable_warnings(leoradar-service-tests)
    add_test(NAME local-service-discovery-tests COMMAND leoradar-service-tests)

    add_executable(leoradar-oui-tests tests/unit/test_oui_database.cpp)
    target_link_libraries(leoradar-oui-tests PRIVATE leoradar_core Qt6::Test)
    leoradar_enable_warnings(leoradar-oui-tests)
    add_test(NAME oui-database-tests COMMAND leoradar-oui-tests)

    add_executable(leoradar-history-tests
        tests/unit/test_scan_history.cpp
        src/application/discovery_service.cpp
        src/application/discovery_service.h
    )
    target_include_directories(leoradar-history-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/application
    )
    target_link_libraries(leoradar-history-tests PRIVATE leoradar_core Qt6::Test)
    leoradar_enable_warnings(leoradar-history-tests)
    add_test(NAME scan-history-unit-tests COMMAND leoradar-history-tests)
    set_tests_properties(scan-history-unit-tests PROPERTIES TIMEOUT 20)

    add_executable(leoradar-network-map-tests tests/unit/test_network_map.cpp)
    target_link_libraries(leoradar-network-map-tests PRIVATE leoradar_core Qt6::Test)
    leoradar_enable_warnings(leoradar-network-map-tests)
    add_test(NAME network-map-unit-tests COMMAND leoradar-network-map-tests)
    set_tests_properties(network-map-unit-tests PROPERTIES TIMEOUT 20)

    add_executable(leoradar-tests
        tests/unit/test_scanner.cpp
    )
    target_link_libraries(leoradar-tests PRIVATE leoradar_core Qt6::Test)
    leoradar_enable_warnings(leoradar-tests)

    add_test(NAME scanner-unit-tests COMMAND leoradar-tests)
    set_tests_properties(scanner-unit-tests PROPERTIES TIMEOUT 20)

    add_executable(leoradar-scan-controller-tests
        tests/unit/test_scan_controller.cpp
        src/application/scan_controller.cpp
        src/application/scan_controller.h
    )
    target_include_directories(leoradar-scan-controller-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/application
    )
    target_link_libraries(leoradar-scan-controller-tests PRIVATE
        leoradar_core Qt6::Concurrent Qt6::Test
    )
    leoradar_enable_warnings(leoradar-scan-controller-tests)
    add_test(NAME scan-controller-unit-tests COMMAND leoradar-scan-controller-tests)
    set_tests_properties(scan-controller-unit-tests PROPERTIES TIMEOUT 20)

    add_executable(leoradar-live-monitoring-controller-tests
        tests/unit/test_live_monitoring_controller.cpp
        src/application/live_monitoring_controller.cpp
        src/application/live_monitoring_controller.h
    )
    target_include_directories(leoradar-live-monitoring-controller-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/application
    )
    target_link_libraries(leoradar-live-monitoring-controller-tests PRIVATE leoradar_core Qt6::Test)
    leoradar_enable_warnings(leoradar-live-monitoring-controller-tests)
    add_test(NAME live-monitoring-controller-tests COMMAND leoradar-live-monitoring-controller-tests)
    set_tests_properties(live-monitoring-controller-tests PROPERTIES TIMEOUT 20)

    add_executable(leoradar-discovery-service-tests
        tests/unit/test_discovery_service.cpp
        src/application/discovery_service.cpp
        src/application/discovery_service.h
    )
    target_include_directories(leoradar-discovery-service-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/application
    )
    target_link_libraries(leoradar-discovery-service-tests PRIVATE leoradar_core Qt6::Test)
    leoradar_enable_warnings(leoradar-discovery-service-tests)
    add_test(NAME discovery-service-unit-tests COMMAND leoradar-discovery-service-tests)
    set_tests_properties(discovery-service-unit-tests PROPERTIES TIMEOUT 20)

    add_executable(leoradar-device-inventory-tests
        tests/unit/test_device_inventory_service.cpp
        src/application/device_inventory_service.cpp
        src/application/device_inventory_service.h
    )
    target_include_directories(leoradar-device-inventory-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/application
    )
    target_link_libraries(leoradar-device-inventory-tests PRIVATE leoradar_core Qt6::Test)
    leoradar_enable_warnings(leoradar-device-inventory-tests)
    add_test(NAME device-inventory-service-tests COMMAND leoradar-device-inventory-tests)
    set_tests_properties(device-inventory-service-tests PROPERTIES TIMEOUT 20)

    add_executable(leoradar-device-tests
        tests/unit/test_device.cpp
    )
    target_link_libraries(leoradar-device-tests PRIVATE leoradar_core Qt6::Test)
    leoradar_enable_warnings(leoradar-device-tests)

    add_test(NAME device-registry-tests COMMAND leoradar-device-tests)
    set_tests_properties(device-registry-tests PROPERTIES TIMEOUT 20)

    add_executable(leoradar-ui-tests
        tests/ui/test_design_tokens.cpp
        src/ui/design_tokens.cpp
        src/ui/theme/theme_manager.cpp
        src/ui/theme/theme_manager.h
        src/ui/design_tokens.h
        resources/leoradar.qrc
    )
    target_include_directories(leoradar-ui-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/theme
    )
    target_link_libraries(leoradar-ui-tests PRIVATE Qt6::Widgets Qt6::Test)
    leoradar_enable_warnings(leoradar-ui-tests)

    add_test(NAME ui-design-token-tests COMMAND leoradar-ui-tests)
    set_tests_properties(ui-design-token-tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 20
    )

    add_executable(leoradar-navigation-tests
        resources/younglion.qrc
        tests/ui/test_navigation_rail.cpp
        src/ui/shell/navigation_rail.cpp
        src/ui/shell/navigation_rail.h
    )
    target_include_directories(leoradar-navigation-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/shell
    )
    target_link_libraries(leoradar-navigation-tests PRIVATE Qt6::Widgets Qt6::Test Qt6::Svg)
    leoradar_enable_warnings(leoradar-navigation-tests)

    add_test(NAME ui-navigation-tests COMMAND leoradar-navigation-tests)
    set_tests_properties(ui-navigation-tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 20
    )

    add_executable(leoradar-scanner-page-tests
        tests/ui/test_scanner_page.cpp
        src/ui/pages/scanner_page.cpp
        src/ui/pages/scanner_page.h
        src/core/scanner.h
    )
    target_include_directories(leoradar-scanner-page-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/pages
        ${CMAKE_CURRENT_SOURCE_DIR}/src/core
        ${CMAKE_CURRENT_SOURCE_DIR}/src/discovery
        ${CMAKE_CURRENT_SOURCE_DIR}/src/platform
    )
    target_link_libraries(leoradar-scanner-page-tests PRIVATE
        Qt6::Widgets Qt6::Network Qt6::Test
    )
    leoradar_enable_warnings(leoradar-scanner-page-tests)

    add_test(NAME ui-scanner-page-tests COMMAND leoradar-scanner-page-tests)
    set_tests_properties(ui-scanner-page-tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 20
    )

    add_executable(leoradar-overview-page-tests
        tests/ui/test_overview_page.cpp
        src/ui/pages/overview_page.cpp
        src/ui/pages/overview_page.h
        src/ui/widgets/metric_card.cpp
        src/ui/widgets/metric_card.h
    )
    target_include_directories(leoradar-overview-page-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/pages
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/widgets
    )
    target_link_libraries(leoradar-overview-page-tests PRIVATE Qt6::Widgets Qt6::Test)
    leoradar_enable_warnings(leoradar-overview-page-tests)

    add_test(NAME ui-overview-page-tests COMMAND leoradar-overview-page-tests)
    set_tests_properties(ui-overview-page-tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 20
    )

    add_executable(leoradar-motion-tests tests/ui/test_motion.cpp)
    target_link_libraries(leoradar-motion-tests PRIVATE Qt6::Widgets Qt6::Test)
    leoradar_enable_warnings(leoradar-motion-tests)
    add_test(NAME ui-motion-tests COMMAND leoradar-motion-tests)
    set_tests_properties(ui-motion-tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 20)

    add_executable(leoradar-workspace-page-tests
        resources/younglion.qrc
        tests/ui/test_workspace_page.cpp
        src/ui/language_manager.cpp
        src/ui/language_manager.h
        resources/leoradar.qrc
        src/ui/pages/workspace_page.cpp
        src/ui/pages/workspace_page.h
        src/ui/widgets/live_topology_view.cpp
        src/ui/widgets/live_topology_view.h
        src/ui/widgets/live_device_list_view.cpp
        src/ui/widgets/live_device_list_view.h
    )
    target_include_directories(leoradar-workspace-page-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/pages
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/widgets
    )
    target_link_libraries(leoradar-workspace-page-tests PRIVATE leoradar_core Qt6::Widgets Qt6::Test Qt6::Svg)
    leoradar_enable_topology_gpu(leoradar-workspace-page-tests)
    leoradar_enable_warnings(leoradar-workspace-page-tests)
    add_test(NAME ui-workspace-page-tests COMMAND leoradar-workspace-page-tests)
    set_tests_properties(ui-workspace-page-tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 20
    )

    add_executable(leoradar-live-topology-view-tests
        resources/younglion.qrc
        tests/ui/test_live_topology_view.cpp
        src/ui/widgets/live_topology_view.cpp
        src/ui/widgets/live_topology_view.h
    )
    target_include_directories(leoradar-live-topology-view-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/widgets
    )
    target_link_libraries(leoradar-live-topology-view-tests PRIVATE leoradar_core Qt6::Widgets Qt6::Test Qt6::Svg)
    leoradar_enable_topology_gpu(leoradar-live-topology-view-tests)
    leoradar_enable_warnings(leoradar-live-topology-view-tests)
    add_test(NAME ui-live-topology-view-tests COMMAND leoradar-live-topology-view-tests)
    set_tests_properties(ui-live-topology-view-tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 20
    )

    add_executable(leoradar-network-toolbar-tests
        tests/ui/test_network_toolbar.cpp
        src/ui/shell/network_toolbar.cpp
        src/ui/shell/network_toolbar.h
    )
    target_include_directories(leoradar-network-toolbar-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/shell
    )
    target_link_libraries(leoradar-network-toolbar-tests PRIVATE Qt6::Widgets Qt6::Test)
    leoradar_enable_warnings(leoradar-network-toolbar-tests)

    add_test(NAME ui-network-toolbar-tests COMMAND leoradar-network-toolbar-tests)
    set_tests_properties(ui-network-toolbar-tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 20
    )

    add_executable(leoradar-status-footer-tests
        tests/ui/test_status_footer.cpp
        src/ui/shell/status_footer.cpp
        src/ui/shell/status_footer.h
    )
    target_include_directories(leoradar-status-footer-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/shell
    )
    target_link_libraries(leoradar-status-footer-tests PRIVATE Qt6::Widgets Qt6::Test)
    leoradar_enable_warnings(leoradar-status-footer-tests)

    add_test(NAME ui-status-footer-tests COMMAND leoradar-status-footer-tests)
    set_tests_properties(ui-status-footer-tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 20
    )

    add_executable(leoradar-ui-component-tests
        tests/ui/test_ui_components.cpp
        src/ui/widgets/metric_card.cpp
        src/ui/widgets/metric_card.h
        src/ui/widgets/placeholder_page.cpp
        src/ui/widgets/placeholder_page.h
    )
    target_include_directories(leoradar-ui-component-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/widgets
    )
    target_link_libraries(leoradar-ui-component-tests PRIVATE Qt6::Widgets Qt6::Test)
    leoradar_enable_warnings(leoradar-ui-component-tests)

    add_test(NAME ui-component-tests COMMAND leoradar-ui-component-tests)
    set_tests_properties(ui-component-tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 20
    )

    add_executable(leoradar-devices-page-tests
        tests/ui/test_devices_page.cpp
        src/ui/pages/devices_page.cpp
        src/ui/pages/devices_page.h
        src/ui/device_filter_proxy_model.cpp
        src/ui/device_filter_proxy_model.h
        src/ui/device_details_widget.cpp
        src/ui/device_details_widget.h
        src/ui/design_tokens.cpp
        src/ui/design_tokens.h
        resources/leoradar.qrc
    )
    target_include_directories(leoradar-devices-page-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/pages
        ${CMAKE_CURRENT_SOURCE_DIR}/src/core
    )
    target_link_libraries(leoradar-devices-page-tests PRIVATE Qt6::Widgets Qt6::Network Qt6::Test)
    leoradar_enable_warnings(leoradar-devices-page-tests)
    add_test(NAME ui-devices-page-tests COMMAND leoradar-devices-page-tests)
    set_tests_properties(ui-devices-page-tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 20
    )

    add_executable(leoradar-ui-model-tests
        tests/ui/test_device_filter_proxy_model.cpp
        src/ui/device_filter_proxy_model.cpp
        src/ui/device_filter_proxy_model.h
    )
    target_include_directories(leoradar-ui-model-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/ui)
    target_link_libraries(leoradar-ui-model-tests PRIVATE Qt6::Widgets Qt6::Network Qt6::Test)
    leoradar_enable_warnings(leoradar-ui-model-tests)

    add_test(NAME ui-device-filter-tests COMMAND leoradar-ui-model-tests)

    add_executable(leoradar-ui-details-tests
        tests/ui/test_device_details_widget.cpp
        src/ui/device_details_widget.cpp
        src/ui/device_details_widget.h
    )
    target_include_directories(leoradar-ui-details-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui
        ${CMAKE_CURRENT_SOURCE_DIR}/src/core
    )
    target_link_libraries(leoradar-ui-details-tests PRIVATE
        Qt6::Widgets
        Qt6::Network
        Qt6::Test
    )
    leoradar_enable_warnings(leoradar-ui-details-tests)

    add_test(NAME ui-device-details-tests COMMAND leoradar-ui-details-tests)
    set_tests_properties(ui-device-details-tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 20
    )
    set_tests_properties(ui-device-filter-tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 20
    )

    add_executable(leoradar-network-map-ui-tests
        tests/ui/test_network_map_page.cpp
        src/ui/pages/network_map_page.cpp
        src/ui/pages/network_map_page.h
        src/ui/design_tokens.cpp
        src/ui/theme/theme_manager.cpp
        src/ui/theme/theme_manager.h
        resources/leoradar.qrc
    )
    target_include_directories(leoradar-network-map-ui-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/pages
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/theme
    )
    target_link_libraries(leoradar-network-map-ui-tests PRIVATE leoradar_core Qt6::Widgets Qt6::Test)
    leoradar_enable_warnings(leoradar-network-map-ui-tests)
    add_test(NAME ui-network-map-tests COMMAND leoradar-network-map-ui-tests)
    set_tests_properties(ui-network-map-tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 20
    )

    add_executable(leoradar-language-tests
        tests/ui/test_language_manager.cpp
        src/ui/language_manager.cpp
        src/ui/language_manager.h
        resources/leoradar.qrc
    )
    target_include_directories(leoradar-language-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui
    )
    target_link_libraries(leoradar-language-tests PRIVATE Qt6::Widgets Qt6::Test)
    leoradar_enable_warnings(leoradar-language-tests)
    add_test(NAME ui-language-tests COMMAND leoradar-language-tests)
    set_tests_properties(ui-language-tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 20
    )

    add_test(NAME app-ui-smoke COMMAND leoradar --smoke-test)
    set_tests_properties(app-ui-smoke PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 20)

    add_test(NAME app-starts COMMAND leoradar --version)
    set_tests_properties(app-starts PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION "LeoRadar"
        TIMEOUT 10
    )
endif()

set(CPACK_PACKAGE_NAME "LeoRadar")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Local network discovery tool")
set(CPACK_PACKAGE_VENDOR "YoungLionOrganization")
if(LEORADAR_NATIVE_PACKAGES)
    set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
    set(CPACK_PACKAGE_NAME "leoradar")
    set(CPACK_PACKAGE_CONTACT "YoungLionOrganization <contact@younglion.xyz>")
    string(REPLACE "-" "~" LEORADAR_NATIVE_VERSION "${LEORADAR_DISPLAY_VERSION}")
    set(CPACK_PACKAGE_VERSION "${LEORADAR_NATIVE_VERSION}")
    set(CPACK_DEBIAN_PACKAGE_MAINTAINER "${CPACK_PACKAGE_CONTACT}")
    set(CPACK_DEBIAN_PACKAGE_SECTION net)
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    set(CPACK_DEBIAN_PACKAGE_DEPENDS "iputils-ping, qt6-qpa-plugins, libqt6svg6")
    set(CPACK_RPM_PACKAGE_LICENSE "GPL-3.0-only")
    set(CPACK_RPM_PACKAGE_GROUP "Applications/Internet")
    set(CPACK_RPM_PACKAGE_REQUIRES "iputils, qt6-qtbase-gui, qt6-qtsvg")
    set(CPACK_RPM_PACKAGE_VERSION "${PROJECT_VERSION}")
    # RPM release orders alpha before a later stable package.
    if(LEORADAR_DISPLAY_VERSION MATCHES "-([A-Za-z0-9.]+)$")
        set(CPACK_RPM_PACKAGE_RELEASE "0.1.${CMAKE_MATCH_1}")
    endif()
    set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION
        /usr/share/applications /usr/share/metainfo /usr/share/icons /usr/share/icons/hicolor
        /usr/share/icons/hicolor/scalable /usr/share/icons/hicolor/scalable/apps)
endif()
include(CPack)
