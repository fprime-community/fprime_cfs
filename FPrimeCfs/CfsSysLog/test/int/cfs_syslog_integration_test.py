"""cfs_syslog_integration_test.py:

Integration tests for the CfsSysLog writer against a running cFS system hosting an F Prime
application that includes the CfsCore subtopology, on the stock F Prime GDS integration test
API (the `fprime_test_api` fixture). The writer's only caller in CfsCore is
FPrimeCfs.CfsFatalHandler, so the tests raise a FATAL and read what it wrote.

The tests need a deployment with a command that fails an FW_ASSERT with one U32 argument, the
value the assertion reports: FPrimeApp.fatalTrigger.TRIGGER_ASSERT in the fprime_cfs_reference
deployment, whose test/int/test_cfs_syslog.py runs these tests. Svc::AssertFatalAdapter makes
the assertion a FATAL event, and the FPrimeCfs.CfsFatalHandler of CfsCore writes the ID of
that event to the ES system log and stops the F Prime application only. The assertion text
itself is not written to the system log: it is on the cFS console and in the FATAL event.

The test API sees what the F Prime dictionary describes. Two things are read elsewhere:

- The ES system log. It is dumped with the cFE ES WRITE_SYSLOG command, sent to CI_LAB as a
  cFS command packet, after ES reports the end of the application's exit: the dump thereby
  shows that ES keeps running commands. The dump file is read from the host directory of the
  cFS /ram volume.
- The cFS console output (the standard output of the cFS executable), for the Fw::Logger line
  of Svc::AssertFatalAdapter and the ES messages of the exit.

The tests leave the F Prime application deleted.

Fixtures and environment:
    fprime_test_api  the stock fixture; pass --dictionary and the other GDS options to pytest
    cfs_console_log  path of the file receiving the cFS console output; a conftest.py of the
                     deployment provides it, else CFS_CONSOLE_LOG is read (cfs_console fixture)
    CFS_ASSERT_COMMAND  the asserting command, default FPrimeApp.fatalTrigger.TRIGGER_ASSERT
    CFS_RAM_DIR      host directory of the cFS /ram volume, default /dev/shm/osal:RAM
    CFS_CMD_PORT     CI_LAB UDP command port, default 1234
"""

import os
import re
import socket
import time
from pathlib import Path

import pytest
from fprime_cfs.packets import build_command_packet

ASSERT_COMMAND = os.environ.get("CFS_ASSERT_COMMAND", "FPrimeApp.fatalTrigger.TRIGGER_ASSERT")
# Each run asserts with its own argument, to tell its assertion from those of earlier runs
ASSERT_VALUE = 100000 + (int(time.time()) % 900000)
# Text of the assertion: file, line and the argument
ASSERT_TEXT = rf'Assert: "[^"\n]*:\d+" {ASSERT_VALUE}\b'
APP = "FPRIME_APP"
CFS_PROCESS = "core-cpu1"
# Lines FPrimeCfs.CfsFatalHandler writes to the system log; the first names the FATAL event
FATAL_TRACE = r"CfsFatalHandler: FATAL 0x[0-9a-f]+ handled; requesting ES exit"
FATAL_RETURNED = r"CfsFatalHandler: FATAL 0x[0-9a-f]+: CFE_ES_ExitApp returned"
# ES messages of an application that ends through CFE_ES_ExitApp
EXIT_REQUESTED = f"CFE_ES_ExitApp: Application {APP} called CFE_ES_ExitApp"
EXIT_COMPLETED = f"Exit Application {APP} Completed."
# Console lines of a cFS process that ended or restarted
PROCESS_ENDED = ("CFE_PSP: Exiting cFE", "CFE_ES_Main")

# CFE_ES_CMD_MID 0x1806: command, secondary header, APID 0x006
CFE_ES_CMD_APID = 0x006
CFE_ES_WRITE_SYSLOG_CC = 11
CFE_MISSION_MAX_PATH_LEN = 64
DUMP_NAME = "cfs_syslog_int.log"
# cFE prefixes each system log entry with a time stamp of this form
ENTRY_TIME = r"\d{4}-\d{3}-\d{2}:\d{2}:\d{2}\.\d{5} "

STEP_TIMEOUT_S = 15


def cfs_pids():
    """Process identifiers of the running cFS processes"""
    pids = []
    for entry in os.listdir("/proc"):
        if entry.isdigit():
            try:
                with open(f"/proc/{entry}/comm", encoding="ascii") as comm:
                    if comm.read().strip() == CFS_PROCESS:
                        pids.append(int(entry))
            except OSError:
                # The process ended while /proc was listed
                continue
    return pids


def console_since(path, offset):
    with open(path, "rb") as console:
        console.seek(offset)
        return console.read().decode("utf-8", errors="replace")


def await_console(path, offset, pattern, timeout):
    """Wait for a regular expression in the console output after a byte offset; True when found"""
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if re.search(pattern, console_since(path, offset)):
            return True
        time.sleep(0.2)
    return False


@pytest.fixture(scope="module")
def cfs_console(request):
    """Path of the cFS console output: the cfs_console_log fixture of the deployment, or CFS_CONSOLE_LOG"""
    try:
        return Path(request.getfixturevalue("cfs_console_log"))
    except pytest.FixtureLookupError:
        pass
    path = os.environ.get("CFS_CONSOLE_LOG")
    assert path, "No cfs_console_log fixture and CFS_CONSOLE_LOG is not set"
    assert Path(path).is_file(), f"cFS console output not found at {path}"
    return Path(path)


@pytest.fixture(scope="module")
def assertion_run(fprime_test_api_session, cfs_console):
    """Command one assertion, dump the system log; return what was observed"""
    api = fprime_test_api_session
    ram_dir = Path(os.environ.get("CFS_RAM_DIR", "/dev/shm/osal:RAM"))
    port = int(os.environ.get("CFS_CMD_PORT", "1234"))
    dump = ram_dir / DUMP_NAME
    if dump.exists():
        dump.unlink()
    pids = cfs_pids()
    assert len(pids) == 1, f"Expected one cFS process, found {pids}"

    api.clear_histories()
    before = cfs_console.stat().st_size
    api.send_command(ASSERT_COMMAND, [ASSERT_VALUE])
    # The FATAL handler requests the exit after one second; ES deletes the application at its
    # next scan, one second later at most
    exited = await_console(cfs_console, before, re.escape(EXIT_COMPLETED), STEP_TIMEOUT_S)
    # Events sent before the exit have arrived by now
    time.sleep(1)
    events = api.get_event_test_history().retrieve()
    api.clear_histories()

    name = f"/ram/{DUMP_NAME}".encode().ljust(CFE_MISSION_MAX_PATH_LEN, b"\0")
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
            sock.sendto(build_command_packet(CFE_ES_CMD_APID, CFE_ES_WRITE_SYSLOG_CC, name), ("127.0.0.1", port))
        deadline = time.monotonic() + STEP_TIMEOUT_S
        while not dump.exists() and time.monotonic() < deadline:
            time.sleep(0.2)
        time.sleep(1)
        console = console_since(cfs_console, before)
        assert dump.exists(), f"ES did not write {dump}; console:\n{console[-3000:]}"
        return {
            "exited": exited,
            "events": events,
            "console": console,
            "dump": dump.read_bytes().decode(errors="replace"),
            "pids_before": pids,
            "pids_after": cfs_pids(),
        }
    finally:
        if dump.exists():
            dump.unlink()


def fatal_event(run):
    """The AF_ASSERT_1 FATAL event of the commanded assertion"""
    fatals = [event for event in run["events"] if event.get_template().get_name() == "AF_ASSERT_1"]
    assert len(fatals) == 1, f"Expected one AF_ASSERT_1 event, received {run['events']}"
    return fatals[0]


def fatal_trace(run):
    """System log line CfsFatalHandler writes for the FATAL event of the commanded assertion"""
    return f"CfsFatalHandler: FATAL 0x{fatal_event(run).get_id():x} handled; requesting ES exit"


def test_fatal_id_in_system_log_dump(assertion_run):
    """The writer's entry is in the ES system log dump: the ID of the assertion's FATAL event

    cFS keeps the system log across the FATALs of earlier tests, so the entry of this run is
    told by the console, which holds the echo of every entry written since the command.
    """
    trace = fatal_trace(assertion_run)
    echoes = re.findall(FATAL_TRACE, assertion_run["console"])
    assert echoes == [trace], f"Expected one '{trace}' on the console, found {echoes}"
    entries = re.findall(ENTRY_TIME + FATAL_TRACE, assertion_run["dump"])
    assert entries, f"Expected a FATAL trace in the dump:\n{assertion_run['dump']}"
    # The last FATAL of the log is the one of this run
    assert entries[-1].endswith(trace), f"Expected '{trace}' as the last FATAL trace in:\n{assertion_run['dump']}"


def test_assert_text_on_console_and_in_fatal_event(assertion_run):
    """The assertion text is where Svc::AssertFatalAdapter puts it

    Its Fw::Logger line is on the console and its FATAL event, with the argument of the
    assertion, is at the ground.
    """
    assert re.search(r"^" + ASSERT_TEXT + r"\s*$", assertion_run["console"], re.MULTILINE)
    fatal = fatal_event(assertion_run)
    assert str(fatal.get_severity()) == "EventSeverity.FATAL", fatal.get_severity()
    # AF_ASSERT_1(file, line, arg1)
    assert fatal.get_args()[2].val == ASSERT_VALUE


def test_assert_text_not_in_system_log(assertion_run):
    """Fw::Logger output stays on the console: the assertion text adds no system log entry"""
    assert not re.search(ASSERT_TEXT, assertion_run["dump"]), f"Assertion text in:\n{assertion_run['dump']}"
    # The only FATAL text of the system log is what FPrimeCfs.CfsFatalHandler writes
    fatal_lines = [line for line in assertion_run["dump"].splitlines() if "FATAL" in line]
    for line in fatal_lines:
        # The first entry follows the header of the dump file on its line
        assert re.search(ENTRY_TIME + f"({FATAL_TRACE}|{FATAL_RETURNED})$", line), f"Unexpected system log entry: {line}"


def test_assert_stops_only_application(assertion_run):
    """The assertion ends as a FATAL that stops the F Prime application and leaves cFS running

    Path: Svc::AssertFatalAdapter -> FATAL event -> FPrimeCfs::CfsFatalHandler -> CFE_ES_ExitApp.
    """
    console = assertion_run["console"]
    dump = assertion_run["dump"]
    assert assertion_run["exited"], f"ES did not complete the exit of {APP}; console:\n{console[-3000:]}"
    # In the system log the trace of the FATAL handler comes first, then the exit request ES
    # records. The trace of this run is the last one of the log
    traces = list(re.finditer(ENTRY_TIME + re.escape(fatal_trace(assertion_run)), dump))
    assert traces, f"Expected the FATAL trace in:\n{dump}"
    after = dump[traces[-1].end() :]
    request = re.search(ENTRY_TIME + re.escape(EXIT_REQUESTED), after)
    assert request, f"Expected the exit request after the FATAL trace in:\n{dump}"
    # No exit returned, and nothing from the handler after the exit request
    assert not re.search(FATAL_RETURNED, after[: request.start()])
    late = after[request.end() :]
    assert not re.search(FATAL_TRACE, late), f"FATAL trace after the exit request in:\n{dump}"
    assert not re.search(FATAL_RETURNED, late), f"Returned exit after the exit request in:\n{dump}"
    # No assertion other than the commanded one on the console
    asserts = re.findall(r"^.*Assert: .*$", console, re.MULTILINE)
    others = [line for line in asserts if not re.search(ASSERT_TEXT, line)]
    assert not others, f"Unexpected assertion: {others}"
    # ES wrote the dump after the exit completed, so ES still runs commands; the process did
    # not end or restart
    assert assertion_run["pids_after"] == assertion_run["pids_before"], "The cFS process ended or restarted"
    for text in PROCESS_ENDED:
        assert text not in console, f"cFS ended or restarted: '{text}' in the console:\n{console[-3000:]}"
