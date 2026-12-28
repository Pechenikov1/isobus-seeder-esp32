// AUX-N джойстик за ISOBUS – ESP32-S3 (платка AUX-N WROOM-1 или THT платката).
// 10 бутона на входовете IN1..IN10 -> AUX-N входове. Кой бутон какво прави се задава на терминала.

#include "board.hpp"
#include "buttons.hpp"
#include "joystick_ids.hpp"
#include "joystick_protocol.hpp"
#include "status_led.hpp"

#include "isobus/hardware_integration/can_hardware_interface.hpp"
#include "isobus/hardware_integration/twai_plugin.hpp"
#include "isobus/isobus/can_NAME.hpp"
#include "isobus/isobus/can_network_manager.hpp"
#include "isobus/isobus/can_partnered_control_function.hpp"
#include "isobus/isobus/can_stack_logger.hpp"
#include "isobus/isobus/isobus_virtual_terminal_client.hpp"

#include "driver/gpio.h"
#include "driver/twai.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#include <array>
#include <atomic>
#include <cstdio>
#include <memory>
#include <string>

extern "C" const std::uint8_t pool_start[] asm("_binary_joystick_pool_iop_start");
extern "C" const std::uint8_t pool_end[] asm("_binary_joystick_pool_iop_end");

namespace
{
	constexpr const char *TAG = "joystick";

	/// Код на модела на входното устройство. Увеличава се при промяна на входовете в пула –
	/// тогава терминалът забравя старото задаване на бутоните.
	constexpr std::uint16_t MODEL_IDENTIFICATION_CODE = 1;

	/// 1407 е тестовият код от примерите на AgIsoStack++ (за серийно производство – собствен код)
	constexpr std::uint16_t MANUFACTURER_CODE = 1407;

	// TWAIPlugin пази указатели към тези структури – трябва да са статични
	twai_general_config_t twaiGeneral = TWAI_GENERAL_CONFIG_DEFAULT(board::CAN_TX_PIN, board::CAN_RX_PIN, TWAI_MODE_NORMAL);
	twai_timing_config_t twaiTiming = TWAI_TIMING_CONFIG_250KBITS();
	twai_filter_config_t twaiFilter = TWAI_FILTER_CONFIG_ACCEPT_ALL();

#if CONFIG_JOYSTICK_DIRECT_FRAMES
	constexpr bool DIRECT_FRAMES = true;
	constexpr const char *VARIANT_NAME = "AUX-N + DIRECT CAN";
#else
	constexpr bool DIRECT_FRAMES = false;
	constexpr const char *VARIANT_NAME = "AUX-N";
#endif

	std::shared_ptr<isobus::CANHardwarePlugin> canDriver;
	std::shared_ptr<isobus::InternalControlFunction> internalCf;
	std::shared_ptr<isobus::VirtualTerminalClient> vtClient;
	std::array<buttons::Button, joystick_ids::BUTTON_COUNT> buttonStates;
	std::atomic<std::uint16_t> pressedMask{ 0 };
	std::atomic<bool> vtConnected{ false };
	bool auxInputsRegistered = false;

	/// AUX-N входовете се регистрират едва след като пулът е качен и терминалът е свързан.
	/// Някои терминали (напр. по-стари AgIsoVirtualTerminal) отговарят с NACK на поддръжката на
	/// AUX-N от още несвързан клиент и клиентът се разкача в цикъл.
	void manage_aux_inputs(bool connected)
	{
		if (connected && !auxInputsRegistered)
		{
			for (int i = 0; i < joystick_ids::BUTTON_COUNT; i++)
			{
				vtClient->add_auxiliary_input_object_id(static_cast<std::uint16_t>(joystick_ids::AUX_INPUT_FIRST + i));
			}
			auxInputsRegistered = true;
			ESP_LOGI(TAG, "AUX-N входовете са активни");
		}
		else if (!connected && auxInputsRegistered)
		{
			for (int i = 0; i < joystick_ids::BUTTON_COUNT; i++)
			{
				vtClient->remove_auxiliary_input_object_id(static_cast<std::uint16_t>(joystick_ids::AUX_INPUT_FIRST + i));
			}
			auxInputsRegistered = false;
		}
	}

	class EspLogger : public isobus::CANStackLogger
	{
	public:
		void sink_CAN_stack_log(CANStackLogger::LoggingLevel level, const std::string &text) override
		{
			switch (level)
			{
				case LoggingLevel::Debug:
					ESP_LOGD("agiso", "%s", text.c_str());
					break;
				case LoggingLevel::Info:
					ESP_LOGI("agiso", "%s", text.c_str());
					break;
				case LoggingLevel::Warning:
					ESP_LOGW("agiso", "%s", text.c_str());
					break;
				default:
					ESP_LOGE("agiso", "%s", text.c_str());
					break;
			}
		}
	};
	EspLogger logger;

	std::uint32_t now_ms()
	{
		return static_cast<std::uint32_t>(esp_timer_get_time() / 1000);
	}

	void init_gpio()
	{
		// Изходите на платката не се ползват – изключени
		if (!board::OUTPUT_PINS.empty())
		{
			std::uint64_t outMask = 0;
			for (gpio_num_t pin : board::OUTPUT_PINS)
			{
				gpio_reset_pin(pin);
				gpio_set_level(pin, 0);
				outMask |= (1ULL << pin);
			}
			gpio_config_t outConfig = {};
			outConfig.pin_bit_mask = outMask;
			outConfig.mode = GPIO_MODE_OUTPUT;
			gpio_config(&outConfig);
			for (gpio_num_t pin : board::OUTPUT_PINS)
			{
				gpio_set_level(pin, 0);
			}
		}

		std::uint64_t inMask = 0;
		for (gpio_num_t pin : board::BUTTON_PINS)
		{
			inMask |= (1ULL << pin);
		}
		gpio_config_t inConfig = {};
		inConfig.pin_bit_mask = inMask;
		inConfig.mode = GPIO_MODE_INPUT;
		inConfig.pull_up_en = GPIO_PULLUP_ENABLE; // външните pull-up са на платката, вътрешните са резерв
		gpio_config(&inConfig);

		if (GPIO_NUM_NC != board::STATUS_LED_PIN)
		{
			gpio_reset_pin(board::STATUS_LED_PIN);
			gpio_set_level(board::STATUS_LED_PIN, 0);
			gpio_set_direction(board::STATUS_LED_PIN, GPIO_MODE_OUTPUT);
		}
	}

	/// Пряк режим: състоянието на бутоните като собствено съобщение до всички (на 100 ms и при промяна)
	void send_direct_frame(std::uint16_t mask, std::uint32_t nowMs)
	{
		static std::uint16_t lastMask = 0xFFFF;
		static std::uint32_t lastSendMs = 0;
		static std::uint8_t sequence = 0;
		if ((mask == lastMask) && ((nowMs - lastSendMs) < joystick_protocol::SEND_PERIOD_MS))
		{
			return;
		}
		joystick_protocol::State state;
		state.buttons = mask;
		state.count = static_cast<std::uint8_t>(joystick_ids::BUTTON_COUNT);
		state.sequence = sequence;
		const auto frame = joystick_protocol::encode(state);
		if (isobus::CANNetworkManager::CANNetwork.send_can_message(joystick_protocol::PGN,
		                                                           frame.data(),
		                                                           frame.size(),
		                                                           internalCf,
		                                                           nullptr,
		                                                           isobus::CANIdentifier::CANPriority::Priority3))
		{
			lastMask = mask;
			lastSendMs = nowMs;
			sequence++;
		}
	}

	/// Екранът на джойстика: натиснат бутон = зелена кутийка (само промените)
	void update_screen(bool connected, std::uint16_t mask)
	{
		static bool shownValid = false;
		static std::uint16_t shownMask = 0;
		if (!connected)
		{
			shownValid = false;
			return;
		}
		if (!shownValid)
		{
			vtClient->send_change_string_value(joystick_ids::VARIANT_TEXT, std::string(VARIANT_NAME));
		}
		if (shownValid && (mask == shownMask))
		{
			return;
		}
		for (int i = 0; i < joystick_ids::BUTTON_COUNT; i++)
		{
			const bool on = (0 != (mask & (1u << i)));
			if (!shownValid || (on != (0 != (shownMask & (1u << i)))))
			{
				vtClient->send_change_background_colour(static_cast<std::uint16_t>(joystick_ids::BOX_FIRST + i), on ? 10 : 7); // лайм / сребристо
			}
		}
		shownMask = mask;
		shownValid = true;
	}

	/// Вика се от CAN стека на всеки 4 ms. VT клиентът, AUX-N входовете и бутоните работят само тук –
	/// в една нишка, без състезание за данните на клиента.
	void on_periodic_update()
	{
		if (nullptr == vtClient)
		{
			return;
		}
		vtClient->update();
		const bool connected = vtClient->get_is_connected();
		vtConnected.store(connected);
		manage_aux_inputs(connected);

		const std::uint32_t now = now_ms();
		std::uint16_t mask = 0;
		for (int i = 0; i < joystick_ids::BUTTON_COUNT; i++)
		{
			const bool raw = (0 == gpio_get_level(board::BUTTON_PINS[i]));
			const auto report = buttonStates[i].update(raw, now);
			if (report.changed && auxInputsRegistered)
			{
				vtClient->update_auxiliary_input(static_cast<std::uint16_t>(joystick_ids::AUX_INPUT_FIRST + i), report.value1, report.value2);
			}
			if (buttonStates[i].pressed())
			{
				mask |= static_cast<std::uint16_t>(1u << i);
			}
		}
		pressedMask.store(mask);
		update_screen(connected, mask);
		if (DIRECT_FRAMES && (nullptr != internalCf) && internalCf->get_address_valid())
		{
			send_direct_frame(mask, now);
		}
	}

	std::string pool_version(const std::uint8_t *data, std::size_t size)
	{
		std::uint32_t h = 2166136261u;
		for (std::size_t i = 0; i < size; i++)
		{
			h = (h ^ data[i]) * 16777619u;
		}
		char text[8];
		std::snprintf(text, sizeof(text), "J%06X", static_cast<unsigned>(h & 0xFFFFFF));
		return std::string(text, 7);
	}

	/// Възстановява CAN след bus-off. Връща false, ако CAN не работи или никой не потвърждава съобщенията.
	bool check_can_bus()
	{
		constexpr std::uint32_t ERROR_PASSIVE = 128;
		twai_status_info_t status = {};
		if (ESP_OK != twai_get_status_info(&status))
		{
			return false;
		}
		if (TWAI_STATE_BUS_OFF == status.state)
		{
			ESP_LOGW(TAG, "CAN bus-off – възстановяване");
			twai_initiate_recovery();
		}
		else if (TWAI_STATE_STOPPED == status.state)
		{
			twai_start();
		}
		return (TWAI_STATE_RUNNING == status.state) && (status.tx_error_counter < ERROR_PASSIVE) && (status.rx_error_counter < ERROR_PASSIVE);
	}

	void update_status_led(bool canOk, bool connected, std::uint32_t nowMs)
	{
		if (GPIO_NUM_NC != board::STATUS_LED_PIN)
		{
			gpio_set_level(board::STATUS_LED_PIN, status_led::is_on(status_led::state(canOk, connected), nowMs) ? 1 : 0);
		}
	}
} // namespace

extern "C" void app_main()
{
	init_gpio();
	ESP_LOGI(TAG, "AUX-N джойстик, версия %s, вариант %s", esp_app_get_description()->version, VARIANT_NAME);

	isobus::CANStackLogger::set_can_stack_logger_sink(&logger);
	isobus::CANStackLogger::set_log_level(isobus::CANStackLogger::LoggingLevel::Info);

	twaiGeneral.rx_queue_len = 40;
	twaiGeneral.tx_queue_len = 20;
	canDriver = std::make_shared<isobus::TWAIPlugin>(&twaiGeneral, &twaiTiming, &twaiFilter);
	isobus::CANHardwareInterface::set_number_of_can_channels(1);
	isobus::CANHardwareInterface::assign_can_channel_frame_handler(0, canDriver);
	if (!isobus::CANHardwareInterface::start() || !canDriver->get_is_valid())
	{
		ESP_LOGE(TAG, "CAN драйверът не стартира");
	}

	std::uint8_t mac[6] = {};
	esp_efuse_mac_get_default(mac);
	const std::uint32_t identity = ((static_cast<std::uint32_t>(mac[3]) << 16) | (mac[4] << 8) | mac[5]) & 0x1FFFFF;

	isobus::NAME name(0);
	name.set_arbitrary_address_capable(true);
	name.set_industry_group(static_cast<std::uint8_t>(isobus::NAME::IndustryGroup::AgriculturalAndForestryEquipment));
	name.set_device_class(0); // неспецифично – органи за управление в кабината
	name.set_device_class_instance(0);
	name.set_function_code(static_cast<std::uint8_t>(isobus::NAME::Function::JoystickControl));
	name.set_function_instance(0);
	name.set_ecu_instance(0);
	name.set_identity_number(identity);
	name.set_manufacturer_code(MANUFACTURER_CODE);

	internalCf = isobus::CANNetworkManager::CANNetwork.create_internal_control_function(name, 0);
	const std::vector<isobus::NAMEFilter> vtFilters = {
		isobus::NAMEFilter(isobus::NAME::NAMEParameters::FunctionCode, static_cast<std::uint8_t>(isobus::NAME::Function::VirtualTerminal)),
		isobus::NAMEFilter(isobus::NAME::NAMEParameters::FunctionInstance, 0),
	};
	auto vtPartner = isobus::CANNetworkManager::CANNetwork.create_partnered_control_function(0, vtFilters);

	const std::size_t poolSize = pool_end - pool_start;
	vtClient = std::make_shared<isobus::VirtualTerminalClient>(vtPartner, internalCf);
	vtClient->set_object_pool(0, pool_start, static_cast<std::uint32_t>(poolSize), pool_version(pool_start, poolSize));
	vtClient->set_object_pool_scaling(0, joystick_ids::DESIGN_MASK_PX, joystick_ids::DESIGN_KEY_PX);
	vtClient->set_auxiliary_input_model_identification_code(MODEL_IDENTIFICATION_CODE);
	vtClient->initialize(false); // без собствена нишка – update() се вика от on_periodic_update()
	isobus::CANHardwareInterface::get_periodic_update_event_dispatcher().add_listener(on_periodic_update);
	ESP_LOGI(TAG, "ISOBUS стартиран, %d бутона, пул %u B", joystick_ids::BUTTON_COUNT, static_cast<unsigned>(poolSize));

	bool wasConnected = false;
	bool canOk = check_can_bus();
	std::uint32_t lastCanCheckMs = now_ms();
	while (true)
	{
		const bool connected = vtConnected.load();
		if (connected && !wasConnected)
		{
			ESP_LOGI(TAG, "VT свързан");
		}
		else if (!connected && wasConnected)
		{
			ESP_LOGW(TAG, "VT прекъснат");
		}
		wasConnected = connected;

		const std::uint32_t now = now_ms();
		if ((now - lastCanCheckMs) >= 1000)
		{
			lastCanCheckMs = now;
			canOk = check_can_bus();
		}
		update_status_led(canOk, connected, now);
		vTaskDelay(pdMS_TO_TICKS(50));
	}
}
