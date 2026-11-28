#include <DeviceConsole.h>
#include <Arduino.h>
#include "ps2.h" // 确认 ps2.h 文件已经适配 ESP32
#include "synaptics.h"

namespace synaptics
{

  int units_per_mm_x;
  int units_per_mm_y;
  uint8_t clickpad_type;

  bool special_command(uint8_t command)
  {
    // Reference: 4.2. TouchPad special command sequences
    uint8_t resolution;
    for (int i = 6; i >= 0; i -= 2)
    {
      resolution = (command >> i) & 0x03;
      if (!ps2::ps2_command(PSMOUSE_CMD_SETRES, &resolution, nullptr)) return false;
    }
    return true;
  }

  bool status_request(uint8_t arg, uint8_t *result)
  {
    // Reference: 4.4. Information queries
    return special_command(arg) && ps2::ps2_command(PSMOUSE_CMD_GETINFO, nullptr, result);
  }

  bool init()
  {
    uint8_t result[3];
    char buffer[256];

    console.println("TouchPad info:");

    if (!synaptics::status_request(0x00, result)) return false;
    uint8_t infoMajor = result[2] & 0x0F;
    uint8_t infoMinor = result[0];
    sprintf(buffer, "  Version: %u.%u", infoMajor, infoMinor);
    console.println(buffer);

    if (!synaptics::status_request(0x02, result)) return false;
    bool capExtended = result[0] & 0x80;
    if (capExtended)
    {
      int nExtendedQueries = (result[0] >> 4) & 0x07;
      if (nExtendedQueries >= 1)
      {
        nExtendedQueries += 8;
      }
      bool middleButton = result[0] & 0x04;
      bool fourButtons = result[2] & 0x08;
      bool multiFinger = result[2] & 0x02;
      bool palmDetect = result[2] & 0x01;

      sprintf(buffer,
              "  Ext Queries: %d\n  Middle Button: %u\n  Four Buttons: %u\n"
              "  Multi-Finger: %u\n  Palm Detection: %u",
              nExtendedQueries, middleButton, fourButtons, multiFinger,
              palmDetect);
      console.println(buffer);
    }

    if (!synaptics::status_request(0x08, result)) return false;
    units_per_mm_x = result[0];
    units_per_mm_y = result[2];
    sprintf(buffer, "  X units per mm: %d\n  Y units per mm: %d", units_per_mm_x,
            units_per_mm_y);
    console.println(buffer);

    if (!synaptics::status_request(0x0C, result)) return false;
    bool coveredPadGest = result[0] & 0x80;
    clickpad_type = (result[0] >> 4) & 0x01 | (result[1] << 1) & 0x02;
    const char *clickPadInfo[4] = {"Not a ClickPad", "1-button ClickPad",
                                   "2-button ClickPad", "Reserved"};
    bool advGest = result[0] & 0x08;
    bool clearPad = result[0] & 0x04;
    sprintf(buffer,
            "  Covered Pad Gesture: %u\n  ClickPad type: %s\n  Adv Gesture: %u",
            coveredPadGest, clickPadInfo[clickpad_type], advGest);
    console.println(buffer);

    // Reference: 4.3. Mode byte
    uint8_t sample_rate = 0x14;

    if (!ps2::disable()) return false;

    if (!ps2::ps2_command(PSMOUSE_CMD_SETSCALE11, nullptr, nullptr)) return false;
    if (!ps2::ps2_command(PSMOUSE_CMD_SETSCALE11, nullptr, nullptr)) return false;
    if (!synaptics::special_command(0xC5)) return false;
    sample_rate = 0x14;
    if (!ps2::ps2_command(PSMOUSE_CMD_SETRATE, &sample_rate, nullptr)) return false;

    if (!ps2::ps2_command(PSMOUSE_CMD_SETSCALE11, nullptr, nullptr)) return false;
    if (!ps2::ps2_command(PSMOUSE_CMD_SETSCALE11, nullptr, nullptr)) return false;
    if (!synaptics::special_command(0x03)) return false;
    sample_rate = 0xC8;
    if (!ps2::ps2_command(PSMOUSE_CMD_SETRATE, &sample_rate, nullptr)) return false;

    return units_per_mm_x > 0 && units_per_mm_y > 0 && ps2::enable();
  }

} // namespace synaptics
