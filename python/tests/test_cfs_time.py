"""The cFS time base in the GDS

FPrimeCfs.CfsSystemTime tags times with TimeBase.TB_CFS_TIME: the framing plugin must pass them
unchanged, the GDS must decode them as TB_CFS_TIME, and the GDS JavaScript configuration of this
package must show them as calendar time counted from the cFE epoch.
"""

import importlib.util
import json
import shutil
import struct
import subprocess
from pathlib import Path

import pytest
from fprime_gds.common.models.serialize.enum_type import EnumType
from fprime_gds.common.models.serialize.numerical_types import U16Type
from fprime_gds.common.models.serialize.time_type import TimeType
from fprime_gds.common.utils.config_manager import ConfigManager

import fprime_cfs.gds
from fprime_cfs.framing import FUNCTION_CODE_CONSTANT, CfsFramerDeframer

FW_PACKET_LOG = 2
TB_CFS_TIME = 5
# 11 days 13:46:40 after the epoch: 1980-012-13:46:40 on the cFS console
CFS_SECONDS = 1000000


@pytest.fixture
def cfs_time_base():
    """Give the GDS configuration the TimeBase of an fprime_cfs deployment dictionary"""
    config = ConfigManager()
    original = config.get_type("TimeBase")
    members = dict(original.ENUM_DICT, TB_CFS_TIME=TB_CFS_TIME)
    config.set_type("TimeBase", EnumType.construct_type("TimeBase", members, U16Type))
    yield
    config.set_type("TimeBase", original)


def time_tag(base: int, seconds: int, microseconds: int = 250000, context: int = 7) -> bytes:
    """Serialized Fw.Time: U16 base, U8 context, U32 seconds, U32 microseconds"""
    return struct.pack(">HBII", base, context, seconds, microseconds)


def test_deframe_keeps_cfs_time(cfs_time_base):
    ConfigManager().set_constant(FUNCTION_CODE_CONSTANT, 0)
    payload = struct.pack(">HI", FW_PACKET_LOG, 0x01000003) + time_tag(TB_CFS_TIME, CFS_SECONDS) + b"args"
    header = struct.pack(">HHH", 0x0800 | FW_PACKET_LOG, 0xC000, 10 + len(payload) - 1)
    packet, leftover, discarded = CfsFramerDeframer().deframe(header + bytes(10) + payload)
    assert packet == payload
    assert leftover == b"" and discarded == b""


def test_gds_decodes_cfs_time_base(cfs_time_base):
    time = TimeType()
    time.deserialize(time_tag(TB_CFS_TIME, CFS_SECONDS), 0)
    assert time.timeBase.val == "TB_CFS_TIME"
    assert (time.timeContext, time.seconds, time.useconds) == (7, CFS_SECONDS, 250000)
    assert time.serialize() == time_tag(TB_CFS_TIME, CFS_SECONDS)


GDS_DIRECTORY = Path(fprime_cfs.gds.__file__).parent

# Imports config.js as the GDS does and prints the strings of the times given as JSON in argv
NODE_SCRIPT = """
const {setConfig} = await import(process.argv[1]);
const config = {timeToStringFn: null};
setConfig(config);
console.log(JSON.stringify(JSON.parse(process.argv[2]).map(config.timeToStringFn)));
"""


def test_flask_settings_select_the_cfs_configuration():
    """What Flask reads through FP_FLASK_SETTINGS: JS_CONFIGURATION_FILE is the packaged config.js"""
    spec = importlib.util.spec_from_file_location("settings", GDS_DIRECTORY / "flask_settings.py")
    settings = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(settings)
    assert Path(settings.JS_CONFIGURATION_FILE) == GDS_DIRECTORY / "config.js"
    assert "export function setConfig(config)" in Path(settings.JS_CONFIGURATION_FILE).read_text()


@pytest.mark.skipif(shutil.which("node") is None, reason="node is needed to run config.js")
def test_javascript_configuration_shows_cfs_time_as_calendar_time(tmp_path):
    module = tmp_path / "config.mjs"
    shutil.copy(GDS_DIRECTORY / "config.js", module)
    times = [
        {"base": TB_CFS_TIME, "context": 0, "seconds": CFS_SECONDS, "microseconds": 250000},
        {"base": 2, "context": 0, "seconds": CFS_SECONDS, "microseconds": 250000},
        {"base": 1, "context": 0, "seconds": CFS_SECONDS, "microseconds": 250000},
    ]
    result = subprocess.run(
        ["node", "--input-type=module", "-e", NODE_SCRIPT, module.as_uri(), json.dumps(times)],
        capture_output=True,
        text=True,
        check=True,
    )
    assert json.loads(result.stdout) == [
        "1980-01-12T13:46:40.250Z",  # cFS time base: counted from the cFE epoch
        "1970-01-12T13:46:40.250Z",  # workstation time: Unix time, as the GDS default
        "1000000.250000",  # any other time base: raw seconds, as the GDS default
    ]
