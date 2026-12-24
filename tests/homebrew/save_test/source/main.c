// Battery save test: a boot counter in cartridge save memory (8 KB EEPROM, 2 address bytes).
// The header carries the game code DLST, so emulators treat the cartridge as a normal game with save memory.
#include <nds.h>
#include <stdio.h>
#include <string.h>
typedef struct { char magic[8]; u32 count, check; } Save;
enum { TYPE = 2, ADDR = 0x100 };
int main(void) {
	consoleDemoInit();
	iprintf("Duolume battery save test\n\n");
	if (!ntrcardOpen()) { iprintf("Slot-1 not available\n"); while (pmMainLoop()) swiWaitForVBlank(); return 0; }
	Save s, r; memset(&s, 0, sizeof s);
	cardReadEeprom(ADDR, (u8*)&s, sizeof s, TYPE);
	int valid = !memcmp(s.magic, "DUOSAVE", 8) && s.check == (s.count ^ 0xA5A55A5A);
	u32 before = valid ? s.count : 0;
	iprintf("Save found:   %s\nStored count: %lu\n", valid ? "yes" : "no", before);
	memcpy(s.magic, "DUOSAVE", 8); s.count = before + 1; s.check = s.count ^ 0xA5A55A5A;
	cardWriteEeprom(ADDR, (u8*)&s, sizeof s, TYPE);
	memset(&r, 0, sizeof r); cardReadEeprom(ADDR, (u8*)&r, sizeof r, TYPE);
	int ok = !memcmp(&r, &s, sizeof s);
	iprintf("Written:      %lu\nRead back:    %s\n\nBOOT NUMBER %lu\n", s.count, ok ? "OK" : "FAILED", s.count);
	while (pmMainLoop()) swiWaitForVBlank();
	return 0;
}
