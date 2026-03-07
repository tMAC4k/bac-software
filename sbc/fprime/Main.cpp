// SPDX-License-Identifier: Apache-2.0
//
// BAC CubeSat — BacSbc Deployment Entry Point
//
// Follows the F Prime v4 pattern: Os::init(), TopologyState,
// setupTopology/startRateGroups/teardownTopology.

#include <BacSbc/Top/BacSbcTopology.hpp>
#include <signal.h>
#include <getopt.h>
#include <cstdlib>
#include <cstdio>
#include <Os/Os.hpp>

static void print_usage(const char* app) {
    (void)printf("Usage: ./%s [options]\n-a\thostname/IP address\n-p\tport_number\n", app);
}

static void signalHandler(int signum) {
    BacSbc::stopRateGroups();
}

int main(int argc, char* argv[]) {
    Os::init();

    U16 port_number = 0;
    I32 option = 0;
    char* hostname = nullptr;

    // Parse command-line arguments (fprime-gds passes -p <port> -a <addr>)
    while ((option = getopt(argc, argv, "hp:a:")) != -1) {
        switch (option) {
            case 'a':
                hostname = optarg;
                break;
            case 'p':
                port_number = static_cast<U16>(atoi(optarg));
                break;
            case 'h':
            case '?':
            default:
                print_usage(argv[0]);
                return (option == 'h') ? 0 : 1;
        }
    }

    // Topology state carries configuration into setup
    BacSbc::TopologyState inputs;
    inputs.hostname = hostname;
    inputs.port = port_number;

    // Setup program shutdown via Ctrl-C
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);
    (void)printf("Hit Ctrl-C to quit\n");

    // Setup topology — construct, init, connect, register, start tasks
    BacSbc::setupTopology(inputs);

    // Block here: linuxTimer.startTimer() drives rate groups until quit()
    BacSbc::startRateGroups(Fw::TimeInterval(1, 0));

    // Tear down topology — stop tasks, free threads, deallocate
    BacSbc::teardownTopology(inputs);
    (void)printf("Exiting...\n");

    return EXIT_SUCCESS;
}
