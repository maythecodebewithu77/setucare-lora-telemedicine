/*
 * ============================================================================
 * SetuCare Doctor Station — RP2040-LoRa Dongle v3 / Raspberry Pi Pico Firmware
 * ============================================================================
 * Hardware target:
 *   - Canonical PCB:  setucare_rp2040_dongle_routed_v3.kicad_pcb (28 x 58 mm, 4L)
 *   - Schematic:      setucare_rp2040_dongle_a4.kicad_sch
 *   - Transceiver:    Ai-Thinker Ra-01 (Semtech SX1278, 433 MHz, SMA edge-mount)
 *   - Also works on a standard Raspberry Pi Pico + external Ra-01/Ra-02 module.
 *
 * Compatible web app:
 *   - apps/doctor-station/Doctor_Encrypted.html  (Web Serial, 115200 8N1, JSON/LF)
 *   - apps/doctor-station/index.html             (plain JSON test mode)
 *   - Fully interoperable with BOTH anm_esp8266_lora & anm_esp32_lora sketches.
 *
 * Open-source stack:
 *   - RadioLib (MIT)            https://github.com/jgromes/RadioLib
 *   - arduino-pico (LGPL)       https://github.com/earlephilhower/arduino-pico
 *
 * EXACT PCB v3 PINOUT (verified from netlist_a4.xml):
 *   SPI0 MISO  -> GP16 (U3 pin 27) <-> U4 (Ra-01) pin 13 (MISO)
 *   SPI0 NSS   -> GP17 (U3 pin 28) <-> U4 (Ra-01) pin 15 (~NSS)
 *   SPI0 SCK   -> GP18 (U3 pin 29) <-> U4 (Ra-01) pin 12 (SCK)
 *   SPI0 MOSI  -> GP19 (U3 pin 30) <-> U4 (Ra-01) pin 14 (MOSI)
 *   LORA_DIO0  -> GP20 (U3 pin 31) <-> U4 (Ra-01) pin 5  (DIO0: TxDone/RxDone)
 *   LORA_RST_N -> GP21 (U3 pin 32) <-> U4 (Ra-01) pin 4  (~RESET)
 *   LORA_DIO1  -> GP22 (U3 pin 34) <-> U4 (Ra-01) pin 6  (DIO1: RxTimeout)
 *   LORA_DIO2  -> GP10 (U3 pin 13) <-> U4 (Ra-01) pin 7  (routed, spare)
 *   LORA_DIO3  -> GP11 (U3 pin 14) <-> U4 (Ra-01) pin 8  (routed, spare)
 *   LORA_DIO4  -> GP12 (U3 pin 15) <-> U4 (Ra-01) pin 10 (routed, spare)
 *   LORA_DIO5  -> GP13 (U3 pin 16) <-> U4 (Ra-01) pin 11 (routed, spare)
 *
 * Note:
 *   On the compact v3 dongle, all unused GPIOs (incl. GP14/GP15/GP25) are NC.
 *   Set BOARD_PICO_DEV_LED to 1 ONLY if using a standard Raspberry Pi Pico board
 *   with an onboard LED on GP25.
 *
 * Local USB diagnostic commands (never consume LoRa airtime):
 *   {"type":"ping","version":1}  -> {"type":"pong", ...}
 *   {"type":"info"}              -> hardware, RF config, RSSI/SNR, counters
 *   {"type":"reset_radio"}       -> re-initializes SX1278 safely
 *
 * SAFETY WARNING:
 *   NEVER transmit without a tuned 433 MHz 50-ohm antenna connected to J1 SMA!
 *   Transmitting into an open port can permanently damage the SX1278 PA.
 * ============================================================================
 */

#include <Arduino.h>
#include <SPI.h>
#include <RadioLib.h>
#include "hardware/watchdog.h"

// Set to 1 ONLY if flashing a standard Raspberry Pi Pico dev board (LED on GP25).
// Leave 0 on the custom SetuCare RP2040-LoRa Dongle v3 (GP25 is NC on v3).
#ifndef BOARD_PICO_DEV_LED
#define BOARD_PICO_DEV_LED 0
#endif

// ---- Exact SetuCare RP2040-LoRa v3 Pinout ----
static constexpr uint8_t PIN_LORA_MISO = 16;
static constexpr uint8_t PIN_LORA_NSS  = 17;
static constexpr uint8_t PIN_LORA_SCK  = 18;
static constexpr uint8_t PIN_LORA_MOSI = 19;
static constexpr uint8_t PIN_LORA_DIO0 = 20;
static constexpr uint8_t PIN_LORA_RST  = 21;
static constexpr uint8_t PIN_LORA_DIO1 = 22;

#if BOARD_PICO_DEV_LED
static constexpr uint8_t PIN_LED = LED_BUILTIN;
#endif

// ---- Shared SetuCare RF Link Parameters (MUST match ANM firmware!) ----
static constexpr float    RF_FREQ_MHZ     = 433.0f;  // India 433 MHz ISM band
static constexpr float    RF_BW_KHZ       = 125.0f;  // 125 kHz bandwidth
static constexpr uint8_t  RF_SF           = 10;      // SF10 long range
static constexpr uint8_t  RF_CR           = 5;       // 4/5 coding rate
static constexpr uint8_t  RF_SYNC_WORD    = 0x42;    // SetuCare private sync word
static constexpr int8_t   RF_TX_POWER_DBM = 17;      // +17 dBm continuous PA_BOOST
static constexpr uint16_t RF_PREAMBLE     = 8;       // 8-symbol preamble
static constexpr uint8_t  RF_CURR_LIM_MA  = 120;     // Protects AP2112K-3.3 LDO

// ---- Framing, Buffers & Timing ----
static constexpr uint32_t SERIAL_BAUD     = 115200;
static constexpr size_t   LORA_CHUNK_SIZE = 200;     // Safely under SX1278 255 B FIFO
static constexpr uint32_t CHUNK_GAP_MS    = 45;      // Receiver IRQ + USB margin
static constexpr uint32_t RX_STALE_MS     = 10000;   // Drop incomplete frames after 10 s
static constexpr size_t   MAX_FRAME_LEN   = 4096;
static constexpr uint32_t WDT_TIMEOUT_MS  = 8000;

// Explicit SPI0 binding
SX1278 radio = new Module(PIN_LORA_NSS, PIN_LORA_DIO0, PIN_LORA_RST, PIN_LORA_DIO1, SPI);

volatile bool g_rxFlag = false;
bool g_loraReady = false;

String g_usbLine;
String g_loraRxBuf;
uint32_t g_lastChunkMs = 0;

// Telemetry counters for {"type":"info"}
uint32_t g_txFrames   = 0;
uint32_t g_txChunks   = 0;
uint32_t g_txErrors   = 0;
uint32_t g_rxFrames   = 0;
uint32_t g_rxChunks   = 0;
uint32_t g_crcErrors  = 0;
uint32_t g_staleDrops = 0;
float    g_lastRssi   = 0.0f;
float    g_lastSnr    = 0.0f;

static void onDio0Rise() {
  g_rxFlag = true;
}

static void ledSet(bool on) {
#if BOARD_PICO_DEV_LED
  digitalWrite(PIN_LED, on ? HIGH : LOW);
#else
  (void)on;
#endif
}

static void emitStatus(const char* type, const char* msg, int code = 0) {
  Serial.print("{\"type\":\"");
  Serial.print(type);
  Serial.print("\",\"role\":\"doctor\",\"lora\":\"");
  Serial.print(g_loraReady ? "ready" : "error");
  if (code != 0) {
    Serial.print("\",\"code\":");
    Serial.print(code);
    Serial.print(",\"message\":\"");
  } else {
    Serial.print("\",\"message\":\"");
  }
  Serial.print(msg);
  Serial.println("\"}");
}

static void emitInfo() {
  Serial.print("{\"type\":\"info\",\"version\":1,\"role\":\"doctor\",");
  Serial.print("\"hw\":\"RP2040-LoRa-v3\",\"lora\":\"");
  Serial.print(g_loraReady ? "ready" : "error");
  Serial.print("\",\"freq_mhz\":");
  Serial.print(RF_FREQ_MHZ, 1);
  Serial.print(",\"sf\":");
  Serial.print(RF_SF);
  Serial.print(",\"bw_khz\":");
  Serial.print(RF_BW_KHZ, 1);
  Serial.print(",\"cr\":");
  Serial.print(RF_CR);
  Serial.print(",\"sync_word\":\"0x");
  Serial.print(RF_SYNC_WORD, HEX);
  Serial.print("\",\"tx_dbm\":");
  Serial.print(RF_TX_POWER_DBM);
  Serial.print(",\"last_rssi\":");
  Serial.print(g_lastRssi, 1);
  Serial.print(",\"last_snr\":");
  Serial.print(g_lastSnr, 1);
  Serial.print(",\"tx_frames\":");
  Serial.print(g_txFrames);
  Serial.print(",\"tx_chunks\":");
  Serial.print(g_txChunks);
  Serial.print(",\"tx_err\":");
  Serial.print(g_txErrors);
  Serial.print(",\"rx_frames\":");
  Serial.print(g_rxFrames);
  Serial.print(",\"rx_chunks\":");
  Serial.print(g_rxChunks);
  Serial.print(",\"crc_err\":");
  Serial.print(g_crcErrors);
  Serial.print(",\"stale_drops\":");
  Serial.print(g_staleDrops);
  Serial.print(",\"uptime_s\":");
  Serial.print(millis() / 1000UL);
  Serial.println("}");
}

static void enterRxMode() {
  if (!g_loraReady) return;
  g_rxFlag = false;
  radio.setPacketReceivedAction(onDio0Rise);
  int st = radio.startReceive();
  if (st != RADIOLIB_ERR_NONE) {
    emitStatus("error", "Failed to enter LoRa RX mode", st);
  }
}

static bool initRadio() {
  radio.clearDio0Action();
  int st = radio.begin(
      RF_FREQ_MHZ,
      RF_BW_KHZ,
      RF_SF,
      RF_CR,
      RF_SYNC_WORD,
      RF_TX_POWER_DBM,
      RF_PREAMBLE);

  if (st != RADIOLIB_ERR_NONE) {
    g_loraReady = false;
    emitStatus("error", "SX1278 init failed. Check 3V3_RF/SPI0 wiring.", st);
    return false;
  }

  radio.setCRC(true);
  radio.setCurrentLimit(RF_CURR_LIM_MA);
  g_loraReady = true;
  enterRxMode();
  return true;
}

static void waitWithWatchdog(uint32_t ms) {
  uint32_t start = millis();
  while (millis() - start < ms) {
    watchdog_update();
    delay(2);
  }
}

static void transmitFrame(String& payload) {
  if (!g_loraReady) {
    g_txErrors++;
    emitStatus("error", "LoRa offline. Frame NOT transmitted.");
    return;
  }

  // Always terminate logical JSON frame with '\n' so receiver reassembles cleanly
  if (!payload.endsWith("\n")) {
    payload += '\n';
  }

  const size_t totalLen = payload.length();
  radio.clearDio0Action();
  ledSet(true);

  bool ok = true;
  for (size_t offset = 0; offset < totalLen; offset += LORA_CHUNK_SIZE) {
    size_t chunkLen = min(LORA_CHUNK_SIZE, totalLen - offset);
    String chunk = payload.substring(offset, offset + chunkLen);

    watchdog_update();
    int st = radio.transmit(chunk);
    watchdog_update();

    if (st != RADIOLIB_ERR_NONE) {
      g_txErrors++;
      emitStatus("error", "LoRa TX chunk failed", st);
      ok = false;
      break;
    }
    g_txChunks++;

    if (offset + LORA_CHUNK_SIZE < totalLen) {
      waitWithWatchdog(CHUNK_GAP_MS);
    }
  }

  if (ok) {
    g_txFrames++;
  }
  ledSet(false);
  enterRxMode();
}

static void handleUsbLine(String& line) {
  line.trim();
  if (line.isEmpty()) return;

  // Local diagnostic commands — intercepted without wasting LoRa airtime
  if (line.indexOf("\"type\":\"ping\"") >= 0 || line.indexOf("\"type\": \"ping\"") >= 0) {
    Serial.print("{\"type\":\"pong\",\"version\":1,\"role\":\"doctor\",\"hw\":\"RP2040-LoRa-v3\",\"lora\":\"");
    Serial.print(g_loraReady ? "ready" : "error");
    Serial.print("\",\"freq_mhz\":");
    Serial.print(RF_FREQ_MHZ, 1);
    Serial.print(",\"sf\":");
    Serial.print(RF_SF);
    Serial.print(",\"uptime_s\":");
    Serial.print(millis() / 1000UL);
    Serial.println("}");
    return;
  }

  if (line.indexOf("\"type\":\"info\"") >= 0 || line.indexOf("\"type\": \"info\"") >= 0) {
    emitInfo();
    return;
  }

  if (line.indexOf("\"type\":\"reset_radio\"") >= 0 || line.indexOf("\"type\": \"reset_radio\"") >= 0) {
    g_loraRxBuf = "";
    if (initRadio()) {
      emitStatus("status", "SX1278 reset OK");
    }
    return;
  }

  if (line.indexOf("\"type\":\"status\"") >= 0 && line.indexOf("test") >= 0) {
    Serial.println(line);
    return;
  }

  // Forward Doctor JSON frame (ack / response / error / encrypted secure_payload) over LoRa
  transmitFrame(line);
}

static void handleRadioRx() {
  if (!g_loraReady || !g_rxFlag) return;
  g_rxFlag = false;

  String chunk;
  int st = radio.readData(chunk);

  if (st == RADIOLIB_ERR_NONE) {
    ledSet(true);
    g_rxChunks++;
    g_lastRssi = radio.getRSSI();
    g_lastSnr  = radio.getSNR();
    g_lastChunkMs = millis();

    if (g_loraRxBuf.length() + chunk.length() >= MAX_FRAME_LEN) {
      g_loraRxBuf = "";
      emitStatus("error", "LoRa RX buffer overflow — partial frame dropped");
    } else {
      g_loraRxBuf += chunk;
      int nlIdx;
      while ((nlIdx = g_loraRxBuf.indexOf('\n')) >= 0) {
        String frame = g_loraRxBuf.substring(0, nlIdx);
        g_loraRxBuf.remove(0, nlIdx + 1);
        frame.trim();
        if (!frame.isEmpty()) {
          g_rxFrames++;
          Serial.println(frame);
        }
      }
    }
    ledSet(false);
  } else if (st == RADIOLIB_ERR_CRC_MISMATCH) {
    g_crcErrors++;
    emitStatus("error", "LoRa CRC mismatch — chunk discarded", st);
  } else {
    emitStatus("error", "LoRa RX read error", st);
  }

  enterRxMode();
}

void setup() {
#if BOARD_PICO_DEV_LED
  pinMode(PIN_LED, OUTPUT);
  ledSet(false);
#endif

  g_usbLine.reserve(MAX_FRAME_LEN);
  g_loraRxBuf.reserve(MAX_FRAME_LEN);

  Serial.begin(SERIAL_BAUD);
  uint32_t waitStart = millis();
  while (!Serial && (millis() - waitStart < 3000)) {
    delay(10);
  }

  // Configure RP2040 SPI0 pins explicitly BEFORE SPI.begin()
  SPI.setRX(PIN_LORA_MISO);
  SPI.setCS(PIN_LORA_NSS);
  SPI.setSCK(PIN_LORA_SCK);
  SPI.setTX(PIN_LORA_MOSI);
  SPI.begin();

  if (initRadio()) {
    emitStatus("status", "SetuCare Doctor RP2040-LoRa v3 ready (433 MHz SF10 BW125 SW=0x42)");
  }

  watchdog_enable(WDT_TIMEOUT_MS, true);
}

void loop() {
  watchdog_update();

  // 1) USB-CDC -> LoRa TX (Doctor Station replies & ACKs)
  while (Serial.available() > 0) {
    char c = static_cast<char>(Serial.read());
    if (c == '\n') {
      handleUsbLine(g_usbLine);
      g_usbLine = "";
    } else if (c != '\r') {
      if (g_usbLine.length() < MAX_FRAME_LEN) {
        g_usbLine += c;
      } else {
        g_usbLine = "";
        emitStatus("error", "USB RX buffer overflow — line dropped");
      }
    }
  }

  // 2) LoRa RX (IRQ-driven via DIO0) -> Reassemble until '\n' -> USB-CDC
  handleRadioRx();

  // 3) Stale partial-frame cleanup (prevents gluing corrupt old chunks to a new case)
  if (!g_loraRxBuf.isEmpty() && (millis() - g_lastChunkMs > RX_STALE_MS)) {
    g_loraRxBuf = "";
    g_staleDrops++;
    emitStatus("error", "Incomplete LoRa frame timed out and cleared");
  }
}
