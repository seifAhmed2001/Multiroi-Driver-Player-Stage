cmake_minimum_required(VERSION 3.10)

# Set the project name and version
project(RoboticsDriver VERSION 1.0 LANGUAGES CXX)

# Specify the C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Define installation paths
set(PLAYER_INSTALL "./robotics-deps/player")
set(DEPTHAI_INSTALL "./robotics-deps/depthai-core")
set(OPENCV_INSTALL "./robotics-deps/opencv")

# Include directories
include_directories(
    ${PLAYER_INSTALL}/include/player-3.1
    ${PLAYER_INSTALL}/include/player-3.1/libplayercore
    ${DEPTHAI_INSTALL}/include/
    ${DEPTHAI_INSTALL}/include/depthai
    ${DEPTHAI_INSTALL}/include/depthai-shared/3rdparty
    ${DEPTHAI_INSTALL}/lib/cmake/depthai/dependencies/include
    ${OPENCV_INSTALL}/include/opencv4
    /usr/include/tirpc
)

# Library paths
link_directories(
    ${PLAYER_INSTALL}/lib
    ${DEPTHAI_INSTALL}/lib
    ${OPENCV_INSTALL}/lib
)

# Source files
set(SOURCES depthai_driver.cpp)

# Define the shared library
add_library(roi SHARED ${SOURCES})

# Link necessary libraries
target_link_libraries(roi
    pthread
    playercore
    depthai-core
    depthai-opencv
    opencv_core
    opencv_imgproc
    opencv_highgui
    tirpc
)

# Enable debugging symbols
set(CMAKE_BUILD_TYPE Debug)

# Automatically copy `libroi.so` to /home/lab01/Robotics/install/lib/ after building
add_custom_command(TARGET roi POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:roi> ${PLAYER_INSTALL}/lib
    COMMENT "Copying libroi.so to ${PLAYER_INSTALL}/lib"
)
