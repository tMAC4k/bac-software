// SPDX-License-Identifier: Apache-2.0
//
// BAC CubeSat — BacSbc Topology Public Interface

#ifndef BAC_SBC_TOPOLOGY_HPP
#define BAC_SBC_TOPOLOGY_HPP

#include "BacSbcTopologyDefs.hpp"
#include <Fw/Time/TimeInterval.hpp>

namespace BacSbc {

void setupTopology(const TopologyState& state);
void startRateGroups(const Fw::TimeInterval& interval);
void stopRateGroups();
void teardownTopology(const TopologyState& state);

}  // namespace BacSbc

#endif  // BAC_SBC_TOPOLOGY_HPP
