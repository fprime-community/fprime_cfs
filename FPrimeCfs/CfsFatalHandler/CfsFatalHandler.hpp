// ======================================================================
// \title  CfsFatalHandler.hpp
// \brief  hpp file for CfsFatalHandler component implementation class
// ======================================================================

#ifndef FPrimeCfs_CfsFatalHandler_HPP
#define FPrimeCfs_CfsFatalHandler_HPP

#include "FPrimeCfs/CfsFatalHandler/CfsFatalHandlerComponentAc.hpp"
#include "FPrimeCfs/CfsFatalHandler/FppConstantsAc.hpp"
#include "Fw/Types/ConstStringBase.hpp"

namespace FPrimeCfs {

class CfsFatalHandler final : public CfsFatalHandlerComponentBase {
  public:
    // ----------------------------------------------------------------------
    // Component construction and destruction
    // ----------------------------------------------------------------------

    //! Construct CfsFatalHandler object
    explicit CfsFatalHandler(const char* const compName  //!< The component name
    );

    //! Destroy CfsFatalHandler object
    ~CfsFatalHandler();

  private:
    // ----------------------------------------------------------------------
    // Handler implementations for typed input ports
    // ----------------------------------------------------------------------

    //! Handler implementation for FatalReceive
    //!
    //! Stops the hosting cFS application through CFE_ES_ExitApp. Returns only
    //! when CFE_ES_ExitApp returns on a task that ES does not resolve to an
    //! external application.
    void FatalReceive_handler(FwIndexType portNum,  //!< The port number
                              FwEventIdType Id      //!< The ID of the FATAL event
                              ) override;

    // ----------------------------------------------------------------------
    // Helper functions
    // ----------------------------------------------------------------------

    //! Write one line to the cFE ES system log through
    //! FPrimeCfs::CfsSysLog::write. The single call site of the system-log
    //! writer in this component.
    static void writeSysLog(const Fw::ConstStringBase& message  //!< The line, ending in a newline
    );

    //! Whether the calling task belongs to an external cFS application,
    //! that is, to the application hosting this component
    static bool callerIsHostingApplicationTask();
};

}  // namespace FPrimeCfs

#endif
