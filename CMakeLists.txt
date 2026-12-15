cmake_minimum_required(VERSION 3.24)
project(obs-recording-notifications VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(OBS_SRC_DIR "" CACHE PATH "Path to local obs-studio source directory")
set(OBS_BUILD_DIR "" CACHE PATH "Path to local obs-studio build_x64 directory")

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)

add_library(${PROJECT_NAME} MODULE
    src/plugin-main.cpp
    src/RecNotifyOverlay.cpp
    src/RecNotifyOverlay.hpp
    resources.qrc
)

if(OBS_SRC_DIR AND OBS_BUILD_DIR)
    target_include_directories(${PROJECT_NAME} PRIVATE
        "${OBS_SRC_DIR}/libobs"
        "${OBS_SRC_DIR}/frontend/api"
        "${OBS_BUILD_DIR}/config"
    )
    target_link_libraries(${PROJECT_NAME} PRIVATE
        "${OBS_BUILD_DIR}/libobs/RelWithDebInfo/obs.lib"
        "${OBS_BUILD_DIR}/frontend/api/RelWithDebInfo/obs-frontend-api.lib"
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
    )
else()
    find_package(libobs REQUIRED)
    find_package(obs-frontend-api REQUIRED)
    target_link_libraries(${PROJECT_NAME} PRIVATE
        OBS::libobs
        OBS::obs-frontend-api
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
    )
endif()

if(WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE user32)
endif()

set_target_properties(${PROJECT_NAME} PROPERTIES
    PREFIX ""
    OUTPUT_NAME "obs-recording-notifications"
)

install(TARGETS ${PROJECT_NAME}
    LIBRARY DESTINATION "obs-recording-notifications/bin/64bit"
    RUNTIME DESTINATION "obs-recording-notifications/bin/64bit"
)
