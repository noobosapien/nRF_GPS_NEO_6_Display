cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})

project(nRF_GPS_NEO_6_Display)

target_include_directories(app PRIVATE
	headers
)

target_sources(app PRIVATE src/main.c src/gps_mod.c src/display_mod.c)
