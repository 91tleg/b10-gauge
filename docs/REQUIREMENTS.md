# Requirements

What the gauge shall do, in terms a driver or the car can see.

| Method | Meaning |
| --- | --- |
| Unit | A host test of one module |
| SIL | A host test of the whole firmware against a simulated ECU |
| HIL | The firmware on the board, against the bench rig |

## ECU link and protocol (ECU)

| ID | Requirement | Method |
| --- | --- | --- |
| ECU-001 | The serial link shall run at 1953.125 baud. | Unit |
| ECU-002 | The gauge shall identify the ECU by its ROM ID, repeating the request every 300 ms and ending an attempt after 1500 ms. | SIL |
| ECU-003 | The gauge shall read the parameters of the profile that matches the ROM ID. | Unit, SIL |
| ECU-004 | A reading shall be decoded to its parameter's displayed unit and scale. | Unit |
| ECU-005 | On a page change the gauge shall stop the stream, wait for 80 ms of line silence, then read the new page's parameter. | SIL |
| ECU-006 | Bytes received while the display redraws a full face (up to 0.8 s) shall not be dropped. | Unit, HIL |

## Link state and stale data (LNK)

| ID | Requirement | Method |
| --- | --- | --- |
| LNK-001 | The link shall be up while the newest confirmed sample is under 1000 ms old, and down otherwise. | SIL, HIL |
| LNK-002 | A dial shall show only a reading under 500 ms old that belongs to its own page. Otherwise it shall show nothing, and a switch page shall show dashes. | SIL |
| LNK-003 | After the ECU falls silent or the stream is damaged, the gauge shall keep trying and recover, with no restart, within a limit of TBD s of clean frames. | SIL, HIL |
| LNK-004 | A page change shall never be held up by retries on another page. | SIL |

## Display (DSP)

| ID | Requirement | Method |
| --- | --- | --- |
| DSP-001 | The first frame shall be drawn at power-on, before the ECU has answered. | SIL |
| DSP-002 | At power-on the needle shall sweep to the top of the scale, to the bottom and to rest before a reading shows. | SIL |
| DSP-003 | A short push during the sweep shall end it. | SIL |
| DSP-004 | Every page shall render on the 240 px and the 360 px panels. | Unit |

## Knob (INP)

| ID | Requirement | Method |
| --- | --- | --- |
| INP-001 | Each click shall move one page, right to the next and left to the previous, with the Info page after the last. | SIL |
| INP-002 | A press released within 500 ms shall change the theme. The change shall stay in RAM until a save. | SIL |
| INP-003 | A press held 2000 ms shall be reported once as a long push. A release just before 2000 ms shall not be one. | SIL |
| INP-004 | Switch edges shall be stable for 30 ms to count and shall be timed at the edge, so a slow loop cannot turn a tap into a long push. | Unit, SIL |
| INP-005 | A turn while the knob is pushed shall be ignored. | SIL |

## Trouble codes (CLR)

| ID | Requirement | Method |
| --- | --- | --- |
| CLR-001 | The gauge shall send clear writes to the ECU only after a long push on a trouble-code page. | SIL, HIL |
| CLR-002 | A clear shall send four writes 384 ms apart, then wait about 22.4 s before it resumes reads. | Unit, SIL |
| CLR-003 | Releasing the knob before 2000 ms shall abandon the clear. | SIL |
| CLR-004 | Turns shall be ignored during a clear. | SIL |
| CLR-005 | A clear shall end as done when the ECU answers again, and shall fail, not wait forever, if the ECU does not return within 30 s. | SIL |

## Settings (SAV)

| ID | Requirement | Method |
| --- | --- | --- |
| SAV-001 | A long press on a page that is not a trouble-code page shall save, and SAVED shall show for 3 s over any page. On failure SAVE FAILED shall show. | Unit, SIL |
| SAV-002 | The saved page and theme shall come persist a restart. | SIL |
| SAV-003 | A saved page shall not be restored when the ECU's ROM ID is not the saved profile's. | SIL |

## System (SYS)

| ID | Requirement | Method |
| --- | --- | --- |
| SYS-001 | A hung loop shall be recovered by the watchdog within 4000 ms, plus the reboot. | HIL |
