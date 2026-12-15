# This file is injected late into rg_tool.py, you can run arbitrary python code here
# For example override python variables or set environment variables with os.putenv

# Espressif chip in the device
IDF_TARGET = "esp32"
# .fw file format, if supported by the device
FW_FORMAT = "none"
# byteboi-rev1's, plus our duke3d (tools/build.sh builds the apps partitions.csv lists and assembles the flash image)
DEFAULT_APPS = "launcher retro-core prboom-go gwenesis duke3d"

# Always a release build (RG_BUILD_RELEASE=1: info-level logging, debug and verbose logs compiled out), also for
# rg_tool's "build" command, which tools/build.sh uses: "release" would also clean every app first and assemble an
# image of its own. This file runs after rg_tool defines build_app and before it builds.
# Also per-app additions to the target's sdkconfig: <app>.sdkconfig here (prboom-go's main task stack), read with it
# when ESP-IDF creates the app's sdkconfig (tools/build.sh starts it over when either is newer). duke3d's
# CMakeLists appends its own on top.
_rg_build_app = build_app
def build_app(app, device_type, with_profiling=False, no_networking=False, is_release=False):
    target = os.path.abspath("components/retro-go/targets/byteboi-2")
    extra = f"{target}/{app}.sdkconfig"
    os.environ["SDKCONFIG_DEFAULTS"] = f"{target}/sdkconfig" + (f";{extra}" if os.path.exists(extra) else "")
    _rg_build_app(app, device_type, with_profiling, no_networking, True)
