// ======================================================================
// \title FPrimeCfs/Os/Cfs/Console.hpp
// \brief OSAL console (OS_printf) implementation of Os::Console
// ======================================================================
#ifndef FPRIMECFS_OS_CFS_CONSOLE_HPP
#define FPRIMECFS_OS_CFS_CONSOLE_HPP

#include <Os/Interfaces/ConsoleInterface.hpp>

namespace Os {
namespace Cfs {
namespace Console {

//! \brief handle of the OSAL console; the OSAL console needs no per-object state
struct CfsConsoleHandle : public ConsoleHandle {};

//! \brief Os::Console implemented on the OSAL console (OS_printf)
class CfsConsole : public ConsoleInterface {
  public:
    //! \brief constructor
    CfsConsole() = default;

    //! \brief copy constructor
    CfsConsole(const CfsConsole& other) = default;

    //! \brief assignment operator
    CfsConsole& operator=(const CfsConsole& other) = default;

    //! \brief destructor
    ~CfsConsole() override = default;

    //! \brief write a message to the OSAL console
    //!
    //! The characters are written verbatim: `%` is not interpreted. Writing stops at the
    //! first null character or after `size` characters, whichever comes first. A message
    //! longer than the OSAL print buffer is written in consecutive pieces. A null message
    //! writes nothing.
    //!
    //! \param message: characters to write
    //! \param size: number of characters to write
    void writeMessage(const CHAR* message, const FwSizeType size) override;

    //! \brief return the underlying console handle (implementation specific)
    //! \return internal handle representation
    ConsoleHandle* getHandle() override;

  private:
    CfsConsoleHandle m_handle;  //!< console handle
};

}  // namespace Console
}  // namespace Cfs
}  // namespace Os
#endif
