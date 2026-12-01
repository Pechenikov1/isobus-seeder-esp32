#include "isobus_app.hpp"

#include "../app_events.hpp"
#include "../board.hpp"
#include "../io.hpp"
#include "../settings.hpp"
#include "../vt_ids.hpp"
#include "speed_source.hpp"

#include "isobus/hardware_integration/can_hardware_interface.hpp"
#include "isobus/hardware_integration/twai_plugin.hpp"
#include "isobus/isobus/can_NAME.hpp"
#include "isobus/isobus/can_constants.hpp"
#include "isobus/isobus/can_network_manager.hpp"
#include "isobus/isobus/can_partnered_control_function.hpp"
#include "isobus/isobus/can_stack_logger.hpp"
#include "isobus/isobus/isobus_virtual_terminal_client.hpp"

#include "driver/twai.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "joystick_protocol.hpp"

#include <atomic>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

extern "C" const std::uint8_t pool_bg_start[] asm("_binary_object_pool_bg_iop_start");
extern "C" const std::uint8_t pool_bg_end[] asm("_binary_object_pool_bg_iop_end");
extern "C" const std::uint8_t pool_en_start[] asm("_binary_object_pool_en_iop_start");
extern "C" const std::uint8_t pool_en_end[] asm("_binary_object_pool_en_iop_end");

namespace isobus_app
{
	namespace
	{
		constexpr const char *TAG = "isobus";

		/// Код на производител. 1407 е тестовият код от примерите на AgIsoStack++.
		/// За серийно производство се взема собствен код от AEF/SAE.
		constexpr std::uint16_t MANUFACTURER_CODE = 1407;

		// TWAIPlugin пази указатели към тези структури – трябва да са статични
		twai_general_config_t twaiGeneral = TWAI_GENERAL_CONFIG_DEFAULT(board::CAN_TX_PIN, board::CAN_RX_PIN, TWAI_MODE_NORMAL);
		twai_timing_config_t twaiTiming = TWAI_TIMING_CONFIG_250KBITS(); // ISOBUS = 250 kbit/s
		twai_filter_config_t twaiFilter = TWAI_FILTER_CONFIG_ACCEPT_ALL();

		std::shared_ptr<isobus::CANHardwarePlugin> canDriver;
		std::shared_ptr<isobus::InternalControlFunction> internalCf;
		std::shared_ptr<isobus::PartneredControlFunction> vtPartner;
		std::shared_ptr<isobus::PartneredControlFunction> tcPartner;
		std::shared_ptr<isobus::VirtualTerminalClient> vtClient;
		tc_link::TcLink tcLink;
		dm1::Dm1 dm1Instance;
		char serialNumber[16] = "0";

		// Диагностика на шината: кадри по адрес на изпращача (за лога)
		std::atomic<std::uint16_t> framesBySource[256];
		std::atomic<std::uint32_t> framesTotal{ 0 };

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

		class VtSink : public ui::Sink
		{
		public:
			bool change_string(std::uint16_t objectId, const std::string &vtEncoded) override
			{
				return vt_connected() && vtClient->send_change_string_value(objectId, vtEncoded);
			}
			bool change_number(std::uint16_t objectId, std::uint32_t value) override
			{
				return vt_connected() && vtClient->send_change_numeric_value(objectId, value);
			}
			bool change_background(std::uint16_t objectId, std::uint8_t colour) override
			{
				return vt_connected() && vtClient->send_change_background_colour(objectId, colour);
			}
			bool change_active_mask(std::uint16_t maskId) override
			{
				return vt_connected() && vtClient->send_change_active_mask(vt_ids::WORKING_SET, maskId);
			}
			bool change_fill_colour(std::uint16_t fillAttributesId, std::uint8_t colour) override
			{
				return vt_connected() &&
				  vtClient->send_change_fill_attributes(fillAttributesId,
				                                        isobus::VirtualTerminalClient::FillType::FillWithSpecifiedColourInFillColourAttribute,
				                                        colour,
				                                        isobus::NULL_OBJECT_ID);
			}
			bool change_line(std::uint16_t lineAttributesId, std::uint8_t colour, std::uint8_t width) override
			{
				return vt_connected() && vtClient->send_change_line_attributes(lineAttributesId, colour, width, 0xFFFF);
			}
			bool set_visible(std::uint16_t objectId, bool visible) override
			{
				return vt_connected() &&
				  vtClient->send_hide_show_object(objectId,
				                                  visible ? isobus::VirtualTerminalClient::HideShowObjectCommand::ShowObject :
				                                            isobus::VirtualTerminalClient::HideShowObjectCommand::HideObject);
			}
			bool move_child(std::uint16_t objectId, std::uint16_t parentId, std::int16_t x, std::int16_t y) override
			{
				// autoScale: координатите се мащабират за терминала, както и самият пул
				return vt_connected() &&
				  vtClient->send_change_child_position(objectId, parentId, static_cast<std::uint16_t>(x), static_cast<std::uint16_t>(y), true);
			}
			bool change_font_colour(std::uint16_t fontId, std::uint8_t colour, std::uint8_t size, std::uint8_t type) override
			{
				return vt_connected() &&
				  vtClient->send_change_font_attributes(fontId, colour, static_cast<isobus::VirtualTerminalClient::FontSize>(size), type, 0);
			}
		};
		VtSink vtSinkInstance;

		/// Етикет на версията на пула (7 знака). При всяка промяна на пула е различен,
		/// за да не зареди терминалът стар запис от паметта си.
		std::string pool_version(char prefix, const std::uint8_t *data, std::size_t size)
		{
			std::uint32_t h = 2166136261u;
			for (std::size_t i = 0; i < size; i++)
			{
				h = (h ^ data[i]) * 16777619u;
			}
			char text[8];
			std::snprintf(text, sizeof(text), "%c%06X", prefix, static_cast<unsigned>(h & 0xFFFFFF));
			return std::string(text, 7);
		}

		void on_soft_key(const isobus::VirtualTerminalClient::VTKeyEvent &event)
		{
			if (isobus::VirtualTerminalClient::KeyActivationCode::ButtonPressedOrLatched == event.keyEvent)
			{
				app_events::post({ app_events::Type::SoftKey, event.objectID, 0 });
			}
		}

		void on_numeric_change(const isobus::VirtualTerminalClient::VTChangeNumericValueEvent &event)
		{
			app_events::post({ app_events::Type::NumericChange, event.objectID, event.value });
		}

		// --- AUX-N функции

		void on_aux_function(const isobus::VirtualTerminalClient::AuxiliaryFunctionEvent &event)
		{
			app_events::post({ app_events::Type::AuxFunction, event.function.functionObjectID, event.value1 });
		}

		void on_aux_assignment_failure(const isobus::VirtualTerminalClient::AuxiliaryAssignmentFailureEvent &)
		{
			ESP_LOGW(TAG, "Терминалът отказа запазеното задаване на AUX-N бутоните");
			app_events::post({ app_events::Type::AuxAssignmentFailed, 0, 0 });
		}

		/// Запазено задаване на бутоните (едно входно устройство – джойстикът)
		struct StoredAuxAssignment
		{
			std::uint64_t deviceName;
			std::uint16_t modelCode;
			std::uint8_t count;
			struct Entry
			{
				std::uint16_t function;
				std::uint16_t input;
				std::uint8_t type;
			} entries[16];
		};
		constexpr const char *AUX_STORAGE_KEY = "aux_pref";

		std::vector<isobus::VirtualTerminalClient::AssignedAuxiliaryFunction> load_aux_assignment(std::uint64_t deviceName, std::uint16_t modelCode, void *)
		{
			std::vector<isobus::VirtualTerminalClient::AssignedAuxiliaryFunction> result;
			StoredAuxAssignment stored;
			std::memset(&stored, 0, sizeof(stored));
			if ((sizeof(stored) == settings::load_blob(AUX_STORAGE_KEY, &stored, sizeof(stored))) &&
			    (stored.deviceName == deviceName) && (stored.modelCode == modelCode))
			{
				for (std::uint8_t i = 0; (i < stored.count) && (i < 16); i++)
				{
					result.push_back({ stored.entries[i].function,
					                   stored.entries[i].input,
					                   static_cast<isobus::VirtualTerminalClient::AuxiliaryTypeTwoFunctionType>(stored.entries[i].type) });
				}
			}
			return result;
		}

		void store_aux_assignment(std::uint64_t deviceName,
		                          std::uint16_t modelCode,
		                          const std::vector<isobus::VirtualTerminalClient::AssignedAuxiliaryFunction> &assignments,
		                          void *)
		{
			StoredAuxAssignment stored;
			std::memset(&stored, 0, sizeof(stored));
			stored.deviceName = deviceName;
			stored.modelCode = modelCode;
			for (const auto &a : assignments)
			{
				if (stored.count >= 16)
				{
					break;
				}
				stored.entries[stored.count].function = a.functionObjectID;
				stored.entries[stored.count].input = a.inputObjectID;
				stored.entries[stored.count].type = static_cast<std::uint8_t>(a.functionType);
				stored.count++;
			}
			settings::save_blob(AUX_STORAGE_KEY, &stored, sizeof(stored));
			ESP_LOGI(TAG, "Запазено задаване на %u AUX-N бутона", static_cast<unsigned>(stored.count));
		}

		// --- пряк режим на джойстика (собствено съобщение до всички)

		void on_joystick_message(const isobus::CANMessage &message, void *)
		{
			joystick_protocol::State state;
			const auto &data = message.get_data();
			if (joystick_protocol::decode(data.data(), data.size(), state))
			{
				app_events::post({ app_events::Type::JoystickState, 0, static_cast<std::uint32_t>(state.buttons) | (static_cast<std::uint32_t>(state.count) << 16) });
			}
		}
	} // namespace

	bool start(const seeder::Params &params, texts::Lang lang, const char *softwareVersion)
	{
		isobus::CANStackLogger::set_can_stack_logger_sink(&logger);
		isobus::CANStackLogger::set_log_level(isobus::CANStackLogger::LoggingLevel::Info);

		twaiGeneral.rx_queue_len = 40;
		twaiGeneral.tx_queue_len = 20;
		canDriver = std::make_shared<isobus::TWAIPlugin>(&twaiGeneral, &twaiTiming, &twaiFilter);
		isobus::CANHardwareInterface::set_number_of_can_channels(1);
		isobus::CANHardwareInterface::assign_can_channel_frame_handler(0, canDriver);
		isobus::CANHardwareInterface::get_can_frame_received_event_dispatcher().add_listener([](const isobus::CANMessageFrame &frame) {
			io::note_can_activity();
			framesTotal.fetch_add(1, std::memory_order_relaxed);
			if (frame.isExtendedFrame)
			{
				framesBySource[frame.identifier & 0xFF].fetch_add(1, std::memory_order_relaxed);
			}
		});
		isobus::CANHardwareInterface::get_can_frame_transmitted_event_dispatcher().add_listener([](const isobus::CANMessageFrame &) { io::note_can_activity(); });
		if (!isobus::CANHardwareInterface::start() || !canDriver->get_is_valid())
		{
			ESP_LOGE(TAG, "CAN драйверът не стартира");
			return false;
		}

		// Уникален номер от MAC адреса
		std::uint8_t mac[6] = {};
		esp_efuse_mac_get_default(mac);
		const std::uint32_t identity = ((static_cast<std::uint32_t>(mac[3]) << 16) | (mac[4] << 8) | mac[5]) & 0x1FFFFF;
		std::snprintf(serialNumber, sizeof(serialNumber), "%02X%02X%02X%02X%02X%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

		isobus::NAME name(0);
		name.set_arbitrary_address_capable(true);
		name.set_industry_group(static_cast<std::uint8_t>(isobus::NAME::IndustryGroup::AgriculturalAndForestryEquipment));
		name.set_device_class(static_cast<std::uint8_t>(isobus::NAME::DeviceClass::PlanterSeeder));
		name.set_device_class_instance(0);
		name.set_function_code(static_cast<std::uint8_t>(isobus::NAME::Function::SectionOnOffControl));
		name.set_function_instance(0);
		name.set_ecu_instance(0);
		name.set_identity_number(identity);
		name.set_manufacturer_code(MANUFACTURER_CODE);

		internalCf = isobus::CANNetworkManager::CANNetwork.create_internal_control_function(name, 0);

		const std::vector<isobus::NAMEFilter> vtFilters = {
			isobus::NAMEFilter(isobus::NAME::NAMEParameters::FunctionCode, static_cast<std::uint8_t>(isobus::NAME::Function::VirtualTerminal)),
			isobus::NAMEFilter(isobus::NAME::NAMEParameters::FunctionInstance, 0),
		};
		const std::vector<isobus::NAMEFilter> tcFilters = {
			isobus::NAMEFilter(isobus::NAME::NAMEParameters::FunctionCode, static_cast<std::uint8_t>(isobus::NAME::Function::TaskController)),
			isobus::NAMEFilter(isobus::NAME::NAMEParameters::FunctionInstance, 0),
		};
		vtPartner = isobus::CANNetworkManager::CANNetwork.create_partnered_control_function(0, vtFilters);
		tcPartner = isobus::CANNetworkManager::CANNetwork.create_partnered_control_function(0, tcFilters);

		// --- Virtual Terminal
		const bool bg = (texts::Lang::Bg == lang);
		const std::uint8_t *pool = bg ? pool_bg_start : pool_en_start;
		const std::size_t poolSize = bg ? (pool_bg_end - pool_bg_start) : (pool_en_end - pool_en_start);
		vtClient = std::make_shared<isobus::VirtualTerminalClient>(vtPartner, internalCf);
		vtClient->set_object_pool(0, pool, static_cast<std::uint32_t>(poolSize), pool_version(bg ? 'B' : 'E', pool, poolSize));
		vtClient->set_object_pool_scaling(0, vt_ids::DESIGN_MASK_PX, vt_ids::DESIGN_KEY_PX);
		vtClient->get_vt_soft_key_event_dispatcher().add_listener(on_soft_key);
		vtClient->get_vt_button_event_dispatcher().add_listener(on_soft_key);
		vtClient->get_vt_change_numeric_value_event_dispatcher().add_listener(on_numeric_change);
		vtClient->get_auxiliary_function_event_dispatcher().add_listener(on_aux_function);
		vtClient->get_auxiliary_assignment_failure_event_dispatcher().add_listener(on_aux_assignment_failure);
		vtClient->set_auxiliary_assignment_callbacks(load_aux_assignment, store_aux_assignment, nullptr);
		vtClient->set_auxiliary_functions_enabled(true);
		vtClient->initialize(true);

		// Пряк режим на джойстика: кадрите се приемат винаги, а главният цикъл ги ползва само при настройка „пряк“
		isobus::CANNetworkManager::CANNetwork.add_global_parameter_group_number_callback(joystick_protocol::PGN, on_joystick_message, nullptr);

		// Скорост на трактора (MSS / GBSD / WBSD / 65256) – за разстоянията на края на нивата
		speed_source::start();

		// --- Task Controller и диагностика
		tcLink.start(tcPartner, internalCf, vtPartner, params, softwareVersion, serialNumber);
		dm1Instance.start(internalCf, softwareVersion, serialNumber);

		ESP_LOGI(TAG, "ISOBUS стартиран, сериен номер %s, пул %s (%u B)", serialNumber, bg ? "BG" : "EN", static_cast<unsigned>(poolSize));
		return true;
	}

	ui::Sink &vt_sink()
	{
		return vtSinkInstance;
	}

	bool vt_connected()
	{
		return (nullptr != vtClient) && vtClient->get_is_connected();
	}

	tc_link::TcLink &tc()
	{
		return tcLink;
	}

	dm1::Dm1 &diagnostics()
	{
		return dm1Instance;
	}

	void log_bus_diagnostics()
	{
		twai_status_info_t status = {};
		twai_get_status_info(&status);
		static const char *const STATES[] = { "STOPPED", "RUNNING", "BUS_OFF", "RECOVERING" };
		char sources[200] = "";
		std::size_t used = 0;
		for (int sa = 0; sa < 256; sa++)
		{
			const std::uint16_t n = framesBySource[sa].exchange(0, std::memory_order_relaxed);
			if ((0 != n) && (used < sizeof(sources) - 16))
			{
				used += std::snprintf(sources + used, sizeof(sources) - used, " %02X:%u", sa, static_cast<unsigned>(n));
			}
		}
		const unsigned myAddress = (nullptr != internalCf) ? internalCf->get_address() : 0xFE;
		ESP_LOGI(TAG,
		         "Шина: %s, моят адрес %02X, TEC=%lu REC=%lu, загубени RX=%lu, грешки шина=%lu, приети %lu кадъра, по адрес [адрес:брой]:%s",
		         STATES[status.state & 3],
		         myAddress,
		         static_cast<unsigned long>(status.tx_error_counter),
		         static_cast<unsigned long>(status.rx_error_counter),
		         static_cast<unsigned long>(status.rx_missed_count + status.rx_overrun_count),
		         static_cast<unsigned long>(status.bus_error_count),
		         static_cast<unsigned long>(framesTotal.exchange(0, std::memory_order_relaxed)),
		         (0 != used) ? sources : " няма");
	}

	void check_can_bus()
	{
		twai_status_info_t status = {};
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
		}
	}
} // namespace isobus_app
