/* SPDX-License-Identifier: GPL-2.0 */
#ifndef AF_NATIVE_PAYLOAD_H
#define AF_NATIVE_PAYLOAD_H

#ifdef __KERNEL__
#include <linux/string.h>
#include <linux/types.h>
#else
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#endif

#define AF_NATIVE_ALIAS_CAP 128

static inline char af_native_lower(char c)
{
	return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
}

static inline bool af_native_alpha(char c)
{
	c = af_native_lower(c);
	return c >= 'a' && c <= 'z';
}

static inline bool af_native_digit(char c)
{
	return c >= '0' && c <= '9';
}

static inline bool af_native_sep(char c, bool windows)
{
	return c == '/' || (windows && c == '\\');
}

/* Compare normalized separators for a fixed root prefix; never read past len. */
static inline size_t af_native_prefix(const char *path, size_t len,
					     const char *prefix, bool windows)
{
	size_t i;

	for (i = 0; prefix[i]; i++) {
		if (i == len)
			return 0;
		if (prefix[i] == '/') {
			if (!af_native_sep(path[i], windows))
				return 0;
		} else if ((windows ? af_native_lower(path[i]) : path[i]) !=
			   prefix[i]) {
			return 0;
		}
	}
	return i;
}

/* A bounded path below a known directory. Allow Wine's lib/wine/../../bin
 * spelling without allowing a component to leave the verified subtree.
 */
static inline bool af_native_relative_path(const char *path, size_t len,
					   bool windows, bool parents)
{
	size_t start = 0, i, depth = 0;

	for (i = 0; i <= len; i++) {
		size_t component;
		unsigned char c;

		if (i < len && !af_native_sep(path[i], windows)) {
			c = path[i];
			if (c < ' ' || c == 127 || c == ':' || c == '"' ||
			    c == '*' || c == '?' || (!windows && c == '\\'))
				return false;
			continue;
		}
		component = i - start;
		if (!component)
			return false;
		if ((component == 1 && path[start] == '.') ||
		    (component == 2 && path[start] == '.' && path[start + 1] == '.')) {
			if (i == len || !parents)
				return false;
			if (component == 2) {
				if (!depth)
					return false;
				depth--;
			}
		} else {
			depth++;
		}
		start = i + 1;
	}
	return true;
}

static inline bool af_native_owner_path(const char *path, size_t len,
					const char *package, size_t pkglen,
					bool windows)
{
	size_t root = af_native_prefix(path, len, "/data/data/", windows);

	if (!root)
		root = af_native_prefix(path, len, "/data/user/0/", windows);
	if (!root || len - root <= pkglen ||
	    memcmp(path + root, package, pkglen) ||
	    !af_native_sep(path[root + pkglen], windows))
		return false;
	root += pkglen + 1;
	return af_native_relative_path(path + root, len - root, windows, true);
}

static inline const char *af_native_leaf(const char *path, size_t len, bool windows)
{
	const char *leaf = path;
	size_t i;

	for (i = 0; i < len; i++)
		if (af_native_sep(path[i], windows))
			leaf = path + i + 1;
	return leaf;
}

static inline bool af_native_eq(const char *text, size_t len, const char *literal)
{
	size_t i;

	for (i = 0; i < len && literal[i]; i++)
		if (af_native_lower(text[i]) != literal[i])
			return false;
	return i == len && !literal[i];
}

/* Shared storage may also contain app-private Android directories. */
static inline bool af_native_external_owner(const char *path, size_t len,
					    const char *package, size_t pkglen)
{
	size_t start = 0, i;
	bool android = false;

	for (i = 0; i < len; i++) {
		const char *part;
		size_t partlen, owner;

		if (!af_native_sep(path[i], true))
			continue;
		part = path + start;
		partlen = i - start;
		if (android && (af_native_eq(part, partlen, "data") ||
				  af_native_eq(part, partlen, "obb") ||
				  af_native_eq(part, partlen, "media"))) {
			owner = i + 1;
			if (len - owner <= pkglen || memcmp(path + owner, package, pkglen) ||
			    !af_native_sep(path[owner + pkglen], true))
				return false;
		}
		android = af_native_eq(part, partlen, "android");
		start = i + 1;
	}
	return true;
}

static inline bool af_native_windows_path(const char *path, size_t len,
					  const char *package, size_t pkglen)
{
	size_t root;

	if (!len || path[0] == '-' || path[0] == '\\')
		return false;
	if (len >= 2 && path[1] == ':') {
		if (len < 4 || !af_native_alpha(path[0]) || !af_native_sep(path[2], true))
			return false;
		/* Wine's Z: is the host filesystem, not a private DOS drive. */
		if (af_native_lower(path[0]) != 'z')
			return af_native_relative_path(path + 3, len - 3, true, false);
		path += 2;
		len -= 2;
	}
	if (!af_native_sep(path[0], true))
		return af_native_relative_path(path, len, true, false);
	if (af_native_owner_path(path, len, package, pkglen, true))
		return true;
	root = af_native_prefix(path, len, "/storage/", true);
	if (!root)
		root = af_native_prefix(path, len, "/sdcard/", true);
	return root && af_native_relative_path(path + root, len - root, true, false) &&
		af_native_external_owner(path + root, len - root, package, pkglen);
}

static inline bool af_native_alias(const char *leaf, size_t length, char *out,
				  size_t capacity)
{
	const char prefix[] = "native:";
	size_t i;

	if (!length || length >= capacity || sizeof(prefix) > capacity - length ||
	    leaf[0] == '.' || leaf[0] == '-' || leaf[0] == ' ' || leaf[length - 1] == ' ')
		return false;
	for (i = 0; i < length; i++) {
		char c = leaf[i];

		if (!af_native_alpha(c) && !af_native_digit(c) && c != '.' &&
		    c != '-' && c != '_' && c != ' ')
			return false;
	}
	memcpy(out, prefix, sizeof(prefix) - 1);
	for (i = 0; i < length; i++)
		out[sizeof(prefix) - 1 + i] = af_native_lower(leaf[i]);
	out[sizeof(prefix) - 1 + length] = 0;
	return true;
}

static inline bool af_native_exe_alias(const char *leaf, size_t length, char *out,
				      size_t capacity)
{
	const char monitor[] = "winmonitor.exe_v";
	size_t i;

	/* Current GameHub's private monitor appends a version to its EXE name. */
	if (length >= sizeof(monitor) && af_native_eq(leaf, sizeof(monitor) - 1, monitor)) {
		for (i = sizeof(monitor) - 1; i < length; i++)
			if (!af_native_digit(leaf[i]))
				return false;
		length = sizeof("winmonitor.exe") - 1;
	}
	return length > 4 && af_native_eq(leaf + length - 4, 4, ".exe") &&
		af_native_alias(leaf, length, out, capacity);
}

/* args is a bounded NUL-delimited argv prefix. UID/package ownership is
 * verified by the caller; this helper only interprets recognized launch
 * shapes. In a bounded snapshot later arguments may be truncated: only
 * fully terminated identity-bearing argv[0] and argv[1] are considered.
 */
static inline bool af_native_payload(const char *package, const char *args,
				     size_t bytes, char *out, size_t cap)
{
	const char *end, *leaf, *payload;
	size_t pkglen = 0, len;
	bool scope, linker;

	if (!out || !cap)
		return false;
	out[0] = 0;
	if (!package || !args || !bytes)
		return false;
	if (cap > AF_NATIVE_ALIAS_CAP)
		cap = AF_NATIVE_ALIAS_CAP;
	while (pkglen < AF_NATIVE_ALIAS_CAP && package[pkglen]) {
		char c = package[pkglen++];

		if (!af_native_alpha(c) && !af_native_digit(c) && c != '_' && c != '.')
			return false;
		if (c == '.' && pkglen > 1 && package[pkglen - 2] == '.')
			return false;
	}
	if (!pkglen || pkglen == AF_NATIVE_ALIAS_CAP || package[0] == '.' ||
	    package[pkglen - 1] == '.')
		return false;
	end = memchr(args, 0, bytes);
	if (!end || end == args)
		return false;
	len = end - args;
	scope = af_native_owner_path(args, len, package, pkglen, false);
	linker = len == sizeof("/system/bin/linker64") - 1 &&
		!memcmp(args, "/system/bin/linker64", len);
	if (!scope && !linker)
		return false;
	if (scope) {
		leaf = af_native_leaf(args, len, false);
		len = end - leaf;
		if (af_native_eq(leaf, len, "wineserver"))
			return af_native_alias(leaf, len, out, cap);
		if (!af_native_eq(leaf, len, "wine") && !af_native_eq(leaf, len, "wine64") &&
		    !af_native_eq(leaf, len, "wine-preloader") &&
		    !af_native_eq(leaf, len, "wine64-preloader"))
			return false;
	}
	payload = end + 1;
	bytes -= payload - args;
	end = memchr(payload, 0, bytes);
	if (!end || end == payload)
		return false;
	len = end - payload;
	if (linker && af_native_owner_path(payload, len, package, pkglen, false)) {
		leaf = af_native_leaf(payload, len, false);
		if (af_native_eq(leaf, end - leaf, "pulseaudio") ||
		    af_native_eq(leaf, end - leaf, "jwm") ||
		    af_native_eq(leaf, end - leaf, "wineserver"))
			return af_native_alias(leaf, end - leaf, out, cap);
	}
	if (!af_native_windows_path(payload, len, package, pkglen))
		return false;
	leaf = af_native_leaf(payload, len, true);
	return af_native_exe_alias(leaf, end - leaf, out, cap);
}

#endif
