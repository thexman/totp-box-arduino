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

The GPS module is a GY-NEO6MV2 (u-blox NEO-6M). It is a serial link, not part of the I2C bus. Its VCC pin accepts 3.3–5 V. Connect only its TX pin to the Arduino. The module RX pin is 3.3 V, so leave it open.

```text
Arduino                         GY-NEO6MV2
5V or 3V3  ------------------   VCC
GND        ------------------   GND
D4         <-----------------   TX
D3         not connected        RX
```

```mermaid
flowchart LR
  subgraph board [Arduino]
    gvcc[5V or 3V3]
    ggnd[GND]
    rxpin[D4]
  end
  subgraph gpsmod [GY-NEO6MV2 NEO-6M]
    gpsvcc[VCC]
    gpsgnd[GND]
    gpstx[TX]
  end
  gvcc --- gpsvcc
  ggnd --- gpsgnd
  gpstx --- rxpin
```

Leave the GPS `PPS` pin open. The time comes from the RMC sentence, which arrives once a second at 9600 baud.

The scanner is a PRATYAHARA GM865. It is also a serial link, but it sends decoded barcode and QR text instead of images. Connect only its TX pin to the Arduino unless you later need scanner configuration commands.

```text
Arduino                         GM865 scanner
5V         ------------------   VCC
GND        ------------------   GND
D6         <-----------------   TX
D5         not connected        RX
```

```mermaid
flowchart LR
  subgraph scanboard [Arduino]
    svcc[5V]
    sgnd[GND]
    srx[D6]
  end
  subgraph scanner [GM865]
    scvcc[VCC]
    scgnd[GND]
    sctx[TX]
  end
  svcc --- scvcc
  sgnd --- scgnd
  sctx --- srx
```

Four menu buttons share ground with the board. Each button pin uses the Arduino internal pull-up, so the switch only needs a wire to GND.

```text
Arduino                         Buttons
D7  ---- up switch ---- GND
D8  ---- down switch -- GND
D9  ---- left switch -- GND
D10 ---- right switch - GND
```

```mermaid
flowchart LR
  subgraph btnboard [Arduino]
    bup[D7]
    bdown[D8]
    bleft[D9]
    bright[D10]
    bgnd[GND]
  end
  subgraph buttons [Switches]
    up[Up]
    down[Down]
    left[Left]
    right[Right]
  end
  bup --- up
  up --- bgnd
  bdown --- down
  down --- bgnd
  bleft --- left
  left --- bgnd
  bright --- right
  right --- bgnd
```

`display_begin` talks to address `0x3C`. Some OLED modules have a solder jumper that moves that address to `0x3D`; change `display_address` in `display.h` if the sketch prints `OLED not found.` The RTC answers at `0x68`. The EEPROM on the same board, at `0x57`, is not used. Credential slots from `EepromStore` use the microcontroller's onboard EEPROM instead.

Use 5V only when the module is marked 5V or 3.3–5V. A module marked 3.3V only should be powered from the 3.3V pin. Serial output is the board's USB connector and is separate from these four wires.
