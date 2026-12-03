#pragma once

#include <lvgl.h>

class WifiManager;
class DeviceConfig;
class SetupPortal;
class Assistant;

void ui_init(WifiManager &wifi, DeviceConfig &config, SetupPortal &portal,
             Assistant &assistant);
void ui_process();
