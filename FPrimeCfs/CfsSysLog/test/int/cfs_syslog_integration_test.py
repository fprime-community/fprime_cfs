"""cfs_syslog_integration_test.py:

Integration tests for CfsSysLog against a running cFS system hosting an F Prime application
that includes the CfsCore subtopology, on the stock F Prime GDS integration test API (the
`fprime_test_api` fixture).

The tests need a deployment with a command that fails an FW_ASSERT with one U32 argument, the
value the assertion reports: FPrimeApp.fatalTrigger.TRIGGER_ASSERT in the fprime_cfs_reference
deployment, whose test/int/test_cfs_syslog.py runs these tests. The assertion becomes a FATAL
event, and the FPrimeCfs.CfsFatalHandler of CfsCore stops the F Prime application only.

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
# cFS keeps the system log across restarts of the executable on one host, so each run asserts
# with its own argument to tell its entry from those of earlier runs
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


def test_assert_text_in_system_log_dump(assertion_run):
    """REQ-CFSSYSLOG-016: the assertion's text is one entry of the ES system log dump"""
    entries = re.findall(ENTRY_TIME + ASSERT_TEXT, assertion_run["dump"])
    assert len(entries) == 1, f"Expected one entry '{ASSERT_TEXT}' in the dump:\n{assertion_run['dump']}"


def test_hook_forwards_to_assert_fatal_adapter(assertion_run):
    """REQ-CFSSYSLOG-017: the hook is the registered one and forwards to Svc::AssertFatalAdapter

    The system log entry shows the hook was the registered one. The adapter's own outputs show
    it still handled the assertion: its Fw::Logger line on the console and its FATAL event,
    with the argument of the assertion, at the ground.
    """
    assert re.search(ENTRY_TIME + ASSERT_TEXT, assertion_run["dump"])
    assert re.search(r"^" + ASSERT_TEXT + r"\s*$", assertion_run["console"], re.MULTILINE)
    fatals = [event for event in assertion_run["events"] if event.get_template().get_name() == "AF_ASSERT_1"]
    assert len(fatals) == 1, f"Expected one AF_ASSERT_1 event, received {assertion_run['events']}"
    assert str(fatals[0].get_severity()) == "EventSeverity.FATAL", fatals[0].get_severity()
    # AF_ASSERT_1(file, line, arg1)
    assert fatals[0].get_args()[2].val == ASSERT_VALUE


def test_logger_output_not_in_system_log(assertion_run):
    """Fw::Logger output stays on the console: the adapter's line adds no system log entry"""
    assert len(re.findall(ASSERT_TEXT, assertion_run["dump"])) == 1
    # The only FATAL text of the system log is what FPrimeCfs.CfsFatalHandler writes: no other
    # text of the FATAL adds an entry
    fatal_lines = [line for line in assertion_run["dump"].splitlines() if "FATAL" in line]
    for line in fatal_lines:
        assert re.fullmatch(ENTRY_TIME + f"({FATAL_TRACE}|{FATAL_RETURNED})", line), f"Unexpected system log entry: {line}"


def test_assert_stops_only_application(assertion_run):
    """The assertion ends as a FATAL that stops the F Prime application and leaves cFS running

    Path: CfsSysLog hook -> Svc::AssertFatalAdapter -> FATAL event -> FPrimeCfs::CfsFatalHandler
    -> CFE_ES_ExitApp.
    """
    console = assertion_run["console"]
    dump = assertion_run["dump"]
    assert assertion_run["exited"], f"ES did not complete the exit of {APP}; console:\n{console[-3000:]}"
    # In the system log the assertion text comes first, then the trace of the FATAL handler,
    # then the exit request ES records
    text = re.search(ENTRY_TIME + ASSERT_TEXT, dump)
    assert text, f"Expected the assertion in:\n{dump}"
    after = dump[text.end() :]
    request = re.search(ENTRY_TIME + re.escape(EXIT_REQUESTED), after)
    assert request, f"Expected the exit request after the assertion in:\n{dump}"
    # Exactly one FATAL is handled between the assertion and the exit request, and no exit returned
    traces = re.findall(FATAL_TRACE, after[: request.start()])
    assert len(traces) == 1, f"Expected one FATAL trace between the assertion and the exit request in:\n{dump}"
    assert not re.search(FATAL_RETURNED, after[: request.start()])
    # After the exit request: nothing from the handler
    late = after[request.end() :]
    assert not re.search(FATAL_TRACE, late), f"FATAL trace after the exit request in:\n{dump}"
    assert not re.search(FATAL_RETURNED, late), f"Returned exit after the exit request in:\n{dump}"
    # No assertion other than the commanded one, on the console or in the system log
    asserts = re.findall(r"^.*Assert: .*$", console, re.MULTILINE)
    others = [line for line in asserts if not re.search(ASSERT_TEXT, line)]
    assert not others, f"Unexpected assertion: {others}"
    # ES wrote the dump after the exit completed, so ES still runs commands; the process did
    # not end or restart
    assert assertion_run["pids_after"] == assertion_run["pids_before"], "The cFS process ended or restarted"
    for text in PROCESS_ENDED:
        assert text not in console, f"cFS ended or restarted: '{text}' in the console:\n{console[-3000:]}"
