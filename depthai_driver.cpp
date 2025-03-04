#include "depthai_driver.h"
#include <iostream>
#include <cmath>
#include <pthread.h>

// Main entry point for registering the driver
// The following is called on startup of the Player framework
extern "C" {
    int player_driver_init(DriverTable* table) {
        std::cout << "player_driver_init: Registering OAK DRIVER ..." << std::endl;
        depthai_Register(table);
        return 0;
    }
}

/// @brief Registers the depth camera driver to the Player driver table.
/// @param table List of available driver classes.
/// TODO: Possibly modify the driver name to be dynamic OR
///       extract the name from the cfg file.
void depthai_Register(DriverTable* table) {
    table->AddDriver("depthaigrid", depthai_init);
}

/// @brief Initializes an instance of the depth camera driver.
/// @param cf Contains a pointer to the cfg file of the Player.
/// @param section File section of the cfg file. 
/// @return An instance of the depth camera driver.
/// @details 
///   This is a callback function that is called when the Player
///   Driver class starts initializing the added drivers.
Driver* depthai_init(ConfigFile* cf, int section) {
    return (Driver*)(new DepthAIGridDriver(cf, section));
}

// Constructor: Initialize the driver and read configuration
DepthAIGridDriver::DepthAIGridDriver(ConfigFile* cf, int section)
    : ThreadedDriver(cf,section,true,PLAYER_MSGQUEUE_DEFAULT_MAXLEN), device(nullptr) {
    // Read info from the cfg file
    numberOfRegions = cf->ReadInt(section, "numberOfRegions", 5);
    numberOfRows = cf->ReadInt(section, "numberOfRows", 1);
    threshold = cf->ReadFloat(section, "threshold", 0.4f);
    // Extract the driver id from th cfg file
    if (cf->ReadDeviceAddr(&laser_id, section, "provides", PLAYER_LASER_CODE, -1, "lidar")) {
        PLAYER_ERROR("Failed to register laser interface.");
        SetError(-1);
        return;
    }
    // Add an interface to the Player depthaigrid driver
    if (AddInterface(laser_id)) {
        PLAYER_ERROR("Failed to add laser interface.");
        SetError(-1);
        return;
    }
}

// Destructor: Clean up resources
DepthAIGridDriver::~DepthAIGridDriver() {
    if (device) delete device;
}

// Main setup: Initialize the DepthAI pipeline
int DepthAIGridDriver::MainSetup() {
    PLAYER_MSG0(0, "Setting up the camera...\n");
    dai::Pipeline pipeline;

    // initialize stereo camera properties
    std::shared_ptr<dai::node::MonoCamera> mono_left = pipeline.create<dai::node::MonoCamera>();
    std::shared_ptr<dai::node::MonoCamera> mono_right = pipeline.create<dai::node::MonoCamera>();
    std::shared_ptr<dai::node::StereoDepth> stereo = pipeline.create<dai::node::StereoDepth>();
    std::shared_ptr<dai::node::SpatialLocationCalculator> spatial_location_calculator = pipeline.create<dai::node::SpatialLocationCalculator>();

    std::shared_ptr<dai::node::XLinkOut> xout_depth = pipeline.create<dai::node::XLinkOut>();
    std::shared_ptr<dai::node::XLinkOut> xout_spatial_data = pipeline.create<dai::node::XLinkOut>();
    std::shared_ptr<dai::node::XLinkIn> xin_spatial_calc_config = pipeline.create<dai::node::XLinkIn>();

    // Initialize stream names of camera
    xout_depth->setStreamName("depth");
    xout_spatial_data->setStreamName("spatialData");
    xin_spatial_calc_config->setStreamName("spatialCalcConfig");

    // Set resolutions of camera lenses
    mono_left->setResolution(dai::MonoCameraProperties::SensorResolution::THE_400_P);
    mono_left->setCamera("left");
    mono_right->setResolution(dai::MonoCameraProperties::SensorResolution::THE_400_P);
    mono_right->setCamera("right");

    stereo->setDefaultProfilePreset(dai::node::StereoDepth::PresetMode::HIGH_DENSITY);
    stereo->setLeftRightCheck(true);
    stereo->setExtendedDisparity(true);
    spatial_location_calculator->inputConfig.setWaitForMessage(false);

    float row_height = 1.0f / numberOfRows;   // Height of each row in normalized coordinates
    float col_width = 1.0f / numberOfRegions; // Width of each column in normalized coordinates

    // Init thresholds for each cell and the ROI
    for (int row = 0; row < numberOfRows; ++row) {
        for (int col = 0; col < numberOfRegions; ++col) {
            dai::SpatialLocationCalculatorConfigData config;
            config.depthThresholds.lowerThreshold = 200;
            config.depthThresholds.upperThreshold = 10000;
            config.roi = dai::Rect(
                dai::Point2f(col * col_width, row * row_height),               // Top-left corner
                dai::Point2f((col + 1) * col_width, (row + 1) * row_height)   // Bottom-right corner
            );
            spatial_location_calculator->initialConfig.addROI(config);
        }
    }

    // link each camera to the hardware
    mono_left->out.link(stereo->left);
    mono_right->out.link(stereo->right);
    stereo->depth.link(spatial_location_calculator->inputDepth);
    spatial_location_calculator->passthroughDepth.link(xout_depth->input);
    spatial_location_calculator->out.link(xout_spatial_data->input);
    xin_spatial_calc_config->out.link(spatial_location_calculator->inputConfig);

    device = new dai::Device(pipeline);

    PLAYER_MSG0(0, "DepthAI driver initialized.");
    return 0;
}

// Main quit: Clean up resources
void DepthAIGridDriver::MainQuit() {
    if (device) delete device;
    PLAYER_MSG0(0, "DepthAI driver shutting down.");
}

// Main loop: Process frames and publish data
void DepthAIGridDriver::Main() {
    while (true) {
        pthread_testcancel();
        process_frame();
        usleep(10000); // 10 ms
    }
}

// Process a single frame
void DepthAIGridDriver::process_frame() {
    if (!device) {
        PLAYER_ERROR("Device not initialized.");
        return;
    }
    // Extract the depth and spatial data
    auto depthQueue = device->getOutputQueue("depth", 4, false);
    auto spatialQueue = device->getOutputQueue("spatialData", 4, false);

    if (!depthQueue || !spatialQueue) {
        PLAYER_ERROR("Failed to get output queues.");
        return;
    }

    auto inDepth = depthQueue->get<dai::ImgFrame>();
    if (!inDepth) {
        PLAYER_ERROR("Failed to get depth frame.");
        return;
    }

    // Convert depth format to opencv format for handling
    cv::Mat depthFrame = inDepth->getFrame();
    cv::Mat depthFrameColor;
    cv::normalize(depthFrame, depthFrameColor, 255, 0, cv::NORM_INF, CV_8UC1);
    cv::equalizeHist(depthFrameColor, depthFrameColor);
    cv::applyColorMap(depthFrameColor, depthFrameColor, cv::COLORMAP_HOT);

    auto spatialData = spatialQueue->get<dai::SpatialLocationCalculatorData>()->getSpatialLocations();
    if (spatialData.empty()) {
        PLAYER_ERROR("Spatial data is empty.");
        return;
    }

    std::vector<float> closest_distance_per_column(numberOfRegions, std::numeric_limits<float>::max());

    for (const auto& data : spatialData) {
        // Denormalize depth frames
        auto roi = data.config.roi.denormalize(depthFrameColor.cols, depthFrameColor.rows);
        // Extract column index to fill vertical distances
        int colIndex = static_cast<int>(roi.topLeft().x) / (depthFrameColor.cols / numberOfRegions);
        if (colIndex >= 0 && colIndex < numberOfRegions) {
            // Extract the closest point in a vertical column to @var closest_distance_per_column
            float rawDistance = std::sqrt(data.spatialCoordinates.x * data.spatialCoordinates.x +
                                          data.spatialCoordinates.y * data.spatialCoordinates.y +
                                          data.spatialCoordinates.z * data.spatialCoordinates.z) / 1000.0f;
            closest_distance_per_column[colIndex] = std::min(closest_distance_per_column[colIndex], rawDistance);
        }
    }

    update_laser_readings(closest_distance_per_column);
}

/// @brief Publish the camera readings in a laser interface.
/// @param closest_distance_per_column A 1D vector containing the closest poing of each column
/// @details
///   The distances are sent out in laser format due to the 1D nature of the lidar interface.
///   Since the robot generates a 2D vector of distances with the depth camera, it would be
///   easier to modify it to a 1D vector containing the closest distance for each column.
void DepthAIGridDriver::update_laser_readings(const std::vector<float>& closest_distance_per_column) {
    player_laser_data laser_data;
    memset(&laser_data, 0, sizeof(laser_data));
    laser_data.min_angle = 0.0;
    laser_data.max_angle = M_PI;
    laser_data.resolution = (M_PI) / numberOfRegions;
    laser_data.ranges_count = numberOfRegions;
    laser_data.max_range = 0.25;

    laser_data.ranges = new float[numberOfRegions];

    for (int col = 0; col < numberOfRegions; ++col) {
            std::cout << "Publishing laser data with distance: " << laser_data.ranges << " \n";
        if (closest_distance_per_column[col] < std::numeric_limits<float>::max()) {
            laser_data.ranges[col] = closest_distance_per_column[col];
        } else {
            laser_data.ranges[col] = std::numeric_limits<float>::max(); // No obstacle detected
        }
    }
    
    std::cout << "Publishing laser data with " << laser_data.ranges_count << " ranges.\n";

    // Publish the laser data
    Publish(laser_id, PLAYER_MSGTYPE_DATA, PLAYER_LASER_DATA_SCAN, &laser_data);

    // Free dynamically allocated memory after publishing
    delete[] laser_data.ranges;
}
