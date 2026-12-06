/* SPDX-License-Identifier: GPL-2.0 */
#include <assert.h>
#include <stdio.h>
#include "gamehub_fas.h"

#define VALID(s) fp_gamehub_watchdogs2(s, sizeof(s) - 1)
#define LINK "/system/bin/linker64\0"
#define EXE "/storage/C006-1854/game/Watch Dogs 2/bin/WatchDogs2.exe"

int main(void)
{
	int frame = 0, game = 0, launcher = 0;

	assert(VALID(LINK EXE "\0"));
	assert(VALID(LINK EXE "\0-partial"));
	assert(VALID("/apex/com.android.runtime/bin/linker64\0" EXE "\0"));
	assert(!VALID(LINK EXE));
	assert(!VALID("linker64\0" EXE "\0"));
	assert(!VALID("/data/local/tmp/linker64\0" EXE "\0"));
	assert(!VALID(LINK "SplashScreen.exe\0" EXE "\0"));
	assert(!VALID(LINK "/storage/game/WatchDogsLegion.exe\0"));
	assert(!VALID(LINK "/storage/game/WatchDogs2.exe.backup\0"));
	assert(!VALID(LINK "/storage//WatchDogs2.exe\0"));
	assert(!VALID(LINK "/storage/a/./WatchDogs2.exe\0"));
	assert(!VALID(LINK "/storage/a/../WatchDogs2.exe\0"));
	assert(!VALID(LINK "/storage/a\\b/WatchDogs2.exe\0"));
	assert(!VALID(LINK "\0" EXE "\0"));
	assert(fp_gamehub_account(&frame, &frame, &game));
	assert(fp_gamehub_account(&game, &frame, &game));
	assert(!fp_gamehub_account(&launcher, &frame, &game));
	assert(!fp_gamehub_account(NULL, &frame, NULL));
	assert(!fp_gamehub_account(&game, &frame, NULL));

	/* Generic GameHub Wine/Proton .exe workload tests (e.g. GTA5.exe) */
#define WORKLOAD(s) fp_gamehub_workload(s, sizeof(s) - 1)
#define WINE "/data/data/com.antutu.ABenchMark/files/usr/opt/wine_proton11.0-arm64x/arm64-v8a/lib/wine/aarch64-unix/wine\0"
	assert(WORKLOAD(LINK EXE "\0"));
	assert(WORKLOAD(WINE "GTA5.exe\0-scOfflineOnly\0"));
	assert(WORKLOAD(WINE "C:\\Games\\Cyberpunk2077.exe\0"));
	assert(WORKLOAD(LINK "/storage/emulated/0/Games/EldenRing.exe\0"));
	assert(!WORKLOAD(WINE "services.exe\0"));
	assert(!WORKLOAD(WINE "explorer.exe\0/desktop=shell\0"));
	assert(!WORKLOAD(WINE "winedevice.exe\0"));
	assert(!WORKLOAD(WINE "gtavlauncher.exe\0"));
	assert(!WORKLOAD("/data/local/tmp/wine\0GTA5.exe\0"));
	assert(!WORKLOAD("/data/data/com.other.app/wine\0GTA5.exe\0"));
	puts("GameHub loader selection and dual-mm accounting predicates passed");
	return 0;
}
