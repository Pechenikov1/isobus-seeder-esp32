// Task Controller клиент (TC-SC): описание на сеялката (DDOP) и обмен на състоянието на секциите.
#pragma once

#include "../logic/seeder_logic.hpp"

#include "isobus/isobus/isobus_device_descriptor_object_pool.hpp"
#include "isobus/isobus/isobus_task_controller_client.hpp"

#include <atomic>
#include <cstdint>
#include <memory>

namespace tc_link
{
	/// Номера на елементите в DDOP (Element Number)
	constexpr std::uint16_t ELEMENT_DEVICE = 0;
	constexpr std::uint16_t ELEMENT_CONNECTOR = 1;
	constexpr std::uint16_t ELEMENT_BOOM = 2;
	constexpr std::uint16_t ELEMENT_SECTION1 = 3;
	constexpr std::uint8_t NUMBER_OF_SECTIONS = 2;

	/// Създава DDOP за сеялка с 2 секции. Чиста функция – тества се и на компютър.
	/// widthMm – обща работна ширина, offsetXMm – ботушите спрямо точката на прикачване (назад < 0),
	/// languageBg – локализация на TC (bg/en, метрични единици).
	/// turnOnMs / turnOffMs – изпреварване на TC при включване/изключване на секция (DDI 205/206).
	bool build_ddop(isobus::DeviceDescriptorObjectPool &ddop,
	                std::uint64_t clientName,
	                std::int32_t widthMm,
	                std::int32_t offsetXMm,
	                std::int32_t turnOnMs,
	                std::int32_t turnOffMs,
	                bool languageBg,
	                const char *softwareVersion,
	                const char *serialNumber);

	class TcLink
	{
	public:
		void start(std::shared_ptr<isobus::PartneredControlFunction> tcPartner,
		           std::shared_ptr<isobus::InternalControlFunction> client,
		           std::shared_ptr<isobus::PartneredControlFunction> vtPartner,
		           const seeder::Params &params,
		           const char *softwareVersion,
		           const char *serialNumber);

		/// Желаните от TC секции. При липса на връзка – всички изключени.
		seeder::TcInput input();

		/// Изпраща актуалното състояние към TC, когато се промени (вика се от управляващата задача).
		void publish(const seeder::Outputs &out, seeder::Mode mode);

		bool connected() const;

		/// TC е превключил контрола на секциите: 1 = авто, 0 = ръчно, -1 = няма нова заявка.
		int take_section_control_request();

	private:
		static bool request_value(std::uint16_t element, std::uint16_t ddi, std::int32_t &value, void *self);
		static bool value_command(std::uint16_t element, std::uint16_t ddi, std::int32_t value, void *self);

		std::shared_ptr<isobus::TaskControllerClient> client;
		std::shared_ptr<isobus::DeviceDescriptorObjectPool> ddop;
		std::int32_t widthMm = 0;

		std::atomic<std::uint32_t> setpointCondensed{ 0 };
		std::atomic<std::uint32_t> actualCondensed{ 0 };
		std::atomic<bool> working{ false };
		std::atomic<bool> autoMode{ false };
		std::atomic<int> sectionControlRequest{ -1 };
		bool wasConnected = false;
		bool published = false;
	};

	/// Кондензирано състояние на секциите (DDI 161/290): 2 бита на секция, 0 = изкл, 1 = вкл, 3 = няма секция.
	std::uint32_t encode_condensed(const bool *sections, std::uint8_t count);
	bool decode_condensed_section(std::uint32_t value, std::uint8_t index);
} // namespace tc_link
