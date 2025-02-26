cmake_minimum_required(VERSION 3.10)

# Set the project name and version
project(RoboticsDriver VERSION 1.0 LANGUAGES CXX)

# Specify the C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Define installation paths
set(INSTALL_PREFIX "/home/lab01/Robotics/install")
set(DEPTHAI_SHARED_PATH "/home/lab01/Robotics/depthai/shared/depthai-shared/3rdparty")

# Include directories
include_directories(
    ${INSTALL_PREFIX}/include
    ${INSTALL_PREFIX}/include/player-3.1
    ${INSTALL_PREFIX}/include/player-3.1/libplayercore
    ${INSTALL_PREFIX}/include/player-3.1/libplayerinterface
    ${INSTALL_PREFIX}/include/depthai
    ${INSTALL_PREFIX}/include/opencv4
    ${DEPTHAI_SHARED_PATH}
    /usr/include/tirpc
    ${INSTALL_PREFIX}/include/depthai-shared/include
    ${INSTALL_PREFIX}/lib/cmake/depthai/dependencies/include
)

# Library paths
link_directories(${INSTALL_PREFIX}/lib)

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
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:roi> ${INSTALL_PREFIX}/lib/
    COMMENT "Copying libroi.so to ${INSTALL_PREFIX}/lib/"
)
