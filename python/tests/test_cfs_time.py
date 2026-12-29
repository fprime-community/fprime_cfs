"""Tests for the cFS time base (TB_CFS_TIME) conversion of the cfs framing plugin"""

import datetime
import struct

import pytest
from fprime_gds.common.models.serialize.enum_type import EnumType
from fprime_gds.common.models.serialize.numerical_types import U16Type
from fprime_gds.common.models.serialize.time_type import TimeType
from fprime_gds.common.utils.config_manager import ConfigManager

from fprime_cfs.cfs_time import DEFAULT_EPOCH, CfsTimeConverter, epoch_seconds
from fprime_cfs.framing import FUNCTION_CODE_CONSTANT, CfsFramerDeframer

FW_PACKET_TELEM = 1
FW_PACKET_LOG = 2
FW_PACKET_FILE = 3
FW_PACKET_PACKETIZED_TLM = 4
TB_WORKSTATION_TIME = 2
TB_SC_TIME = 3
TB_CFS_TIME = 5
# 1980-01-01T00:00:00Z as Unix time
EPOCH_1980 = 315532800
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


def event(base: int, seconds: int) -> bytes:
    return struct.pack(">HI", FW_PACKET_LOG, 0x01000003) + time_tag(base, seconds) + b"args"


def test_epoch_seconds_default_is_1980_utc():
    assert epoch_seconds(DEFAULT_EPOCH) == EPOCH_1980


def test_epoch_seconds_honors_offset():
    assert epoch_seconds("1980-01-01T01:00:00+01:00") == EPOCH_1980


@pytest.mark.parametrize("epoch", ["1980", "not a date", "1980-01-01T00:00:00.5"])
def test_epoch_seconds_rejects_bad_epoch(epoch):
    with pytest.raises(ValueError):
        epoch_seconds(epoch)


def test_event_time_converted_to_calendar_time(cfs_time_base):
    converted = CfsTimeConverter().convert(event(TB_CFS_TIME, CFS_SECONDS))
    assert converted == event(TB_WORKSTATION_TIME, CFS_SECONDS + EPOCH_1980)
    # The GDS reads the converted tag as the date the cFS console prints
    gds_time = TimeType()
    gds_time.deserialize(converted, 6)
    assert gds_time.get_datetime(datetime.timezone.utc) == datetime.datetime(
        1980, 1, 12, 13, 46, 40, 250000, tzinfo=datetime.timezone.utc
    )


def test_channel_time_converted(cfs_time_base):
    packet = struct.pack(">HI", FW_PACKET_TELEM, 42) + time_tag(TB_CFS_TIME, 10) + b"\x01"
    expected = (
        struct.pack(">HI", FW_PACKET_TELEM, 42)
        + time_tag(TB_WORKSTATION_TIME, 10 + EPOCH_1980)
        + b"\x01"
    )
    assert CfsTimeConverter().convert(packet) == expected


def test_packetized_telemetry_time_converted(cfs_time_base):
    """The packet identifier before the time tag is a U16, not a U32"""
    packet = struct.pack(">HH", FW_PACKET_PACKETIZED_TLM, 1) + time_tag(TB_CFS_TIME, 10) + b"v"
    expected = (
        struct.pack(">HH", FW_PACKET_PACKETIZED_TLM, 1)
        + time_tag(TB_WORKSTATION_TIME, 10 + EPOCH_1980)
        + b"v"
    )
    assert CfsTimeConverter().convert(packet) == expected


def test_configured_epoch_is_used(cfs_time_base):
    converted = CfsTimeConverter("2000-01-01T00:00:00").convert(event(TB_CFS_TIME, 5))
    assert converted == event(TB_WORKSTATION_TIME, 946684800 + 5)


@pytest.mark.parametrize("base", [TB_WORKSTATION_TIME, TB_SC_TIME])
def test_other_time_bases_unchanged(cfs_time_base, base):
    packet = event(base, CFS_SECONDS)
    assert CfsTimeConverter().convert(packet) == packet


def test_packets_without_time_tag_unchanged(cfs_time_base):
    """A file packet whose bytes would read as TB_CFS_TIME at the time tag offset"""
    packet = struct.pack(">HI", FW_PACKET_FILE, 0) + time_tag(TB_CFS_TIME, 10)
    assert CfsTimeConverter().convert(packet) == packet


@pytest.mark.parametrize("packet", [b"", b"\x00", event(TB_CFS_TIME, 10)[:12], b"\xff\xff" * 10])
def test_short_or_foreign_packets_unchanged(cfs_time_base, packet):
    assert CfsTimeConverter().convert(packet) == packet


def test_dictionary_without_cfs_time_base_converts_nothing():
    packet = event(TB_CFS_TIME, CFS_SECONDS)
    assert CfsTimeConverter().convert(packet) == packet


def test_time_past_u32_left_unconverted(cfs_time_base, caplog):
    converter = CfsTimeConverter()
    last = 0xFFFFFFFF - EPOCH_1980
    assert converter.convert(event(TB_CFS_TIME, last)) == event(TB_WORKSTATION_TIME, 0xFFFFFFFF)
    packet = event(TB_CFS_TIME, last + 1)
    assert converter.convert(packet) == packet
    assert converter.convert(packet) == packet
    assert caplog.text.count("leaving TB_CFS_TIME time tags unconverted") == 1


def test_deframe_converts_cfs_time(cfs_time_base):
    ConfigManager().set_constant(FUNCTION_CODE_CONSTANT, 0)
    payload = event(TB_CFS_TIME, CFS_SECONDS)
    header = struct.pack(">HHH", 0x0800 | FW_PACKET_LOG, 0xC000, 10 + len(payload) - 1)
    packet, leftover, discarded = CfsFramerDeframer().deframe(header + bytes(10) + payload)
    assert packet == event(TB_WORKSTATION_TIME, CFS_SECONDS + EPOCH_1980)
    assert leftover == b"" and discarded == b""


def test_framer_arguments():
    arguments = CfsFramerDeframer.get_arguments()
    assert arguments[("--cfs-time-epoch",)]["default"] == DEFAULT_EPOCH
    CfsFramerDeframer.check_arguments(cfs_time_epoch="2000-01-01T00:00:00")
    with pytest.raises(ValueError, match="--cfs-time-epoch"):
        CfsFramerDeframer.check_arguments(cfs_time_epoch="soon")
