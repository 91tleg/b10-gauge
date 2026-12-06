# SSM1 ECU behavior and timing, measured on a real car

What a real Subaru SSM1 ECU does on the wire, measured from the nRF52840 DK
connected to the car's B35 Select Monitor connector. Use this as the
reference when the firmware or the fake ECUs (`firmware/test/test_ssm1.c`,
`firmware/dev/fake_ecu.py`, `firmware/hil/fixture/ecu_sim.cpp`) need to
match the real thing.

## Test conditions

- ECU: 91 Turbo, ROM ID `71 36 21` (profile key 0x3671).
- Key on. The engine was idling for the live-value capture. Engine state was
  not recorded for the timing runs.
- Serial: 8 data bits, even parity, 1 stop bit, 1953 baud. No parity or
  framing errors across every capture, so these settings are right.
- Method: the DK was flashed with a temporary bridge build. Bytes sent from a
  Mac on the console port went straight to the ECU, and every received byte
  was logged with the DK's 1 ms clock. Times below are from when the DK
  queued a command, not from when the last bit left the wire. A 4-byte
  command takes about 22 ms to send (5.6 ms per byte).
- Receive times are firmware poll times, so they carry about 1 to 2 ms of
  jitter.
- Trial counts are small (stated per row). Treat them as observations, not
  guarantees.

## Commands used

| Command | Bytes |
| --- | --- |
| Stop | `12 00 00 00` |
| Read address | `78 hi lo 00` |
| ROM ID | `00 FF FF 00` |

Write commands (`AA hi lo data`) were never sent, so their behavior is not
covered here.

## Stream format and timing

A read makes the ECU stream the same address until it is stopped or given a
new read. Each sample is one 3-byte frame: address high, address low, data.

| Property | Measured |
| --- | --- |
| Frame period | 82.0 ms (81 to 83 over 61 frames) |
| Gap between bytes in a frame | 5.6 ms (5 to 7) |
| Time from queuing a read to the first reply byte | 34 to 69 ms, mean 51 (10 trials) |
| Bytes sent by the ECU per second while streaming | about 36 |

- The read-to-first-byte time drifted down by about 3 to 4 ms between
  consecutive trials, then jumped back up. That fits a free-running ECU
  polling cycle of about 82 ms. This is a guess and was not tested.
- The stream persists. After a DK reset the ECU was still streaming whatever
  it was last asked for, so a session must start with a stop.

## Stop

14 trials, with the stop sent at random points in the frame period.

- The ECU always finishes the frame it is sending. No partial frame follows a
  stop.
- After the DK queued the stop, at most 6 bytes (two frames) still arrived.
  The last byte came within 36 ms.
- One frame started 25 ms after the stop was queued, which is about when the
  stop finished arriving at the ECU. So expect up to two more frames and
  silence about 40 ms after a stop.

## Changing address

- A new read with no stop in front of it switches the stream at once (3
  trials). One leftover frame, or the tail of one, from the old address can
  arrive first. After a read, the first bytes may be the end of an in-flight
  frame, so frame alignment has to be re-established from the address bytes.
- A stop then a read works with a very short gap between them. Gap is queue
  time to queue time.

| Starting state | Gap tried | Answered |
| --- | --- | --- |
| Normal parameter stream | 22 to 25, 41 to 45, 64, 84, 104, 153 ms | 6 of 6 at each gap |
| ROM ID stream | 61 to 65, 84, 103 to 105, 151 to 156, 202 to 204, 301 to 305, 502 to 506 ms | 5 of 5 at each gap |

- A gap of 0 (read sent in the same burst as the stop) was not measured
  validly, because the tool merged the two commands.
- The ECU therefore does not need the 80 ms quiet wait the firmware inserts
  after a stop. 20 ms worked from a normal stream and 61 ms from the ROM ID
  stream.

## ROM ID

The ROM ID command only does anything while the ECU is streaming. Sent while
idle it was ignored (1 trial).

Sequence on the car, reading address 0xFFFE then sending the ROM ID command
2 to 3 ms later (times in ms on the DK clock):

```
T 2137: 78 FF FE 00     read 0xFFFE
T 2140: 00 FF FF 00     ROM ID command
R 2183: FF FE EC        the only header frame
R 2264: 71 36 21        the ID bytes, no header
R 2346: 71 36 21        repeating every ~82 ms
R 2429: 71 36 21        until a stop or a new read
```

- The frame before the ID is an ordinary stream frame for 0xFFFE (`FF FE`
  plus a data byte, here `EC`).
- After that the ECU repeats the three ID bytes `r0 r1 r2` as a bare 3-byte
  group every 82 ms. No `FF FE` header comes with them.
- Sending the ROM ID command again (the firmware repeats it every 300 ms)
  produced no further header.
- ROM ID value is `r0 | r1 << 8 | r2 << 16`, here 0x213671. The profile key
  is the low 16 bits, 0x3671.
- A stop ends the ID stream. One more group can arrive after the stop was
  queued, then silence. A read sent 61 to 506 ms after that stop was answered.
- Alcyone's library (`ssm.c` in `alcyone.tar.gz` at alcyone.org.uk/ssm) also
  takes the three bytes after the command as the ID. It sends `00 46 48 49`
  where this project sends `00 FF FF 00`. The project's bytes work on this
  ECU.

## Unexplained

An earlier firmware build sent the read for 0xFFFE and the ROM ID command
back to back (about 2 ms apart, 8 bytes on the wire). In its own cycles, 2
of 4 observed pairs got no reply at all, not even `FF FE` frames, and the
other 2 worked. The failures followed a stop sent while the ECU was
repeating the ID, with 81 to 114 ms before the read. Stop-then-read alone at
those gaps did not reproduce it (see the table above). The read plus ROM ID
pair, spaced 0, 30, 100 and 300 ms apart, was never tested, so the cause is
not confirmed.

The firmware no longer sends the pair back to back. It sends the ROM ID
command after the first byte of the answer to the read arrives, and it
starts a new cycle with a stop if nothing arrives within 300 ms. That change
has not been tried on the car.

## Not covered

- Writes and the trouble-code clear sequence.
- Behavior with the engine off for any timing figure.
- Other ROM IDs and ECU generations.
- Weak-signal ECUs (Alcyone's "92 problem"). The signal here was clean, with
  no errors.
