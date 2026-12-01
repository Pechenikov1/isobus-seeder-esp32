#include "dm1.hpp"

#include "isobus/hardware_integration/can_hardware_interface.hpp"

namespace dm1
{
	namespace
	{
		using FMI = isobus::DiagnosticProtocol::FailureModeIdentifier;
		using Lamp = isobus::DiagnosticProtocol::LampStatus;

		const std::array<DtcDef, static_cast<std::size_t>(seeder::Alarm::Count)> DTCS = { {
		  { SPN_BASE + 0, FMI::MechanicalSystemNotResponding, Lamp::AmberWarningLampSolid }, // LiftTimeout
		  { SPN_BASE + 1, FMI::MechanicalSystemNotResponding, Lamp::AmberWarningLampSolid }, // LowerTimeout
		  { SPN_BASE + 2, FMI::MechanicalSystemNotResponding, Lamp::AmberWarningLampSolid }, // WingsInTimeout
		  { SPN_BASE + 3, FMI::MechanicalSystemNotResponding, Lamp::AmberWarningLampSolid }, // WingsOutTimeout
		  { SPN_BASE + 4, FMI::DataValidBelowNormalMostSevere, Lamp::AmberWarningLampSolid }, // HopperEmpty
		  { SPN_BASE + 5, FMI::ConditionExists, Lamp::AmberWarningLampSolid }, // BlockedLeft
		  { SPN_BASE + 6, FMI::ConditionExists, Lamp::AmberWarningLampSolid }, // BlockedRight
		  { SPN_BASE + 7, FMI::DataValidBelowNormalModeratelySevere, Lamp::AmberWarningLampSolid }, // FanLow
		  { SPN_BASE + 8, FMI::DataErratic, Lamp::AmberWarningLampSolid }, // LiftSensorsConflict
		  { SPN_BASE + 9, FMI::DataErratic, Lamp::AmberWarningLampSolid }, // WingSensorsConflict
		  { SPN_BASE + 10, FMI::AbnormalUpdateRate, Lamp::AmberWarningLampSolid }, // SpeedMissing
		} };
	} // namespace

	const std::array<DtcDef, static_cast<std::size_t>(seeder::Alarm::Count)> &table()
	{
		return DTCS;
	}

	void Dm1::start(std::shared_ptr<isobus::InternalControlFunction> internal, const char *softwareVersion, const char *serialNumber)
	{
		protocol = std::make_unique<isobus::DiagnosticProtocol>(internal);
		protocol->initialize();
		protocol->set_product_identification_code(serialNumber);
		protocol->set_product_identification_brand("Pechenikov");
		protocol->set_product_identification_model("ISOBUS seeder controller");
		protocol->set_software_id_field(0, softwareVersion);
		protocol->set_ecu_id_field(isobus::DiagnosticProtocol::ECUIdentificationFields::HardwareID, "Tractor_Controller_SMD");
		protocol->set_ecu_id_field(isobus::DiagnosticProtocol::ECUIdentificationFields::SerialNumber, serialNumber);
		protocol->set_ecu_id_field(isobus::DiagnosticProtocol::ECUIdentificationFields::ManufacturerName, "Pechenikov");

		auto &functionalities = protocol->ControlFunctionFunctionalitiesMessageInterface;
		functionalities.set_functionality_is_supported(isobus::ControlFunctionFunctionalities::Functionalities::MinimumControlFunction, 1, true);
		functionalities.set_functionality_is_supported(isobus::ControlFunctionFunctionalities::Functionalities::UniversalTerminalWorkingSet, 1, true);
		functionalities.set_functionality_is_supported(isobus::ControlFunctionFunctionalities::Functionalities::TaskControllerBasicClient, 1, true);
		functionalities.set_functionality_is_supported(isobus::ControlFunctionFunctionalities::Functionalities::TaskControllerSectionControlClient, 1, true);
		functionalities.set_task_controller_section_control_client_option_state(1, 2);

		isobus::DiagnosticProtocol *raw = protocol.get();
		isobus::CANHardwareInterface::get_periodic_update_event_dispatcher().add_listener([raw]() { raw->update(); });
	}

	void Dm1::set_alarms(std::uint32_t activeAlarms, bool stoppedInfo)
	{
		if (nullptr == protocol)
		{
			return;
		}
		if (stoppedInfo != lastStoppedInfo)
		{
			protocol->set_diagnostic_trouble_code_active(isobus::DiagnosticProtocol::DiagnosticTroubleCode(SPN_STOPPED_INFO, FMI::ConditionExists, Lamp::None), stoppedInfo);
			lastStoppedInfo = stoppedInfo;
		}
		if (activeAlarms == lastAlarms)
		{
			return;
		}
		const std::uint32_t changed = activeAlarms ^ lastAlarms;
		for (std::size_t i = 0; i < DTCS.size(); i++)
		{
			if (0 != (changed & (1u << i)))
			{
				const auto &d = DTCS[i];
				protocol->set_diagnostic_trouble_code_active(isobus::DiagnosticProtocol::DiagnosticTroubleCode(d.spn, d.fmi, d.lamp), 0 != (activeAlarms & (1u << i)));
			}
		}
		lastAlarms = activeAlarms;
	}
} // namespace dm1
