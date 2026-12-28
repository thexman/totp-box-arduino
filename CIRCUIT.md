# Circuit

The sketch drives a GME12864-80 (1.3 inch, 128×64, SH1106) and a RUIZHI DS3231 real-time clock from the same I2C pins. Both modules use those four wires. No extra parts when each module already has I2C pull-ups, which these boards usually do. Power both from the same supply so the bus levels match.

```text
Arduino                         GME12864-80          RUIZHI DS3231
5V or 3V3  ------------------   VCC        ------    VCC
GND        ------------------   GND        ------    GND
SCL        ------------------   SCL        ------    SCL
SDA        ------------------   SDA        ------    SDA
```

```mermaid
flowchart LR
  subgraph mcu [Arduino]
    vcc[5V or 3V3]
    gnd[GND]
    scl[SCL]
    sda[SDA]
  end
  subgraph panel [GME12864-80 SH1106]
    pvcc[VCC]
    pgnd[GND]
    pscl[SCL]
    psda[SDA]
  end
  subgraph rtc [RUIZHI DS3231]
    rvcc[VCC]
    rgnd[GND]
    rscl[SCL]
    rsda[SDA]
  end
  vcc --- pvcc
  vcc --- rvcc
  gnd --- pgnd
  gnd --- rgnd
  scl --- pscl
  scl --- rscl
  sda --- psda
  sda --- rsda
```

| OLED pin | Signal | Arduino Uno | Other boards |
| --- | --- | --- | --- |
| VCC | Supply | 5V | 3V3 when the module is marked 3.3 V only. Otherwise the board's logic supply. |
| GND | Ground | GND | GND |
| SCL | I2C clock | A5 | The pin labeled SCL |
| SDA | I2C data | A4 | The pin labeled SDA |

| RTC pin | Signal | Arduino Uno | Other boards |
| --- | --- | --- | --- |
| VCC | Supply | Same rail as the OLED | Same rail as the OLED |
| GND | Ground | GND | GND |
| SCL | I2C clock | A5 | The pin labeled SCL |
| SDA | I2C data | A4 | The pin labeled SDA |

Leave the RTC `SQW` and `32K` pins open. The coin cell stays in the module.

The GPS module is an ATGM336H (GPS and BeiDou). It is a serial link, not part of the I2C bus. The chip is 3.3 V; use the supply marked on the breakout (many boards have a regulator and accept 5 V). Connect only its TX pin to the Arduino. The module RX pin is 3.3 V, so leave it open.

```text
Arduino                         ATGM336H
VCC (see board)  -------------  VCC
GND        ------------------   GND
D4         <-----------------   TX
D3         not connected        RX
```

```mermaid
flowchart LR
  subgraph board [Arduino]
    gvcc[VCC]
    ggnd[GND]
    rxpin[D4]
  end
  subgraph gpsmod [ATGM336H GPS+BeiDou]
    gpsvcc[VCC]
    gpsgnd[GND]
    gpstx[TX]
  end
  gvcc --- gpsvcc
  ggnd --- gpsgnd
  gpstx --- rxpin
```

Leave the GPS `PPS` pin open. The time comes from the RMC sentence (typically `$GNRMC`), which arrives once a second at 9600 baud.

The scanner is a PRATYAHARA GM865. It is a TTL UART link: the module sends decoded text on TX, and the Arduino can send setup commands on RX. Default baud is 9600 8N1. Do not plug the module's USB into a PC while using the TTL pins — USB-HID mode steals the scan payload even when UART config ACKs still work.

```text
Arduino                         GM865 scanner
5V         ------------------   VCC
GND        ------------------   GND
D6         <-----------------   TX
D5         ----------------->   RX
```

```mermaid
flowchart LR
  subgraph scanboard [Arduino]
    svcc[5V]
    sgnd[GND]
    srx[D6]
    stx[D5]
  end
  subgraph scanner [GM865]
    scvcc[VCC]
    scgnd[GND]
    sctx[TX]
    scrx[RX]
  end
  svcc --- scvcc
  sgnd --- scgnd
  sctx --- srx
  stx --- scrx
```

The keypad is a 4x4 matrix, the same module as the common membrane keypad: pins 1–4 are rows and pins 5–8 are columns. It has no power or ground wire. The sketch pulls the rows up and drives one column low at a time. Do not use the tutorial's D2–D9 wiring: D3/D4 are the GPS link and D5/D6 are the scanner.

```text
Arduino                         4x4 keypad
D7         ----------------     pin 1  row 1     1 2 3 A
D8         ----------------     pin 2  row 2     4 5 6 B
D9         ----------------     pin 3  row 3     7 8 9 C
D10        ----------------     pin 4  row 4     * 0 # D
D11        ----------------     pin 5  column 1
D12        ----------------     pin 6  column 2
A0         ----------------     pin 7  column 3
A1         ----------------     pin 8  column 4
```

Menu keys are `2` up, `8` down, `4` left, `6` right. `*` is back, the same as `4`. `#` is confirm, the same as `6`.

```mermaid
flowchart LR
  subgraph btnboard [Arduino]
    r1[D7]
    r2[D8]
    r3[D9]
    r4[D10]
    c1[D11]
    c2[D12]
    c3[A0]
    c4[A1]
  end
  subgraph keypad [4x4 keypad]
    kr1[pin 1 row]
    kr2[pin 2 row]
    kr3[pin 3 row]
    kr4[pin 4 row]
    kc1[pin 5 col]
    kc2[pin 6 col]
    kc3[pin 7 col]
    kc4[pin 8 col]
  end
  r1 --- kr1
  r2 --- kr2
  r3 --- kr3
  r4 --- kr4
  c1 --- kc1
  c2 --- kc2
  c3 --- kc3
  c4 --- kc4
```

`display_begin` talks to address `0x3C`. Some OLED modules have a solder jumper that moves that address to `0x3D`; change `display_address` in `display.h` if the sketch prints `OLED not found.` The RTC answers at `0x68`. The EEPROM on the same board, at `0x57`, is not used. Credential slots from `EepromStore` use the microcontroller's onboard EEPROM instead.

Use 5V only when the module is marked 5V or 3.3–5V. A module marked 3.3V only should be powered from the 3.3V pin. Serial output is the board's USB connector and is separate from these four wires.
