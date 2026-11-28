#include "settings.hpp"

#include "esp_log.h"
#include "nvs.h"

namespace settings
{
	namespace
	{
		constexpr const char *TAG = "settings";
		constexpr const char *NAMESPACE = "seeder";
	} // namespace

	seeder::Params load()
	{
		seeder::Params params;
		nvs_handle_t handle;
		if (ESP_OK != nvs_open(NAMESPACE, NVS_READONLY, &handle))
		{
			ESP_LOGI(TAG, "Няма записани настройки – ползват се стойностите по подразбиране");
			return params;
		}
		for (std::size_t i = 0; i < seeder::PARAM_COUNT; i++)
		{
			std::int32_t value = 0;
			if (ESP_OK == nvs_get_i32(handle, seeder::PARAM_DEFS[i].nvsKey, &value))
			{
				params.set(static_cast<seeder::ParamId>(i), value);
			}
		}
		nvs_close(handle);
		return params;
	}

	bool save(seeder::ParamId id, std::int32_t value)
	{
		nvs_handle_t handle;
		if (ESP_OK != nvs_open(NAMESPACE, NVS_READWRITE, &handle))
		{
			ESP_LOGE(TAG, "nvs_open");
			return false;
		}
		const char *key = seeder::PARAM_DEFS[static_cast<std::size_t>(id)].nvsKey;
		std::int32_t old = 0;
		esp_err_t err = ESP_OK;
		if ((ESP_OK != nvs_get_i32(handle, key, &old)) || (old != value))
		{
			err = nvs_set_i32(handle, key, value);
			if (ESP_OK == err)
			{
				err = nvs_commit(handle);
			}
		}
		nvs_close(handle);
		if (ESP_OK != err)
		{
			ESP_LOGE(TAG, "Грешка при запис на %s", key);
		}
		return ESP_OK == err;
	}

	bool save_blob(const char *key, const void *data, std::size_t length)
	{
		nvs_handle_t handle;
		if (ESP_OK != nvs_open(NAMESPACE, NVS_READWRITE, &handle))
		{
			return false;
		}
		esp_err_t err = nvs_set_blob(handle, key, data, length);
		if (ESP_OK == err)
		{
			err = nvs_commit(handle);
		}
		nvs_close(handle);
		if (ESP_OK != err)
		{
			ESP_LOGE(TAG, "Грешка при запис на %s", key);
		}
		return ESP_OK == err;
	}

	std::size_t load_blob(const char *key, void *data, std::size_t maxLength)
	{
		nvs_handle_t handle;
		if (ESP_OK != nvs_open(NAMESPACE, NVS_READONLY, &handle))
		{
			return 0;
		}
		std::size_t length = maxLength;
		if (ESP_OK != nvs_get_blob(handle, key, data, &length))
		{
			length = 0;
		}
		nvs_close(handle);
		return length;
	}
} // namespace settings
