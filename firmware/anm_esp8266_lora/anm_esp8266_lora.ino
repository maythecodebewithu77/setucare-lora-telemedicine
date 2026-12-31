/*
 * ============================================================================
 * SetuCare ANM Field Node — ESP8266 (NodeMCU / Wemos D1 Mini) + SX1278 Firmware
 * ============================================================================
 * Hardware target:
 *   - ESP8266 (NodeMCU v2/v3 or Wemos D1 Mini) via USB-OTG to ANM tablet
 *   - Ai-Thinker Ra-01 / Ra-02 (Semtech SX1278, 433 MHz, 3.3 V logic ONLY!)
 *
 * Compatible web app:
 *   - apps/anm-assistant/ANM_Encrypted.html  (Web Serial, 115200 8N1, JSON/LF)
 *   - apps/anm-assistant/index.html          (plain JSON test mode)
 *   - Fully interoperable with doctor_rp2040_lora (RP2040 Dongle v3).
 *
 * Open-source stack:
 *   - RadioLib (MIT)  https://github.com/jgromes/RadioLib
 *   - ESP8266 Arduino Core (LGPL)
 *
 * BOOT-SAFE ESP8266 <-> Ra-01 / Ra-02 (SX1278) WIRING:
 *   VCC     -> 3.3V (dedicated >= 300 mA LDO recommended; NEVER 5 V!)
 *   GND     -> GND
 *   SCK     -> GPIO14 (D5)  <-> Ra-01/02 SCK
 *   MISO    -> GPIO12 (D6)  <-> Ra-01/02 MISO
 *   MOSI    -> GPIO13 (D7)  <-> Ra-01/02 MOSI
 *   NSS/CS  -> GPIO15 (D8)  <-> Ra-01/02 NSS  (keep 10k pull-down to GND for boot)
 *   RST     -> GPIO16 (D0)  <-> Ra-01/02 RESET
 *   DIO0    -> GPIO5  (D1)  <-> Ra-01/02 DIO0 (TxDone / RxDone IRQ)
 *   DIO1    -> GPIO4  (D2)  <-> Ra-01/02 DIO1 (RxTimeout)
 *
 * Notes:
 *   - GPIO0, GPIO2, TX/RX remain completely free for clean flashing & USB serial.
 *   - Uses ICACHE_RAM_ATTR on the DIO0 ISR (required on ESP8266 to avoid crashes).
 *   - Keeps Wi-Fi OFF to cut current draw and prevent RF/supply noise on 3.3 V.
 *
 * SAFETY WARNING:
 *   NEVER power or transmit without a tuned 433 MHz 50-ohm antenna attached!
 * ============================================================================
 */

#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <SPI.h>
#include <RadioLib.h>

// ---- Boot-Safe ESP8266 Pin Definitions (NodeMCU / D1 Mini) ----
static constexpr uint8_t PIN_LORA_SCK  = 14;  // D5 (HSPI CLK)
static constexpr uint8_t PIN_LORA_MISO = 12;  // D6 (HSPI MISO)
static constexpr uint8_t PIN_LORA_MOSI = 13;  // D7 (HSPI MOSI)
static constexpr uint8_t PIN_LORA_NSS  = 15;  // D8 (CS — pulled LOW on NodeMCU)
static constexpr uint8_t PIN_LORA_RST  = 16;  // D0 (RESET)
static constexpr uint8_t PIN_LORA_DIO0 = 5;   // D1 (IRQ)
static constexpr uint8_t PIN_LORA_DIO1 = 4;   // D2 (RxTimeout)

// ---- Shared SetuCare RF Link Parameters (MUST match Doctor RP2040 firmware!) ----
static constexpr float    RF_FREQ_MHZ     = 433.0f;  // India 433 MHz ISM band
static constexpr float    RF_BW_KHZ       = 125.0f;  // 125 kHz bandwidth
static constexpr uint8_t  RF_SF           = 10;      // SF10 long range
static constexpr uint8_t  RF_CR           = 5;       // 4/5 coding rate
static constexpr uint8_t  RF_SYNC_WORD    = 0x42;    // SetuCare private sync word
static constexpr int8_t   RF_TX_POWER_DBM = 17;      // +17 dBm continuous PA_BOOST
static constexpr uint16_t RF_PREAMBLE     = 8;       // 8-symbol preamble
static constexpr uint8_t  RF_CURR_LIM_MA  = 120;     // Protects 3.3 V LDO

// ---- Framing, Buffers & Timing ----
static constexpr uint32_t SERIAL_BAUD     = 115200;
static constexpr size_t   LORA_CHUNK_SIZE = 200;     // Safely under SX1278 255 B FIFO
static constexpr uint32_t CHUNK_GAP_MS    = 45;      // Matches Doctor RP2040 timing
static constexpr uint32_t RX_STALE_MS     = 10000;   // Drop incomplete frames after 10 s
static constexpr size_t   MAX_FRAME_LEN   = 4096;

SX1278 radio = new Module(PIN_LORA_NSS, PIN_LORA_DIO0, PIN_LORA_RST, PIN_LORA_DIO1);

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

static void ICACHE_RAM_ATTR onDio0Rise() {
  g_rxFlag = true;
}

static void emitStatus(const char* type, const char* msg, int code = 0) {
  Serial.print("{\"type\":\"");
  Serial.print(type);
  Serial.print("\",\"role\":\"anm\",\"lora\":\"");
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
  Serial.print("{\"type\":\"info\",\"version\":1,\"role\":\"anm\",");
  Serial.print("\"hw\":\"ESP8266-SX1278\",\"lora\":\"");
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
  Serial.print(",\"free_heap\":");
  Serial.print(ESP.getFreeHeap());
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
    emitStatus("error", "SX1278 init failed. Check 3.3V/SPI wiring (D5-D8, D0-D2).", st);
    return false;
  }

  radio.setCRC(true);
  radio.setCurrentLimit(RF_CURR_LIM_MA);
  g_loraReady = true;
  enterRxMode();
  return true;
}

static void waitSafe(uint32_t ms) {
  uint32_t start = millis();
  while (millis() - start < ms) {
    ESP.wdtFeed();
    yield();
    delay(2);
  }
}

static void transmitFrame(String& payload) {
  if (!g_loraReady) {
    g_txErrors++;
    emitStatus("error", "LoRa offline. Frame NOT transmitted.");
    return;
  }

  if (!payload.endsWith("\n")) {
    payload += '\n';
  }

  const size_t totalLen = payload.length();
  radio.clearDio0Action();

  bool ok = true;
  for (size_t offset = 0; offset < totalLen; offset += LORA_CHUNK_SIZE) {
    size_t chunkLen = min(LORA_CHUNK_SIZE, totalLen - offset);
    String chunk = payload.substring(offset, offset + chunkLen);

    ESP.wdtFeed();
    yield();
    int st = radio.transmit(chunk);
    ESP.wdtFeed();
    yield();

    if (st != RADIOLIB_ERR_NONE) {
      g_txErrors++;
      emitStatus("error", "LoRa TX chunk failed", st);
      ok = false;
      break;
    }
    g_txChunks++;

    if (offset + LORA_CHUNK_SIZE < totalLen) {
      waitSafe(CHUNK_GAP_MS);
    }
  }

  if (ok) {
    g_txFrames++;
  }
  enterRxMode();
}

static void handleUsbLine(String& line) {
  line.trim();
  if (line.isEmpty()) return;

  if (line.indexOf("\"type\":\"ping\"") >= 0 || line.indexOf("\"type\": \"ping\"") >= 0) {
    Serial.print("{\"type\":\"pong\",\"version\":1,\"role\":\"anm\",\"hw\":\"ESP8266-SX1278\",\"lora\":\"");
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

  // Forward ANM JSON frame (consultation / response_ack / secure_payload) over LoRa
  transmitFrame(line);
}

static void handleRadioRx() {
  if (!g_loraReady || !g_rxFlag) return;
  g_rxFlag = false;

  String chunk;
  int st = radio.readData(chunk);

  if (st == RADIOLIB_ERR_NONE) {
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
  } else if (st == RADIOLIB_ERR_CRC_MISMATCH) {
    g_crcErrors++;
    emitStatus("error", "LoRa CRC mismatch — chunk discarded", st);
  } else {
    emitStatus("error", "LoRa RX read error", st);
  }

  enterRxMode();
}

void setup() {
  // Disable Wi-Fi RF to save battery & eliminate 3.3 V rail spikes during LoRa TX
  WiFi.mode(WIFI_OFF);
  WiFi.forceSleepBegin();
  delay(1);

  g_usbLine.reserve(MAX_FRAME_LEN);
  g_loraRxBuf.reserve(MAX_FRAME_LEN);

  Serial.begin(SERIAL_BAUD);
  delay(150);

  // Explicit ESP8266 HSPI pins (NodeMCU/D1 Mini default D5/D6/D7 + D8 CS)
  pinMode(PIN_LORA_NSS, OUTPUT);
  digitalWrite(PIN_LORA_NSS, HIGH);
  SPI.begin();

  if (initRadio()) {
    emitStatus("status", "SetuCare ANM ESP8266-SX1278 ready (433 MHz SF10 BW125 SW=0x42)");
  }
}

void loop() {
  ESP.wdtFeed();
  yield();

  // 1) USB Serial -> LoRa TX (ANM consultations & response_ack)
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

  // 2) LoRa RX (IRQ-driven via DIO0) -> Reassemble until '\n' -> USB Serial
  handleRadioRx();

  // 3) Clear incomplete frames after 10 s so bad packets never corrupt new Rx replies
  if (!g_loraRxBuf.isEmpty() && (millis() - g_lastChunkMs > RX_STALE_MS)) {
    g_loraRxBuf = "";
    g_staleDrops++;
    emitStatus("error", "Incomplete LoRa frame timed out and cleared");
  }
}
