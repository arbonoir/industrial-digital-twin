# Industrial Digital Twin: IoT to AR Pipeline

**Status:** Phase 2 Complete (Edge-to-Cloud Pipeline Operational)  
**Version:** 3.1 (Bare-Metal I2C + Secure TLS Bypass)  
**Tech Stack:** C++, ESP32-S3, I2C Protocol, Docker (Node-RED, Mosquitto), Cloudflare Tunnels, Unity AR

## 1. Project Overview
This project demonstrates a complete "Industry 4.0" digital twin loop. It captures real-time vibration, temperature, humidity, and atmospheric pressure from an edge device, securely transmits it via a Cloudflare Tunnel to an Oracle Cloud server, processes it through Node-RED, and stages it on an MQTT broker for Augmented Reality visualization.

## 2. The Edge Node (Hardware & Firmware)
* **Microcontroller:** ESP32-S3 DevKitC (N16R8)
* **Sensors:** MPU6500 (Motion), AHT20 (Humidity), BMP280 (Pressure/Temp)
* **Drivers:** 100% custom bare-metal I2C implementation. Bypassed standard library hardware locks (`WHO_AM_I` register mismatch) and manually implemented Bosch factory calibration math for the BMP280.
* **Networking:** ESP32 formats raw memory into a JSON string and executes an HTTPS POST request. Implemented `WiFiClientSecure` to bypass strict local guest network Captive Portals and SSL certificate validation issues.

## 3. The Cloud Infrastructure
* **Ingest:** Cloudflare Zero Trust Tunnel exposes a secure endpoint (`https://.../ingest`) without opening router ports.
* **Processing:** Dockerized **Node-RED** receives the HTTPS POST, acknowledges receipt (HTTP 200), and translates the payload.
* **Distribution:** Dockerized **Eclipse Mosquitto** receives the payload from Node-RED on internal port `1883` and holds it on the `edge/telemetry` topic, exposing a WebSockets port (`9001`) for the frontend.

## 4. Next Steps
- [x] Phase 1: Hardware Edge Node Verified
- [x] Phase 2: Cloud Ingest and MQTT Distribution
- [ ] Phase 3: Unity AR frontend development and WebSockets integration