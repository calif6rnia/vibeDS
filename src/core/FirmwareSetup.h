// Generated firmware with a valid user profile (English), so games that read it behave like on a configured console.
#pragma once
#include <cstring>
#include "SPI_Firmware.h"
namespace duo {
using melonDS::Firmware;
inline Firmware makeFirmware() {
    Firmware fw(0); auto& u = fw.GetEffectiveUserData();
    static const char16_t name[] = u"Duo", msg[] = u"Two screens, one light";
    memset(u.Nickname, 0, sizeof u.Nickname); memcpy(u.Nickname, name, 6); u.NameLength = 3;
    memset(u.Message, 0, sizeof u.Message); memcpy(u.Message, msg, sizeof(msg) - 2); u.MessageLength = sizeof(msg) / 2 - 1;
    u.BirthdayMonth = 3; u.BirthdayDay = 21; u.FavoriteColor = 5;
    u.Settings &= ~7; u.Settings |= 1; // English
    u.ExtendedSettings.ExtendedLanguage = Firmware::Language::English;
    u.TouchCalibrationADC1[0] = u.TouchCalibrationADC1[1] = 0; u.TouchCalibrationPixel1[0] = u.TouchCalibrationPixel1[1] = 0;
    u.TouchCalibrationADC2[0] = 255 << 4; u.TouchCalibrationADC2[1] = 191 << 4; u.TouchCalibrationPixel2[0] = 255; u.TouchCalibrationPixel2[1] = 191;
    fw.UpdateChecksums(); return fw;
}
}
