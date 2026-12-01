// Проверка на DDOP (описанието за Task Controller) и DM1 таблицата – на компютър с AgIsoStack++.
#include "isobus/dm1.hpp"
#include "isobus/tc_link.hpp"

#include "isobus/isobus/isobus_standard_data_description_indices.hpp"

#include <cstdio>
#include <set>
#include <vector>

namespace
{
	int failures = 0;

#define CHECK(cond)                                                       \
	do                                                                    \
	{                                                                     \
		if (!(cond))                                                      \
		{                                                                 \
			std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++;                                                   \
		}                                                                 \
	} while (0)
} // namespace

int main()
{
	using namespace isobus::task_controller_object;

	std::printf("ddop build / serialize / parse\n");
	isobus::DeviceDescriptorObjectPool ddop;
	const std::uint64_t name = 0xA00C810000000001ULL;
	CHECK(tc_link::build_ddop(ddop, name, 6000, -1500, 5000, 300, true, "0.4.7", "AABBCCDDEEFF"));
	std::vector<std::uint8_t> binary;
	CHECK(ddop.generate_binary_object_pool(binary));
	std::printf("  DDOP: %u objects, %zu bytes\n", static_cast<unsigned>(ddop.size()), binary.size());
	CHECK(binary.size() > 100);

	isobus::DeviceDescriptorObjectPool parsed;
	CHECK(parsed.deserialize_binary_object_pool(binary, isobus::NAME(name)));
	CHECK(parsed.size() == ddop.size());

	// Секциите: лява Y < 0, дясна Y > 0, ширина 3000 mm, X = -1500
	int sections = 0;
	for (std::uint16_t i = 0; i < parsed.size(); i++)
	{
		auto obj = parsed.get_object_by_index(i);
		if (ObjectTypes::DeviceElement == obj->get_object_type())
		{
			auto element = std::static_pointer_cast<DeviceElementObject>(obj);
			if (DeviceElementObject::Type::Section == element->get_type())
			{
				sections++;
				for (std::uint16_t c = 0; c < element->get_number_child_objects(); c++)
				{
					auto child = parsed.get_object_by_id(element->get_child_object_id(c));
					CHECK(nullptr != child);
					if ((nullptr != child) && (ObjectTypes::DeviceProperty == child->get_object_type()))
					{
						auto prop = std::static_pointer_cast<DevicePropertyObject>(child);
						const auto ddi = prop->get_ddi();
						if (static_cast<std::uint16_t>(isobus::DataDescriptionIndex::DeviceElementOffsetY) == ddi)
						{
							CHECK(prop->get_value() == ((element->get_element_number() == tc_link::ELEMENT_SECTION1) ? -1500 : 1500));
						}
						if (static_cast<std::uint16_t>(isobus::DataDescriptionIndex::DeviceElementOffsetX) == ddi)
						{
							CHECK(prop->get_value() == -1500);
						}
						if (static_cast<std::uint16_t>(isobus::DataDescriptionIndex::ActualWorkingWidth) == ddi)
						{
							CHECK(prop->get_value() == 3000);
						}
					}
				}
			}
		}
	}
	CHECK(2 == sections);

	// Изпреварване на TC (DDI 205/206) на работния орган
	int leadProps = 0;
	for (std::uint16_t i = 0; i < parsed.size(); i++)
	{
		auto obj = parsed.get_object_by_index(i);
		if (ObjectTypes::DeviceProperty == obj->get_object_type())
		{
			auto prop = std::static_pointer_cast<DevicePropertyObject>(obj);
			if (static_cast<std::uint16_t>(isobus::DataDescriptionIndex::SCSetpointTurnOnTime) == prop->get_ddi())
			{
				CHECK(5000 == prop->get_value());
				leadProps++;
			}
			if (static_cast<std::uint16_t>(isobus::DataDescriptionIndex::SCSetpointTurnOffTime) == prop->get_ddi())
			{
				CHECK(300 == prop->get_value());
				leadProps++;
			}
		}
	}
	CHECK(2 == leadProps);

	std::printf("condensed work state\n");
	const bool both[2] = { true, false };
	const std::uint32_t v = tc_link::encode_condensed(both, 2);
	CHECK((v & 0x0F) == 0x01);
	CHECK((v >> 4) == 0x0FFFFFFF); // неизползваните секции = 3
	CHECK(tc_link::decode_condensed_section(v, 0));
	CHECK(!tc_link::decode_condensed_section(v, 1));
	CHECK(!tc_link::decode_condensed_section(0xFFFFFFFF, 0));

	std::printf("dm1 table\n");
	std::set<std::uint32_t> spns;
	for (const auto &d : dm1::table())
	{
		CHECK(d.spn >= 520192 && d.spn <= 524287);
		spns.insert(d.spn);
	}
	CHECK(spns.size() == dm1::table().size());

	if (0 == failures)
	{
		std::printf("ALL DDOP TESTS PASSED\n");
		return 0;
	}
	std::printf("%d FAILURE(S)\n", failures);
	return 1;
}
