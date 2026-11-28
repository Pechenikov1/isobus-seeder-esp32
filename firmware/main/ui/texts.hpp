// Текстове за VT екрана по време на работа (български и английски) и прекодиране за терминала.
// Чист C++ – тества се и на компютър.
#pragma once

#include "../logic/seeder_logic.hpp"

#include <cstdint>
#include <string>

namespace texts
{
	enum class Lang : std::uint8_t
	{
		Bg = 0,
		En = 1
	};

	enum class Id : std::uint8_t
	{
		ModeAuto,
		ModeManual,
		TcConnected,
		TcNone,
		PosRaised,
		PosLowered,
		PosMiddle,
		PosLifting,
		PosLowering,
		PosSensorError,
		WingsIn,
		WingsOut,
		WingsMiddle,
		WingsFolding,
		WingsUnfolding,
		SeqManual,
		SeqIdle,
		SeqWorking,
		SeqWaitA,
		SeqLifting,
		SeqTurning,
		SeqLowering,
		SeqReady,
		Section1,
		Section2,
		SectionOn,
		SectionOff,
		Ok,
		HopperEmpty,
		BlockedLeft,
		BlockedRight,
		BlockedBoth,
		MoreAlarms,
		AppliesAfterRestart, ///< промяна, която важи след рестарт (език, ширина, отместване)
		AuxAssignmentFailed, ///< терминалът отказа запазеното задаване на AUX-N бутоните
		Count
	};

	/// Текст в UTF-8
	const char *get(Lang lang, Id id);

	/// Текст на аларма в UTF-8
	const char *alarm(Lang lang, seeder::Alarm a);

	/// Съобщение за отказана команда в UTF-8 (празно за Reject::None)
	const char *reject(Lang lang, seeder::Reject r);

	/// UTF-8 -> кодовата таблица на пула (ISO 8859-5 за български, ISO 8859-1 за английски),
	/// отрязано или допълнено с интервали до точно `length` знака.
	std::string to_vt(Lang lang, const std::string &utf8, std::size_t length);
} // namespace texts
