// SPDX-License-Identifier: Apache-2.0
//
// BAC CubeSat — BacSbc Topology Constants

#ifndef BAC_SBC_TOPOLOGY_DEFS_HPP
#define BAC_SBC_TOPOLOGY_DEFS_HPP

#include <Fw/Types/MallocAllocator.hpp>

namespace BacSbc {

    /// Queue depths for active components
    namespace Defaults {
        constexpr FwSizeType QUEUE_DEPTH = 10;
        constexpr FwSizeType STACK_SIZE  = 64 * 1024;  // 64 KiB default stack
    }

    /// CspBridge task config (highest BAC priority)
    namespace CspBridgeConfig {
        constexpr FwSizeType QUEUE_DEPTH = 20;
        constexpr FwSizeType STACK_SIZE  = 64 * 1024;
        constexpr Os::Task::ParamType PRIORITY = 40;
    }

    /// HkCollector task config (medium priority)
    namespace HkCollectorConfig {
        constexpr FwSizeType QUEUE_DEPTH = 10;
        constexpr FwSizeType STACK_SIZE  = 32 * 1024;
        constexpr Os::Task::ParamType PRIORITY = 50;
    }

    /// CamCapture task config (lowest BAC priority)
    namespace CamCaptureConfig {
        constexpr FwSizeType QUEUE_DEPTH = 10;
        constexpr FwSizeType STACK_SIZE  = 64 * 1024;
        constexpr Os::Task::ParamType PRIORITY = 90;
    }

    /// SocketCAN interface used by CspBridge
    constexpr const char* CSP_CAN_INTERFACE = "can0";

    /// I2C bus number for CM5 carrier board sensors
    constexpr int I2C_BUS = 1;

    /// Image storage directory
    constexpr const char* IMAGE_STORAGE_DIR = "/cf/images";

}  // namespace BacSbc

#endif  // BAC_SBC_TOPOLOGY_DEFS_HPP
