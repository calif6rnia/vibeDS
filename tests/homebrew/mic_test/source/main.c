// Microphone test: records with the DS's own sound service (ARM7, touch chip AUX input) and shows what arrived.
// The Result block is found in main RAM by its magic text, so that test scripts can read exact numbers.
#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define RATE 8000
typedef struct { char magic[12]; u32 blocks, samples; s32 min, max; u32 mean, hash, crossings; } Result;
Result res __attribute__((aligned(32)));
static volatile u32 pending; static void* volatile src; static volatile int len;
static void handler(void* data, int length) { src = data; len = length; pending++; }
int main(void) {
	consoleDemoInit(); iprintf("Duolume microphone test\n");
	static const volatile char m[] = "EVPNJDSFTVMU"; for (int i = 0; i < 12; i++) res.magic[i] = m[i] - 1; // written at run time, so the text exists once in memory
	u32 size = RATE * 2 / 30; size &= ~31; u8* buf = memalign(32, size);
	soundMicRecord(buf, size, MicFormat_12Bit, RATE, handler);
	u32 seen = 0; s16 last = 0;
	while (pmMainLoop()) {
		swiWaitForVBlank();
		if (pending == seen) continue;
		seen = pending; int n = len / 2; DC_InvalidateRange(src, len); s16* p = (s16*)src;
		s32 lo = 32767, hi = -32768; u32 sum = 0, cross = 0;
		for (int i = 0; i < n; i++) { s32 v = p[i]; if (v < lo) lo = v; if (v > hi) hi = v; sum += v < 0 ? -v : v; if ((v < 0) != (last < 0)) cross++; last = v; res.hash = (res.hash ^ (u16)v) * 16777619u; }
		res.blocks++; res.samples += n; res.min = lo; res.max = hi; res.mean = n ? sum / n : 0; res.crossings = cross;
		int bar = res.mean / 700; if (bar > 30) bar = 30;
		iprintf("\x1b[4;0Hblocks  %lu   \nmin %ld max %ld      \nmean level %lu     \n", res.blocks, res.min, res.max, res.mean);
		for (int i = 0; i < 30; i++) iprintf(i < bar ? "#" : ".");
	}
	return 0;
}
