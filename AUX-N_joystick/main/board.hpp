// Изводи на джойстика.
//  * ESP32-S3: THT платката (ESP32S3_Tractor_Controller rev B) – основният вариант.
//  * ESP32 (класически, напр. ESP32-WROOM-32 DevKit): за проби с отделен CAN модул и бутони към маса.
// Чипът се избира с  idf.py set-target esp32s3 | esp32
#pragma once

#include "driver/gpio.h"
#include "sdkconfig.h"

#include <array>

namespace board
{
#if CONFIG_IDF_TARGET_ESP32S3
	/// IN1..IN10 на THT платката – през оптрони, активни при 0 (бутонът свързва клемата към маса)
	constexpr std::array<gpio_num_t, 10> BUTTON_PINS = {
		GPIO_NUM_4, ///< IN1  – бутон 1
		GPIO_NUM_5, ///< IN2  – бутон 2
		GPIO_NUM_6, ///< IN3  – бутон 3
		GPIO_NUM_7, ///< IN4  – бутон 4
		GPIO_NUM_15, ///< IN5  – бутон 5
		GPIO_NUM_16, ///< IN6  – бутон 6
		GPIO_NUM_8, ///< IN7  – бутон 7
		GPIO_NUM_9, ///< IN8  – бутон 8
		GPIO_NUM_10, ///< IN9  – бутон 9
		GPIO_NUM_11, ///< IN10 – бутон 10
	};

	/// OUT1..OUT8 на THT платката – не се ползват от джойстика, държат се изключени
	constexpr std::array<gpio_num_t, 8> OUTPUT_PINS = {
		GPIO_NUM_1, GPIO_NUM_2, GPIO_NUM_42, GPIO_NUM_41, GPIO_NUM_40, GPIO_NUM_39, GPIO_NUM_47, GPIO_NUM_21,
	};

	/// CAN модул SN65HVD230: TX -> GPIO17, RX -> GPIO18
	constexpr gpio_num_t CAN_TX_PIN = GPIO_NUM_17;
	constexpr gpio_num_t CAN_RX_PIN = GPIO_NUM_18;

#elif CONFIG_IDF_TARGET_ESP32
	/// Класически ESP32 (WROOM-32): бутоните са директно между GPIO и маса (вътрешен pull-up).
	/// Не се ползват: 6–11 (флаш), 0/2/5/12/15 (при старт), 34–39 (без pull-up), 1/3 (USB сериен порт).
	constexpr std::array<gpio_num_t, 10> BUTTON_PINS = {
		GPIO_NUM_13, ///< бутон 1
		GPIO_NUM_14, ///< бутон 2
		GPIO_NUM_19, ///< бутон 3
		GPIO_NUM_21, ///< бутон 4
		GPIO_NUM_22, ///< бутон 5
		GPIO_NUM_23, ///< бутон 6
		GPIO_NUM_25, ///< бутон 7
		GPIO_NUM_26, ///< бутон 8
		GPIO_NUM_27, ///< бутон 9
		GPIO_NUM_32, ///< бутон 10
	};

	/// Няма изходи за изключване
	constexpr std::array<gpio_num_t, 0> OUTPUT_PINS = {};

	/// CAN модул SN65HVD230: TX -> GPIO17, RX -> GPIO18 (на WROVER с PSRAM GPIO16/17 са заети – тогава сменете)
	constexpr gpio_num_t CAN_TX_PIN = GPIO_NUM_17;
	constexpr gpio_num_t CAN_RX_PIN = GPIO_NUM_18;

#else
#error "Поддържани чипове: ESP32-S3 (THT платката) и ESP32"
#endif
} // namespace board
