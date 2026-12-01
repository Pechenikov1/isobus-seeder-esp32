// Активни аларми -> DM1 (ISO 11783-12 / J1939-73). Терминалът и диагностичните уреди ги виждат като DTC.
#pragma once

#include "../logic/seeder_logic.hpp"

#include "isobus/isobus/isobus_diagnostic_protocol.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace dm1
{
	/// Собствени SPN (обхват за производителя 520192..524287): 520200 + номер на алармата
	constexpr std::uint32_t SPN_BASE = 520200;
	/// Информация (без лампа): тракторът е спрян, а автоматиката на края на нивата чака
	constexpr std::uint32_t SPN_STOPPED_INFO = SPN_BASE + 11;

	struct DtcDef
	{
		std::uint32_t spn;
		isobus::DiagnosticProtocol::FailureModeIdentifier fmi;
		isobus::DiagnosticProtocol::LampStatus lamp;
	};

	/// Таблица аларма -> DTC (индекс = seeder::Alarm)
	const std::array<DtcDef, static_cast<std::size_t>(seeder::Alarm::Count)> &table();

	class Dm1
	{
	public:
		void start(std::shared_ptr<isobus::InternalControlFunction> internal,
		           const char *softwareVersion,
		           const char *serialNumber);

		/// Синхронизира активните DTC с маската от аларми (вика се при промяна).
		/// stoppedInfo – информационен DTC без лампа („тракторът е спрян, автоматиката чака“).
		void set_alarms(std::uint32_t activeAlarms, bool stoppedInfo = false);

	private:
		std::unique_ptr<isobus::DiagnosticProtocol> protocol;
		std::uint32_t lastAlarms = 0;
		bool lastStoppedInfo = false;
	};
} // namespace dm1
