// Проверява VT пула с парсера на AgIsoStack++: всички обекти валидни, няма липсващи препратки.
#include "isobus/isobus/isobus_virtual_terminal_server_managed_working_set.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>

int main(int argc, char *argv[])
{
	std::ifstream file(argv[1], std::ios::binary);
	std::vector<std::uint8_t> buffer((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	isobus::VirtualTerminalServerManagedWorkingSet ws;
	bool parsed = ws.parse_iop_into_objects(buffer.data(), static_cast<std::uint32_t>(buffer.size()));
	const auto &tree = ws.get_object_tree();
	int invalid = 0;
	int missingChildren = 0;
	for (const auto &entry : tree)
	{
		const auto &obj = entry.second;
		if (!obj->get_is_valid(tree))
		{
			std::cout << "INVALID object " << entry.first << " type " << static_cast<int>(obj->get_object_type()) << "\n";
			invalid++;
		}
		for (std::uint16_t i = 0; i < obj->get_number_children(); i++)
		{
			std::uint16_t child = obj->get_child_id(i);
			if (child != 0xFFFF && tree.find(child) == tree.end())
			{
				std::cout << "MISSING child " << child << " of " << entry.first << "\n";
				missingChildren++;
			}
		}
	}
	std::cout << "parsed=" << parsed << " objects=" << tree.size() << " invalid=" << invalid << " missing=" << missingChildren << "\n";
	return (parsed && invalid == 0 && missingChildren == 0) ? 0 : 1;
}
