// Стенд-симулатор на скорост за ISOBUS (ESP32 / ESP32-S3 + SN65HVD230, TX=GPIO17, RX=GPIO18, 250 kbit/s).
// Заявява адрес 0xF0 (Address Claim) и праща на 100 ms скорост като MSS, GBSD, WBSD или PGN 65256.
// Управление през серийния порт (115200), команда + Enter:
//   8 / 8.5   – скорост в km/h          s – стоп (0 km/h)        r – заден ход вкл/изкл
//   m / g / w / v – MSS / GBSD / WBSD / 65256                     x – спира/пуска изпращането (липса на скорост)
//   ?         – помощ
// Бутон BOOT (GPIO0): стоп <-> последната скорост.
#include <ctype.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/twai.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define CAN_TX_PIN GPIO_NUM_17
#define CAN_RX_PIN GPIO_NUM_18
#define BOOT_PIN GPIO_NUM_0
#define MY_ADDRESS 0xF0
#define SEND_PERIOD_MS 100

static const char *TAG = "speed_sim";

typedef enum
{
	SRC_MSS = 0,
	SRC_GBSD,
	SRC_WBSD,
	SRC_VEHICLE
} source_t;

static const char *SOURCE_NAMES[] = { "MSS (61474)", "GBSD (65097)", "WBSD (65096)", "65256" };
static const uint32_t SOURCE_PGNS[] = { 0xF022, 0xFE49, 0xFE48, 0xFEE8 };

static float speedKmh = 8.0f;
static float lastMovingKmh = 8.0f;
static bool reverse = false;
static bool sending = true;
static source_t source = SRC_MSS;
static uint64_t distanceMm = 0;

/// NAME: самоконфигуриращ се, земеделска техника, производител 1407 (тестов код на AgIsoStack++)
static uint64_t make_name(void)
{
	const uint64_t identity = 0x5EED1;
	const uint64_t manufacturer = 1407;
	const uint64_t function = 0; // общо предназначение
	const uint64_t deviceClass = 0;
	const uint64_t industryGroup = 2;
	return identity | (manufacturer << 21) | (function << 40) | (deviceClass << 49) | (industryGroup << 60) | (1ULL << 63);
}

static uint32_t can_id(uint8_t priority, uint32_t pgn, uint8_t source_address)
{
	return ((uint32_t)priority << 26) | (pgn << 8) | source_address;
}

static void send_frame(uint32_t id, const uint8_t data[8])
{
	twai_message_t msg = { 0 };
	msg.extd = 1;
	msg.identifier = id;
	msg.data_length_code = 8;
	memcpy(msg.data, data, 8);
	twai_transmit(&msg, pdMS_TO_TICKS(5));
}

static void send_address_claim(void)
{
	const uint64_t name = make_name();
	uint8_t data[8];
	for (int i = 0; i < 8; i++)
	{
		data[i] = (uint8_t)(name >> (8 * i));
	}
	send_frame(can_id(6, 0xEEFF, MY_ADDRESS), data); // PGN 60928 до всички (PS = 0xFF)
}

static void send_speed(void)
{
	uint8_t d[8];
	memset(d, 0xFF, sizeof(d));
	const uint8_t direction = reverse ? 0 : 1;
	if (SRC_VEHICLE == source)
	{
		const uint16_t raw = (uint16_t)(speedKmh * 256.0f + 0.5f); // 1/256 km/h
		d[2] = raw & 0xFF;
		d[3] = raw >> 8;
		send_frame(can_id(6, 0xFEE8, MY_ADDRESS), d);
		return;
	}
	const uint16_t raw = (uint16_t)(speedKmh / 0.0036f + 0.5f); // mm/s
	const uint32_t dist = (uint32_t)(distanceMm & 0xFFFFFFFF);
	d[0] = raw & 0xFF;
	d[1] = raw >> 8;
	d[2] = dist & 0xFF;
	d[3] = (dist >> 8) & 0xFF;
	d[4] = (dist >> 16) & 0xFF;
	d[5] = (dist >> 24) & 0xFF;
	switch (source)
	{
		case SRC_MSS:
			d[6] = 0xFF; // причина за изход: няма
			d[7] = (uint8_t)(direction | (1 << 2) | (3 << 5) | 0x80); // източник: по земята; ограничение: няма
			break;
		case SRC_GBSD:
			d[7] = (uint8_t)(direction | 0xFC);
			break;
		case SRC_WBSD:
			d[6] = 0xFF;
			d[7] = (uint8_t)(direction | (1 << 2) | 0xF0); // ключ: вкл
			break;
		default:
			break;
	}
	send_frame(can_id(3, SOURCE_PGNS[source], MY_ADDRESS), d);
}

static void print_status(void)
{
	printf("СКОРОСТ: %s %.1f km/h %s, изминато %.1f m%s\n",
	       SOURCE_NAMES[source],
	       (double)speedKmh,
	       reverse ? "НАЗАД" : "напред",
	       (double)distanceMm / 1000.0,
	       sending ? "" : "  [ИЗПРАЩАНЕТО Е СПРЯНО]");
}

static void print_help(void)
{
	printf("Команди (+Enter): <число> km/h | s стоп | r заден ход | m MSS | g GBSD | w WBSD | v 65256 | x спри/пусни изпращането | ? помощ\n");
	printf("Бутон BOOT: стоп <-> последната скорост\n");
}

static void handle_command(char *line)
{
	while (isspace((unsigned char)*line))
	{
		line++;
	}
	if (0 == *line)
	{
		return;
	}
	const char c = (char)tolower((unsigned char)line[0]);
	if (isdigit((unsigned char)c) || ('.' == c))
	{
		float v = strtof(line, NULL);
		if (v < 0.0f)
		{
			v = 0.0f;
		}
		if (v > 60.0f)
		{
			v = 60.0f;
		}
		speedKmh = v;
		if (v > 0.0f)
		{
			lastMovingKmh = v;
		}
	}
	else if ('s' == c)
	{
		speedKmh = 0.0f;
	}
	else if ('r' == c)
	{
		reverse = !reverse;
	}
	else if ('m' == c)
	{
		source = SRC_MSS;
	}
	else if ('g' == c)
	{
		source = SRC_GBSD;
	}
	else if ('w' == c)
	{
		source = SRC_WBSD;
	}
	else if ('v' == c)
	{
		source = SRC_VEHICLE;
	}
	else if ('x' == c)
	{
		sending = !sending;
	}
	else
	{
		print_help();
		return;
	}
	print_status();
}

static void handle_rx(void)
{
	twai_message_t msg;
	while (ESP_OK == twai_receive(&msg, 0))
	{
		if (!msg.extd || (msg.data_length_code < 3))
		{
			continue;
		}
		const uint8_t pf = (msg.identifier >> 16) & 0xFF;
		const uint8_t ps = (msg.identifier >> 8) & 0xFF;
		// Заявка (PGN 59904) за Address Claim (60928 = 0x00EE00) до всички или до нас
		if ((0xEA == pf) && ((0xFF == ps) || (MY_ADDRESS == ps)) && (0x00 == msg.data[0]) && (0xEE == msg.data[1]) && (0x00 == msg.data[2]))
		{
			send_address_claim();
		}
	}
}

static void check_bus(void)
{
	twai_status_info_t status;
	if (ESP_OK != twai_get_status_info(&status))
	{
		return;
	}
	if (TWAI_STATE_BUS_OFF == status.state)
	{
		ESP_LOGW(TAG, "CAN bus-off – възстановяване");
		twai_initiate_recovery();
	}
	else if (TWAI_STATE_STOPPED == status.state)
	{
		twai_start();
		send_address_claim();
	}
}

void app_main(void)
{
	twai_general_config_t g = TWAI_GENERAL_CONFIG_DEFAULT(CAN_TX_PIN, CAN_RX_PIN, TWAI_MODE_NORMAL);
	g.rx_queue_len = 32;
	g.tx_queue_len = 16;
	twai_timing_config_t t = TWAI_TIMING_CONFIG_250KBITS();
	twai_filter_config_t f = TWAI_FILTER_CONFIG_ACCEPT_ALL();
	ESP_ERROR_CHECK(twai_driver_install(&g, &t, &f));
	ESP_ERROR_CHECK(twai_start());

	uart_driver_install(UART_NUM_0, 256, 0, 0, NULL, 0);
	gpio_config_t boot = { .pin_bit_mask = 1ULL << BOOT_PIN, .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE };
	gpio_config(&boot);

	printf("\n=== Стенд-симулатор на скорост (ISOBUS), адрес 0x%02X ===\n", MY_ADDRESS);
	print_help();
	vTaskDelay(pdMS_TO_TICKS(100));
	send_address_claim();
	vTaskDelay(pdMS_TO_TICKS(260)); // ISO 11783-5: изчакване след заявката за адрес
	print_status();

	char line[32];
	size_t lineLen = 0;
	int64_t lastSendUs = esp_timer_get_time();
	int64_t lastStatusUs = lastSendUs;
	int64_t lastBusCheckUs = lastSendUs;
	bool bootWasPressed = false;

	while (true)
	{
		const int64_t now = esp_timer_get_time();

		uint8_t ch;
		while (uart_read_bytes(UART_NUM_0, &ch, 1, 0) > 0)
		{
			if (('\r' == ch) || ('\n' == ch))
			{
				line[lineLen] = 0;
				handle_command(line);
				lineLen = 0;
			}
			else if (lineLen < sizeof(line) - 1)
			{
				line[lineLen++] = (char)ch;
			}
		}

		const bool bootPressed = (0 == gpio_get_level(BOOT_PIN));
		if (bootPressed && !bootWasPressed)
		{
			speedKmh = (speedKmh > 0.0f) ? 0.0f : lastMovingKmh;
			print_status();
		}
		bootWasPressed = bootPressed;

		handle_rx();

		if ((now - lastSendUs) >= SEND_PERIOD_MS * 1000)
		{
			const float dt = (float)(now - lastSendUs) / 1000000.0f;
			lastSendUs = now;
			distanceMm += (uint64_t)(speedKmh / 3.6f * 1000.0f * dt);
			if (sending)
			{
				send_speed();
			}
		}
		if ((now - lastStatusUs) >= 5000000)
		{
			lastStatusUs = now;
			print_status();
		}
		if ((now - lastBusCheckUs) >= 1000000)
		{
			lastBusCheckUs = now;
			check_bus();
		}
		vTaskDelay(pdMS_TO_TICKS(10));
	}
}
