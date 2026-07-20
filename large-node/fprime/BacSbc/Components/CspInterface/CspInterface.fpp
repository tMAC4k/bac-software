module Roci {

    @ Status of a CSP transport operation.
    enum CspStatus: U8 {
        CSP_OK = 0 @< Operation completed
        CSP_ERROR = 1 @< Connect/alloc/timeout failure (see driver events)
    }

    @ One-way CSP send (fire and forget).
    port CspSend(
        node: U8 @< Destination CSP node address
        cspPort: U8 @< Destination CSP port
        ref payload: Fw.Buffer @< Payload to send
    ) -> Roci.CspStatus

    @ Round-trip CSP transaction: send the request and wait for one reply
    @ packet on the same connection. On CSP_OK the reply is copied into
    @ rxPayload and its size is set to the number of bytes received.
    port CspTransact(
        node: U8 @< Destination CSP node address
        cspPort: U8 @< Destination CSP port
        ref txPayload: Fw.Buffer @< Request payload
        ref rxPayload: Fw.Buffer @< Reply buffer; size set to bytes received
    ) -> Roci.CspStatus

    @ Received CSP packet delivered to the client (called from the driver
    @ receive task; the payload is only valid for the duration of the call).
    port CspRecv(
        node: U8 @< Source CSP node address
        cspPort: U8 @< Destination CSP port the packet arrived on
        ref payload: Fw.Buffer @< Packet payload
    )

    @ CSP transport driver: owns libcsp, the SocketCAN interface and the
    @ router/receive tasks. Clients send through the cspSend/cspTransact
    @ ports and receive packets on the cspRecv port, keeping all
    @ CSP-specific code out of the protocol components.
    passive component CspInterface {

        @ One-way send from clients.
        guarded input port cspSend: Roci.CspSend

        @ Round-trip transaction from clients.
        guarded input port cspTransact: Roci.CspTransact

        @ Received packets delivered to the client.
        output port cspRecv: Roci.CspRecv

        # ------------------------------------------------------------------
        # Events
        # ------------------------------------------------------------------

        @ CSP initialized and listening on the CAN interface.
        event CONNECTED \
            severity activity high \
            format "CspInterface: connected to CAN interface"

        @ CSP transport error (interface open, connect, alloc, worker start).
        event TRANSPORT_ERROR(
            msg: string size 80
        ) \
            severity warning high \
            format "CspInterface: error - {}"

        ###############################################################################
        # Standard AC Ports: Required for Events                                      #
        ###############################################################################
        @ Port for requesting the current time
        time get port timeGetOut

        @ Enables event handling
        import Fw.Event
    }
}
