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

static inline bool fp_gamehub_account(const void *mm, const void *renderer, const void *workload)
{
	return mm && (mm == renderer || mm == workload);
}
#endif
