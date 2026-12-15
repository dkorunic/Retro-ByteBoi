idf_component_register(SRCS main.c REQUIRES retro-go duke3d driver esp_adc app_update)
rg_setup_compile_options(-O2)
# The game ends with exit() (main.c)
target_link_options(${COMPONENT_LIB} INTERFACE -Wl,--wrap=exit)
