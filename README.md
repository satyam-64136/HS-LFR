# Dyoraa 16-Channel Sensor Array - Bench Test and Calibration Tool

An Arduino Nano sketch for bench-testing a 16-channel curved QRE1113GR reflectance sensor array (74HCT4067 analog multiplexer) before using it on a line follower robot. It shows raw readings, a per-sensor calibrated view, and a simple 0/100 "black or white" view per sensor, and it includes serial diagnostics for tracking down noise and wiring problems.

The sketch works with or without the OLED display. Everything can also be controlled from the Serial Monitor.

## Contents

- [Hardware](#hardware)
- [Wiring](#wiring)
- [Architecture](#architecture)
- [Software setup](#software-setup)
- [Quick start](#quick-start)
- [Views](#views)
- [Controls](#controls)
- [Serial commands](#serial-commands)
- [Calibration](#calibration)
- [Workflows](#workflows)
- [Reading the results](#reading-the-results)
- [Diagnostics](#diagnostics)
- [Troubleshooting](#troubleshooting)
- [Known limits](#known-limits)
- [Configuration](#configuration)

## Hardware

| Part | Notes |
| --- | --- |
| Arduino Nano (ATmega328P, 5 V) | CH340 clone boards work. If upload fails, choose Processor: ATmega328P (Old Bootloader). |
| Dyoraa 16-channel curved sensor array | 16 x QRE1113GR, 74HCT4067 multiplexer, 5 V, analog output. Header order as printed: GND, Cin, S3, S2, S1, S0, VCC. |
| OLED, 128x64, I2C (optional) | Default address 0x3C. Most 1.3 inch modules use the SH1106 chip (the sketch default). A 0.96 inch SSD1306 module needs one setting changed (see Configuration). |
| 2 push buttons (optional) | MODE and CAL. Not needed if you use the serial commands. |

## Wiring

| Sensor board | Nano |
| --- | --- |
| VCC | 5V |
| GND | GND |
| Cin (analog output) | A0 |
| S0 | A1 |
| S1 | A2 |
| S2 | A3 |
| S3 | D4 |

| OLED | Nano |
| --- | --- |
| GND | GND |
| VCC | 5V (or 3V3 if the module is 3.3 V only) |
| SDA | A4 |
| SCL | A5 |

| Button | Nano |
| --- | --- |
| MODE | D2 to GND |
| CAL | D11 to GND |

The buttons use the internal pull-up, so no resistors are needed. Each button is a pushbutton between the pin and GND.

Use short, firmly seated jumper wires. Loose jumper connections produced large, fast reading swings during development, and re-seating the wires made the readings stable.

### Wiring diagram

```mermaid
flowchart LR
  subgraph NANO["Arduino Nano"]
    n5v["5V"]
    ngnd["GND"]
    na0["A0"]
    na1["A1"]
    na2["A2"]
    na3["A3"]
    nd4["D4"]
    na4["A4 SDA"]
    na5["A5 SCL"]
    nd2["D2"]
    nd11["D11"]
  end
  subgraph SENS["Sensor board header"]
    svcc["VCC"]
    sgnd["GND"]
    scin["Cin"]
    ss0["S0"]
    ss1["S1"]
    ss2["S2"]
    ss3["S3"]
  end
  subgraph OLEDB["OLED module"]
    ovcc["VCC"]
    ognd["GND"]
    osda["SDA"]
    oscl["SCL"]
  end
  bmode["MODE button to GND"]
  bcal["CAL button to GND"]
  n5v --- svcc
  ngnd --- sgnd
  na0 --- scin
  na1 --- ss0
  na2 --- ss1
  na3 --- ss2
  nd4 --- ss3
  n5v --- ovcc
  ngnd --- ognd
  na4 --- osda
  na5 --- oscl
  nd2 --- bmode
  nd11 --- bcal
```

## Architecture

### System architecture

The sensor board holds 16 reflectance sensors and one analog multiplexer. The Nano chooses a channel with four select lines and reads the chosen sensor on a single analog input. Output goes to the OLED, the Serial Monitor, or both.

```mermaid
flowchart LR
  subgraph ARRAY["Dyoraa 16-channel sensor board"]
    S["16 x QRE1113GR<br/>IR emitter and phototransistor"]
    MUX["74HCT4067<br/>16 to 1 analog multiplexer"]
  end
  subgraph NANO["Arduino Nano ATmega328P"]
    SEL["Select outputs<br/>S0 A1, S1 A2, S2 A3, S3 D4"]
    ADC["ADC input A0"]
    FW["sensor_test.ino firmware"]
    I2C["I2C A4 and A5"]
    BIN["Button inputs<br/>D2 MODE, D11 CAL"]
    USB["USB serial 115200"]
  end
  OLED["SSD1306 OLED 128x64"]
  BTNS["MODE and CAL buttons"]
  PC["Computer<br/>Serial Monitor or Plotter"]
  S -->|"16 analog outputs"| MUX
  FW --> SEL
  SEL -->|"4 bit channel number"| MUX
  MUX -->|"Cin, selected sensor"| ADC
  ADC --> FW
  FW --> I2C
  I2C --> OLED
  BTNS --> BIN
  BIN --> FW
  FW --> USB
  USB --> PC
  PC -->|"single character commands"| USB
```

### Signal path of one scan

```mermaid
sequenceDiagram
  participant FW as Firmware
  participant MUX as 74HCT4067
  participant ADC as Nano ADC
  loop channel 0 to 15
    FW->>MUX: write S0 to S3 for this channel
    Note over FW,MUX: wait for the settle time, 20 us by default
    MUX->>ADC: route the selected sensor to Cin
    FW->>ADC: throw-away read
    FW->>ADC: four reads, averaged
    ADC-->>FW: raw value 0 to 1023
  end
  Note over FW: raw array holds 16 values
```

### Firmware structure

```mermaid
flowchart TB
  LOOP["loop"]
  SCAN["scan<br/>reads all 16 channels"]
  RAW["raw array"]
  CMD["serial command handler"]
  DIAG["diagnostics<br/>stabilityTest, flickerTest, vccRippleTest"]
  BTNH["button handler<br/>MODE and CAL"]
  CALIB["min and max calibration<br/>vmin and vmax arrays"]
  CAPB["captureBase<br/>32 scan average"]
  BASE["white baseline array"]
  COMP["computeLine<br/>lineVal array"]
  OUT["output<br/>draw every 250 ms<br/>serial line every 400 ms"]
  LOOP --> SCAN
  LOOP --> CMD
  LOOP --> BTNH
  LOOP --> OUT
  SCAN --> RAW
  CMD --> DIAG
  CMD --> CAPB
  BTNH --> CALIB
  BTNH --> CAPB
  CAPB --> BASE
  RAW --> CALIB
  RAW --> COMP
  BASE --> COMP
  RAW --> OUT
  CALIB --> OUT
  COMP --> OUT
```

### Main loop

```mermaid
flowchart TD
  A["scan 16 channels"] --> B{"serial byte waiting"}
  B -->|"yes"| C["run the command"]
  B -->|"no"| D
  C --> D{"calibrating"}
  D -->|"yes"| E["update vmin and vmax"]
  D -->|"no"| F
  E --> F{"MODE pressed or m received"}
  F -->|"yes"| G["next view<br/>take a snapshot when entering HOLD"]
  F -->|"no"| H
  G --> H{"CAL pressed or c received"}
  H -->|"yes"| I{"LINE view"}
  I -->|"yes"| J["store the white baseline"]
  I -->|"no"| K["start or stop calibration"]
  H -->|"no"| L
  J --> L{"LINE view and baseline stored"}
  K --> L
  L -->|"yes"| M["computeLine"]
  L -->|"no"| N
  M --> N{"250 ms since last draw"}
  N -->|"yes"| O["draw the OLED"]
  N -->|"no"| P
  O --> P{"400 ms since last print and not HOLD"}
  P -->|"yes"| Q["print 16 values to serial"]
  P -->|"no"| A
  Q --> A
```

### View state machine

```mermaid
stateDiagram-v2
  [*] --> RAW
  RAW --> CALIBRATED: MODE
  CALIBRATED --> HOLD: MODE
  HOLD --> LINE: MODE
  LINE --> RAW: MODE
  note right of RAW
    CAL starts or stops min and max calibration
  end note
  note right of HOLD
    Values frozen, serial stream paused
  end note
  note right of LINE
    CAL stores the white baseline
  end note
```

## Software setup

1. Install the Arduino IDE.
2. In Library Manager install **SSD1306Ascii** (by Bill Greiman).
3. Select Board: Arduino Nano, Processor: ATmega328P (use Old Bootloader if upload fails).
4. Open `sensor_test.ino` and upload.
5. Open the Serial Monitor at **115200 baud**.

## Quick start

1. Fix the sensor bar level, about 1 to 3 mm above a flat white surface. Do not hold it by hand.
2. In the Serial Monitor you should see one line of 16 comma-separated values about twice per second.
3. Send `m` until the OLED title reads `CAL on WHITE first` (or the view you want), send `w` with the board over white, then slide a black strip under the bar. Sensors over the black strip print `100`, the rest print `0`.

## Views

Press MODE (or send `m`) to cycle through four views.

| View | OLED title | What it shows |
| --- | --- | --- |
| 0 RAW | `RAW 0-1023` | Raw 10-bit ADC value of each sensor. Four values per OLED row: channels 0-3, 4-7, 8-11, 12-15. |
| 1 CALIBRATED | `CALIBRATED 0-100` | Each sensor scaled to 0-100 using the min and max recorded during calibration. Channels with less than 80 counts of range show `--`. |
| 2 HOLD | `HOLD - MODE=next` | Freezes the display and pauses the serial stream so the values can be read calmly. |
| 3 LINE | `LINE 0/100 black=100` | Each sensor shows 100 (black seen) or 0 (white). Channels with no headroom show `--`. Needs a white baseline first. |

The Serial Monitor prints 16 comma-separated values about every 400 ms. In views 0 to 2 these are raw values; in the LINE view they are `0`, `100` or `-1`.

## Controls

| Button | Normal views | LINE view |
| --- | --- | --- |
| MODE (D2) | Next view | Next view |
| CAL (D11) | Start or stop min/max calibration | Store the white baseline |

## Serial commands

Send a single character (the line-ending setting does not matter).

| Command | Function |
| --- | --- |
| `m` | Same as pressing MODE. |
| `c` | Same as pressing CAL. |
| `w` | Store the white baseline for the LINE view (average of 32 scans). |
| `t` | 5-second stability test. Prints mean, min, max and spread for each channel, the scan time, and the min and max supply voltage. |
| `f` | Fast single-channel test (channel 8, 300 samples). Prints min, max, mean, number of swings and an approximate frequency. Use it to look for a periodic disturbance. |
| `F` | Same as `f`, but prints all 300 samples one per line for the Serial Plotter. |
| `v` | Measures the 5 V rail 300 times and prints min, max and peak-to-peak in mV. |
| `r` | Toggles scan order (0 to 15 or 15 to 0). If a pattern flips, it follows the scan, not the sensors. |
| `d` | Toggles multiplexer settle time between 20 us and 1000 us. |

## Calibration

### Min/max calibration (views 0 to 2)

1. Press CAL (or send `c`). The OLED shows `CALIBRATING - sweep`.
2. Slowly sweep the sensor bar over both white and black so every sensor sees both.
3. Press CAL again to stop.
4. Switch to the CALIBRATED view. White should read near 0 and black near 100 on every channel.

A channel needs at least 80 counts between its min and max to be trusted. Otherwise it shows `--`.

### White baseline (LINE view)

1. Place the bar over white at the height you will use.
2. Press CAL while in the LINE view, or send `w`. The sketch averages 32 scans per sensor.
3. Move black under the bar.

How the LINE view decides:

- For each sensor it takes the difference between the current reading and its own white baseline.
- It subtracts the median of those differences over all valid sensors. A drift that moves all sensors together (supply or pickup noise) is cancelled.
- A sensor shows 100 when it is more than `LINE_MARGIN` (default 60) above that corrected value.
- A sensor whose white baseline is above `BASE_MAX` (default 940) is too close to the 1023 limit to show black. It prints `-1` on serial and `--` on the OLED, and it is left out of the median.

Re-capture the baseline whenever you change the height, the lighting or the surface.

## Workflows

### Bench test workflow

```mermaid
flowchart TD
  START["Start"] --> WIRE["Wire the sensor board and the Nano<br/>make sure every jumper is firmly seated"]
  WIRE --> UP["Upload the sketch and open the Serial Monitor at 115200"]
  UP --> MOUNT["Mount the bar level, 1 to 3 mm above white paper<br/>hands off"]
  MOUNT --> T["Send t for the stability test"]
  T --> STAB{"spread under about 15 on every channel"}
  STAB -->|"no"| DIAG["Run the diagnostics workflow"]
  STAB -->|"yes"| HEAD{"white reads below about 900 on all channels"}
  HEAD -->|"no"| LOWER["Lower and level the bar"]
  LOWER --> T
  HEAD -->|"yes"| LV["Press m until the LINE view, then send w over white"]
  LV --> TAPE["Slide black tape slowly under the bar"]
  TAPE --> CHECK{"a block of 100 follows the tape and the rest stay 0"}
  CHECK -->|"yes"| DONE["Sensor verified"]
  CHECK -->|"no"| DIAG
```

### LINE view decision pipeline

Runs once per scan for every channel in the LINE view.

```mermaid
flowchart TD
  A["raw reading"] --> X{"white baseline above BASE_MAX"}
  X -->|"yes"| Y["output -1, shown as --<br/>left out of the median"]
  X -->|"no"| B["d = raw minus own white baseline"]
  B --> C["median of d over all valid channels"]
  C --> D["corrected = d minus median"]
  D --> E{"corrected above LINE_MARGIN"}
  E -->|"yes"| F["output 100, black"]
  E -->|"no"| G["output 0, white"]
```

### Diagnostics workflow

```mermaid
flowchart TD
  P["Readings unstable, or white and black look the same"] --> R1["Reseat every jumper<br/>check GND, VCC and Cin first"]
  R1 --> V["Send v"]
  V --> V1{"supply ripple above about 50 mV"}
  V1 -->|"yes"| PW["Use a power bank or another USB port<br/>add 100 uF and 100 nF at the sensor VCC and GND"]
  V1 -->|"no"| F["Send f"]
  F --> F1{"regular wave on channel 8"}
  F1 -->|"yes"| F2{"still present in a dark room"}
  F2 -->|"yes"| EL["Electrical pickup<br/>check grounding, charger and wires"]
  F2 -->|"no"| LI["Ambient light<br/>keep the bar close to the surface and shield it"]
  F1 -->|"no"| H{"values change little between white and black"}
  H -->|"yes"| HT["Lower and level the bar to 1 to 3 mm<br/>check the emitters with a phone camera"]
  H -->|"no"| GOOD["Sensor behaves normally<br/>continue with calibration"]
```

## Reading the results

- On this board **black reads higher than white**. This matches the supplier's reference code and the bench readings.
- The 16 channels follow the physical order along the bar, channel 0 at one end and channel 15 at the other. The sensors differ in gain, so white readings form a ramp from low (channel 0) to high (channel 15). Calibration removes this.
- Use the sensor at about 1 to 3 mm from the surface. The QRE1113GR datasheet gives its response at 1 mm, and the same sensor on Pololu's QTR-8A is rated for about 3 mm. Reflected signal drops quickly with distance.
- A 25 mm line normally covers 3 to 4 neighbouring sensors, so expect a block of 3 or 4 values of 100.

## Diagnostics

Typical sequence when readings look wrong:

1. `t` with the board fixed and still. A spread under about 15 per channel means stable.
2. `v`. Peak-to-peak supply ripple above about 50 mV points to the power source.
3. `f`. A regular wave on a single channel points to a periodic disturbance. If it still appears with the room dark, it is electrical, not ambient light.
4. `r` and `d` to rule out scan-order and settling effects.

## Troubleshooting

| Symptom | Likely cause and fix |
| --- | --- |
| Compile error `'mi' does not name a type` | A stray character at the start of the first line. Delete it so the file starts with `//`. |
| Serial Monitor shows garbage characters | Baud rate mismatch. Set 115200. |
| Values jump by hundreds between lines on a still setup | Loose jumper connection (check GND, VCC and Cin first), or a noisy supply (laptop charger or USB port). Reseat all wires, try a power bank, and run `v` and `f`. This was the main cause during development. |
| White and black read almost the same | Sensor too far from the surface, board tilted, or a connection problem. Lower and level the bar to 1 to 3 mm. |
| Some channels sit at 1023 even over white | The sensor is saturated. Lower the bar, level it, and re-capture the baseline. Check whether the sensor emitters glow (see below). |
| A channel never changes | Check its emitter with a phone camera. IR LEDs show as a faint purple glow. Then check the board connections. |
| False 100 on the end channels while moving the bar | The curved bar tilts more at its ends. Keep the bar still while testing, or raise `LINE_MARGIN`. |
| OLED stays blank | Check SDA and SCL wiring and the I2C address (0x3C or 0x3D). The sketch still runs over serial without the OLED. |

## Known limits

- The right-hand channels (12 to 15) read at or near 1023 on white in the development setup, so they cannot show black. Lower and level the bar, or exclude those channels.
- The LINE view uses a fixed margin for all channels. It is a bench-test tool, not the line-following firmware.
- Each channel reading is the average of 4 ADC reads, and the serial and OLED outputs refresh every 400 ms and 250 ms, so this sketch is not a measure of the sensor's maximum speed.

## Configuration

Constants near the top of `sensor_test.ino`:

| Constant | Default | Meaning |
| --- | --- | --- |
| `OLED_ADDR` | `0x3C` | OLED I2C address. Some modules use `0x3D`. |
| `OLED_IS_SH1106` | 1 | 1 for an SH1106 display (most 1.3 inch modules), 0 for an SSD1306 display (0.96 inch modules). |
| `MIN_RANGE` | 80 | Minimum min-to-max range for a channel to be shown calibrated. |
| `LINE_MARGIN` | 60 | How far above its baseline (after drift removal) a sensor must read to show 100. Try 40 for more sensitivity or 100 for fewer false detections. |
| `BASE_MAX` | 940 | White baseline above which a channel is treated as having no headroom. |
| `settleUs` | 20 | Multiplexer settle time in microseconds (toggle with `d`). |

If the picture looks shifted by a couple of pixels or has noise on the edges, set `OLED_IS_SH1106` to the other value and re-upload.

## Files

| File | Purpose |
| --- | --- |
| `sensor_test.ino` | The bench-test and calibration sketch. |
| `README.md` | This file. |
