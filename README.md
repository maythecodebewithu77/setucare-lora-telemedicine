# SetuCare — Offline Rural Telemedicine over 433 MHz LoRa

**Zero-Internet · Zero-Cloud · End-to-End AES-256-GCM Encrypted Telemedicine System**

SetuCare bridges rural **Auxiliary Nurse Midwives (ANMs)** at remote sub-centres and **Doctors** at district hospitals over a **433 MHz LoRa (`SX1278`)** point-to-point radio link — with **no cellular signal, no Wi-Fi, no internet, and no cloud/AWS backend required**.

> **Hackathon Submission Edition (Standalone LoRa + Web Serial):** This repository contains strictly the **offline LoRa + USB-Serial** version of SetuCare — **zero AWS, cloud, or external server dependencies**. All patient records stay inside local browser storage, and all radio frames are encrypted directly in the browser with **AES-256-GCM** before leaving the USB cable.

---

## Table of Contents
1. [Problem & Solution Overview](#problem--solution-overview)
2. [System Architecture](#system-architecture)
3. [Hardware Prototypes & Custom PCB (Rev v3)](#hardware-prototypes--custom-pcb-rev-v3)
4. [ANM Field Assistant — Detailed Features & Screenshots](#anm-field-assistant--detailed-features--screenshots)
5. [Doctor Station — Detailed Features & Screenshots](#doctor-station--detailed-features--screenshots)
6. [How to Use & Navigate Both Apps (Step-by-Step)](#how-to-use--navigate-both-apps-step-by-step)
7. [Technical Deep Dive (RF, Framing, Security & Firmware)](#technical-deep-dive)
8. [Bill of Materials & Pinouts](#bill-of-materials--pinouts)
9. [Firmware Flashing & Local Diagnostics](#firmware-flashing--local-diagnostics)
10. [Repository Structure](#repository-structure)
11. [Hackathon Demo Checklist & Verification Status](#hackathon-demo-checklist--verification-status)
12. [License & Attributions](#license--attributions)

---

## Problem & Solution Overview

Rural hill and forest sub-centres frequently lose 4G/5G connectivity during emergencies, leaving ANMs unable to consult hospital physicians when a patient presents with severe fever, low SpO₂, hypertension, or breathing distress.

**SetuCare solves this with:**
- **Dedicated Sub-GHz LoRa Hardware:** Low-cost `SX1278` (`Ra-01` / `Ra-02`) 433 MHz modules paired with **RP2040 / Raspberry Pi Pico** (Doctor Station) and **ESP8266** (or optional **ESP32**) (ANM Field Node), plus a custom compact 4-layer USB-C RP2040-LoRa dongle PCB (`28 × 58 mm`).
- **Zero-Install Web Serial Apps:** Two standalone HTML applications (`ANM_Encrypted.html` and `Doctor_Encrypted.html`) run directly in Chrome/Edge via the **Web Serial API** — no servers, no app store installs, no internet required.
- **Clinical-Style Triage & Workflow:** Structured 6-step ANM consultation wizard with automatic vital-sign validation, rule-based Priority Assistant (`Emergency` / `Priority` / `Routine`), masked ABHA ID workflow, and a matching Doctor triage queue with draft saving, orders, and acknowledgement tracking.
- **End-to-End Browser Encryption:** Frames are wrapped in **AES-256-GCM** inside the browser before crossing USB or LoRa RF, so any eavesdropping radio sees only opaque Base64 ciphertext.

---

## System Architecture

```text
┌────────────────────────────────────────────────────────────────────────────┐
│  RURAL SUB-CENTRE (NO INTERNET)                                            │
│  [ANM Tablet / Laptop]                                                     │
│     apps/anm-assistant/ANM_Encrypted.html (AES-256-GCM + Web Serial)       │
│            │  USB-OTG / Serial (115200 8N1, newline-delimited JSON)        │
│            ▼                                                               │
│  [ANM Field Node: ESP8266 (NodeMCU/D1 Mini) or ESP32 + Ra-01/Ra-02]        │
│     firmware/anm_esp8266_lora  (or firmware/anm_esp32_lora)                │
│     Wi-Fi OFF · 200 B chunking · 45 ms gap · HW CRC ON                     │
└───────────────────────────────┬────────────────────────────────────────────┘
                                │
             433.0 MHz LoRa RF  │  SF10 · BW 125 kHz · CR 4/5
             Sync Word 0x42     │  +17 dBm PA_BOOST · Encrypted JSON chunks
                                ▼
┌────────────────────────────────────────────────────────────────────────────┐
│  DISTRICT HOSPITAL (OFFLINE WORKSTATION)                                   │
│  [Doctor Dongle: SetuCare RP2040-LoRa v3 PCB or Pico + Ra-02]              │
│     firmware/doctor_rp2040_lora  (USB-CDC + SPI0 + IRQ DIO0)               │
│            │  USB-C Male Plug (direct plug-in, 115200 8N1, LF JSON)        │
│            ▼                                                               │
│  [Doctor Laptop / Workstation]                                             │
│     apps/doctor-station/Doctor_Encrypted.html (AES-256-GCM + Web Serial)   │
└────────────────────────────────────────────────────────────────────────────┘
```

For a complete navigation walkthrough and judge demo script, see [docs/USER_GUIDE.md](docs/USER_GUIDE.md).

---

## Hardware Prototypes & Custom PCB (Rev v3)

### Working Bench Prototypes (Breadboard / Perfboard)

| Doctor Station LoRa Module (`Raspberry Pi Pico` + `Ra-02` + 433 MHz Whip Antenna) | ANM Field Node LoRa Module (`ESP8266 NodeMCU` + `Ra-02` + 433 MHz Whip Antenna) |
| :---: | :---: |
| ![Doctor RP2040 Pico + Ra-02 Prototype](docs/images/prototype_doctor_pico_ra02.jpg) | ![ANM ESP8266 NodeMCU + Ra-02 Prototype](docs/images/prototype_anm_esp8266_ra02.jpg) |
| Breadboard prototype pairing a USB-C RP2040 Pico with an Ai-Thinker `Ra-02` (`SX1278`, 433 MHz) and external antenna via IPEX pigtail. | Perfboard prototype pairing an `ESP8266 NodeMCU` with an Ai-Thinker `Ra-02` (`SX1278`, 433 MHz) and external antenna via IPEX pigtail. |

### Custom Production PCB — SetuCare RP2040-LoRa Dongle (`v3`, 28 × 58 mm, 4-Layer)

Compact direct-plug **male USB-C** dongle combining the **RP2040** MCU, **16 MB QSPI Flash**, **AP2112K-3.3** LDO, **USBLC6-2SC6** ESD protection, **Ai-Thinker Ra-01 (SX1278)** 433 MHz transceiver, ferrite-isolated `+3V3_RF` supply, and an edge-mount **50 Ω SMA** screw-type antenna connector (`J1`).

| PCB Top View (`v3` Routed) | PCB Bottom View (`v3` Routed) | 3D Isometric Render (`v3`) |
| :---: | :---: | :---: |
| ![PCB v3 Top](docs/images/dongle_v3_top.png) | ![PCB v3 Bottom](docs/images/dongle_v3_bottom.png) | ![PCB v3 Isometric](docs/images/dongle_v3_iso.png) |

- **Schematic (`A4` Landscape):** [View PDF](docs/images/schematic_a4.pdf) · [Vector SVG](hardware/exports/schematic_a4.svg)
- **Canonical KiCad Files:** [PCB (`v3`)](hardware/setucare_rp2040_dongle_routed_v3.kicad_pcb) · [Schematic (`A4`)](hardware/setucare_rp2040_dongle_a4.kicad_sch) · [Project File](hardware/setucare_rp2040_dongle_routed_v3.kicad_pro) · [Gerbers](hardware/exports/gerbers/) · [3D STEP](hardware/exports/setucare_rp2040_dongle_routed_v3.step)
- **3D Model Note:** `hardware/3dmodels/lora-ra-02-ai-thinker.STEP` is visually scaled to fit the bare `Ai-Thinker Ra-01` (`16 × 17 mm`, `2.0 mm` pitch) SMD footprint.

> **RF & Power Safety:** Always connect a tuned **433 MHz 50 Ω antenna** to `J1` (SMA) / IPEX **before powering on or transmitting**. Power `Ra-01`/`Ra-02` strictly at **3.3 V** (≥ 300 mA peak; never 5 V). Leave π-match shunts `C15` and `C21` **DNP** (unpopulated) and populate `R8 = 0 Ω` unless tuning a custom antenna network.

---

## ANM Field Assistant — Detailed Features & Screenshots

App files: **`apps/anm-assistant/ANM_Encrypted.html`** (encrypted, recommended) and **`apps/anm-assistant/index.html`** (plain JSON bench test).

### Key Features
1. **Home Dashboard**
   - Personalized greeting with health worker profile (name, sub-centre, district), live clock, notification badge, and LoRa/USB connection pill.
   - Prominent **Start a new consultation** (`+ New patient`) hero button.
   - Live triage summary cards counting **Emergency**, **Priority**, and **Routine** cases waiting for doctor review.
   - **Recent consultations** feed showing Patient ID, timestamp, priority badge, and status (`Doctor reviewing`, `Waiting for doctor`, `Doctor responded`, `Completed`).
2. **6-Step Guided Consultation Wizard (`New Patient`)**
   - **Step 1 — Patient Info & ABHA ID Linking:** Optional masked ABHA/UHI lookup card (`Fetch records`, `Link ABHA`, `Skip` if no ABHA ID, manual fallback), auto-generated Consultation ID, age, sex pill-radios, weight (kg), and optional local name/identifier.
   - **Step 2 — Vital Signs with Real-Time Validation:** Large touch-friendly inputs for **Body Temperature (°C)**, **Blood Pressure (Sys/Dia mmHg)**, **Heart Rate (BPM)**, **SpO₂ (%)**, **Blood Glucose (mg/dL)** with `Fasting` / `Random` / `Post-meal` context, **Respiratory Rate (breaths/min)**, and optional **Height (cm)**. Out-of-range values trigger inline amber/red verification alerts immediately (`✓ Reading recorded` vs `⚠ Please verify this reading`).
   - **Step 3 — Categorized Symptoms:** Instant search filter plus color-coded toggle chips grouped into 5 clinical categories (**General**, **Respiratory**, **Gastrointestinal**, **Neurological**, **Other**), optional per-symptom severity tagging, and free-text `Other symptom`.
   - **Step 4 — Health Records & Observations:** Quick medical history chips (`Diabetes`, `Hypertension`, `Heart condition`, `Asthma`, `Kidney condition`, `Pregnancy`, `Previous major illness`, `Current medication`, `No known history`), additional clinical observations textarea, and a voice-input button (`Add by voice`).
   - **Step 5 — Rule-Based Priority Assistant:** Automatically analyzes entered vitals, symptoms, and pregnancy history to recommend **Emergency**, **Priority**, or **Routine**, listing every human-readable reason. ANMs can **Confirm & continue** or **Change priority** (override modal requires optional clinical justification). *(Demo decision-support aid — not a diagnostic tool.)*
   - **Step 6 — Review & Encrypted Transmission:** Full structured summary with one-tap `Edit` jumps, real-time sending progress screen (`Encrypting → Transmitting → Waiting for ACK → Delivered`), automatic retry/offline fallback (`Saved on this tablet`), and clear `(Demo)` badges when hardware is disconnected.
3. **Patients Directory (`Patients`)**
   - Searchable list of all patient visits by Patient ID, displaying demographics, ABHA-linked tag, last visit timestamp, and latest priority badge.
   - Clicking any row opens **Patient Detail** with longitudinal history and latest vitals.
4. **Messages & Doctor Responses (`Messages`)**
   - Grouped inbox separating **Urgent cases**, **Priority cases**, and **Routine** cases with unread badge count on the sidebar.
   - **Doctor Response View** shows clinical assessment, prescribed orders/recommendations with interactive **medicine given / pending checklist**, follow-up advice, and safety warnings.
5. **Settings & Hardware Console (`Settings`)**
   - **End-to-End AES-256-GCM Encryption** card to configure the shared passphrase (default: `SetuCareSecure2026`).
   - Health worker profile card.
   - **Web Serial USB Connection** (`Connect ESP32` / `Disconnect`, `Test connection` ping, `Send test JSON`).
   - **Simulate Connection** toggle (`Connected` / `Weak connection` / `No connection`) for offline demos with no hardware attached.
   - **Enhanced Serial Debug Monitor** HUD (`TX`/`RX`/`ERR`/`SYS` color-coded log up to 500 entries, pretty JSON viewer, quick `Ping`/`Test`/`Clear`/`Connect` toolbar, raw JSON injector).
   - **Multi-language selector** UI pills: English, தமிழ் (Tamil), हिन्दी (Hindi), മലയാളം (Malayalam), ಕನ್ನಡ (Kannada), తెలుగు (Telugu).
   - Mobile-responsive bottom navigation bar for tablets and phones.

### ANM Interface Screenshots

| Home Dashboard | Step 1 — Patient & ABHA |
| :---: | :---: |
| ![ANM Home](docs/images/screenshots/anm_01_home.png) | ![ANM Patient Wizard](docs/images/screenshots/anm_02_wizard_patient.png) |

| Step 2 — Vitals Validation | Step 3 — Categorized Symptoms |
| :---: | :---: |
| ![ANM Vitals](docs/images/screenshots/anm_03_wizard_vitals.png) | ![ANM Symptoms](docs/images/screenshots/anm_04_wizard_symptoms.png) |

| Step 5 — Priority Assistant | Patients Directory |
| :---: | :---: |
| ![ANM Priority Assistant](docs/images/screenshots/anm_05_wizard_priority.png) | ![ANM Patients](docs/images/screenshots/anm_06_patients.png) |

| Messages Inbox | Settings (AES-256-GCM & Hardware) |
| :---: | :---: |
| ![ANM Messages](docs/images/screenshots/anm_07_messages.png) | ![ANM Settings](docs/images/screenshots/anm_08_settings.png) |

---

## Doctor Station — Detailed Features & Screenshots

App files: **`apps/doctor-station/Doctor_Encrypted.html`** (encrypted, recommended) and **`apps/doctor-station/index.html`** (plain JSON bench test).

### Key Features
1. **Triage Dashboard (`Dashboard`)**
   - Displays physician identity & hospital header, live clock, **separate USB Gateway and LoRa RF Link status pills** (intentionally never fakes RF link state just because USB is plugged in), and unread notification bell.
   - Four top KPI cards: **Waiting for Review**, **Emergency**, **Priority**, and **Routine**.
   - **Recent consultations** list with `NEW` flags, masked age/sex, priority badges, and clinical workflow state (`Waiting for review`, `In review`, `Responded`, `Completed`).
2. **Workflow Queues (`Incoming`, `In review`, `Responded`, `Completed`)**
   - Dedicated sidebar queues separating every stage of the clinical lifecycle so urgent cases never get buried.
   - Unread counter badge on `Incoming`; search and filter controls inside queue views.
3. **Consultation Detail & Doctor Response Panel**
   - Full patient summary banner with Consultation ID, received timestamp, priority badge, and **`DEMO`** marker if synthetic.
   - **Priority Breakdown Card** listing every trigger reason reported by the ANM station.
   - **Patient Demographics Card** including masked **ABHA ID Linked** indicator (`•••• •••• XXXX`).
   - **Vital Signs, Reported Symptoms, Medical History & Clinical Handover Notes** cards.
   - **Side-by-side Doctor Response & Orders Panel:** structured inputs for **Clinical Assessment**, **Recommendations & Treatment Orders** (one per line), **Follow-up Instructions**, **Internal Doctor Notes**, priority re-assessment, **`Save Draft`**, **`Send Response` / `Resend Response`** (queues locally if gateway disconnected), and **`Mark Completed`**.
4. **Communication & Outbox (`Communication`)**
   - **USB Gateway Connection** panel (`Connect` / `Disconnect`, `Test Link` ping, `Show Debug Console` button, explicit `115200 baud · 8N1 · schema v1` note).
   - **Transparent LoRa Link Telemetry** explanation (`unknown` until verifiable telemetry arrives).
   - **Outbox — Responses Awaiting Transmission** showing pending/failed doctor responses with a one-click **`Transmit All Pending Responses`** batch action upon reconnect.
5. **Settings & Workstation Controls (`Settings`)**
   - **End-to-End AES-256-GCM Encryption** card (must match ANM passphrase; default `SetuCareSecure2026`).
   - **Doctor Profile & Station Identity** (editable Physician Full Name & Hospital Name packaged with every outgoing response).
   - **Clinical Demonstration Mode** (`Enable/Disable Demo Mode`, `Inject Demo Patient`, `Purge Demo Records`) — safely tags synthetic patients so they never transmit over LoRa or mix with real cases.
   - **Local Encrypted Storage** counter and `Purge All Local Records` reset action.
   - **Serial Telemetry HUD** showing connection state, LoRa state, last packet type, ACK/response statuses, retry counter, in-flight queue, and raw RX/TX JSON frames.

### Doctor Station Screenshots

| Dashboard | Incoming Queue |
| :---: | :---: |
| ![Doctor Dashboard](docs/images/screenshots/doctor_01_dashboard.png) | ![Doctor Incoming](docs/images/screenshots/doctor_02_incoming.png) |

| Consultation Detail & Orders | Communication & Outbox |
| :---: | :---: |
| ![Doctor Detail](docs/images/screenshots/doctor_03_detail.png) | ![Doctor Communication](docs/images/screenshots/doctor_04_communication.png) |

| Settings (AES-256-GCM & Demo Controls) |
| :---: |
| ![Doctor Settings](docs/images/screenshots/doctor_05_settings.png) |

---

## How to Use & Navigate Both Apps (Step-by-Step)

### Prerequisites
- A Chromium-based desktop/tablet browser (**Google Chrome**, **Microsoft Edge**, or **Brave**) for **Web Serial API** support. *(Firefox and Safari do not support Web Serial.)*
- Two programmed LoRa nodes with **433 MHz antennas attached** (e.g., Doctor RP2040/Pico + ANM ESP8266/ESP32).

### Quick Start (Live Hardware Mode)
1. **Open the apps** directly from disk (no web server needed):
   - ANM side: `apps/anm-assistant/ANM_Encrypted.html`
   - Doctor side: `apps/doctor-station/Doctor_Encrypted.html`
2. **Verify the Encryption Passphrase:**
   - Go to **Settings** on **both** apps.
   - Confirm **Shared Encryption Password** matches identically (default prototype key: `SetuCareSecure2026`).
3. **Connect USB Serial Hardware:**
   - **ANM App:** Open **Settings → ESP32 connection → Connect ESP32** → select the ESP8266/ESP32 COM port → click **Test connection** to verify `{"type":"pong"}`.
   - **Doctor App:** Open **Communication → Connect ESP32** → select the RP2040/Pico COM port → click **Test ESP32 Link**.
4. **Send a Consultation (ANM Side):**
   - Click **New Patient** (sidebar or Home hero card).
   - Complete **Step 1 (Patient)** → **Step 2 (Vitals)** → **Step 3 (Symptoms)** → **Step 4 (Health Records)** → **Step 5 (Priority Assistant)** → **Step 6 (Review)**.
   - Click **Send consultation**. The browser encrypts the JSON with AES-256-GCM, streams it over USB at `115200 8N1`, and waits for the Doctor Station's LoRa `ack`.
5. **Review & Respond (Doctor Side):**
   - Watch **Incoming** update with the new case and unread badge.
   - Click the consultation row to open **Consultation Detail**.
   - Click **Start review**, enter **Clinical Assessment**, **Recommendations & Treatment Orders** (one per line), and **Follow-up Instructions**.
   - Click **Send Response** (or **Save Draft** to finish later).
6. **Receive Orders (ANM Side):**
   - Open **Messages** → click the case marked **`Doctor responded`** → view orders and check off medicines as administered.

### Demo Mode (No Hardware Required)
- **ANM App:** Go to **Settings → Simulate connection** and choose `Connected`, `Weak connection`, or `No connection` to demo delivery, retries, and offline queuing.
- **Doctor App:** Go to **Settings → Clinical Demonstration Mode → Enable Demo Mode**, then click **Inject Demo Patient** to test triage queues and the response editor without touching live LoRa hardware.

---

## Technical Deep Dive

### 1. Shared LoRa RF Link Parameters (All 3 Firmware Targets)
| Parameter | Value | Engineering Rationale |
| :--- | :--- | :--- |
| Frequency | `433.0 MHz` | India 433 MHz ISM band (license-exempt low-power) |
| Modulation | LoRa (`SX1278` via `RadioLib 7.x`) | High link budget & interference immunity |
| Bandwidth | `125.0 kHz` | Balanced sensitivity vs airtime |
| Spreading Factor | `SF10` | Strong NLOS / hilly terrain penetration |
| Coding Rate | `4/5` | Forward error correction against bit errors |
| Sync Word | `0x42` | Private SetuCare network isolation (ignores public `0x12`/`0x34`) |
| TX Power | `+17 dBm` (`PA_BOOST`) | Continuous rated output; `120 mA` current limit protects 3.3 V LDO |
| Preamble | `8 symbols` | Standard reliable lock time |
| Hardware CRC | `ON` | Corrupt chunks dropped before USB forwarding |
| Chunking | `200 B` max, `45 ms` gap | Fits safely below SX1278 `255 B` hardware FIFO |
| Reassembly | `4096 B` RX buffer, `10 s` timeout | Prevents partial corrupt frames from sticking across cases |
| USB Interface | `115200 8N1`, LF-delimited JSON | Native Web Serial API compatible |

### 2. Application-Layer Encryption Envelope (`AES-256-GCM`)
Before writing to Web Serial, both `ANM_Encrypted.html` and `Doctor_Encrypted.html` encrypt the entire logical JSON payload using the Web Crypto API (`crypto.subtle`):

```json
{
  "type": "secure_payload",
  "iv": "<base64-encoded 12-byte random IV>",
  "data": "<base64-encoded AES-256-GCM ciphertext + 128-bit auth tag>"
}
```

- **Inner message types:** `consultation`, `ack`, `response`, `response_ack`, `error`, `ping`/`pong`, `status`.
- **Integrity:** AES-GCM verifies the 128-bit authentication tag on decryption — modified or mismatched-key frames fail closed.
- **Fresh IV per frame:** Every transmission generates a new random 12-byte IV via `crypto.getRandomValues`.

> **Security Disclosure (Prototype → Production Roadmap):** The current browser prototype derives the 256-bit AES-GCM key using `SHA-256(passphrase)`. Before deploying with real patient records in production, upgrade key derivation to salted **PBKDF2** (≥ 100,000 iterations) or per-station **pre-shared random keys / HKDF** with nonce/replay tracking and key rotation.

### 3. Custom PCB Design Highlights (`setucare_rp2040_dongle_routed_v3.kicad_pcb`)
- **4-Layer Stackup** (`28 × 58 mm`) with continuous ground return plane and zero curved/90° traces (`0` `PCB_ARC`).
- **Power Integrity:** Separate `+3V3` (RP2040 + Flash) and `+3V3_RF` (Ra-01) isolated by ferrite bead `FB1` (`BLM18PG601SN1D`, `600 Ω @ 100 MHz`) with dedicated `10 µF` + `100 nF` + `100 pF C0G` RF bypass capacitors.
- **Tight Decoupling Placement (`v3` vs `v2`):** Reduced via count from `157` → **`113` (−28%)**, hugging decoupling caps directly against IC pins (`C13`/`C14` placed on `B.Cu` directly under `U3` IOVDD pins `0.60–0.97 mm`; `C19`/`C20` `2.34 mm` from `U4.3`; `C3` `2.46 mm` from `U1.1`).
- **USB & ESD:** Edge-mounted **Molex `105444-0001` male USB-C plug** with `R2 = 5.1 kΩ` Rd pull-down on `CC1 (A5)`, `USBLC6-2SC6` TVS protection (`U5`), and `27 Ω 1%` series termination resistors (`R6`/`R7`).
- **ERC (`erc_a4.json`):** `0` errors (`2` expected `footprint_link_issues` warnings when inspected standalone outside the matching project context).
- **DRC (`drc_routed_v3.json`):** `0` unconnected items, `0` shorts, `0` courtyard overlaps, `0` dangling tracks/vias, `113` vias. Remaining reported items are `copper_edge_clearance: 42` (edge-straddling `P1` USB-C plug and `J1` SMA) and `clearance: 86` (tight QFN-56 / QSPI / Ra-01 escapes vs strict rule threshold).

---

## Bill of Materials & Pinouts

- **Grouped BOM (21 line items: 36 populated + 2 DNP):** [docs/BOM.csv](docs/BOM.csv)
- **Per-RefDes BOM (exact 38 components from `netlist_a4.xml`):** [docs/BOM_per_refdes.csv](docs/BOM_per_refdes.csv)
- **Complete Pinout & Wiring Tables (RP2040 v3, ESP8266 NodeMCU/D1 Mini, ESP32 DevKit V1):** [docs/PINOUT.md](docs/PINOUT.md)

| Key Components (`v3`) | MPN / Part | Qty |
| :--- | :--- | :---: |
| MCU (`U3`) | `RP2040` (`SC0914(13)`) | 1 |
| LoRa Module (`U4`) | `Ai-Thinker Ra-01` (`SX1278`, 433 MHz) | 1 |
| Flash (`U2`) | `W25Q128JVSIQ` (16 MB QSPI) | 1 |
| LDO Regulator (`U1`) | `AP2112K-3.3TRG1` (3.3 V, 600 mA) | 1 |
| USB ESD TVS (`U5`) | `USBLC6-2SC6` | 1 |
| USB-C Male Plug (`P1`) | `Molex 105444-0001` | 1 |
| RF Connector (`J1`) | `Amphenol 132289` (50 Ω Edge-Mount SMA) | 1 |
| Crystal (`Y1`) | `ABM8-272-T3` (12 MHz) | 1 |
| Ferrite Bead (`FB1`) | `BLM18PG601SN1D` (600 Ω @ 100 MHz) | 1 |
| DNP (`C15`, `C21`) | π-match shunt pads (leave unpopulated) | 2 |

---

## Firmware Flashing & Local Diagnostics

All three Arduino sketches share **`RadioLib` (`v7.x`, MIT)** and include matching `platformio.ini` configs (`src_dir = .`) so Arduino IDE and PlatformIO build the exact same `.ino` source file.

### Option A — Arduino IDE
1. Install **`RadioLib`** (by Jan Gromeš, `v7.x`) from Library Manager.
2. Flash each board:
   - **Doctor Station (`RP2040-LoRa v3` / `Raspberry Pi Pico`):** `firmware/doctor_rp2040_lora/doctor_rp2040_lora.ino`
     - Board core: **Earle Philhower `arduino-pico`** (`Flash Size: 16MB` for v3, `2MB` for stock Pico).
     - Keep `BOARD_PICO_DEV_LED = 0` for the custom v3 dongle (`GP25` is NC); set `1` only for a standard Pico dev board.
   - **ANM Field Node (`ESP8266 NodeMCU` / `Wemos D1 Mini`):** `firmware/anm_esp8266_lora/anm_esp8266_lora.ino`
     - Board core: **ESP8266 Community** (`NodeMCU 1.0` or `LOLIN(WEMOS) D1 R2 & mini`).
     - Wi-Fi is forced OFF in `setup()` to cut battery draw and prevent 3.3 V rail spikes during LoRa TX.
   - **ANM Field Node (Optional `ESP32 DevKit V1`):** `firmware/anm_esp32_lora/anm_esp32_lora.ino`
     - Board core: **Espressif `esp32`** (`DOIT ESP32 DEVKIT V1`). Wi-Fi and Bluetooth are disabled.

### Option B — PlatformIO CLI
```bash
# Doctor Station — SetuCare RP2040-LoRa Dongle v3
pio run -d firmware/doctor_rp2040_lora -e doctor_rp2040_v3 -t upload

# Doctor Station — Standard Raspberry Pi Pico + external Ra-01/Ra-02
pio run -d firmware/doctor_rp2040_lora -e doctor_pico_dev -t upload

# ANM Field Node — ESP8266 NodeMCU v2 / Wemos D1 Mini
pio run -d firmware/anm_esp8266_lora -e anm_nodemcuv2 -t upload
pio run -d firmware/anm_esp8266_lora -e anm_d1_mini -t upload

# ANM Field Node — Optional ESP32 DevKit V1
pio run -d firmware/anm_esp32_lora -e anm_esp32dev -t upload
```

### Local USB Diagnostic Commands (Zero LoRa Airtime)
Send over Serial Monitor (`115200`, `Newline` line ending):
```json
{"type":"ping","version":1}
{"type":"info"}
{"type":"reset_radio"}
```
- `ping` → returns `{"type":"pong", ...}` with role, hardware ID, frequency, SF, and uptime.
- `info` → returns last `RSSI`/`SNR`, TX/RX frame & chunk counts, CRC errors, stale drops, and uptime.
- `reset_radio` → safely re-initializes the `SX1278` transceiver.

---

## Repository Structure

```text
setucare-lora-github/
├── apps/
│   ├── anm-assistant/
│   │   ├── ANM_Encrypted.html        # ANM Web Serial UI (AES-256-GCM)
│   │   └── index.html                # ANM plain JSON bench-test UI
│   └── doctor-station/
│       ├── Doctor_Encrypted.html     # Doctor Web Serial UI (AES-256-GCM)
│       └── index.html                # Doctor plain JSON bench-test UI
├── docs/
│   ├── BOM.csv                       # Grouped BOM (21 line items)
│   ├── BOM_per_refdes.csv            # Per-RefDes BOM (38 components)
│   ├── PINOUT.md                     # Exact RP2040 v3, ESP8266, ESP32 pinouts
│   ├── USER_GUIDE.md                 # Navigation guide & hackathon demo script
│   └── images/
│       ├── prototype_doctor_pico_ra02.jpg
│       ├── prototype_anm_esp8266_ra02.jpg
│       ├── dongle_v3_top.png
│       ├── dongle_v3_bottom.png
│       ├── dongle_v3_iso.png
│       ├── schematic_a4.pdf
│       └── screenshots/              # 13 multi-tab screenshots of both apps
├── firmware/
│   ├── doctor_rp2040_lora/           # Doctor Station: RP2040 v3 / Pico
│   ├── anm_esp8266_lora/             # ANM Field Node: ESP8266
│   └── anm_esp32_lora/               # ANM Field Node (optional): ESP32
├── hardware/
│   ├── setucare_rp2040_dongle_routed_v3.kicad_pcb
│   ├── setucare_rp2040_dongle_a4.kicad_sch
│   ├── setucare_rp2040_dongle_routed_v3.kicad_pro
│   ├── fp-lib-table
│   ├── setucare_local.pretty/
│   ├── 3dmodels/
│   └── exports/                      # Gerbers, STEP, PDFs, SVG, netlist, ERC/DRC
├── .gitignore
├── LICENSE                           # MIT
└── README.md
```

---

## Hackathon Demo Checklist & Verification Status

- **Zero AWS / Cloud Confirmation:** Audited every file in this repository — **no AWS SDKs, cloud endpoints, MQTT brokers, or relay gateway code** exist in this repo.
- **Web App Verification (Headless Chrome CDP):**
  - `ANM_Encrypted.html`: **0 JS errors** across Home, Wizard Steps 1–5, Patients, Messages, and Settings. *(Fixed the early IIFE closure that hid the enhanced Serial Monitor & fixed `renderSettings()` so the AES-256-GCM card renders cleanly.)*
  - `Doctor_Encrypted.html`: **0 JS errors** across Dashboard, Incoming, Detail/Orders, Communication, and Settings. *(Fixed `renderSettings()` `ReferenceError` and wired `encryptionKey` in `handleFieldInput()`.)*
- **Firmware Verification:**
  - `anm_esp32_lora` (`anm_esp32dev`): **Compiled cleanly** via PlatformIO (`espressif32 @ 8.0.0`, Arduino core `3.3.12`, `RadioLib @ 7.8.1`) — `RAM: 14.4%` (`47,320 B`), `Flash: 70.1%` (`918,959 B`).
  - `doctor_rp2040_lora` & `anm_esp8266_lora`: Verified against `netlist_a4.xml` and `RadioLib 7.8.1` (`SX127x.h`/`SX1278.h`) headers (`IRAM_ATTR` removed on RP2040 for `arduino-pico` safety). Not yet compiled locally because the `raspberrypi` and `espressif8266` PlatformIO platforms are not pre-installed on this machine.
- **Hardware Verification:** `erc_a4.json` (`0` errors, `2` expected footprint link warnings standalone); `drc_routed_v3.json` (`0` unconnected, `0` shorts, `0` courtyard overlaps, `113` vias; remaining edge-straddle & tight-escape notes listed above).

---

## License & Attributions

Released under the [MIT License](LICENSE). Third-party libraries retain their original licenses:
- [`RadioLib`](https://github.com/jgromes/RadioLib) — MIT License
- [`arduino-pico`](https://github.com/earlephilhower/arduino-pico) — LGPL-2.1
- ESP8266 Arduino Core — LGPL-2.1
- ESP32 Arduino Core — LGPL-2.1
