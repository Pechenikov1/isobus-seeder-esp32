// Съхранение на параметрите в NVS (енергонезависима памет).
#pragma once

#include "logic/params.hpp"

#include <cstddef>

namespace settings
{
	/// Чете всички параметри. Липсващите остават със стойностите по подразбиране.
	seeder::Params load();

	/// Записва един параметър (само ако е различен от записания).
	bool save(seeder::ParamId id, std::int32_t value);

	/// Записва/чете произволни данни (заданията на AUX-N бутоните). key – до 15 знака.
	bool save_blob(const char *key, const void *data, std::size_t length);
	std::size_t load_blob(const char *key, void *data, std::size_t maxLength);
} // namespace settings
