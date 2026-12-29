# WiFi Home Sense
Status: source only. Not yet compiled or tested on hardware.

## Hardware
- 3 to 5 ESP32-S3 dev boards with USB power (one per main room, away from metal)
- A 2.4 GHz router (keep its position and channel fixed)
- Android 8+ phone on the same network, with client/AP isolation off

## Architecture
router <-> ESP32 (CSI to motion score) -> UDP 5566 -> phone (calibration, room match, UI)

## Flash each board (ESP-IDF 5.x)
Edit the 4 lines at the top of firmware/main/main.c (PHONE_IP = phone's address; reserve it in the router).
    cd firmware && idf.py set-target esp32s3 && idf.py build flash monitor

## Build the APK
Open this folder in Android Studio (JDK 17), let it sync, then Build > Build APK(s).
APK: app/build/outputs/apk/debug/app-debug.apk. Copy to the phone and allow installing from that source.

## Test accuracy
For each room, do 20 walks of 15 s and note the app's answer. Also leave the home empty for 1 hour and count false alarms.
Accuracy = correct / 20. Retrain after moving furniture, boards or the router.

## Limits
- Detects movement, not a still person. "No movement" does not mean empty.
- No standing/sitting classification, no people counting, no exact position.
- Pets and fans can trigger it.
- UDP is unauthenticated: use a trusted home network only.
- Calibration is stored in app-private storage; nothing leaves your network.
- Senses only while the app is open.
