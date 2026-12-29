"""fprime_cfs.cfs_time: ground-side support for the cFS time base, TimeBase.TB_CFS_TIME

FPrimeCfs.CfsSystemTime tags every F Prime time with TB_CFS_TIME: cFE spacecraft time, in
seconds since the cFE mission epoch (CFE_MISSION_TIME_EPOCH_*, 1980-01-01 by default).
fprime-gds turns only TB_WORKSTATION_TIME (seconds since the Unix epoch, 1970-01-01) into
a calendar time, in the Python layer and in the browser alike, and offers no plugin hook
for other time bases. The `cfs` framing plugin therefore converts the time tag of each
downlinked event, channel and telemetry packet here, before the GDS decodes it: a
TB_CFS_TIME tag becomes the same instant as TB_WORKSTATION_TIME. Tags in any other time
base, and packets of any other kind, pass unchanged.
"""

import datetime
import logging
import struct

from fprime_gds.common.utils.config_manager import ConfigManager

LOGGER = logging.getLogger("cfs_time")

CFS_TIME_BASE = "TB_CFS_TIME"
GDS_TIME_BASE = "TB_WORKSTATION_TIME"
# cFE default mission epoch: CFE_MISSION_TIME_EPOCH_YEAR 1980, _DAY 1, 00:00:00
DEFAULT_EPOCH = "1980-01-01T00:00:00"
# Fw.Time seconds are serialized as a big-endian U32
SECONDS_FORMAT = ">I"
SECONDS_MAX = 0xFFFFFFFF
# Dictionary type of the identifier that precedes the time tag, by packet descriptor
ID_TYPES = {
    "FW_PACKET_TELEM": "FwChanIdType",
    "FW_PACKET_LOG": "FwEventIdType",
    "FW_PACKET_PACKETIZED_TLM": "FwTlmPacketizeIdType",
}


def epoch_seconds(epoch: str) -> int:
    """Unix time, in whole seconds, of an ISO 8601 epoch; UTC unless it names an offset

    Raises ValueError when the text is not an ISO 8601 date and time or carries a fraction
    of a second, which the U32 seconds of Fw.Time cannot hold.
    """
    moment = datetime.datetime.fromisoformat(epoch)
    if moment.tzinfo is None:
        moment = moment.replace(tzinfo=datetime.timezone.utc)
    if moment.microsecond:
        raise ValueError(f"cFS epoch {epoch} must be a whole second")
    return int(moment.timestamp())


class CfsTimeConverter:
    """Rewrites TB_CFS_TIME time tags of F Prime packets as TB_WORKSTATION_TIME"""

    def __init__(self, epoch: str = DEFAULT_EPOCH):
        config = ConfigManager()
        self.epoch = epoch_seconds(epoch)
        self.descriptor = config.get_type("ComCfg.Apid")()
        time_base = config.get_type("TimeBase")
        self.base_format = time_base.REP_TYPE.get_serialize_format()
        # None when the dictionary has no cFS time base: nothing is converted
        self.cfs_base = time_base.ENUM_DICT.get(CFS_TIME_BASE)
        self.gds_base = time_base.ENUM_DICT[GDS_TIME_BASE]
        base_size = struct.calcsize(self.base_format)
        context_size = config.get_type("FwTimeContextStoreType")().getSize()
        # Offsets of the time base and of the seconds, by packet descriptor name
        self.offsets = {}
        for name, id_type in ID_TYPES.items():
            base = self.descriptor.getSize() + config.get_type(id_type)().getSize()
            self.offsets[name] = (base, base + base_size + context_size)
        self.warned = False

    def convert(self, packet: bytes) -> bytes:
        """The packet with a TB_CFS_TIME time tag rewritten; the packet itself otherwise"""
        if self.cfs_base is None:
            return packet
        try:
            self.descriptor.deserialize(packet, 0)
        except Exception:  # Not an F Prime packet of this dictionary: left to the GDS
            return packet
        offsets = self.offsets.get(self.descriptor.val)
        if offsets is None:
            return packet
        base_offset, seconds_offset = offsets
        if len(packet) < seconds_offset + struct.calcsize(SECONDS_FORMAT):
            return packet
        if struct.unpack_from(self.base_format, packet, base_offset)[0] != self.cfs_base:
            return packet
        seconds = struct.unpack_from(SECONDS_FORMAT, packet, seconds_offset)[0] + self.epoch
        if not 0 <= seconds <= SECONDS_MAX:
            if not self.warned:
                LOGGER.warning(
                    "cFS time is outside the Unix times Fw.Time can hold; "
                    "leaving %s time tags unconverted",
                    CFS_TIME_BASE,
                )
                self.warned = True
            return packet
        converted = bytearray(packet)
        struct.pack_into(self.base_format, converted, base_offset, self.gds_base)
        struct.pack_into(SECONDS_FORMAT, converted, seconds_offset, seconds)
        return bytes(converted)
