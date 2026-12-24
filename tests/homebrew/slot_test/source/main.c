// GBA slot test: reads the card in slot 2 of the DS and shows what it finds. The Result block is found in main RAM by its magic text,
// so that test scripts can read exact numbers. A = one more write to the card (save memory, expansion RAM or rumble register, whatever is there).
#include <nds.h>
#include <calico/arm/mpu.h>
#include <stdio.h>
#include <string.h>
#define ROM16 ((vu16*)0x08000000)
#define SAVE8 ((vu8*)0x0A000000)
#define XRAM16 ((vu16*)0x09000000)
#define XRAM32 ((vu32*)0x09000000)
enum { None = 0, Game = 1, Ram = 2, Rumble = 3 };
typedef struct { char magic[12]; u32 frames, kind, headerOk, title, romHash, saveBoot, saveNow, saveErrors, ramWords, ramErrors, ramLocked, ramNow, kicks, writes; } Result;
Result res __attribute__((aligned(32)));
static u32 saveGet(void) { return SAVE8[0] == 'D' && SAVE8[1] == 'S' ? SAVE8[4] | SAVE8[5] << 8 | SAVE8[6] << 16 | (u32)SAVE8[7] << 24 : 0; }
static u8 pat(u32 n, u32 i) { return (u8)(n * 31 + i * 7 + (i >> 5)); }
static u32 saveCheck(u32 n) { u32 bad = 0; for (u32 i = 0; i < 4096; i++) bad += SAVE8[0x100 + i] != pat(n, i); return bad; }      // 4 KB pattern of the last write
static void savePut(u32 n) { SAVE8[0] = 'D'; SAVE8[1] = 'S'; for (int i = 0; i < 4; i++) SAVE8[4 + i] = (u8)(n >> (8 * i)); for (u32 i = 0; i < 4096; i++) SAVE8[0x100 + i] = pat(n, i); }
int main(void) {
	consoleDemoInit(); iprintf("Duolume GBA slot test\n");
	static const volatile char m[] = "EVPTMPUSFTVM"; for (int i = 0; i < 12; i++) res.magic[i] = m[i] - 1;   // written at run time, so the text exists once in memory
	*(vu16*)0x04000204 &= ~0x80;                                                                          // slot 2 belongs to the ARM9
	for (int i = 7; i >= 0; i--) if (!(armMpuGetRegion(i) & 1)) {                                           // the start-up code leaves slot 2 closed to the program
		armMpuSetRegionDataPerm(i, CP15_PU_PERM_RW); armMpuSetRegionDCacheEnable(i, false); armMpuSetRegionWrBufEnable(i, false); armMpuSetRegionAddrSize(i, 0x08000000, CP15_PU_64M); break; }
	const vu8* h = (const vu8*)ROM16;
	if (h[0xB2] == 0x96) res.kind = Game;
	else if (ROM16[0xB6 / 2] == 0x2424 && ROM16[0xB4 / 2] == 0x2400) res.kind = Ram;
	else if (ROM16[0] == 0xFFFD && ROM16[1] == 0xFFFD) res.kind = Rumble;
	if (res.kind == Game) {
		u8 c = 0; for (int i = 0xA0; i <= 0xBC; i++) c -= h[i]; c -= 0x19; res.headerOk = c == h[0xBD];
		res.title = h[0xA0] | h[0xA1] << 8 | h[0xA2] << 16 | (u32)h[0xA3] << 24;
		u32 x = 2166136261u; for (u32 i = 0; i < 0x20000 / 2; i++) x = (x ^ ROM16[i]) * 16777619u; res.romHash = x;   // the first 128 KB
		res.saveBoot = saveGet(); if (res.saveBoot) res.saveErrors = saveCheck(res.saveBoot);
	} else if (res.kind == Ram) {
		*(vu16*)0x08240000 = 0; XRAM16[0] = 0x1234; res.ramLocked = XRAM16[0] == 0xFFFF; *(vu16*)0x08240000 = 1;       // closed until it is unlocked
		for (u32 i = 0; i < 0x200000; i += 61) XRAM32[i] = i * 2654435761u + 1;                                       // the whole 8 MB
		for (u32 i = 0; i < 0x200000; i += 61) { res.ramWords++; res.ramErrors += XRAM32[i] != i * 2654435761u + 1; }
		XRAM32[64] = 1;
	}
	static const char* const names[] = {"empty", "GBA game", "Memory Expansion Pak", "Rumble Pak"}; char t[13]; for (int i = 0; i < 12; i++) t[i] = res.kind == Game ? h[0xA0 + i] : 0; t[12] = 0;
	while (pmMainLoop()) {
		swiWaitForVBlank(); scanKeys(); res.frames++;
		if (keysDown() & KEY_A) { res.writes++; if (res.kind == Game) { u32 n = saveGet() + 1; savePut(n); res.saveErrors = saveCheck(n); } if (res.kind == Ram) XRAM32[64]++; }
		if (res.kind == Rumble && (keysHeld() & KEY_A)) { ROM16[0] = res.kicks & 1 ? 0 : 2; res.kicks++; }
		if (res.kind == Game) res.saveNow = saveGet();
		if (res.kind == Ram) res.ramNow = XRAM32[64];
		iprintf("\x1b[3;0HSlot 2: %s        \n", names[res.kind]);
		if (res.kind == Game) iprintf("title %s  header %s\nhash of 128 KB %08lx\nsave at start %lu now %lu  \nsave errors %lu   \n", t, res.headerOk ? "ok" : "BAD", res.romHash, res.saveBoot, res.saveNow, res.saveErrors);
		if (res.kind == Ram) iprintf("closed before unlock: %s\n%lu words over 8 MB, %lu errors\ncounter %lu   \n", res.ramLocked ? "yes" : "NO", res.ramWords, res.ramErrors, res.ramNow);
		if (res.kind == Rumble) iprintf("register writes %lu   \n", res.kicks);
	}
	return 0;
}
