// ======================================================================
// \title  CfsSysLogAssertHook.hpp
// \brief  Assert hook writing F Prime assert text to the cFE ES system log
// ======================================================================
#ifndef FPRIMECFS_CFSSYSLOGASSERTHOOK_HPP
#define FPRIMECFS_CFSSYSLOGASSERTHOOK_HPP

#include "FPrimeCfs/CfsSysLog/CfsSysLog.hpp"
#include "Fw/Types/Assert.hpp"

namespace FPrimeCfs {

//! Delay, in milliseconds, of each hold-loop pass after a returned ES exit
constexpr U32 ASSERT_HOLD_DELAY_MS = 500;

//! Text written when ES exit returns
constexpr CHAR ASSERT_EXIT_RETURNED_TEXT[] = "CfsSysLog: CFE_ES_ExitApp returned";

//! \brief Assert hook writing each outermost assertion's text to the cFE ES
//! system log
//!
//! Forwards every report and action to the hook registered before it. With no
//! earlier hook it stops the hosting cFS application through CFE_ES_ExitApp.
class CfsSysLogAssertHook final : public Fw::AssertHook {
    friend class CfsSysLogTester;

  public:
    //! Register the module's single hook in front of the hook registered now
    //!
    //! Clears the nested-assertion state on every call; registers on the first
    //! call only.
    static void install();

    //! Write the assert text unless nested, then forward to the earlier hook
    void reportAssert(FILE_NAME_ARG file,
                      FwSizeType lineNo,
                      FwSizeType numArgs,
                      FwAssertArgType arg1,
                      FwAssertArgType arg2,
                      FwAssertArgType arg3,
                      FwAssertArgType arg4,
                      FwAssertArgType arg5,
                      FwAssertArgType arg6) override;

    //! Write the assert text formatted by the base reportAssert to the system log
    void printAssert(const CHAR* msg) override;

    //! Forward to the earlier hook; with none, stop the hosting application
    void doAssert() override;

  private:
    CfsSysLogAssertHook();

    //! Get the m_handling index of the calling task
    //! \return true when OSAL knows the calling task and index is set
    static bool getTaskIndex(FwSizeType& index);

    //! \return true when ES attributes the calling task to a cFE core application
    static bool isCoreTask();

    //! The module's single hook
    static CfsSysLogAssertHook s_hook;

    //! Hook registered when install() first ran; nullptr when there was none
    Fw::AssertHook* m_earlier;

    //! true once install() has registered the hook
    bool m_registered;

    //! Per OSAL task: true while that task's outermost assertion is inside
    //! reportAssert
    bool m_handling[OS_MAX_TASKS];
};

}  // namespace FPrimeCfs

#endif
