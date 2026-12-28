# AUX-N джойстик за ISOBUS (ESP32-S3)

Отделен фърмуер за платката, която стои **в трактора** – [AUX-N WROOM-1](../hardware/AUX-N_Joystick_WROOM1) или [THT платката](../hardware/THT_ESP32S3_DevKit) (същите GPIO, един и същ файл) – и превръща обикновен джойстик с бутони в ISOBUS **AUX-N** входно устройство.
Платката на сеялката си остава със своя фърмуер (`firmware/`).

* 10 бутона на входовете **IN1–IN10**, всеки е AUX-N вход „бутон с връщане“ (Boolean momentary).
* **Кой бутон какво прави се задава на терминала** (менюто за AUX задаване), не в джойстика.
* Собствен екран на терминала: натиснатият бутон светва в зелено – удобно за проверка на кабелите.
* Изходите OUT1–OUT8 на THT платката не се ползват и са изключени.

## Варианти

| Вариант | Кога | На екрана на джойстика |
|---|---|---|
| **AUX-N** | терминал с AUX-N (Trimble GFX-750) – сеялката с „Джойстик“ = 0 | `AUX-N` |
| **AUX-N + DIRECT CAN** | AgIsoVirtualTerminal – сеялката с „Джойстик“ = 1 | `AUX-N + DIRECT CAN` |

Вариантът „DIRECT CAN“ освен AUX-N праща и собствено CAN съобщение със състоянието на бутоните (около 0,6 % натоварване на шината). Сеялката го ползва само при настройка „Джойстик“ = 1, иначе го игнорира.

## Статус светодиод (D6, GPIO48, от 0.2.1)

Мига бързо – няма CAN връзка; мига бавно – търси терминал; свети постоянно – свързан.

## Важно

1. **Терминалът трябва да поддържа AUX-N.** Trimble GFX-750 – да. AgIsoVirtualTerminal засега **не** поддържа задаване на AUX-N.
2. **Машината трябва да има AUX-N функции.** Сеялката ги има от фърмуер **0.2.0** (9 функции: вдигни, спусни, стоп, секции, авто/ръчен, крила, потвърди аларма).
3. Бутонът за **AgOpenGPS** не се свързва тук – той отива с жица директно към AiO платката.
4. CAN модулът SN65HVD230 обикновено има **резистор 120 Ω** между CANH и CANL. На тракторна ISOBUS шина (тя има свои терминатори) той трябва да се **махне**. Оставя се само при проба на маса с два уреда.

## Свързване (THT платка)

За платката AUX-N WROOM-1 вижте [нейното описание](../hardware/AUX-N_Joystick_WROOM1/README_проект.md).

| Клема | Към |
|---|---|
| J1 (+12 V, GND) | захранване от трактора (през предпазител) |
| IN1 … IN10 | бутоните; другият край на всеки бутон – към **маса** |
| CAN модул CANH/CANL | ISOBUS шината в кабината (250 kbit/s) |

## Изграждане и качване

```bash
cd AUX-N_joystick
bash tools/setup_agisostack.sh
. ~/esp/esp-idf/export.sh
idf.py set-target esp32s3
idf.py build flash monitor                       # вариант AUX-N

# вариант AUX-N + DIRECT CAN
idf.py -B build-direct -D SDKCONFIG=sdkconfig.build-direct -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.direct" set-target esp32s3
idf.py -B build-direct -D SDKCONFIG=sdkconfig.build-direct -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.direct" build flash monitor
```

## Проба на класически ESP32 (WROOM-32)

Същият фърмуер работи и на обикновен ESP32 с отделен CAN модул SN65HVD230 – за проби без THT платката.

| ESP32 | Към |
|---|---|
| GPIO17 | TX на CAN модула |
| GPIO18 | RX на CAN модула |
| 3.3V, GND | 3.3V, GND на модула |
| GPIO 13, 14, 19, 21, 22, 23, 25, 26, 27, 32 | бутони 1–10, другият край на бутона – към **GND** |

```bash
idf.py -B build-esp32 -D SDKCONFIG=sdkconfig.esp32 set-target esp32
idf.py -B build-esp32 -D SDKCONFIG=sdkconfig.esp32 build flash monitor
```

На ESP32-WROVER (с PSRAM) GPIO16/17 са заети – сменете CAN изводите в `main/board.hpp`.

## Задаване на бутоните (Trimble GFX-750)

Подробно, стъпка по стъпка: [docs/GFX-750_AUX-N.md](docs/GFX-750_AUX-N.md).

1. Включете сеялката (или друга машина с AUX-N функции) и джойстика към шината.
2. На терминала: UT → AUX задаване. Вляво са функциите на машината, вдясно – „BUTTON 1“ … „BUTTON 10“.
3. Изберете функция и натиснете бутона на джойстика (или го изберете от списъка). Терминалът запомня задаването.

Ако по-късно се промени броят или видът на входовете, в `main/main.cpp` се увеличава `MODEL_IDENTIFICATION_CODE` – тогава терминалът иска ново задаване.

## Тестове на компютър

```bash
cmake -S test/host -B build-host && cmake --build build-host && ctest --test-dir build-host --output-on-failure
```
