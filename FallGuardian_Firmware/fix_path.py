"""
Pre-build script for FallGuardian ESP32 CSI Node
1. Removes MinGW from PATH (conflicts with Xtensa cross-compiler)
2. Ensures WiFi CSI is enabled in the generated sdkconfig
"""
import os

Import("env")

# 1. Filter out MinGW from PATH
path = os.environ.get("PATH", "")
filtered = ";".join(p for p in path.split(";") if "mingw" not in p.lower())
os.environ["PATH"] = filtered
env["ENV"]["PATH"] = filtered

# 2. Ensure WiFi CSI is enabled in sdkconfig
sdkconfig_path = os.path.join(env.subst("$PROJECT_DIR"), "sdkconfig.esp32dev")
if os.path.exists(sdkconfig_path):
    with open(sdkconfig_path, "r") as f:
        content = f.read()

    modified = False

    # Enable CSI if not already set
    if "CONFIG_ESP_WIFI_CSI_ENABLED=y" not in content:
        if "# CONFIG_ESP_WIFI_CSI_ENABLED is not set" in content:
            content = content.replace(
                "# CONFIG_ESP_WIFI_CSI_ENABLED is not set",
                "CONFIG_ESP_WIFI_CSI_ENABLED=y"
            )
        else:
            # Append if not present at all
            content += "\nCONFIG_ESP_WIFI_CSI_ENABLED=y\n"
        modified = True

    # Disable task watchdog if not already
    if "CONFIG_ESP_TASK_WDT_EN=n" not in content:
        if "CONFIG_ESP_TASK_WDT_EN=y" in content:
            content = content.replace(
                "CONFIG_ESP_TASK_WDT_EN=y",
                "CONFIG_ESP_TASK_WDT_EN=n"
            )
            modified = True

    if modified:
        with open(sdkconfig_path, "w") as f:
            f.write(content)
        print("fix_path.py: Patched sdkconfig.esp32dev (CSI enabled, WDT disabled)")

print("fix_path.py: PATH cleaned, sdkconfig verified")
