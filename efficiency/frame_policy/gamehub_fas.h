/* SPDX-License-Identifier: GPL-2.0 */
#ifndef FRAME_POLICY_GAMEHUB_H
#define FRAME_POLICY_GAMEHUB_H

#ifdef __KERNEL__
#include <linux/string.h>
#include <linux/types.h>
#else
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#endif

#define FP_GAMEHUB "com.antutu.ABenchMark"
#define FP_GAMEHUB_RENDERER FP_GAMEHUB ":pcengine"

/* Exact observed loader layout. Scope the initial adapter to the tested title.
 * get_cmdline() can return a truncated tail: only complete identity arguments
 * are accepted. The caller verifies both owner UID and live parent relation.
 */
static inline bool fp_gamehub_watchdogs2(const char *args, size_t size)
{
	const char system[] = "/system/bin/linker64";
	const char apex[] = "/apex/com.android.runtime/bin/linker64";
	const char root[] = "/storage/";
	const char exe[] = "/WatchDogs2.exe";
	const char *end, *payload, *next;
	size_t i, start = 1, length;

	end = memchr(args, 0, size);
	if (!end)
		return false;
	length = end - args;
	if (!(length == sizeof(system) - 1 && !memcmp(args, system, length)) &&
	    !(length == sizeof(apex) - 1 && !memcmp(args, apex, length)))
		return false;
	payload = end + 1;
	next = memchr(payload, 0, size - (payload - args));
	if (!next)
		return false;
	length = next - payload;
	if (length < sizeof(root) + sizeof(exe) - 2 ||
	    memcmp(payload, root, sizeof(root) - 1) ||
	    memcmp(next - (sizeof(exe) - 1), exe, sizeof(exe) - 1))
		return false;
	for (i = 1; i < length; i++) {
		if ((unsigned char)payload[i] < ' ' || payload[i] == '\\')
			return false;
		if (payload[i] != '/')
			continue;
		/* Reject dot components and empty path components. */
		if (i == start || (i == start + 1 && payload[start] == '.') ||
		    (i == start + 2 && payload[start] == '.' && payload[start + 1] == '.'))
			return false;
		start = i + 1;
	}
	return true;
}

static inline char fp_gamehub_lower(char c)
{
	return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
}

static inline bool fp_gamehub_ieq(const char *a, size_t alen, const char *b)
{
	size_t i;

	for (i = 0; b[i]; i++) {
		if (i == alen || fp_gamehub_lower(a[i]) != fp_gamehub_lower(b[i]))
			return false;
	}
	return i == alen;
}

static inline bool fp_gamehub_ends_exe(const char *s, size_t len)
{
	return len > 4 && s[len - 4] == '.' &&
	       fp_gamehub_lower(s[len - 3]) == 'e' &&
	       fp_gamehub_lower(s[len - 2]) == 'x' &&
	       fp_gamehub_lower(s[len - 1]) == 'e';
}

static inline bool fp_gamehub_helper_exe(const char *leaf, size_t len)
{
	static const char *const helpers[] = {
		"services.exe", "winedevice.exe", "plugplay.exe", "svchost.exe",
		"winmonitor.exe", "explorer.exe", "rpcss.exe", "tabtip.exe",
		"conhost.exe", "start.exe", "cmd.exe", "msiexec.exe",
		"gtavlauncher.exe", "playgtav.exe", "launcher.exe", "ghcertfix.exe",
		"wineboot.exe", "rundll32.exe", "crashhandler.exe", "socialclubhelper.exe",
	};
	size_t i;

	for (i = 0; i < sizeof(helpers) / sizeof(helpers[0]); i++) {
		if (fp_gamehub_ieq(leaf, len, helpers[i]))
			return true;
	}
	return false;
}

static inline bool fp_gamehub_valid_unix_path(const char *path, size_t len)
{
	size_t i, start = 1;

	if (len < 2 || path[0] != '/')
		return false;
	for (i = 1; i < len; i++) {
		if ((unsigned char)path[i] < ' ' || path[i] == '\\')
			return false;
		if (path[i] != '/')
			continue;
		if (i == start || (i == start + 1 && path[start] == '.') ||
		    (i == start + 2 && path[start] == '.' && path[start + 1] == '.'))
			return false;
		start = i + 1;
	}
	return start < len;
}

static inline bool fp_gamehub_wine_loader(const char *arg0, size_t len)
{
	static const char p1[] = "/data/data/" FP_GAMEHUB "/";
	static const char p2[] = "/data/user/0/" FP_GAMEHUB "/";
	const char *leaf = arg0;
	size_t i, leaf_len;

	if (!fp_gamehub_valid_unix_path(arg0, len))
		return false;
	if (!((len > sizeof(p1) - 1 && !memcmp(arg0, p1, sizeof(p1) - 1)) ||
	      (len > sizeof(p2) - 1 && !memcmp(arg0, p2, sizeof(p2) - 1))))
		return false;
	for (i = 0; i < len; i++) {
		if (arg0[i] == '/')
			leaf = arg0 + i + 1;
	}
	leaf_len = (size_t)((arg0 + len) - leaf);
	return fp_gamehub_ieq(leaf, leaf_len, "wine") ||
	       fp_gamehub_ieq(leaf, leaf_len, "wine64") ||
	       fp_gamehub_ieq(leaf, leaf_len, "wine-preloader") ||
	       fp_gamehub_ieq(leaf, leaf_len, "wine64-preloader");
}

/* Match GameHub PC workloads: both WatchDogs2/linker64 and generic Wine/Proton
 * .exe games (e.g. GTA5.exe) while rejecting system/Wine helper executables.
 */
static inline bool fp_gamehub_workload(const char *args, size_t size)
{
	const char system[] = "/system/bin/linker64";
	const char apex[] = "/apex/com.android.runtime/bin/linker64";
	const char root[] = "/storage/";
	const char *end, *payload, *next, *leaf;
	size_t arg0_len, pay_len, leaf_len, i;
	bool is_linker, is_wine;

	if (fp_gamehub_watchdogs2(args, size))
		return true;
	end = memchr(args, 0, size);
	if (!end)
		return false;
	arg0_len = (size_t)(end - args);
	is_linker = (arg0_len == sizeof(system) - 1 && !memcmp(args, system, arg0_len)) ||
		    (arg0_len == sizeof(apex) - 1 && !memcmp(args, apex, arg0_len));
	is_wine = !is_linker && fp_gamehub_wine_loader(args, arg0_len);
	if (!is_linker && !is_wine)
		return false;

	payload = end + 1;
	if (payload >= args + size)
		return false;
	next = memchr(payload, 0, size - (size_t)(payload - args));
	if (!next)
		return false;
	pay_len = (size_t)(next - payload);
	if (!pay_len || !fp_gamehub_ends_exe(payload, pay_len))
		return false;

	if (is_linker) {
		if (pay_len <= sizeof(root) - 1 || memcmp(payload, root, sizeof(root) - 1) ||
		    !fp_gamehub_valid_unix_path(payload, pay_len))
			return false;
	} else {
		for (i = 0; i < pay_len; i++) {
			if ((unsigned char)payload[i] < ' ')
				return false;
		}
	}

	leaf = payload;
	for (i = 0; i < pay_len; i++) {
		if (payload[i] == '/' || payload[i] == '\\')
			leaf = payload + i + 1;
	}
	leaf_len = (size_t)(next - leaf);
	if (!fp_gamehub_ends_exe(leaf, leaf_len) || fp_gamehub_helper_exe(leaf, leaf_len))
		return false;
	return true;
}

static inline bool fp_gamehub_account(const void *mm, const void *renderer, const void *workload)
{
	return mm && (mm == renderer || mm == workload);
}
#endif
