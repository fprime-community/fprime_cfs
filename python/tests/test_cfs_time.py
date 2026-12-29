"""The cfs framing plugin leaves the cFS time base to the GDS

FPrimeCfs.CfsSystemTime tags times with TimeBase.TB_CFS_TIME: the framing plugin must pass them
unchanged, and the GDS must decode them as TB_CFS_TIME.
"""

import struct

import pytest
from fprime_gds.common.models.serialize.enum_type import EnumType
from fprime_gds.common.models.serialize.numerical_types import U16Type
from fprime_gds.common.models.serialize.time_type import TimeType
from fprime_gds.common.utils.config_manager import ConfigManager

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
