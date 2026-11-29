/* SPDX-License-Identifier: GPL-2.0 */
#include <assert.h>
#include <stdio.h>
#include "native_payload.h"

#define OWNER "com.antutu.ABenchMark"
#define WINE "/data/data/" OWNER "/files/usr/opt/wine_proton11.0-arm64x/arm64-v8a/lib/wine/aarch64-unix/wine\0"
#define WINE64 "/data/user/0/" OWNER "/files/usr/bin/wine64\0"
#define PRELOAD "/data/user/0/" OWNER "/files/usr/bin/wine64-preloader\0"
#define LINKER "/system/bin/linker64\0"
#define APEX_LINKER "/apex/com.android.runtime/bin/linker64\0"
#define WRAPPER "/data/user/0/" OWNER "/files/usr/bin/box64\0"
#define BB_PROBE "/data/user/0/" OWNER "/files/usr/bin/bb-probe\0"
#define CASE(a, out) { a, sizeof(a) - 1, out }

int main(void)
{
	const struct {
		const char *args;
		size_t bytes;
		const char *want;
	} cases[] = {
		CASE(WINE "GTA5.exe\0-scOfflineOnly\0", "native:gta5.exe"),
		CASE(WINE "GTA5.exe\0-irrelevant-tail", "native:gta5.exe"),
		CASE(WINE "C:\\windows\\system32\\services.exe\0", "native:services.exe"),
		CASE(WINE "c:/windows/system32/WINEDEVICE.EXE\0", "native:winedevice.exe"),
		CASE(WINE "C:\\windows\\system32\\svchost.exe\0-k\0", "native:svchost.exe"),
		CASE(WINE64 "D:\\My Games\\Cult Of The Lamb.exe\0", "native:cult of the lamb.exe"),
		CASE(PRELOAD "RDR2.exe\0", "native:rdr2.exe"),
		CASE(WINE "Z:\\data\\user\\0\\" OWNER "\\files\\usr\\embedded\\winmonitor.exe_v43158178\0",
		     "native:winmonitor.exe"),
		CASE("/data/data/" OWNER "/files/usr/opt/wine/arm64/lib/wine/../../bin/wineserver\0", "native:wineserver"),
		CASE(LINKER "/data/user/0/" OWNER "/files/usr/bin/pulseaudio\0--system=false\0", "native:pulseaudio"),
		CASE(LINKER "/data/user/0/" OWNER "/files/usr/bin/jwm\0", "native:jwm"),
		CASE(LINKER "/storage/C006-1854/game/Grand Theft Auto V/Grand Theft Auto V/GTAVLauncher.exe\0-nobattleye\0",
		     "native:gtavlauncher.exe"),
		CASE(LINKER "/storage/emulated/0/Android/data/" OWNER "/files/GTA5.exe\0", "native:gta5.exe"),
		CASE(WINE "Z:\\storage\\EA00-0010\\games\\Game.exe\0", "native:game.exe"),
		CASE("/data/user/0/" OWNER "/files/usr/bin/wine-preloader\0Some_Game.v1.exe\0", "native:some_game.v1.exe"),
		CASE("wine\0GTA5.exe\0", NULL),
		CASE("wineserver\0", NULL),
		CASE("/system/bin/wine\0GTA5.exe\0", NULL),
		CASE("/data/data/com.foreign/files/wine\0GTA5.exe\0", NULL),
		CASE("/data/user/0/" OWNER "x/files/wine\0GTA5.exe\0", NULL),
		CASE("/data/user/10/" OWNER "/files/wine\0GTA5.exe\0", NULL),
		CASE("/data/user/0/" OWNER "/../com.foreign/files/wine\0GTA5.exe\0", NULL),
		CASE("/data/data/" OWNER "/files/DATA/wine/../../../../bin/wineserver\0", NULL),
		CASE("/data/data/" OWNER "//files/wine\0GTA5.exe\0", NULL),
		CASE("/data/data/" OWNER "/files/ordinary-launcher\0GTA5.exe\0", NULL),
		CASE(WINE "Z:\\DaTa\\UsEr\\0\\com.foreign\\files\\service.exe\0", NULL),
		CASE(WINE "/data/data/com.foreign/files/service.exe\0", NULL),
		CASE(WINE "Z:\\data\\user\\0\\" OWNER "\\..\\com.foreign\\service.exe\0", NULL),
		CASE(LINKER "/data/user/0/com.foreign/files/usr/bin/pulseaudio\0", NULL),
		CASE(LINKER "/storage/emulated/0/Android/data/com.foreign/files/service.exe\0", NULL),
		CASE(LINKER "/sdcard/a/../../data/data/com.foreign/service.exe\0", NULL),
		CASE("linker64\0GTA5.exe\0", NULL),
		CASE(LINKER "/system/bin/pulseaudio\0", NULL),
		CASE(LINKER "/system/bin/sh\0/storage/GTA5.exe\0", NULL),
		CASE(LINKER "/data/user/0/" OWNER "/files/wine\0GTA5.exe\0", "native:gta5.exe"),
		CASE(APEX_LINKER WINE "--debugmsg\0-all\0GTA5.exe\0", "native:gta5.exe"),
		CASE(APEX_LINKER "/data/user/0/" OWNER "/files/usr/bin/jwm\0", "native:jwm"),
		CASE(LINKER WRAPPER "wine64\0D:\\Games\\Test Game.exe\0", "native:test game.exe"),
		CASE(PRELOAD "wine64\0GTA5.exe\0", "native:gta5.exe"),
		CASE(BB_PROBE "/data/user/0/" OWNER "/files/usr/bin/boot-linked.bin\0", "native:boot-linked.bin"),
		CASE(WINE "--debugmsg\0-all\0GTA5.exe\0", "native:gta5.exe"),
		CASE(WINE "--\0GTA5.exe\0", "native:gta5.exe"),
		CASE(WINE "--dll=foo\0--debugmsg=+all\0GTA5.exe\0", "native:gta5.exe"),
		CASE(WINE "--bogus\0GTA5.exe\0", NULL),
		CASE(WINE "--debugmsg\0--\0GTA5.exe\0", NULL),
		CASE(LINKER "wine\0GTA5.exe\0", NULL),
		CASE(APEX_LINKER "/data/user/0/com.foreign/files/wine\0GTA5.exe\0", NULL),
		CASE(WRAPPER "/data/user/0/com.foreign/files/wine\0GTA5.exe\0", NULL),
		CASE(WRAPPER "wine64\0Launcher.exe\0GTA5.exe\0", "native:launcher.exe"),
		CASE(WRAPPER "unknown\0GTA5.exe\0", NULL),
		CASE(WRAPPER "box64\0box64\0box64\0box64\0box64\0box64\0box64\0wine64\0GTA5.exe\0", NULL),
		CASE("/SYSTEM/bin/linker64\0/storage/GTA5.exe\0", NULL),
		CASE(WINE "GTA5.exe", NULL),
		CASE(WINE "\0GTA5.exe\0", NULL),
		CASE(WINE, NULL),
		CASE("/data/user/0/" OWNER "/files/wine", NULL),
		CASE(WINE "GTA[5].exe\0", NULL),
		CASE(WINE "GT\tA5.exe\0", NULL),
		CASE(WINE "C:\\Games\\A{B}.exe\0", NULL),
		CASE(WINE "C:foo.exe\0", NULL),
		CASE(WINE "\\\\server\\share\\game.exe\0", NULL),
		CASE(WINE "C:\\Games\\.hidden.exe\0", NULL),
		CASE(WINE "GTA5.exe_v7\0", NULL),
		CASE(WINE "winmonitor.exe_vxyz\0", NULL),
		CASE(WINE "version.dll\0GTA5.exe\0", NULL),
	};
	char out[160], tmp[512], buf[8];
	size_t i, n, prefix = sizeof(WINE) - 1;

	for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		const char *want = cases[i].want;
		bool match;

		memset(out, '!', sizeof(out));
		match = af_native_payload(OWNER, cases[i].args, cases[i].bytes,
					  out, sizeof(out));
		if (match != !!want || (want ? strcmp(out, want) : out[0] != 0)) {
			fprintf(stderr, "Case %zu expected %s, found %s\n", i,
				want ? want : "(false)", match ? out : "(false)");
			return 1;
		}
		assert(out[AF_NATIVE_ALIAS_CAP] == '!');
	}
	assert(!af_native_payload("com.foreign", WINE "a.exe\0", prefix + 6, out, sizeof(out)));
	assert(!af_native_payload("../x", WINE "a.exe\0", prefix + 6, out, sizeof(out)));
	assert(!af_native_payload(OWNER, NULL, 0, out, sizeof(out)));
	assert(!af_native_payload(OWNER, WINE, 0, out, sizeof(out)));
	assert(!af_native_payload(OWNER, WINE, prefix, NULL, 0));
	assert(!af_native_payload(OWNER, WINE "a.exe\0", prefix + 6, buf, sizeof(buf)));
	assert(!buf[0]);
	assert(af_native_payload(OWNER, WINE "a.exe\0", prefix + 6, out, sizeof("native:a.exe")));
	assert(!af_native_payload(OWNER, WINE "a.exe\0", prefix + 6, out, sizeof("native:a.exe") - 1));
	for (n = 0; n <= 120; n++) {
		memcpy(tmp, WINE, prefix);
		memset(tmp + prefix, 'A', n);
		memcpy(tmp + prefix + n, ".exe", sizeof(".exe"));
		assert(af_native_payload(OWNER, tmp, prefix + n + sizeof(".exe"), out,
					 sizeof(out)) == (n > 0 && n <= 116));
		if (n > 0 && n <= 116)
			assert(strlen(out) == 7 + n + 4 && out[7] == 'a');
	}
	puts("Native Wine payload/scoping parser passed");
	return 0;
}
