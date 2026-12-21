# Cave Story (NXEngine 1.0.0.6, Caitlin Shaw) as a retro-go app: tools/patch_retro_go.sh puts this directory in the
# retro-go tree as cavestory/, with the patched game sources in cavestory/upstream, and rg_tool.py builds it like the
# others.
cmake_minimum_required(VERSION 3.5)
set(COMPONENTS "main retro-go byteboi_game cavestory")
set(RG_ENABLE_NETWORKING 0)
# The target's sdkconfig (rg_tool's SDKCONFIG_DEFAULTS), then this app's own additions
set(SDKCONFIG_DEFAULTS "$ENV{SDKCONFIG_DEFAULTS};${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults")
include(../base.cmake)
project(cavestory)
