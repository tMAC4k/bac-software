// SPDX-License-Identifier: Apache-2.0
//
// BAC CubeSat — BacSbc Topology Definitions
//
// Required by the F Prime topology autocoder.
// Follows the Ref deployment pattern.

#ifndef BAC_SBC_TOPOLOGY_DEFS_HPP
#define BAC_SBC_TOPOLOGY_DEFS_HPP

#include "BacSbc/Top/FppConstantsAc.hpp"

// Subtopology PingEntries includes
#include "Svc/Subtopologies/CdhCore/PingEntries.hpp"
#include "Svc/Subtopologies/ComFprime/PingEntries.hpp"
#include "Svc/Subtopologies/FileHandling/PingEntries.hpp"

// Subtopology TopologyDefs includes
#include "Svc/Subtopologies/CdhCore/SubtopologyTopologyDefs.hpp"
#include "Svc/Subtopologies/ComFprime/SubtopologyTopologyDefs.hpp"
#include "Svc/Subtopologies/FileHandling/SubtopologyTopologyDefs.hpp"

// ComFprime enum includes (used by autocoded topology for port indexing)
#include "Svc/Subtopologies/ComFprime/Ports_ComBufferQueueEnumAc.hpp"
#include "Svc/Subtopologies/ComFprime/Ports_ComPacketQueueEnumAc.hpp"

/**
 * \brief Ping entry constants for health monitoring
 *
 * Each component that supports health pings needs WARN and FATAL
 * thresholds. WARN pings missed -> WARNING_HI event. FATAL pings
 * missed -> FATAL event.
 */
namespace PingEntries {
namespace BacSbc_cspBridge {
    enum { WARN = 3, FATAL = 5 };
}
namespace BacSbc_hkCollector {
    enum { WARN = 3, FATAL = 5 };
}
namespace BacSbc_camCapture {
    enum { WARN = 3, FATAL = 5 };
}
namespace BacSbc_rateGroup1Comp {
    enum { WARN = 3, FATAL = 5 };
}
namespace BacSbc_rateGroup2Comp {
    enum { WARN = 3, FATAL = 5 };
}
namespace BacSbc_cmdSeq {
    enum { WARN = 3, FATAL = 5 };
}
}  // namespace PingEntries

namespace BacSbc {

/**
 * \brief Topology state object
 *
 * The topology autocoder requires a TopologyState struct.
 * Contains subtopology states and BAC-specific hardware configuration.
 */
struct TopologyState {
    // GDS connection (for TcpClient comDriver)
    const char* hostname = nullptr;
    U16 port = 0;

    // Subtopology states
    CdhCore::SubtopologyState cdhCore;
    ComFprime::SubtopologyState comFprime;
    FileHandling::SubtopologyState fileHandling;

    // BAC hardware config
    const char* canInterface = "can0";
    int i2cBus = 1;
    const char* imageStorageDir = "/cf/images";
};

namespace PingEntries = ::PingEntries;

}  // namespace BacSbc

#endif  // BAC_SBC_TOPOLOGY_DEFS_HPP
