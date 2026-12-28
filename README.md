# ISOBUS Seeder ESP32

Контролер за пневматична сеялка с ESP32-S3 и ISOBUS (Virtual Terminal, Task Controller – секции, DM1 аларми).
Платка за 12 V тракторна инсталация: 8 изхода за хидравлични соленоиди/съединители, 10 оптоизолирани входа, CAN.

*ISOBUS controller for a pneumatic seeder: ESP32-S3, AgIsoStack++, VT + TC-SC + DM1, KiCad hardware. Documentation in Bulgarian.*

| Папка | Съдържание |
|---|---|
| [`firmware/`](firmware) | Фърмуер (ESP-IDF 5.x, C++) – виж [firmware/README.md](firmware/README.md) |
| [`firmware/docs/concept_bg.md`](firmware/docs/concept_bg.md) | Концепция и логика на управление |
| [`AUX-N_joystick/`](AUX-N_joystick) | AUX-N джойстик за кабината – отделен фърмуер, 10 бутона (платка AUX-N WROOM-1 или THT) – виж [AUX-N_joystick/README.md](AUX-N_joystick/README.md) |
| [`hardware/SMD_ESP32S3_N16R8/`](hardware/SMD_ESP32S3_N16R8) | Платка с ESP32-S3-WROOM-1-N16R8, MCP2562, SMD елементи – rev A (поръчана) – KiCad, Gerber, BOM, JLCPCB, шаблон за паста |
| [`hardware/SMD_ESP32S3_N16R8_rev_B/`](hardware/SMD_ESP32S3_N16R8_rev_B) | Същата платка, rev B: + D7 NUP2105L (TVS защита на CAN-H/CAN-L) – KiCad, Gerber, BOM, JLCPCB, шаблон за паста |
| [`hardware/AUX-N_Joystick_WROOM1/`](hardware/AUX-N_Joystick_WROOM1) | Малка платка за джойстика: ESP32-S3-WROOM-1, 10 входа, SN65HVD230, JST XH – rev C (непроизвеждана) – KiCad, Gerber, BOM |
| [`hardware/THT_ESP32S3_DevKit/`](hardware/THT_ESP32S3_DevKit) | Платка за развойна ESP32-S3 (44 пина), THT елементи, CAN модул SN65HVD230 – KiCad, Gerber, BOM |

![SMD платка](hardware/SMD_ESP32S3_N16R8/Tractor_Controller_SMD_3D.png)

## Състояние

* Сеялка: **0.4.7-beta** – край на нивата по разстояние; чака полеви тест.
* AUX-N джойстик: **0.2.0-beta** (в кода 0.2.1 – статус светодиод) – с AgIsoVirtualTerminal работи в директен режим (проба на маса); предстои проба с GFX-750.
* Готовите файлове за качване са в [Releases](https://github.com/Pechenikov1/isobus-seeder-esp32/releases).
* Предстои: проба с реални датчици и хидравлика, задаване на AUX-N на GFX-750, брояч на площ, Wi-Fi/OTA.

## Бърз старт (фърмуер)

```bash
cd firmware
bash tools/setup_agisostack.sh
. ~/esp/esp-idf/export.sh
idf.py set-target esp32s3
idf.py build flash monitor
```

## Лиценз

[MIT](LICENSE) – свободно ползване, промяна и споделяне, с посочване на автора.
ISOBUS стекът [AgIsoStack++](https://github.com/Open-Agriculture/AgIsoStack-plus-plus) е също MIT и се изтегля отделно.

Ползвате на собствена отговорност – контролерът управлява хидравлика; проверете всяка функция на място, преди работа на полето.
