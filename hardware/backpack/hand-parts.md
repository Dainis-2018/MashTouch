# Backpack: parts to buy separately

Parts that the PCB house does not fit (`Fit = hand` in `parts.csv`), their mating parts, and the parts that go off the board. Quantities are per board; the last column is for the 2 assembled boards. LCSC numbers were checked on 2026‑11‑22; check stock in the cart.

The boards come from PCBWay; order these parts from LCSC (or another distributor) separately.

## Soldered to the board

| Ref | Part | LCSC | Per board | 2 boards |
|---|---|---|---|---|
| J3, J5 | 3.5 mm pluggable header, 2‑pin, right angle, closed (KANGNEX WJ15EDGRC‑3.5‑02P‑14‑00A) | C61791 | 2 | 4 |
| J2 | 3.5 mm header, 4‑pin (KANGNEX WJ15EDGRC‑3.5‑04P‑14‑00A) | search the MPN | 1 | 2 |
| J1 | 3.5 mm header, 8‑pin (WJ15EDGRC‑3.5‑08P‑14‑00A or another 15EDGRC‑3.5‑08P) | not found, see *Terminals* | 1 | 2 |
| J4 | 3.5 mm header, 11‑pin | not at LCSC, see *Terminals* | 1 | 2 |
| J7 | JST PH 6‑pin top entry, B6B‑PH‑K‑S | C131342 | 1 | 2 |
| J8 | 2×16 male header, 2.54 mm, 2.5 mm body (HCTL PZ254‑2‑16‑Z‑8.5); **shorten the mating pins**, see *J8* | C2894977 | 1 | 2 |
| J9, JP1–JP3 | 1×3 pin header cut from a 1×40 2.54 mm strip (BOOMELE 2.54‑1*40P) | C2337 | 4 × 3 pins | 1 strip |
| JP1–JP3 | 2.54 mm jumper shunt, closed top (Ckmtw Z‑207002P0‑0001) | C132447 | 3 | 6 + spares |
| F1 | Keystone 3568 mini blade fuse holder (PCB, 4 pins) | C5249699 (3568) or C3205378 (3568‑10); compare the pin drawing with the footprint | 1 | 2 |

## Plugs and other mating parts

| For | Part | LCSC | Per board | 2 boards |
|---|---|---|---|---|
| J3, J5 | 3.5 mm plug, 2‑pin, screw (KANGNEX WJ15EDGK‑3.5‑02P‑14‑00A) | C42701 | 2 | 4 |
| J2 | plug, 4‑pin (WJ15EDGK‑3.5‑04P‑14‑00A) | C44920 | 1 | 2 |
| J1 | plug, 8‑pin (WJ15EDGK‑3.5‑08P‑14‑00A) | C45557 | 1 | 2 |
| J4 | plug, 11‑pin | not at LCSC, see *Terminals* | 1 | 2 |
| F1 | mini blade fuse 7.5 A (ATM / APM) | car parts shop | 1 | 2 + spares |
| J7 | pre-crimped 6‑pin JST PH cable, 20–30 cm | (ordered separately) | 1 | 2 |

## Off the board

| Part | Notes | Per board |
|---|---|---|
| Push buttons, 12 mm stainless, momentary, ring LED **5 V** (or "3–6 V"), single colour | Start/Pause green, Pump blue or yellow | 2 |
| Speaker 8 Ω, 1–2 W, with an MX1.25 2‑pin plug | comes with the panel (-C version); buy one only for a second controller | 1 |
| M2 spacer 3.5 mm, male‑female, + M2 × 4 mm screw | stack the backpack on the panel's 4 mm standoffs; measure the stack first (`docs/backpack-layout.md`) | 4 + 4 |

## Terminals

The footprints are Phoenix MC 1,5/…‑G‑3,5 (3.5 mm pitch, right-angle, closed header). "15EDGRC‑3.5" headers and "15EDGK‑3.5" plugs from KANGNEX, DEGSON and others are copies of it, but buy **headers and plugs from the same maker** so they mate. LCSC has the 2‑, 4‑ and 8‑pin KANGNEX plugs, the 2‑pin header and (by its MPN) the 4‑pin header; an 8‑pin and an 11‑pin header and an 11‑pin plug were not found there.

Two ways to complete the set:

- **One maker for all sizes (simplest):** an AliExpress "15EDG 3.5 mm 2P–12P" header + plug set, which includes 11‑pin. Cheap, and header and plug always match. Check that the header is the closed right-angle type (15EDGRC).
- **Phoenix Contact** from Mouser, Digi‑Key or TME: headers MC 1,5/2‑, /4‑, /8‑, /11‑G‑3,5 and plugs MC 1,5/2‑, /4‑, /8‑, /11‑ST‑3,5. The footprints are made for these.

## J8

The panel's J8 socket is 5.1 mm tall and the header's mating pins must be **4.5 mm or shorter** (`docs/backpack-layout.md`, *Stack gap*). The LCSC 2×16 headers have 6 mm mating pins. Either buy a 2×16 header with 3–4 mm mating pins elsewhere, or cut the mating pins of C2894977 to 4 mm with flush cutters before soldering (measure the socket depth on the real panel first).
