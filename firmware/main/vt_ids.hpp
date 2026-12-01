// ГЕНЕРИРАН ФАЙЛ – не редактирайте. Източник: tools/gen_pool.py
#pragma once

#include "logic/params.hpp"

#include <array>
#include <cstdint>

namespace vt_ids
{
	constexpr std::uint32_t DESIGN_MASK_PX = 480;
	constexpr std::uint32_t DESIGN_KEY_PX = 80;

	constexpr std::uint16_t WORKING_SET = 0;
	constexpr std::uint16_t MASK_MAIN = 1000;
	constexpr std::uint16_t MASK_SETTINGS = 1100;
	constexpr std::uint16_t MASK_SETTINGS2 = 1101;
	constexpr std::uint16_t MASK_ALARM = 1200;
	constexpr std::uint16_t SKM_MAIN = 2000;
	constexpr std::uint16_t KEY_LIFT = 2001;
	constexpr std::uint16_t KEY_LOWER = 2002;
	constexpr std::uint16_t KEY_STOP = 2003;
	constexpr std::uint16_t KEY_MODE = 2004;
	constexpr std::uint16_t KEY_SECTION1 = 2005;
	constexpr std::uint16_t KEY_SECTION2 = 2006;
	constexpr std::uint16_t KEY_WINGS_IN = 2007;
	constexpr std::uint16_t KEY_WINGS_OUT = 2008;
	constexpr std::uint16_t KEY_SETTINGS = 2009;
	constexpr std::uint16_t KEY_AUTOHYD = 2010;
	constexpr std::uint16_t SKM_SETTINGS = 2100;
	constexpr std::uint16_t KEY_BACK = 2101;
	constexpr std::uint16_t KEY_PAGE2 = 2102;
	constexpr std::uint16_t SKM_SETTINGS2 = 2150;
	constexpr std::uint16_t KEY_PAGE1 = 2151;
	constexpr std::uint16_t SKM_ALARM = 2200;
	constexpr std::uint16_t KEY_ACK = 2201;
	constexpr std::uint16_t FONT_BIG = 3001;
	constexpr std::uint16_t FONT_MED = 3002;
	constexpr std::uint16_t FONT_SMALL = 3003;
	constexpr std::uint16_t FONT_BIG_BLACK = 3004;
	constexpr std::uint16_t FONT_KEY = 3005;
	constexpr std::uint16_t FONT_INPUT = 3006;
	constexpr std::uint16_t FONT_TITLE = 3007;
	constexpr std::uint16_t FONT_KEY_AUTOHYD = 3008;
	constexpr std::uint16_t STR_MODE = 4001;
	constexpr std::uint16_t STR_TC = 4002;
	constexpr std::uint16_t STR_POSITION = 4003;
	constexpr std::uint16_t STR_WINGS = 4004;
	constexpr std::uint16_t STR_SEQUENCE = 4005;
	constexpr std::uint16_t STR_SECTION1 = 4006;
	constexpr std::uint16_t STR_SECTION2 = 4007;
	constexpr std::uint16_t STR_HOPPER = 4008;
	constexpr std::uint16_t STR_BOOTS = 4009;
	constexpr std::uint16_t STR_MESSAGE = 4010;
	constexpr std::uint16_t STR_ALARM_TEXT = 4011;
	constexpr std::uint16_t STR_ALARM_MORE = 4012;
	constexpr std::uint16_t STR_SPEED = 4013;
	constexpr std::uint16_t NUM_FAN_RPM = 5001;
	constexpr std::uint16_t IN_WaitAMs = 6001;
	constexpr std::uint16_t IN_LiftMaxMs = 6003;
	constexpr std::uint16_t IN_LowerMaxMs = 6004;
	constexpr std::uint16_t IN_WingsMaxMs = 6005;
	constexpr std::uint16_t IN_LowerDelayMs = 6006;
	constexpr std::uint16_t IN_FanMinRpm = 6007;
	constexpr std::uint16_t IN_FanPulsesPerRev = 6008;
	constexpr std::uint16_t IN_FanGraceMs = 6009;
	constexpr std::uint16_t IN_WingsNeedRaised = 6010;
	constexpr std::uint16_t IN_WidthMm = 6011;
	constexpr std::uint16_t IN_OffsetXMm = 6012;
	constexpr std::uint16_t IN_HopperDelayMs = 6013;
	constexpr std::uint16_t IN_BlockedDelayMs = 6014;
	constexpr std::uint16_t IN_Language = 6015;
	constexpr std::uint16_t IN_JoystickMode = 6016;
	constexpr std::uint16_t IN_AutoHydraulics = 6017;
	constexpr std::uint16_t IN_LiftDistanceCm = 6018;
	constexpr std::uint16_t IN_LowerBeforeCm = 6019;
	constexpr std::uint16_t IN_TcLeadMs = 6020;
	constexpr std::uint16_t IN_TcOffMs = 6021;
	constexpr std::uint16_t IN_SeedTravelMs = 6022;
	constexpr std::uint16_t IN_LowerTimeMs = 6023;
	constexpr std::uint16_t IN_StopSpeedKmh10 = 6024;
	constexpr std::uint16_t IN_StopWarnS = 6025;
	constexpr std::uint16_t IN_SpeedSource = 6026;
	constexpr std::uint16_t AUX_LIFT = 8001;
	constexpr std::uint16_t AUX_LOWER = 8002;
	constexpr std::uint16_t AUX_STOP = 8003;
	constexpr std::uint16_t AUX_SECTION1 = 8004;
	constexpr std::uint16_t AUX_SECTION2 = 8005;
	constexpr std::uint16_t AUX_MODE = 8006;
	constexpr std::uint16_t AUX_WINGS_IN = 8007;
	constexpr std::uint16_t AUX_WINGS_OUT = 8008;
	constexpr std::uint16_t AUX_ACK = 8009;
	constexpr std::uint16_t FILL_HOPPER = 9001;
	constexpr std::uint16_t FILL_METER1 = 9002;
	constexpr std::uint16_t FILL_METER2 = 9003;
	constexpr std::uint16_t FILL_FAN = 9004;
	constexpr std::uint16_t FILL_STEEL = 9005;
	constexpr std::uint16_t FILL_FRAME = 9006;
	constexpr std::uint16_t FILL_SOIL = 9007;
	constexpr std::uint16_t LINE_WHITE = 9101;
	constexpr std::uint16_t LINE_HOPPER = 9102;
	constexpr std::uint16_t GFX_MACHINE = 9201;
	constexpr std::uint16_t GFX_WINGS_OUT = 9202;
	constexpr std::uint16_t GFX_WINGS_MID = 9203;
	constexpr std::uint16_t GFX_WINGS_IN = 9204;
	constexpr std::uint16_t GFX_FAN = 9205;
	constexpr std::uint16_t GFX_HOPPER_EMPTY = 9206;
	constexpr std::uint16_t GFX_BOOTS = 9207;
	constexpr std::uint16_t GFX_BOOTS_WINGS_OUT = 9208;
	constexpr std::uint16_t GFX_BOOTS_WINGS_IN = 9209;

	constexpr std::uint16_t STR_MODE_LEN = 7;
	constexpr std::uint16_t STR_TC_LEN = 16;
	constexpr std::uint16_t STR_POSITION_LEN = 13;
	constexpr std::uint16_t STR_WINGS_LEN = 13;
	constexpr std::uint16_t STR_SEQUENCE_LEN = 19;
	constexpr std::uint16_t STR_SECTION1_LEN = 12;
	constexpr std::uint16_t STR_SECTION2_LEN = 12;
	constexpr std::uint16_t STR_HOPPER_LEN = 13;
	constexpr std::uint16_t STR_BOOTS_LEN = 13;
	constexpr std::uint16_t STR_MESSAGE_LEN = 38;
	constexpr std::uint16_t STR_ALARM_TEXT_LEN = 26;
	constexpr std::uint16_t STR_ALARM_MORE_LEN = 26;
	constexpr std::uint16_t STR_SPEED_LEN = 15;

	constexpr std::uint16_t MACHINE_X = 20;
	constexpr std::uint16_t MACHINE_Y_LOWERED = 84;
	constexpr std::uint16_t MACHINE_Y_MIDDLE = 74;
	constexpr std::uint16_t MACHINE_Y_RAISED = 64;
	constexpr std::uint16_t COLOUR_HOPPER = 68;
	constexpr std::uint16_t FONT_SIZE_KEY = 2;

	struct SettingField
	{
		std::uint16_t objectId;
		seeder::ParamId param;
		std::int32_t vtOffset; ///< стойност във VT = параметър - vtOffset
	};

	constexpr std::array<SettingField, 25> SETTING_FIELDS = { {
	  { IN_WaitAMs, seeder::ParamId::WaitAMs, 0 },
	  { IN_LiftMaxMs, seeder::ParamId::LiftMaxMs, 0 },
	  { IN_LowerMaxMs, seeder::ParamId::LowerMaxMs, 0 },
	  { IN_WingsMaxMs, seeder::ParamId::WingsMaxMs, 0 },
	  { IN_LowerDelayMs, seeder::ParamId::LowerDelayMs, 0 },
	  { IN_WingsNeedRaised, seeder::ParamId::WingsNeedRaised, 0 },
	  { IN_FanMinRpm, seeder::ParamId::FanMinRpm, 0 },
	  { IN_FanPulsesPerRev, seeder::ParamId::FanPulsesPerRev, 0 },
	  { IN_FanGraceMs, seeder::ParamId::FanGraceMs, 0 },
	  { IN_HopperDelayMs, seeder::ParamId::HopperDelayMs, 0 },
	  { IN_BlockedDelayMs, seeder::ParamId::BlockedDelayMs, 0 },
	  { IN_Language, seeder::ParamId::Language, 0 },
	  { IN_JoystickMode, seeder::ParamId::JoystickMode, 0 },
	  { IN_AutoHydraulics, seeder::ParamId::AutoHydraulics, 0 },
	  { IN_LiftDistanceCm, seeder::ParamId::LiftDistanceCm, 0 },
	  { IN_LowerBeforeCm, seeder::ParamId::LowerBeforeCm, 0 },
	  { IN_TcLeadMs, seeder::ParamId::TcLeadMs, 0 },
	  { IN_TcOffMs, seeder::ParamId::TcOffMs, 0 },
	  { IN_SeedTravelMs, seeder::ParamId::SeedTravelMs, 0 },
	  { IN_LowerTimeMs, seeder::ParamId::LowerTimeMs, 0 },
	  { IN_StopSpeedKmh10, seeder::ParamId::StopSpeedKmh10, 0 },
	  { IN_StopWarnS, seeder::ParamId::StopWarnS, 0 },
	  { IN_SpeedSource, seeder::ParamId::SpeedSource, 0 },
	  { IN_WidthMm, seeder::ParamId::WidthMm, 0 },
	  { IN_OffsetXMm, seeder::ParamId::OffsetXMm, -20000 },
	} };
} // namespace vt_ids
