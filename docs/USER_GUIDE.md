# SetuCare — App Navigation & Hackathon Demo Walkthrough

This guide walks judges, developers, and testers through every screen of both offline SetuCare interfaces (`ANM_Encrypted.html` and `Doctor_Encrypted.html`).

---

## 1. ANM Field Assistant Navigation Map

| Tab (Sidebar / Bottom Nav) | Purpose | Key Controls |
| :--- | :--- | :--- |
| **Home** | Operational overview at the rural sub-centre | `+ New patient` CTA, Emergency/Priority/Routine counter cards, Recent consultations list, header connection pill |
| **New Patient** | 6-step structured consultation wizard | Back/Next stepper, ABHA lookup/skip, live vital-sign range checks, searchable categorized symptom chips, medical history chips, voice-note button, Priority Assistant override modal, Review & Send |
| **Patients** | Local patient registry | Search by Patient ID, ABHA-linked tag, click row for Patient Detail & latest vitals |
| **Messages** | Doctor reply inbox grouped by urgency | Urgent / Priority / Routine sections, unread indicator badge, click row to read Doctor Response & check off prescribed medicines |
| **Settings** | Security, hardware & demo controls | AES-256-GCM shared passphrase, Health worker profile, `Connect ESP32` / `Test connection` / `Send test JSON`, Simulate connection pills, Enhanced Serial Debug Monitor, 6-language selector |

### Wizard Step-by-Step Summary
1. **Patient:** Enter or fetch ABHA ID (or skip), fill age, sex, weight, and optional local name.
2. **Vitals:** Enter Temp (°C), BP (Sys/Dia), HR (BPM), SpO₂ (%), Glucose (mg/dL + context), Respiratory Rate, optional Height. Watch inline amber/red checks flag abnormal readings immediately.
3. **Symptoms:** Filter with search bar or tap categorized chips (`General`, `Respiratory`, `Gastrointestinal`, `Neurological`, `Other`); optional `Other symptom` text.
4. **Health Records:** Select chronic conditions (`Diabetes`, `Hypertension`, `Pregnancy`, etc.) + handover observations (or `Add by voice`).
5. **Priority:** Review the automatic `Emergency` / `Priority` / `Routine` recommendation and reasons. Tap `Change priority` to override if clinically warranted.
6. **Review:** Audit all fields with one-tap `Edit` links, then tap **Send consultation**.

---

## 2. Doctor Station Navigation Map

| Tab (Sidebar) | Purpose | Key Controls |
| :--- | :--- | :--- |
| **Dashboard** | High-level hospital triage summary | Waiting / Emergency / Priority / Routine KPI cards, Recent consultations, header LoRa + USB pills |
| **Incoming** | Unreviewed consultation queue | Unread badge count, click any row to open Consultation Detail |
| **In review** | Cases currently being assessed | Tracks active reviews before response submission |
| **Responded** | Cases with transmitted/draft replies | Shows delivery status (`Sent` / `Pending` / `Failed`) |
| **Completed** | Closed consultations | Full archived history on local browser storage |
| **Communication** | USB gateway, telemetry & outbox | `Connect ESP32`, `Test ESP32 Link`, `Show Debug Console`, Pending Outbox + `Transmit All Pending Responses` |
| **Settings** | Security, profile & demo mode | AES-256-GCM passphrase, Doctor Name/Hospital, `Enable Demo Mode`, `Inject Demo Patient`, `Purge Demo Records`, `Purge All Local Records` |

---

## 3. 3-Minute Live Hackathon Demo Script

1. **Show Offline Guarantee:** Put both laptops in Airplane Mode / disconnect Wi-Fi to prove zero internet or cloud usage.
2. **Show Hardware:** Display the Doctor `RP2040 Pico + Ra-02` and ANM `ESP8266 NodeMCU + Ra-02` prototypes (and the custom 4-layer `v3` USB-C dongle PCB). Verify **433 MHz antennas** are firmly attached.
3. **Connect Both Stations:** In `ANM_Encrypted.html` (**Settings**) and `Doctor_Encrypted.html` (**Communication**), connect at `115200 8N1` and run a local `ping` check.
4. **Show Shared Encryption Key:** Confirm both Settings tabs display the **End-to-End Encryption (AES-256-GCM)** card with matching passphrase.
5. **Create an Emergency Case (ANM):** Enter `SpO₂ = 92%`, `Temp = 38.9 °C`, `BP = 148/94`, select `Fever`, `Cough`, `Difficulty breathing`, and show the **Priority Assistant** automatically flagging **`Emergency`** with human-readable reasons.
6. **Transmit & Inspect Encrypted Frame:** Open the **Debug Console / Serial Monitor** on the Doctor side to show judges the opaque `{"type":"secure_payload","iv":"...","data":"..."}` ciphertext arriving over 433 MHz LoRa, then decrypted cleanly inside the Doctor UI.
7. **Doctor Replies:** Click **Start review**, add Clinical Assessment + Treatment Orders (e.g., *Paracetamol 500 mg*, *Oxygen check*, *Refer to District Hospital*), and click **Send Response**.
8. **ANM Receives & Checks Off Orders:** Open **Messages** on the ANM tablet, view the decrypted response, and tick the medication given checklist.
