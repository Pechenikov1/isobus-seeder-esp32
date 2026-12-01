idf_component_register(
  SRCS "main.cpp"
       "bench.cpp"
       "io.cpp"
       "settings.cpp"
       "app_events.cpp"
       "logic/seeder_logic.cpp"
       "logic/speed_select.cpp"
       "ui/texts.cpp"
       "ui/vt_screen.cpp"
       "ui/aux_functions.cpp"
       "ui/direct_joystick.cpp"
       "isobus/isobus_app.cpp"
       "isobus/tc_link.cpp"
       "isobus/dm1.cpp"
       "isobus/speed_source.cpp"
  INCLUDE_DIRS "."
  REQUIRES agisostack joystick_protocol driver nvs_flash esp_timer esp_hw_support esp_app_format
  EMBED_FILES "pool/object_pool_bg.iop" "pool/object_pool_en.iop")

target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
