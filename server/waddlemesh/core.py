"""What the server does with a packet, whichever way it came (LoRa or Wi-Fi)."""

import collections
import hashlib
import hmac
import logging
import time

from . import packet as P
from . import roster as R

log = logging.getLogger("waddlemesh")

# Over LoRa an answer must stay short: at most this many packets per SYNC_REQ.
LORA_SYNC_LIMIT = 12
WIFI_SYNC_LIMIT = 200  # a unit that was away long asks again while answers are full
# The status page shows an SOS packet this long.
SOS_SHOWN_S = 300
# A counter this far above the sender's newest is noted as suspicious: a real
# unit counts one per packet (and skips a small range after a restart).
COUNTER_JUMP = 1_000_000


def no_hops(raw):
    """A copy with hops 0: answers to one unit are not passed on by the others."""
    return raw[:3] + bytes([raw[3] & 0xF0]) + raw[4:]


class Server:
    def __init__(self, store, network, admin_key=None):
        self.store = store
        self.network = network
        self.admin_key = admin_key  # Ed25519 public key that signs the roster
        self._roster = None  # (version, parsed roster), read again when a newer one is set
        self.started = time.time()
        self.radio = None  # set by the gateway link: radio.send(raw)
        self.relayed = collections.deque(maxlen=256)  # packets already passed on

    def roster(self):
        """The newest roster (set by the admin's tool with set-roster), or None."""
        version = self.store.roster_version()
        if not version:
            return None
        if not self._roster or self._roster[0] != version:
            _, signed, _ = self.store.roster()
            try:
                self._roster = (version, R.parse(signed, self.admin_key))
            except R.BadRoster as e:
                log.error("stored roster %d is no good: %s", version, e)
                return None
        return self._roster[1]

    def member_for_token(self, token):
        """The member whose roster token hash matches token (its hex text), or None."""
        r = self.roster()
        if not r or not token:
            return None
        digest = hashlib.sha256(token.encode()).digest()[:16]
        found = None
        for m in r.members:
            if hmac.compare_digest(digest, m.token_hash):
                found = m.number
        return found

    def _ack(self, member, counter, state, to):
        h = P.Header(type=P.ACK, network=self.network, sender=P.SERVER, recipient=to,
                     counter=self.store.next_counter())
        return h.pack() + P.Ack(member, counter, state).pack()

    def handle(self, raw, via, rssi=None, snr=None, handed_over=False):
        """Handles one packet. Returns the packets to send back to that unit.

        via is "lora" or "wifi". Packets that arrived over Wi-Fi and are meant
        for other units are also sent out over LoRa, so units in range of the
        gateway get them at once. handed_over: kept by the gateway while the Pi
        was away; it relayed and answered then, so only store it.
        """
        try:
            h = P.parse_header(raw)
        except P.BadPacket as e:
            log.debug("dropped packet: %s", e)
            if via == "lora" and raw[:1] == bytes([P.MAGIC]):
                self.store.note_suspicious("ødelagt pakke", None, "over LoRa: %s" % e)
            return []
        if h.network != self.network or h.sender == P.SERVER:
            return []
        if via == "lora" and not handed_over:
            self._watch(h)
        if handed_over:
            if h.type in (P.MSG, P.POS, P.SOS):
                self.store.add_packet(h, raw, via)
            elif h.type == P.ACK:
                try:
                    self.store.add_ack(P.parse_ack(raw[P.HEADER_SIZE:]), h.sender, raw)
                except P.BadPacket:
                    pass
            return []
        self.store.seen_unit(h.sender, via, rssi=rssi, snr=snr)
        if via == "lora":
            self._relay(h, raw)

        if h.type in (P.MSG, P.POS, P.SOS):
            new = self.store.add_packet(h, raw, via)
            if new and via == "wifi" and self.radio:
                self.radio.send(raw)
            if h.type == P.SOS:
                self.store.sos_heard(h.sender)
                if new:
                    log.warning("SOS from member %d", h.sender)
                # The sender's SOS screen shows that the server has it.
                return [self._ack(h.sender, h.counter, P.STORED, P.person(h.sender))]
            if h.type == P.MSG and self.store.has_all_pieces(h):
                return [self._ack(h.sender, h.counter, P.STORED, P.person(h.sender))]
            return []

        body = raw[P.HEADER_SIZE:]
        if h.type == P.ACK:
            try:
                ack = P.parse_ack(body)
            except P.BadPacket:
                return []
            self.store.add_ack(ack, h.sender, raw)
            if via == "wifi" and self.radio:
                self.radio.send(raw)
            return []

        if h.type == P.SYNC_REQ:
            try:
                req = P.parse_sync_req(body)
            except P.BadPacket:
                return []
            self.store.seen_unit(h.sender, via, battery=req.battery, build="%02x" % req.build, flags=req.flags)
            return self.sync_answer(h.sender, req, via)

        if h.type == P.FETCH:
            try:
                f = P.parse_fetch(body)
            except P.BadPacket:
                return []
            limit = LORA_SYNC_LIMIT if via == "lora" else WIFI_SYNC_LIMIT
            return [no_hops(raw) for raw in self.store.messages_between(f.sender, f.after, f.before, h.sender, limit)]
        return []

    def _watch(self, h):
        """Notes what looks like someone sending as a member over the radio
        (docs/waddle/SECURITY.md). The header is not signed, so this only shows
        that it happens; it changes nothing."""
        r = self.roster()
        if r and P.person(h.sender) not in {m.number for m in r.members}:
            self.store.note_suspicious("ukjent avsender", h.sender, "%s over LoRa" % P.TYPE_NAMES.get(h.type, h.type))
        if h.type in (P.MSG, P.POS, P.SOS):
            newest = self.store.max_counter(h.type, h.sender)
            # A unit given a former member's number starts at the time it joined
            # (counterFloor, unix seconds): a jump up to about now is that, not an attack.
            fresh_start = 1_600_000_000 <= h.counter <= time.time() + 86400
            if newest is not None and h.counter > newest + COUNTER_JUMP and not fresh_start:
                self.store.note_suspicious("teller hopper", h.sender, "%s over LoRa: %d etter %d" % (
                    P.TYPE_NAMES.get(h.type, h.type), h.counter, newest))

    def _relay(self, h, raw):
        """The gateway passes packets on like a unit does (protocol/PROTOCOL.md,
        "Relaying"), at once, so the units hear it and skip their own relay."""
        key = (h.type, h.sender, h.counter, h.piece_index)
        if not self.radio or h.hops == 0 or h.type == P.SYNC_REQ or key in self.relayed:
            return
        self.relayed.append(key)
        out = bytearray(raw)
        out[3] = (out[3] & 0xF0) | (h.hops - 1)
        self.radio.send(bytes(out))

    def sync_answer(self, device, req, via):
        """Everything a device is missing (from every other device, its
        member's other one too): the newest roster when its own is older,
        then messages, positions and ACKs. Over LoRa the roster always goes whole
        (up to 13 pieces with 32 members), and first, so it is never cut off;
        positions and ACKs only when new since its last LoRa sync. Everything
        goes with hops 0: the unit asked, the others need not pass it on."""
        member = P.person(device)
        lora = via == "lora"
        limit = LORA_SYNC_LIMIT if lora else WIFI_SYNC_LIMIT
        since = self.store.last_sync(device) if lora else 0
        if lora:
            self.store.set_last_sync(device)
        out = []
        stored = self.store.roster()
        if stored and req.roster_version < stored[0]:
            out += stored[2]
            limit = max(limit, len(out))
        listed_only = bool(req.flags & P.SYNC_LISTED_ONLY)
        for sender in P.DEVICES:
            if sender == device or (listed_only and not req.last_counter[sender]):
                continue
            out += self.store.messages_after(sender, req.last_counter[sender], member, limit)
        out += self.store.latest_positions(member, since)
        for counter in self.store.newest_whole_messages(device, since=since):
            out.append(self._ack(device, counter, P.STORED, member))
        out += self.store.acks_for(device, max(0, req.last_counter.get(device, 0) - 50), since)
        # And for the member's other device's messages: "delivered" and "read"
        # show on both their T5 and their phone.
        other = device ^ P.PHONE
        out += self.store.acks_for(other, max(0, req.last_counter.get(other, 0) - 50), since)
        # What its member read on the other device (PHONE.md, R10).
        out += self.store.reads_by(device ^ P.PHONE, since)
        out = [no_hops(raw) for raw in out[:limit]]
        log.info("sync for device %d via %s: %d packets", device, via, len(out))
        return out

    def status(self):
        """Every unit set up or heard, for the status page (no keys, no content)."""
        now = int(time.time())
        heard = {u["member"]: u for u in self.store.units()}
        r = self.roster()
        names = {m.number: m.name for m in r.members} if r else {}
        units = []
        for member in sorted(set(heard) | set(names)):
            u = heard.get(member) or {"member": member, "last_seen": None, "via": None, "battery": None,
                                      "build": None, "rssi": None, "snr": None, "flags": None, "sos_at": None}
            # A phone shows as its member with "(mobil)".
            u["name"] = (names.get(P.person(member)) or "Enhet %d" % P.person(member)) + (
                " (mobil)" if member & P.PHONE else "")
            u["ago_s"] = now - u["last_seen"] if u["last_seen"] else None
            flags = u["flags"]
            u["on_trip"] = None if flags is None else bool(flags & P.SYNC_ON_TRIP)
            check = None if flags is None else (flags >> P.SYNC_CHECK_SHIFT) & 7
            u["check"] = P.CHECK_NAMES[check] if check is not None and check < len(P.CHECK_NAMES) else None
            # SOS: the unit says its SOS is on, or an SOS packet came in the last 5 minutes.
            u["sos"] = bool(flags and flags & P.SYNC_SOS) or bool(u["sos_at"] and now - u["sos_at"] < SOS_SHOWN_S)
            units.append(u)
        counts = self.store.counts()
        count, notes = self.store.suspicious()
        return {"units": units, "packets": {P.TYPE_NAMES[t]: n for t, n in sorted(counts.items())},
                "roster": r.version if r else None, "uptime_s": int(time.time() - self.started),
                "suspicious": {"count": count, "notes": notes}}
