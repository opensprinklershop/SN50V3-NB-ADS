# Dragino SN50V3-NB ADS1115 MQTT Firmware

Dieses Repository enthält die modifizierte Open-Source-Firmware für das **Dragino SN50V3-NB** NB-IoT Sensor-Modul (MCU: STM32L072, NB-IoT: BC660K-GL).

Die Firmware wurde speziell für das Auslesen von **4 zusätzlichen analogen Messkanälen** über einen externen **ADS1115 16-Bit ADC** angepasst und überträgt alle Sensordaten direkt strukturiert über **MQTT im JSON-Format** (unterstützt durch `AT+PRO=3,5`).

Das Projekt wird auf GitHub unter **[OpenSprinklerShop/SN50V3-NB-ADS](https://github.com/OpenSprinklerShop/SN50V3-NB-ADS)** publiziert.

---

## 1. Features & Modifikationen

*   **ADS1115 Integration (I2C)**: Kontinuierliches Auslesen der 4 hochauflösenden Kanäle des ADS1115.
*   **Vollwertiges MQTT & JSON Payload**: Bei Aktivierung von `AT+CFGMOD=12` und `AT+PRO=3,5` werden die Daten direkt als lesbares JSON-Objekt übertragen.
*   **Integrierte SMT50-Konvertierung**: Die Firmware berechnet die Bodenfeuchtigkeit (% VWC) und die Temperatur (°C) von zwei angeschlossenen Truebner SMT50-Sensoren automatisch mit ressourcenschonender Integer-Arithmetik und liefert diese direkt im JSON-Uplink mit (verhindert Float-Printf Overhead).

---

## 2. Hardware-Anschluss & Verkabelung

Der ADS1115 wird an den internen bzw. externen 11-poligen Anschluss des SN50V3-NB angeschlossen. Der ADS1115 benötigt 5V Betriebsspannung und wird über den geschalteten Pin 2 versorgt. Um Energie zu sparen, schaltet die Firmware den 5V-Pin vor der Messung ein und direkt danach wieder ab.

### Anschlussbelegung (Pinout)

| Klemme (Pin) | Bezeichnung | ADS1115 Pin | Beschreibung |
| :---: | :--- | :---: | :--- |
| **2** | **+5V geschaltet** | **VDD / VCC** | Betriebsspannung ADS1115 |
| **3** | PA4 (ADC1) | - | Analogeingang für SMT50-Temperatur (max. 1.1V nutzbar) |
| **4** | **SCL** | **SCL** | I2C Clock (PB6 oder PB8) |
| **5** | **SDA** | **SDA** | I2C Data (PB7 oder PB9) |
| **9** | PA0 (ADC3) | - | Analogeingang für SMT50-Temperatur (max. 1.1V nutzbar, Klemme beschriftet mit "PA8") |
| **11**| **GND** | **GND & ADDR**| Masse & I2C-Adresse (ADDR auf GND = `0x48`) |

### Anschlussbild SMT50

![SMT50 Anschluss am ADS1115](ADS1115-CON.png)

### SMT50 Kanalzuordnung

Ein SMT50 belegt je **2 ADS1115-Kanäle** (ein Analogausgang für Feuchte, einer für Temperatur). Die Umrechnung in die MQTT-Felder erfolgt direkt in der Firmware (`Drivers/BSP/src/nb_payload.c`):

| MQTT-Feld | ADS1115-Kanal | Formel |
| :--- | :---: | :--- |
| `smt50_1_moisture_vwc` | **A0** | VWC % = mV / 60 |
| `smt50_1_temp_c` | **A1** | °C = (mV − 500) / 10 |
| `smt50_2_moisture_vwc` | **A2** | VWC % = mV / 60 |
| `smt50_2_temp_c` | **A3** | °C = (mV − 500) / 10 |

*   **SMT50 #1** → A0 = Feuchte, A1 = Temperatur
*   **SMT50 #2** → A2 = Feuchte, A3 = Temperatur

Die Rohwerte werden zusätzlich als `ads1115_a0_mv … a3_mv` mitgesendet. Die Temperatur-Formel `(mV − 500) / 10` entspricht dem Truebner SMT50 (0,5 V = 0 °C, +10 mV/°C). Die Feuchte ist linear als `mV / 60` implementiert (3000 mV → 50 % VWC).

> **Wichtige Änderung (PA4/PA8-Klemme):** Die internen Eingänge für `adc1` und `adc3` sind nur bis **1.1V** nutzbar. Für SMT50 dürfen diese Eingänge daher nur für den Temperaturkanal verwendet werden (typisch 0.2..1.0V). Für SMT50-Bodenfeuchte (bis 3V) muss auf ADS1115-Kanäle umgeklemmt werden.

> **Hinweis für erweiterte SMT50-Konfigurationen:** Für detaillierte Dokumentation zu 2x, 3x und 4x SMT50-Anschlüssen mit kompletten JavaScript-Decodern und erweiterten Verkabelungsschemas siehe auch das Schwester-Projekt [SN50V3-LS](https://github.com/OpenSprinklerShop/SN50V3-LS-ADS) (Abschnitte 2.1–2.3 sowie 3.1–3.3).

### Montage & Inbetriebnahme

1. **Platine ausbauen:** Schrauben Sie die Hauptplatine aus dem Gehäuse, um ausreichend Platz für das Anklemmen der Sensoradern zu haben.
2. **Verkabeln:** Führen Sie die Sensorkabel des SMT50 durch die PG-Verschraubungen **und durch die Zweier-Dichtung**, die sich in der Packung befindet, und schließen Sie die Adern an den Schraubklemmen der Zusatzplatine an.
3. **Platine einbauen:** Platine wieder sicher im Gehäuse verschrauben. Je nach Platz eventuell nur mit 2 Schrauben.
4. **SIM-Karte einsetzen:** Setzen Sie die SIM-Karte ein.
5. **Stromversorgung aktivieren:** Setzen Sie den gelben Jumper (Power) auf der Platine, um das Gerät mit der Batterie zu verbinden.

---

## 3. MQTT JSON Payload Struktur (`AT+CFGMOD=12`)

Bei der Übertragung via MQTT (`AT+PRO=3,5`) sendet das Gerät ein JSON-Objekt mit folgendem Aufbau:

```json
{
  "IMEI": "86xxxxxxxxxxxxx",
  "IMSI": "46xxxxxxxxxxxxx",
  "Model": "SN50V3-NB",
  "mod": 12,
  "battery": 3.61,
  "signal": 18,
  "time": "2026/06/05 23:15:00",
  "adc1": 900,
  "adc3": 900,
  "ads1115_a0_mv": 1800,
  "ads1115_a1_mv": 900,
  "ads1115_a2_mv": 0,
  "ads1115_a3_mv": 500,
  "smt50_1_moisture_vwc": 30.00,
  "smt50_1_temp_c": 40.0,
  "smt50_2_moisture_vwc": 0.00,
  "smt50_2_temp_c": 0.0
}
```

### JSON-Felderbeschreibung:
*   `battery`: Batteriespannung (V)
*   `adc1` / `adc3`: Interne MCU Analogwerte (mV, SMT50 nur Temperatur, max. 1.1V)
*   `ads1115_a0_mv` bis `_a3_mv`: Gemessene Spannungen am ADS1115 (mV)
*   `smt50_1_moisture_vwc` / `smt50_2_moisture_vwc`: Bodenfeuchtigkeit in % Volumetric Water Content (skaliert: 0..3V entspricht 0..50% VWC)
*   `smt50_1_temp_c` / `smt50_2_temp_c`: Bodentemperatur in °C (skaliert: 0..3V entspricht -40 °C bis +60 °C)

---

## 4. Diagnose & Schlaf-Absicherung

Hintergrund: Bei einem Kunden zog ein SN50V3-NB (Dragino-Firmware v1.2.4, gleiche Codebasis) zeitweise
dauerhaft 50–60 mA statt ~10 µA im Ruhezustand und entleerte die 8,5-Ah-Zelle in drei Monaten. Ursache in der
Zustandsmaschine: Nach einem Modem-Neustart (`AT+QRST`, ausgelöst nach mehr als sechs Fehlern, z. B. bei
fehlgeschlagenen MQTT-Handshakes oder verlorener Registrierung) ging das Modul mit `CFUN=1` wieder hoch und wurde
bis zum nächsten TDC-Zyklus (bis zu einer Stunde) nicht schlafen gelegt. Diese Firmware enthält dagegen drei
Absicherungen und macht den Zustand sichtbar.

### Absicherungen

*   **Schlaf nach Modem-Neustart:** Nach `AT+QRST` wird das Modul sofort wieder mit `AT+QSCLK=1` + `AT+CFUN=0`
    schlafen gelegt (`nbInit.c`, Zustand `_AT_QRST`).
*   **Wach-Limit:** Ist ein Zyklus länger als `DIAG_AWAKE_LIMIT_S` (Standard 900 s, `Drivers/BSP/inc/diag.h`)
    aktiv, bricht die Firmware den laufenden NB-Task ab, legt das Modem schlafen (bei Nichtantwort per
    Hardware-Reset) und wartet auf den nächsten TDC, der eine komplette Neu-Initialisierung durchführt.
    900 s liegen über dem längsten regulären Netzsuch-Fenster (`AT+CSQTIME=10` → 600 s).
*   **Hauptschleifen-Watchdog:** Der IWDG wird im RTC-Alarm (alle 10 s) nur noch nachgetriggert, solange die
    Hauptschleife Fortschritt macht oder das Gerät im Ruhezustand ist. Hängt die Hauptschleife länger als
    `DIAG_STALL_LIMIT_S` (180 s) bei aktivem NB-Task, löst der IWDG einen Reset aus (längster regulärer
    Modem-Timeout: 10 × 2 s).

### Zusätzliche JSON-Felder (alle MQTT-JSON-Modi, direkt nach `time`)

| Feld | Inhalt |
| :--- | :--- |
| `awake_s` | Sekunden, die der aktuelle Zyklus bis zum Uplink wach war (10-s-Raster) |
| `awake_prev_s` | Wachzeit des letzten abgeschlossenen Zyklus (der eigentliche Indikator: normal 20–60 s) |
| `awake_total_s` | Wachzeit seit dem letzten Reset |
| `uptime_s` | Sekunden seit dem letzten Reset |
| `err_cnt` | NB-Task-Fehler seit Reset |
| `modem_rst_cnt` | Modem-Neustarts (`AT+QRST`) seit Reset |
| `forced_sleep_cnt` | Eingriffe des Wach-Limits seit Reset |
| `reset_reason` | 0 keiner, 1 Low-Power, 2 WWDG, 3 IWDG, 4 Software, 5 POR, 6 NRST-Pin, 7 Brown-out |

Ein Gerät, das regelmäßig `awake_prev_s` im Minutenbereich oder steigende `modem_rst_cnt`/`forced_sleep_cnt`
meldet, hat ein Netz- oder Modemproblem, auch wenn die Batteriespannung noch unauffällig ist.

### AT-Befehle

```
AT+DIAG          Wachzeiten, Zähler, Uptime und Reset-Ursache ausgeben
AT+DIAG=0        Zähler zurücksetzen
AT+MODEM=<cmd>   rohen AT-Befehl an das BC660K-Modul senden und Antwort ausgeben,
                 z. B. AT+MODEM=AT+CEREG?  AT+MODEM=AT+CPSMS?  AT+MODEM=AT+QSCLK?
AT+GETLOG        Protokolle der letzten 20 Upload-Zyklen aus dem Flash (enthält auch "Forced sleep")
```

`AT+MODEM` antwortet zwischen den Uplinks meist mit `(no response, module asleep?)`, weil das Modul dann mit
`QSCLK=1`/`CFUN=0` schläft; sinnvoll ist der Befehl direkt nach `AT+GETSENSORVALUE=1` oder während eines Uplinks.

---

## 5. Kompilieren & Flashen

### A. Kompilieren über MSYS2 (Makefile) oder Linux
1. Öffnen Sie die MSYS2 / MinGW64 Shell.
2. Stellen Sie sicher, dass die arm-none-eabi GCC Toolchain installiert ist.
3. Führen Sie folgende Befehle aus:
   ```bash
   export PATH=/mingw64/bin:/usr/bin:/bin:$PATH
   cd /d/projekte/Dragino-SN50V3-NB
   make
   ```
4. Die flashbare Datei befindet sich anschließend unter `build/NBSN95.bin`.

Unter Linux mit der Distributions-Toolchain (`arm-none-eabi-gcc`, getestet mit openSUSE / GCC 13):
```bash
make PREFIX=arm-none-eabi-
```
`Src/newlib_stubs.c` liefert ein schwaches `_fputwc_r`, das in der openSUSE-newlib-nano fehlt; andere
Toolchains ignorieren den Stub. Die Firmware muss unter 130 KB bleiben (`STM32L072CZYx_FLASH.ld`, Konfigurationsbereich
ab `0x08028000`); `arm-none-eabi-size build/NBSN95.elf` zeigt den Stand.

### B. Firmware flashen (ISP-Modus)
Flashen Sie die Applikations-Firmware immer ab Adresse **`0x08007800`** (nicht `0x08000000`, sonst überschreiben Sie den Bootloader!).

Führen Sie das Flashen über die STM32 Programmer CLI aus:
```bat
STM32_Programmer_CLI.exe -c port=COM3 br=115200 parity=EVEN -d build/NBSN95.bin 0x08007800 -v
```

**Vorgehensweise:**
1. SW1 auf dem Board auf **ISP** stellen.
2. **USB-Kabel trennen** und wieder einstecken (Reset-Button allein reicht nicht).
3. Flashen ausführen.
4. SW1 zurück auf **Normal** schieben.
5. USB-Kabel trennen und wieder anschließen → Das Gerät bootet die neue Firmware.

### C. Erstes Flashen: Gerätepasswort erhalten

Diese Firmware legt den Konfigurationsbereich an eine andere Flash-Adresse als die Original-Dragino-Firmware (Page 1280 statt 1200, für mehr Firmware-Platz). Das Passwort vom Geräte-Aufkleber liegt bei der Original-Firmware auf Page 1210 (`0x08025D00`) und wird vom größeren Image überschrieben. Es muss deshalb **vor dem Flashen ausgelesen und danach wieder eingetragen** werden, sonst gilt nach dem ersten Start das feste Ersatzpasswort `377612`.

**Automatisch (empfohlen):** `tools/flash_keep_pw.py` ersetzt den Flash-Befehl aus Abschnitt B. Das Skript liest das Passwort im ISP-Modus aus (ohne Anmeldung), zeigt es zum Vergleich mit dem Aufkleber an, flasht und schreibt es an die neue Adresse (`0x08028500`):

```bat
python tools\flash_keep_pw.py --port COM3
```

Findet das Skript kein gültiges Passwort (z. B. Ausleseschutz aktiv), bricht es ab, bevor etwas geflasht wird. Dann das Passwort von Hand auslesen und mit `--password <Passwort>` übergeben. `--read-only` zeigt nur das Passwort an.

**Von Hand:**

1. Vor dem Flashen an der Konsole anmelden (Passwort vom Aufkleber) und `AT+PWORD=?` notieren.
2. Flashen wie in Abschnitt B.
3. Nach dem ersten Start mit `377612` anmelden und das notierte Passwort wieder setzen:
   ```
   377612
   AT+PWORD=<Passwort vom Aufkleber>
   ```

`AT+PWORD=` nimmt nur 6 bis 8 Zeichen an. Ist das Passwort auf dem Aufkleber kürzer, geht nur der Weg über das Skript.

Ein Gerät darf nicht mit `377612` ausgeliefert werden: das Passwort ist öffentlich bekannt und auf allen Geräten gleich, die Konsole ist auch über Bluetooth erreichbar (BLE-Name = IMEI).

Unabhängig vom Passwort gehen beim ersten Flashen **alle bisherigen Einstellungen** verloren (MQTT-Server, Benutzer/Passwort, Topics, `TDC`, `CFGMOD`, `PRO`, DNS, NTP); das Gerät muss neu konfiguriert werden. Bei späteren Updates von einer Version dieser Firmware auf eine neuere bleiben Passwort und Einstellungen erhalten (das Skript erkennt das und übernimmt das vorhandene Passwort).

Danach z. B. `AT+CFGMOD=12`, `AT+PRO=3,5` sowie die MQTT-Parameter neu setzen (siehe Abschnitt 3).

---

## 6. Sicherheit

Diese Firmware weicht an folgenden Stellen bewusst von der Original-Dragino-Firmware ab.

### Konsole (USB und Bluetooth)

- **Passwort ist Pflicht.** `AT+PWORD=0` (Passwort abschalten) gibt es nicht mehr. Neue Passwörter brauchen 6 bis 8 druckbare Zeichen ohne Leerzeichen.
- **Ersatzpasswort `377612`** gilt nur, wenn im Gerät kein Passwort gespeichert ist (erstes Flashen ohne `tools/flash_keep_pw.py`, `AT+FDR`). Nach der Anmeldung damit nimmt die Konsole ausschließlich `AT+PWORD=<neu>` an. Dasselbe gilt für Geräte, bei denen das Passwort früher mit `AT+PWORD=0` abgeschaltet wurde: dort lautet es `0` und muss sofort ersetzt werden.
- **Sperre nach Fehlversuchen:** drei freie Versuche, danach 30 s Wartezeit, die sich mit jedem weiteren Fehlversuch verdoppelt (maximal 32 min). Während der Sperre wird auch das richtige Passwort abgewiesen; sie endet erst mit Ablauf der Wartezeit. Der Zähler übersteht einen Neustart und wird durch eine erfolgreiche Anmeldung zurückgesetzt. Als Versuch zählen nur Eingaben mit der Länge des Passworts, damit Meldungen des Bluetooth-Moduls die Sperre nicht auslösen.
- **Abmeldung** nach 5 Minuten (`Password timeout`).
- Überlange Eingabezeilen werden abgeschnitten statt in den Speicher zu laufen.

### Bluetooth

Das BLE-Modul (DX-BT24) reicht die Konsole unverschlüsselt durch; Kopplung und Verschlüsselung kann das Modul nicht. Das Passwort ist bei einer Bluetooth-Sitzung also mitlesbar. Deshalb:

- Bluetooth ist nur 60 s nach einem Neustart oder Druck auf die ACT-Taste erreichbar und schläft danach.
- `AT+BLE=0` schaltet Bluetooth direkt nach dem Start ab (wirksam nach `ATZ`). Die ACT-Taste weckt es weiterhin für 60 s. `AT+BLE=1` ist der Auslieferungszustand.
- Für fest installierte Geräte: per USB konfigurieren und `AT+BLE=0` setzen.

Der Dragino-Bootloader hat ein eigenes Bluetooth-Fenster direkt nach dem Reset (Firmware-Update per BLE). Darauf hat diese Firmware keinen Einfluss, siehe „Offene Punkte".

### Downlink

- Der Downlink `{"Config":"[AT+...]"}` der Original-Firmware (beliebige AT-Befehle aus der Ferne, ohne Anmeldung) wird **nicht mehr ausgeführt**.
- Weiterhin unterstützt werden die festen Hex-Befehle (`01` TDC, `02` CFGMOD, `04FF` Neustart, `06` INTMOD, `07` QoS usw.). Angenommen wird nur eine gerade Anzahl Hex-Zeichen, höchstens 20 Byte.
- Alle Empfangspfade (MQTT, UDP, TCP, CoAP) kopieren mit Längenprüfung; fehlerhafte oder überlange Daten werden verworfen.

### Übertragung

- Verschlüsselt überträgt nur **MQTT mit TLS** (`AT+PRO=3,x`, `AT+TLSMOD=1,<level>`). UDP, TCP und CoAP sind in dieser Firmware unverschlüsselt.
- Nach `AT+FDR`/`AT+FDR1` ist `AT+TLSMOD=1,0` voreingestellt; die Presets ThingSpeak, Datacake und HiveMQ nutzen dann Port 8883. **Ein eigener Broker muss dann ebenfalls den TLS-Port (üblich 8883) anbieten.** Mit TLS gegen Port 1883 kommt keine Verbindung zustande; die Konsole warnt davor beim Start und beim Setzen von `AT+SERVADDR`/`AT+TLSMOD`. Für einen unverschlüsselten Broker `AT+TLSMOD=0,0` setzen.
- Level 0 verschlüsselt, prüft aber den Server nicht. Für die Serverprüfung (`AT+TLSMOD=1,1`) muss das CA-Zertifikat im Modem liegen (Quectel `AT+QSSLCFG`, über `AT+MODEM=` erreichbar).
- Beim Start steht eine Warnung auf der Konsole, solange die Übertragung unverschlüsselt ist oder der Server nicht geprüft wird.
- TLS kostet bei jedem Uplink zusätzlich Energie (Handshake). Wer bewusst darauf verzichtet: `AT+TLSMOD=0,0`.

### Ausleseschutz

`AT+RDP=1` aktiviert den Ausleseschutz der MCU (Level 1) und startet neu. Danach lassen sich Flash und EEPROM (Passwort, MQTT-Zugangsdaten) weder über SWD noch über den ISP-Modus auslesen. `AT+RDP=?` zeigt den Zustand.

**Nicht umkehrbar ohne Komplettlöschung:** Mit Ausleseschutz nimmt der ISP-Modus auch kein Flashen mehr an. Ein Update per ISP verlangt dann „Readout Unprotect“ (`STM32_Programmer_CLI ... -rdu`); das löscht den gesamten Chip einschließlich Dragino-Bootloader (`0x08000000`), Passwort und Konfiguration. Anschließend müssen Bootloader und Firmware neu geflasht werden. `tools/flash_keep_pw.py` kann auf einem geschützten Gerät das Passwort nicht lesen und bricht ab; das Passwort dann vorher per `AT+PWORD=?` notieren und mit `--password` übergeben.

Den Schutz deshalb erst setzen, wenn das Gerät fertig konfiguriert ist und der Bootloader als Datei vorliegt.

### Offene Punkte

- **Firmware-Update über Bluetooth:** Der Dragino-Bootloader nimmt in den ersten Sekunden nach einem Reset Updates per BLE an. Laut Dragino prüft erst der Bootloader ab v1.3 das Gerätepasswort, eine Signaturprüfung ist nicht dokumentiert. Am Gerät zu klären: Bootloader-Version, ob das Update ohne oder mit falschem Passwort angenommen wird und wo der Bootloader das Passwort liest (diese Firmware speichert es an anderer Adresse als das Original).
- AT- und MQTT-Passwort liegen im Klartext im Flash und sind nach der Anmeldung auslesbar (`AT+PWORD=?`, `AT+PWD=?`).
- Die Hex-Downlinks sind nur so gut geschützt wie der Transport (Broker-Zugangsdaten, TLS).

