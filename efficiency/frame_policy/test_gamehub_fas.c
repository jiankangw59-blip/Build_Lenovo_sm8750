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
	puts("GameHub loader selection and dual-mm accounting predicates passed");
	return 0;
}
