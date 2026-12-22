module FPrimeCfs {

    @ Delay, in milliseconds, between the FATAL ID trace and the ES exit request
    constant CFS_FATAL_HANDLER_EXIT_DELAY_MS = 1000

    @ Delay, in milliseconds, of each hold-loop pass after a returned ES exit
    constant CFS_FATAL_HANDLER_HOLD_DELAY_MS = 500

    @ FATAL event handler for an F Prime application hosted as a cFS
    @ application. A drop-in replacement for Svc.FatalHandler: on a FATAL
    @ announcement it stops the hosting cFS application through
    @ CFE_ES_ExitApp. The cFS process and the other applications keep running.
    passive component CfsFatalHandler {

        @ FATAL announcement input port. Returns only when ES exit returns on a
        @ task that ES does not resolve to an external application.
        sync input port FatalReceive: Svc.FatalEvent

    }

}
