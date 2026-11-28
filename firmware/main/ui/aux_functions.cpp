#include "aux_functions.hpp"

#include "../vt_ids.hpp"

namespace aux_functions
{
	seeder::Command command_for(std::uint16_t functionObjectId)
	{
		switch (functionObjectId)
		{
			case vt_ids::AUX_LIFT:
				return seeder::Command::Lift;
			case vt_ids::AUX_LOWER:
				return seeder::Command::Lower;
			case vt_ids::AUX_STOP:
				return seeder::Command::Stop;
			case vt_ids::AUX_SECTION1:
				return seeder::Command::ToggleSection1;
			case vt_ids::AUX_SECTION2:
				return seeder::Command::ToggleSection2;
			case vt_ids::AUX_MODE:
				return seeder::Command::ToggleMode;
			case vt_ids::AUX_WINGS_IN:
				return seeder::Command::WingsIn;
			case vt_ids::AUX_WINGS_OUT:
				return seeder::Command::WingsOut;
			case vt_ids::AUX_ACK:
				return seeder::Command::AckAlarms;
			default:
				return seeder::Command::None;
		}
	}
} // namespace aux_functions
