// ======================================================================
// \title  CspInterface.hpp
// \brief  hpp file for the CSP transport driver component
// ======================================================================

#ifndef Roci_CspInterface_HPP
#define Roci_CspInterface_HPP

#include <Os/Task.hpp>
#include "BacSbc/Components/CspInterface/CspInterfaceComponentAc.hpp"

extern "C" {
#include <bac/node_ids.h>
}

namespace Roci {

class CspInterface final : public CspInterfaceComponentBase {
  public:
    //! CSP connect/read timeout in milliseconds.
    static constexpr U32 CSP_TIMEOUT_MS = 1000;

    //! CSP socket listen backlog.
    static constexpr U32 CSP_CONN_BACKLOG = 10;

    //! Construct CspInterface object
    explicit CspInterface(const char* const compName);

    //! Destroy CspInterface object
    ~CspInterface();

    //! Initialize libcsp and open the SocketCAN interface.
    //! Called after component construction and port connection.
    //! @param canInterface  SocketCAN interface name (e.g. "can0")
    void configure(const char* canInterface);

  private:
    // ----------------------------------------------------------------------
    // Handler implementations for typed input ports
    // ----------------------------------------------------------------------

    //! Handler implementation for cspSend (one-way send)
    Roci::CspStatus cspSend_handler(FwIndexType portNum,
                                    U8 node,
                                    U8 cspPort,
                                    Fw::Buffer& payload) override;

    //! Handler implementation for cspTransact (send + one reply)
    Roci::CspStatus cspTransact_handler(FwIndexType portNum,
                                        U8 node,
                                        U8 cspPort,
                                        Fw::Buffer& txPayload,
                                        Fw::Buffer& rxPayload) override;

    // ------------------------------------------------------------------
    // Worker tasks
    // ------------------------------------------------------------------

    //! Os::Task entry + receive loop: blocks on csp_accept(), delivers
    //! packets to the client through the cspRecv port.
    static void rxTaskEntry(void* ptr);

    //! Os::Task entry + router loop: pumps csp_route_work() so frames
    //! reach the sockets.
    static void routerTaskEntry(void* ptr);

    // ------------------------------------------------------------------
    // State
    // ------------------------------------------------------------------

    Os::Task m_rxTask;      //!< Receive task handle
    Os::Task m_routerTask;  //!< CSP router task handle (pumps csp_route_work)
    bool m_running;         //!< Worker task run flag
    bool m_cspInitialized;  //!< libcsp init success flag
};

}  // namespace Roci

#endif
