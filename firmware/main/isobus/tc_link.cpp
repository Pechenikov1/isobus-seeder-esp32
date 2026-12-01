#include "tc_link.hpp"

#include "isobus/isobus/can_constants.hpp"
#include "isobus/isobus/isobus_standard_data_description_indices.hpp"

#include <array>
#include <string>

namespace tc_link
{
	namespace
	{
		using isobus::DataDescriptionIndex;
		using PD = isobus::task_controller_object::DeviceProcessDataObject;
		using ElementType = isobus::task_controller_object::DeviceElementObject::Type;

		// Уникални номера на обектите в DDOP (Object ID)
		enum ObjectId : std::uint16_t
		{
			OBJ_DEVICE_ELEMENT = 1,
			OBJ_DEVICE_WORK_STATE = 2,
			OBJ_CONNECTOR = 3,
			OBJ_CONNECTOR_X = 4,
			OBJ_CONNECTOR_Y = 5,
			OBJ_CONNECTOR_TYPE = 6,
			OBJ_BOOM = 7,
			OBJ_BOOM_X = 8,
			OBJ_BOOM_Y = 9,
			OBJ_BOOM_Z = 10,
			OBJ_BOOM_WIDTH = 11,
			OBJ_SECTION_CONTROL_STATE = 12,
			OBJ_ACTUAL_CONDENSED = 13,
			OBJ_SETPOINT_CONDENSED = 14,
			OBJ_TURN_ON_TIME = 15,
			OBJ_TURN_OFF_TIME = 16,
			OBJ_SECTION1 = 20, ///< 20, 21
			OBJ_SECTION1_X = 22, ///< 22, 23
			OBJ_SECTION1_Y = 24, ///< 24, 25
			OBJ_SECTION1_WIDTH = 26, ///< 26, 27
			OBJ_PRESENTATION_MM = 100,
			OBJ_PRESENTATION_M = 101,
			OBJ_PRESENTATION_MS = 102,
		};

		constexpr std::uint8_t PROP_DEFAULT_SET = static_cast<std::uint8_t>(PD::PropertiesBit::MemberOfDefaultSet);
		constexpr std::uint8_t PROP_SETTABLE = static_cast<std::uint8_t>(PD::PropertiesBit::Settable);
		constexpr std::uint8_t TRIG_ON_CHANGE = static_cast<std::uint8_t>(PD::AvailableTriggerMethods::OnChange);
		constexpr std::uint8_t TRIG_TIME = static_cast<std::uint8_t>(PD::AvailableTriggerMethods::TimeInterval);

		/// Тип на прикачването (DDI 157): 3 = навесна на трите точки (ISO 730)
		constexpr std::int32_t CONNECTOR_TYPE_3POINT_MOUNTED = 3;

		constexpr std::uint16_t ddi(DataDescriptionIndex d)
		{
			return static_cast<std::uint16_t>(d);
		}

		/// Кратък отпечатък (7 знака) – TC презарежда DDOP само ако той се промени
		std::string structure_label(std::int32_t widthMm, std::int32_t offsetXMm, std::int32_t turnOnMs, std::int32_t turnOffMs, const char *softwareVersion)
		{
			std::uint32_t h = 2166136261u;
			auto mix = [&h](std::uint32_t v) {
				for (int i = 0; i < 4; i++)
				{
					h ^= (v >> (8 * i)) & 0xFF;
					h *= 16777619u;
				}
			};
			mix(static_cast<std::uint32_t>(widthMm));
			mix(static_cast<std::uint32_t>(offsetXMm));
			mix(static_cast<std::uint32_t>(turnOnMs));
			mix(static_cast<std::uint32_t>(turnOffMs));
			for (const char *p = softwareVersion; (nullptr != p) && (0 != *p); p++)
			{
				mix(static_cast<unsigned char>(*p));
			}
			static const char HEX[] = "0123456789ABCDEF";
			std::string label = "S";
			for (int i = 0; i < 6; i++)
			{
				label += HEX[(h >> (4 * i)) & 0x0F];
			}
			return label;
		}
	} // namespace

	std::uint32_t encode_condensed(const bool *sections, std::uint8_t count)
	{
		std::uint32_t value = 0;
		for (std::uint8_t i = 0; i < 16; i++)
		{
			std::uint32_t state = 0x03; // няма такава секция
			if (i < count)
			{
				state = sections[i] ? 0x01 : 0x00;
			}
			value |= state << (2 * i);
		}
		return value;
	}

	bool decode_condensed_section(std::uint32_t value, std::uint8_t index)
	{
		return 0x01 == ((value >> (2 * index)) & 0x03);
	}

	bool build_ddop(isobus::DeviceDescriptorObjectPool &ddop,
	                std::uint64_t clientName,
	                std::int32_t widthMm,
	                std::int32_t offsetXMm,
	                std::int32_t turnOnMs,
	                std::int32_t turnOffMs,
	                bool languageBg,
	                const char *softwareVersion,
	                const char *serialNumber)
	{
		ddop.clear();
		bool ok = true;

		// Локализация: език, десетична запетая/точка, 24 ч, ддммгггг, метрични единици
		const std::array<std::uint8_t, 7> localization = languageBg ? std::array<std::uint8_t, 7>{ 'b', 'g', 0x00, 0x00, 0x00, 0x00, 0xFF } :
		                                                              std::array<std::uint8_t, 7>{ 'e', 'n', 0x40, 0x00, 0x00, 0x00, 0xFF };

		ok &= ddop.add_device("Pneumatic seeder", softwareVersion, serialNumber, structure_label(widthMm, offsetXMm, turnOnMs, turnOffMs, softwareVersion), localization, std::vector<std::uint8_t>(), clientName);

		// Основен елемент
		ok &= ddop.add_device_element("Seeder", ELEMENT_DEVICE, 0, ElementType::Device, OBJ_DEVICE_ELEMENT);
		ok &= ddop.add_device_process_data("Actual Work State", ddi(DataDescriptionIndex::ActualWorkState), isobus::NULL_OBJECT_ID, PROP_DEFAULT_SET, TRIG_ON_CHANGE, OBJ_DEVICE_WORK_STATE);

		// Точка на прикачване (референтната точка на машината)
		ok &= ddop.add_device_element("Connector", ELEMENT_CONNECTOR, OBJ_DEVICE_ELEMENT, ElementType::Connector, OBJ_CONNECTOR);
		ok &= ddop.add_device_process_data("Connector X", ddi(DataDescriptionIndex::DeviceElementOffsetX), OBJ_PRESENTATION_MM, PROP_SETTABLE, 0, OBJ_CONNECTOR_X);
		ok &= ddop.add_device_process_data("Connector Y", ddi(DataDescriptionIndex::DeviceElementOffsetY), OBJ_PRESENTATION_MM, PROP_SETTABLE, 0, OBJ_CONNECTOR_Y);
		ok &= ddop.add_device_property("Type", CONNECTOR_TYPE_3POINT_MOUNTED, ddi(DataDescriptionIndex::ConnectorType), isobus::NULL_OBJECT_ID, OBJ_CONNECTOR_TYPE);

		// Работен орган (boom) – всички отмествания са спрямо референтната точка (прикачването)
		ok &= ddop.add_device_element("Boom", ELEMENT_BOOM, OBJ_DEVICE_ELEMENT, ElementType::Function, OBJ_BOOM);
		ok &= ddop.add_device_property("Offset X", offsetXMm, ddi(DataDescriptionIndex::DeviceElementOffsetX), OBJ_PRESENTATION_MM, OBJ_BOOM_X);
		ok &= ddop.add_device_property("Offset Y", 0, ddi(DataDescriptionIndex::DeviceElementOffsetY), OBJ_PRESENTATION_MM, OBJ_BOOM_Y);
		ok &= ddop.add_device_property("Offset Z", 0, ddi(DataDescriptionIndex::DeviceElementOffsetZ), OBJ_PRESENTATION_MM, OBJ_BOOM_Z);
		ok &= ddop.add_device_process_data("Working Width", ddi(DataDescriptionIndex::ActualWorkingWidth), OBJ_PRESENTATION_M, PROP_DEFAULT_SET, TRIG_ON_CHANGE, OBJ_BOOM_WIDTH);
		ok &= ddop.add_device_process_data("Section Control State", ddi(DataDescriptionIndex::SectionControlState), isobus::NULL_OBJECT_ID, PROP_DEFAULT_SET | PROP_SETTABLE, TRIG_ON_CHANGE | TRIG_TIME, OBJ_SECTION_CONTROL_STATE);
		ok &= ddop.add_device_process_data("Actual Work State 1-16", ddi(DataDescriptionIndex::ActualCondensedWorkState1_16), isobus::NULL_OBJECT_ID, PROP_DEFAULT_SET, TRIG_ON_CHANGE | TRIG_TIME, OBJ_ACTUAL_CONDENSED);
		ok &= ddop.add_device_process_data("Setpoint Work State 1-16", ddi(DataDescriptionIndex::SetpointCondensedWorkState1_16), isobus::NULL_OBJECT_ID, PROP_DEFAULT_SET | PROP_SETTABLE, TRIG_ON_CHANGE, OBJ_SETPOINT_CONDENSED);
		// Изпреварване: TC праща „ВКЛ“ turnOnMs преди линията (сеялката го ползва, за да се спусне навреме)
		ok &= ddop.add_device_property("Turn On Time", turnOnMs, ddi(DataDescriptionIndex::SCSetpointTurnOnTime), OBJ_PRESENTATION_MS, OBJ_TURN_ON_TIME);
		ok &= ddop.add_device_property("Turn Off Time", turnOffMs, ddi(DataDescriptionIndex::SCSetpointTurnOffTime), OBJ_PRESENTATION_MS, OBJ_TURN_OFF_TIME);

		// Секции: 1 = лява, 2 = дясна (по посоката на движение, Y > 0 надясно)
		const std::int32_t sectionWidth = widthMm / NUMBER_OF_SECTIONS;
		for (std::uint8_t i = 0; i < NUMBER_OF_SECTIONS; i++)
		{
			const std::int32_t offsetY = (-widthMm / 2) + (i * sectionWidth) + (sectionWidth / 2);
			ok &= ddop.add_device_element((0 == i) ? "Section left" : "Section right", ELEMENT_SECTION1 + i, OBJ_BOOM, ElementType::Section, OBJ_SECTION1 + i);
			ok &= ddop.add_device_property("Offset X", offsetXMm, ddi(DataDescriptionIndex::DeviceElementOffsetX), OBJ_PRESENTATION_MM, OBJ_SECTION1_X + i);
			ok &= ddop.add_device_property("Offset Y", offsetY, ddi(DataDescriptionIndex::DeviceElementOffsetY), OBJ_PRESENTATION_MM, OBJ_SECTION1_Y + i);
			ok &= ddop.add_device_property("Width", sectionWidth, ddi(DataDescriptionIndex::ActualWorkingWidth), OBJ_PRESENTATION_M, OBJ_SECTION1_WIDTH + i);
		}

		ok &= ddop.add_device_value_presentation("mm", 0, 1.0f, 0, OBJ_PRESENTATION_MM);
		ok &= ddop.add_device_value_presentation("m", 0, 0.001f, 2, OBJ_PRESENTATION_M);
		ok &= ddop.add_device_value_presentation("ms", 0, 1.0f, 0, OBJ_PRESENTATION_MS);

		if (!ok)
		{
			return false;
		}

		auto element = [&ddop](std::uint16_t id) {
			return std::static_pointer_cast<isobus::task_controller_object::DeviceElementObject>(ddop.get_object_by_id(id));
		};

		element(OBJ_DEVICE_ELEMENT)->add_reference_to_child_object(OBJ_DEVICE_WORK_STATE);

		auto connector = element(OBJ_CONNECTOR);
		connector->add_reference_to_child_object(OBJ_CONNECTOR_X);
		connector->add_reference_to_child_object(OBJ_CONNECTOR_Y);
		connector->add_reference_to_child_object(OBJ_CONNECTOR_TYPE);

		auto boom = element(OBJ_BOOM);
		for (std::uint16_t child : { OBJ_BOOM_X, OBJ_BOOM_Y, OBJ_BOOM_Z, OBJ_BOOM_WIDTH, OBJ_SECTION_CONTROL_STATE, OBJ_ACTUAL_CONDENSED, OBJ_SETPOINT_CONDENSED, OBJ_TURN_ON_TIME, OBJ_TURN_OFF_TIME })
		{
			boom->add_reference_to_child_object(child);
		}

		for (std::uint8_t i = 0; i < NUMBER_OF_SECTIONS; i++)
		{
			auto section = element(OBJ_SECTION1 + i);
			section->add_reference_to_child_object(OBJ_SECTION1_X + i);
			section->add_reference_to_child_object(OBJ_SECTION1_Y + i);
			section->add_reference_to_child_object(OBJ_SECTION1_WIDTH + i);
		}
		return true;
	}

	void TcLink::start(std::shared_ptr<isobus::PartneredControlFunction> tcPartner,
	                   std::shared_ptr<isobus::InternalControlFunction> internal,
	                   std::shared_ptr<isobus::PartneredControlFunction> vtPartner,
	                   const seeder::Params &params,
	                   const char *softwareVersion,
	                   const char *serialNumber)
	{
		widthMm = params.get(seeder::ParamId::WidthMm);
		ddop = std::make_shared<isobus::DeviceDescriptorObjectPool>();
		const bool bg = (0 == params.get(seeder::ParamId::Language));
		if (!build_ddop(*ddop,
		                internal->get_NAME().get_full_name(),
		                widthMm,
		                params.get(seeder::ParamId::OffsetXMm),
		                params.get(seeder::ParamId::TcLeadMs),
		                params.get(seeder::ParamId::TcOffMs),
		                bg,
		                softwareVersion,
		                serialNumber))
		{
			return;
		}

		client = std::make_shared<isobus::TaskControllerClient>(tcPartner, internal, vtPartner);
		client->configure(ddop,
		                  1, // гредове (booms)
		                  NUMBER_OF_SECTIONS, // секции
		                  0, // канали за позиционен контрол
		                  true, // документиране (TC-BAS)
		                  false, // TC-GEO без позиционен контрол
		                  false, // TC-GEO с позиционен контрол
		                  false, // peer control
		                  true); // контрол на секциите (TC-SC)
		client->add_request_value_callback(&TcLink::request_value, this);
		client->add_value_command_callback(&TcLink::value_command, this);
		client->initialize(true);
	}

	int TcLink::take_section_control_request()
	{
		return sectionControlRequest.exchange(-1);
	}

	bool TcLink::connected() const
	{
		return (nullptr != client) && client->get_is_connected();
	}

	seeder::TcInput TcLink::input()
	{
		seeder::TcInput in;
		in.connected = connected();
		if (in.connected && !wasConnected)
		{
			setpointCondensed.store(0); // нова връзка – секциите са изключени, докато TC не ги включи
			published = false;
		}
		wasConnected = in.connected;
		if (in.connected)
		{
			const std::uint32_t sp = setpointCondensed.load();
			for (std::uint8_t i = 0; i < NUMBER_OF_SECTIONS; i++)
			{
				in.section[i] = decode_condensed_section(sp, i);
			}
		}
		return in;
	}

	void TcLink::publish(const seeder::Outputs &out, seeder::Mode mode)
	{
		if (nullptr == client)
		{
			return;
		}
		const std::uint32_t actual = encode_condensed(out.clutch, NUMBER_OF_SECTIONS);
		const bool isWorking = out.clutch[0] || out.clutch[1];
		const bool isAuto = (seeder::Mode::Auto == mode);

		const bool actualChanged = (actualCondensed.exchange(actual) != actual);
		const bool workingChanged = (working.exchange(isWorking) != isWorking);
		const bool modeChanged = (autoMode.exchange(isAuto) != isAuto);

		if (!connected())
		{
			return;
		}
		if (actualChanged || !published)
		{
			client->on_value_changed_trigger(ELEMENT_BOOM, ddi(DataDescriptionIndex::ActualCondensedWorkState1_16));
		}
		if (workingChanged || !published)
		{
			client->on_value_changed_trigger(ELEMENT_DEVICE, ddi(DataDescriptionIndex::ActualWorkState));
		}
		if (modeChanged || !published)
		{
			client->on_value_changed_trigger(ELEMENT_BOOM, ddi(DataDescriptionIndex::SectionControlState));
		}
		published = true;
	}

	bool TcLink::request_value(std::uint16_t, std::uint16_t requestedDdi, std::int32_t &value, void *selfPtr)
	{
		auto self = static_cast<TcLink *>(selfPtr);
		switch (requestedDdi)
		{
			case ddi(DataDescriptionIndex::ActualWorkState):
				value = self->working.load() ? 1 : 0;
				break;
			case ddi(DataDescriptionIndex::ActualWorkingWidth):
				value = self->widthMm;
				break;
			case ddi(DataDescriptionIndex::SectionControlState):
				value = self->autoMode.load() ? 1 : 0;
				break;
			case ddi(DataDescriptionIndex::ActualCondensedWorkState1_16):
				value = static_cast<std::int32_t>(self->actualCondensed.load());
				break;
			case ddi(DataDescriptionIndex::SetpointCondensedWorkState1_16):
				value = static_cast<std::int32_t>(self->setpointCondensed.load());
				break;
			default:
				value = 0;
				break;
		}
		return true;
	}

	bool TcLink::value_command(std::uint16_t, std::uint16_t commandedDdi, std::int32_t value, void *selfPtr)
	{
		auto self = static_cast<TcLink *>(selfPtr);
		switch (commandedDdi)
		{
			case ddi(DataDescriptionIndex::SetpointCondensedWorkState1_16):
				self->setpointCondensed.store(static_cast<std::uint32_t>(value));
				break;
			case ddi(DataDescriptionIndex::SectionControlState):
				self->sectionControlRequest.store((0 != value) ? 1 : 0);
				break;
			default:
				break;
		}
		return true;
	}
} // namespace tc_link
