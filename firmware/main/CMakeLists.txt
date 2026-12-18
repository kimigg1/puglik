file(GLOB modules *.c)
idf_component_register(SRCS ${modules} INCLUDE_DIRS ".")
target_compile_definitions(${COMPONENT_LIB} PRIVATE LV_LVGL_H_INCLUDE_SIMPLE)
target_compile_options(${COMPONENT_LIB} PRIVATE -fno-math-errno)
