# Brief: add a microSD card to the BioElectric Sensor board (KiCad)

## Your task
Add a microSD card slot, wired for SPI mode, to the **BioElectric Sensor board** (currently v0.4, dated Nov 15 2026) in KiCad.
The firmware already supports SD logging and expects the exact pins below, so **don't change the pin assignment** without
also telling the firmware side. Today's board has no SD card at all. Firmware detects that and shows "No SD Card".

The KiCad project is `BioSymphonic_Development/public/BioSymphonic_BioElectric_Node/` (`BioElectric.kicad_sch`, `.kicad_pcb`,
`.kicad_pro`). A copy also exists under `private/Lora_ESP32C_SD_Logger/hardware_ref/`; confirm with the user which one is live
before editing.

## The board today (what you'll be working around)
- **MCU:** Seeed Studio **XIAO ESP32C3**, symbol `XIAO-ESP32-C3-DIP`, footprint `BioSymphonic:XIAO_ESP32C3_DIP`, ref **U2**.
  It runs at 3.3 V logic. The XIAO ESP32S3 is pin-compatible with this footprint.
- **ADC:** ADS1115 breakout (**U1**) on I2C, with 4 high-impedance probe inputs on JST-XH jacks J1, J5, J4, J3 (Inputs 1–4) and
  shunt resistors R5–R8 (1M–10M) to GND.
- **Also on the board:** SSD1306 OLED (Brd1, I2C), NeoPixel connector J6, LED D1 with R1, button SW1 with R3 pull-down,
  4× M3 holes (36 × 56 mm spacing), and an OLED keep-clear area of 30 × 31 mm.
- **Parts style:** mostly through-hole (resistor footprint `Xenoform_Kicad:Resistor_TRT`). Assembled by hand.

### XIAO U2 pad usage (from the current PCB)
| U2 pad | XIAO pin | GPIO (C3) | Current net | SD use |
|---|---|---|---|---|
| 1 | D0 | 2 | unconnected | **avoid** (boot-strap pin) |
| 2 | D1 | 3 | button SW1 | — |
| 3 | D2 | 4 | NeoPixel data (J6) | — |
| 4 | D3 | 5 | LED via R1 | — |
| 5 | D4 / SDA | 6 | I2C SDA (OLED + ADS1115) | — |
| 6 | D5 / SCL | 7 | I2C SCL | — |
| 7 | **D6 / TX** | 21 | unconnected | **SD CS** |
| 8 | D7 / RX | 20 | unconnected | optional **card detect** |
| 9 | **D8 / SCK** | 8 | unconnected | **SD SCK** |
| 10 | **D9 / MISO** | 9 | unconnected | **SD MISO (DO)** |
| 11 | **D10 / MOSI** | 10 | unconnected | **SD MOSI (DI)** |
| 12 | 3V3 | — | `Net-(Brd1-VCC)`, the 3.3 V rail | SD VDD |
| 13 | GND | — | `Net-(Brd1-GND)` | SD VSS |
| 14 | 5V | — | J6 NeoPixel V+ | **never** to the SD card |

## Required connections (firmware contract, `include/Pins.h`)
| Signal | XIAO pin | microSD pin (SPI mode) |
|---|---|---|
| CS | **D6** (U2 pad 7) | pin 2, DAT3/CD |
| MOSI | **D10** (U2 pad 11) | pin 3, CMD |
| VDD | **3V3** (U2 pad 12) | pin 4 |
| SCK | **D8** (U2 pad 9) | pin 5, CLK |
| GND | **GND** (U2 pad 13) | pin 6, VSS, and the socket shell |
| MISO | **D9** (U2 pad 10) | pin 7, DAT0 |
| — | — | pin 8 DAT1 and pin 1 DAT2: not used in SPI mode. Pull up to 3V3. |

Firmware runs SPI at 4 MHz. The card must be FAT32.

## Electrical rules
1. **3.3 V only.** The card is powered from the XIAO 3V3 pin. Never 5 V, and no level shifting is needed.
2. **Pull-ups (10k–47k to 3V3)** on CS, MOSI, MISO, DAT1 and DAT2. That's standard for SD in SPI mode, and it keeps the card
   deselected while the MCU boots.
3. **ESP32-C3 boot-strap pins: never pull D8 (GPIO8) or D9 (GPIO9) low.** Pulling D9 low at reset puts the chip into download
   mode. Pull-ups are fine. Don't put a pull-down or a capacitor to GND on either. Also avoid D0 (GPIO2).
4. **Decoupling:** 10 µF plus 100 nF from VDD to GND, placed right at the socket.
5. **Optional:** a 22–33 Ω series resistor on SCK near the XIAO, for cleaner edges.
6. **Optional card detect:** socket CD switch to **D7** (U2 pad 8) with a 10k pull-up. Check the socket datasheet for which way
   the switch closes. Firmware doesn't use CD yet, but routing it now is cheap.

## Layout rules (important for this board)
- **Keep SPI traces away from the analog probe inputs.** The ADS1115 inputs (nets to U1 A0–A3, jacks J1/J3/J4/J5,
  shunts R5–R8) sit at 1–10 MΩ, so fast SPI edges couple straight into them as noise. Route SPI on the XIAO side of the board,
  don't run it parallel to or under those nets, and keep the ground pour unbroken between them.
- Solid ground pour on both layers, with stitching vias around the socket.
- Put the socket at a **board edge** so the card can be inserted and removed, and outside the OLED keep-clear area and the
  M3 hole clearances.
- Keep SPI traces short. The XIAO pads D8–D10 are adjacent, so this should be easy.

## Part options (check stock and footprints before committing)
**Recommended: an SMD microSD socket on the board.** It's the cleanest option, and the pitch is hand-solderable with flux.

| Part | Manufacturer PN | KiCad footprint (stock library) | Notes |
|---|---|---|---|
| microSD socket, push-push, with card detect | **Molex 104031-0811** | `Connector_Card:microSD_HC_Molex_104031-0811` | Common and widely stocked |
| Alternative socket | Hirose DM3AT-SF-PEJM5 | `Connector_Card:microSD_HC_Hirose_DM3AT-SF-PEJM5` | Push-push, has detect |
| Alternative socket | Würth 693072010801 | `Connector_Card:microSD_HC_Wuerth_693072010801` | Push-push |
| Schematic symbol | — | `Connector:Micro_SD_Card_Det` (or the plain `Micro_SD_Card`) | |
| Pull-ups ×5 (CS, MOSI, MISO, DAT1, DAT2), CD pull-up ×1 | 10k, through-hole or 0805 | match the board's resistor style | |
| Decoupling | 10 µF + 100 nF | 0805 or through-hole | at the socket |

**Easiest option, all through-hole:** a 1×7 2.54 mm header footprint for the **Adafruit Micro SD SPI/SDIO breakout, #4682**.
It's 3 V only and already has its own pull-ups. Its pins are 3V, GND, CLK, SO, SI, CS and DET: CLK→D8, SO→D9, SI→D10, CS→D6,
DET→D7 (optional). There's no socket to solder, but it's a bigger board on top.

**Not recommended for a PCB:** the Adafruit microSD **BFF #5683**. It's meant to stack pin-for-pin under a XIAO, which doesn't
fit well when the XIAO itself is soldered to this PCB. A breadboard test with it worked (see the main README).

Confirm the part numbers and footprints against the manufacturer datasheets and your supplier before ordering. This list
comes from general knowledge, not a live stock check.

## Done when
- The schematic has the socket, pull-ups and decoupling, wired to U2 pads 7, 9, 10, 11, 12 and 13 (plus 8 if you add CD).
- ERC passes. The PCB is routed, and DRC passes.
- SPI is routed clear of the analog input area, and the socket sits at an accessible board edge.
- The silkscreen labels the slot, and the board revision is bumped (for example v0.5).
- Tell the user, and the firmware side, if any pin differs from the table above. Firmware pins live in
  `BioSymphonic_BioElectric_Integrated/include/Pins.h` (this brief: `docs/SD_CARD_KICAD_BRIEF.md`) (`PIN_SD_CS`, `PIN_SD_SCK`, `PIN_SD_MISO`, `PIN_SD_MOSI`).
