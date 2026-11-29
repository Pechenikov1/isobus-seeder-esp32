idf_component_register(
  SRCS "main.cpp"
       "buttons.cpp"
  INCLUDE_DIRS "."
  REQUIRES agisostack joystick_protocol driver esp_timer esp_hw_support esp_app_format
  EMBED_FILES "pool/joystick_pool.iop")

target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
