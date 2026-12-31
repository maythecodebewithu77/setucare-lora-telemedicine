# SetuCare Hardware Pinout & Wiring Reference

> **RF SAFETY WARNING:** Always attach a tuned **433 MHz 50 Ω antenna** to the SMA connector (`J1` / Ra-02 IPEX/SMA) **before powering on or transmitting**. Transmitting into an open port can permanently damage the SX1278 power amplifier.
>
> **3.3 V LOGIC ONLY:** The Ai-Thinker `Ra-01` / `Ra-02` (Semtech `SX1278`) is **NOT 5 V tolerant**. Power it from a regulated **3.3 V** rail capable of ≥ 300 mA peak during `+17 dBm` TX bursts.

---

## 1. Doctor Station — SetuCare RP2040-LoRa Dongle v3 (`setucare_rp2040_dongle_routed_v3.kicad_pcb`)

Verified directly from `hardware/exports/netlist_a4.xml` (`setucare_rp2040_dongle_a4.kicad_sch`).

| Signal | Net Name | RP2040 (`U3`) Pin | GPIO | Ra-01 (`U4`) Pin | Role |
| :--- | :--- | :---: | :---: | :---: | :--- |
| SPI0 MISO | `/LORA_MISO` | 27 | `GP16` | 13 (`MISO`) | Active (SPI data in) |
| SPI0 NSS | `/LORA_NSS` | 28 | `GP17` | 15 (`~NSS`) | Active (chip select) |
| SPI0 SCK | `/LORA_SCK` | 29 | `GP18` | 12 (`SCK`) | Active (SPI clock) |
| SPI0 MOSI | `/LORA_MOSI` | 30 | `GP19` | 14 (`MOSI`) | Active (SPI data out) |
| LoRa DIO0 | `/LORA_DIO0` | 31 | `GP20` | 5 (`DIO0`) | Active (`TxDone`/`RxDone` IRQ) |
| LoRa Reset | `/LORA_RST` | 32 | `GP21` | 4 (`~RESET`) | Active (active-low reset) |
| LoRa DIO1 | `/LORA_DIO1` | 34 | `GP22` | 6 (`DIO1`) | Active (`RxTimeout`) |
| LoRa DIO2 | `/LORA_DIO2` | 13 | `GP10` | 7 (`DIO2`) | Routed, spare |
| LoRa DIO3 | `/LORA_DIO3` | 14 | `GP11` | 8 (`DIO3`) | Routed, spare |
| LoRa DIO4 | `/LORA_DIO4` | 15 | `GP12` | 10 (`DIO4`) | Routed, spare |
| LoRa DIO5 | `/LORA_DIO5` | 16 | `GP13` | 11 (`DIO5`) | Routed, spare |
| RF Antenna | `/RF_ANT_433` | — | — | 1 (`ANT`) | 50 Ω via `R8` (`0 Ω`) to `J1` SMA (`C15`, `C21` DNP) |
| Power | `/+3V3_RF` | — | — | 3 (`VDD`) | Isolated from `+3V3` via `FB1` + `C18`/`C19`/`C20` |
| Ground | `GND` | 19, 57 (EP) | — | 2, 9, 16 | Solid ground plane |

### USB-C, Flash, Clock & Boot (`v3`)
- **USB-C Male Plug (`P1`, Molex `105444-0001`):**
  - `A4/A9/B4/B9` → `VBUS` → `U5.5` (`USBLC6-2SC6`) → `U1.1/3` (`AP2112K-3.3`)
  - `A5` (`CC1`) → `R2` (`5.1 kΩ 1%`) → `GND` (`B5` left NC, standard USB-C UFP/sink plug)
  - `A6` (`D+`) → `U5.1` → `R6` (`27 Ω 1%`) → `U3.47` (`USB_DP`)
  - `A7` (`D-`) → `U5.3` → `R7` (`27 Ω 1%`) → `U3.46` (`USB_DM`)
- **QSPI Flash (`U2`, `W25Q128JVSIQ`, 16 MB):** `GP51`–`GP56` dedicated QSPI pins + `R4` (`10 kΩ` pull-up on `~CS`)
- **BOOTSEL (`SW1`):** `U3.56` (`~QSPI_SS`) → `R1` (`1 kΩ`) → `SW1` → `GND`
- **Crystal (`Y1`, 12 MHz `ABM8-272-T3`):** `U3.20` (`XIN`), `U3.21` (`XOUT`) via `R5` (`1 kΩ`), `C1 = C2 = 15 pF`
- **Important Note:** Unlike a standard Raspberry Pi Pico dev board, **`GP14`, `GP15`, and `GP25` are NC on `v3`** (no onboard status LEDs). Use `BOARD_PICO_DEV_LED=0` for the custom dongle, or `=1` only on a stock Pico dev board wired to an external Ra-01/Ra-02.

---

## 2. ANM Field Node — ESP8266 (NodeMCU v2/v3 or Wemos D1 Mini) + Ra-01/Ra-02

Uses boot-safe HSPI pins so `GPIO0`, `GPIO2`, `TX`, and `RX` stay completely free for flashing and USB serial.

| ESP8266 GPIO | NodeMCU / D1 Mini Label | Ra-01 / Ra-02 (`SX1278`) | Notes |
| :---: | :---: | :--- | :--- |
| `3V3` | `3V3` | `VDD` (pin 3) | **3.3 V ONLY** (≥ 300 mA recommended) |
| `GND` | `GND` | `GND` (pins 2, 9, 16) | Common ground |
| `GPIO14` | `D5` | `SCK` (pin 12) | HSPI CLK |
| `GPIO12` | `D6` | `MISO` (pin 13) | HSPI MISO |
| `GPIO13` | `D7` | `MOSI` (pin 14) | HSPI MOSI |
| `GPIO15` | `D8` | `~NSS` (pin 15) | Keep **10 kΩ pull-down to GND** (already built into NodeMCU/D1 Mini) so ESP8266 boots cleanly |
| `GPIO16` | `D0` | `~RESET` (pin 4) | Active-low reset |
| `GPIO5` | `D1` | `DIO0` (pin 5) | `TxDone`/`RxDone` interrupt (`ICACHE_RAM_ATTR`) |
| `GPIO4` | `D2` | `DIO1` (pin 6) | `RxTimeout` |

---

## 3. ANM Field Node (Optional Alternative) — ESP32 DevKit V1 + Ra-01/Ra-02

Uses standard VSPI pins; Wi-Fi and Bluetooth are disabled in firmware to reduce 3.3 V rail noise and battery draw.

| ESP32 GPIO | Ra-01 / Ra-02 (`SX1278`) | Notes |
| :---: | :--- | :--- |
| `3V3` | `VDD` (pin 3) | **3.3 V ONLY** (≥ 300 mA recommended) |
| `GND` | `GND` (pins 2, 9, 16) | Common ground |
| `GPIO18` | `SCK` (pin 12) | VSPI CLK |
| `GPIO19` | `MISO` (pin 13) | VSPI MISO |
| `GPIO23` | `MOSI` (pin 14) | VSPI MOSI |
| `GPIO5` | `~NSS` (pin 15) | Chip select |
| `GPIO14` | `~RESET` (pin 4) | Active-low reset |
| `GPIO26` | `DIO0` (pin 5) | `TxDone`/`RxDone` interrupt (`IRAM_ATTR`) |
| `GPIO33` | `DIO1` (pin 6) | `RxTimeout` |

---

## 4. Shared RF Link Settings (All 3 Firmware Targets)

| Parameter | Value | Notes |
| :--- | :--- | :--- |
| Frequency | `433.0 MHz` | India 433 MHz ISM band |
| Bandwidth | `125.0 kHz` | Matches `SX1278` low-noise RX |
| Spreading Factor | `SF10` | Long-range rural link margin |
| Coding Rate | `4/5` | Standard forward error correction |
| Sync Word | `0x42` | Private SetuCare network isolation |
| TX Power | `+17 dBm` | Continuous `PA_BOOST` (current limit `120 mA`) |
| Preamble | `8 symbols` | Fast lock + low overhead |
| Hardware CRC | `ON` | Bad chunks dropped before USB forwarding |
| Chunking | `200 B` / `45 ms` gap | Fits safely inside 255 B SX1278 FIFO |
| Serial Interface | `115200 8N1`, LF JSON | Web Serial API (`ANM_Encrypted.html` / `Doctor_Encrypted.html`) |
