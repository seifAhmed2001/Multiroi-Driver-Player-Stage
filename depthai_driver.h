#ifndef DEPTHAI_DRIVER_H
#define DEPTHAI_DRIVER_H

#include <playercore.h>
#include <depthai/depthai.hpp>
#include <vector>
#include <mutex>

// Forward declarations
class DepthAIGridDriver;

void depthai_Register(DriverTable* table);
Driver* depthai_init(ConfigFile* cf, int section);

class DepthAIGridDriver : public ThreadedDriver {
public:
    DepthAIGridDriver(ConfigFile* cf, int section);
    virtual ~DepthAIGridDriver();

    int MainSetup();
    void MainQuit();
    void Main();

private:
    // Helper functions
    void processFrame();
    void updateLaserReadings(const std::vector<float>& closestDistancePerColumn) ;

    // DepthAI components
    dai::Device* device;
    dai::Pipeline pipeline;

    // Player laser interface
    player_devaddr_t laser_id;
    int numberOfRegions;
    int numberOfRows;
    float threshold;

    std::vector<std::vector<float>> gridDistances;
    std::vector<bool> columnObstacle;
};

#endif // DEPTHAI_DRIVER_H
