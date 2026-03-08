// SPDX-License-Identifier: Apache-2.0
//
// BAC CubeSat — BacSbc Topology Setup and Teardown
//
// Follows the Ref deployment pattern from the F Prime framework.
// Autocoded functions are generated from instances.fpp and topology.fpp.

// Provides access to autocoded functions
#include <BacSbc/Top/BacSbcTopologyAc.hpp>

// Necessary project-specified types
#include <Fw/Types/MallocAllocator.hpp>

// Allows easy reference to objects in FPP/autocoder required namespaces
using namespace BacSbc;

// Allocator for cmdSeq buffer
Fw::MallocAllocator mallocator;

// Rate group divisor configuration:
//   Divisor 1 = 1 Hz (every tick), Divisor 10 = 0.1 Hz (every 10th tick)
Svc::RateGroupDriver::DividerSet rateGroupDivisorsSet{{{1, 0}, {10, 0}}};

// Rate group context arrays (unused in this project, but required by API)
U32 rateGroup1Context[Svc::ActiveRateGroup::CONNECTION_COUNT_MAX] = {};
U32 rateGroup2Context[Svc::ActiveRateGroup::CONNECTION_COUNT_MAX] = {};

enum TopologyConstants {
    COMM_PRIORITY = 34,
};

/**
 * \brief configure/setup components in project-specific way
 */
void configureTopology() {
    // Rate group driver needs a divisor list
    rateGroupDriverComp.configure(rateGroupDivisorsSet);

    // Rate groups require context arrays
    rateGroup1Comp.configure(rateGroup1Context, FW_NUM_ARRAY_ELEMENTS(rateGroup1Context));
    rateGroup2Comp.configure(rateGroup2Context, FW_NUM_ARRAY_ELEMENTS(rateGroup2Context));

    // Command sequencer needs memory for command sequences
    cmdSeq.allocateBuffer(0, mallocator, 5 * 1024);
}

namespace BacSbc {

void setupTopology(const TopologyState& state) {
    // Autocoded initialization. Function provided by autocoder.
    initComponents(state);
    // Autocoded id setup. Function provided by autocoder.
    setBaseIds();
    // Autocoded connection wiring. Function provided by autocoder.
    connectComponents();
    // Autocoded command registration. Function provided by autocoder.
    regCommands();
    // Autocoded configuration. Function provided by autocoder.
    configComponents(state);

    // Configure comDriver for GDS communication (if host/port provided)
    if (state.hostname != nullptr && state.port != 0) {
        comDriver.configure(state.hostname, state.port);
    }

    // Project-specific component configuration
    configureTopology();

    // Autocoded parameter loading. Function provided by autocoder.
    loadParameters();
    // Autocoded task kick-off (active components). Function provided by autocoder.
    startTasks(state);

    // Start comDriver if GDS connection is configured
    if (state.hostname != nullptr && state.port != 0) {
        Os::TaskString name("ReceiveTask");
        comDriver.start(name, COMM_PRIORITY, Default::STACK_SIZE);
    }

    // BAC hardware initialization (after F Prime tasks are running)
    cspBridge.initCsp(state.canInterface);
    hkCollector.initSensors(state.i2cBus);
    camCapture.initCameras(state.imageStorageDir);
}

void startRateGroups(const Fw::TimeInterval& interval) {
    // linuxTimer.startTimer() blocks until quit() is called.
    // This drives the fundamental tick rate of the system.
    linuxTimer.startTimer(interval);
}

void stopRateGroups() {
    linuxTimer.quit();
}

void teardownTopology(const TopologyState& state) {
    // Autocoded (active component) task clean-up
    stopTasks(state);
    freeThreads(state);

    // Stop the comDriver, free thread
    comDriver.stop();
    (void)comDriver.join();

    // Resource deallocation
    cmdSeq.deallocateBuffer(mallocator);
    tearDownComponents(state);
}

}  // namespace BacSbc
