// ======================================================================
// \title  CfsFatalHandlerTester.hpp
// \brief  hpp file for CfsFatalHandler component test harness implementation
// class
// ======================================================================

#ifndef FPrimeCfs_CfsFatalHandlerTester_HPP
#define FPrimeCfs_CfsFatalHandlerTester_HPP

#include "FPrimeCfs/CfsFatalHandler/CfsFatalHandler.hpp"
#include "FPrimeCfs/CfsFatalHandler/CfsFatalHandlerGTestBase.hpp"
#include "FPrimeCfs/CfsFatalHandler/test/ut/stubs/CfeStubs.hpp"

namespace FPrimeCfs {

class CfsFatalHandlerTester final : public CfsFatalHandlerGTestBase {
  public:
    // Maximum size of histories storing events, telemetry, and port outputs
    static const FwSizeType MAX_HISTORY_SIZE = 10;

    // Instance ID supplied to the component instance under test
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;

    //! How an invocation of FatalReceive ended
    enum class Outcome {
        RETURNED,      //!< The handler returned to the caller
        LEFT_IN_EXIT,  //!< The handler never came back from CFE_ES_ExitApp
        LEFT_IN_HOLD   //!< The handler was still delaying after CFE_ES_ExitApp
                       //!< returned
    };

  public:
    //! Construct object CfsFatalHandlerTester
    CfsFatalHandlerTester();

    //! Destroy object CfsFatalHandlerTester
    ~CfsFatalHandlerTester();

  public:
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    //! Each FATAL announcement requests ES exit with APP_ERROR
    void testExitRequested();

    //! The FATAL ID is in the ES system log before the exit request
    void testTraceBeforeExit();

    //! The calling task is delayed the exit delay before the exit request
    void testExitDelay();

    //! A failed system-log write does not prevent the exit request
    void testSysLogWriteFails();

    //! A failed delay does not prevent the exit request
    void testExitDelayFails();

    //! A returned ES exit writes the failure to the ES system log
    void testReturnedExitLogged();

    //! A returned exit on a hosting-application task repeats the hold delay
    void testReturnedExitHostingTask();

    //! A returned exit on a cFE core task returns to the caller
    void testReturnedExitCoreTask();

    //! A returned exit on a task ES cannot resolve returns to the caller
    void testReturnedExitUnknownTask();

  private:
    //! Invoke FatalReceive and report how the invocation ended
    Outcome announceFatal(FwEventIdType id);

    //! Index in the call log of the first call of a kind, or -1
    static int firstIndexOf(CfeStub::Call::Kind kind);

    //! Number of calls of a kind in the call log
    static unsigned int countOf(CfeStub::Call::Kind kind);

    //! Check the calls up to and including the exit request:
    //! trace of the ID, the exit delay, CFE_ES_ExitApp(APP_ERROR)
    static void checkExitSequence(FwEventIdType id);

    //! Check that the call after the exit request is the exit-failure line for
    //! the ID and that it is the only such write
    static void checkExitFailureLogged(FwEventIdType id);

    //! The system-log line expected for an ID: prefix, hexadecimal ID, suffix
    static std::string expectedLine(FwEventIdType id, const char* suffix);

    //! Connect ports
    void connectPorts();

    //! Initialize components
    void initComponents();

  private:
    //! The component under test
    CfsFatalHandler component;
};

}  // namespace FPrimeCfs

#endif
