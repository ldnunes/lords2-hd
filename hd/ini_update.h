/* ini_update.h - new settings reach a player's lords2hd.ini. Included by lords2hd.c (after logf_).
 *
 * At each start, ini_add_missing() adds the settings lords2hd.ini doesn't have yet, with their comments and default
 * values. Nothing that is there changes: not a value, a comment, a line the patch doesn't know, or their order. No
 * lords2hd.ini = the whole shipped one is written. It works however the patch was updated (installer, zip or a copied
 * ddraw.dll); the zip has no lords2hd.ini, so unzipping it can't replace a player's settings.
 *
 * The shipped ini is in the DLL. Windows' own reader (GetPrivateProfileString, as read_settings uses) says which keys
 * are missing; the parsing here only finds where a new one goes. The result is written beside the ini and read back
 * before it replaces it. Anything unexpected leaves the ini as it is: a missing key has the same default in the code. */

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc23-extensions"
static const char kShippedIni[] = {
#embed "lords2hd.ini"
	, 0
};
#pragma clang diagnostic pop
#define INI_MAX (1 << 20)   // a larger lords2hd.ini isn't ours to edit

enum { INI_BLANK, INI_NOTE, INI_SECTION, INI_KEY, INI_OTHER };
/* One line of an ini: what it is, its section's or key's name, and where the next line starts. */
static int ini_line(const char *p, const char *end, char *name, int cap, const char **next)
{
	const char *e = memchr(p, '\n', end - p), *q;
	*next = e = e ? e + 1 : end;
	name[0] = 0;
	while (e > p && strchr("\r\n\t ", e[-1])) e--;
	while (p < e && (*p == ' ' || *p == '\t')) p++;
	if (p == e) return INI_BLANK;
	if (*p == ';') return INI_NOTE;
	int kind = *p == '[' ? INI_SECTION : INI_KEY;
	if (kind == INI_SECTION) p++;
	q = memchr(p, kind == INI_SECTION ? ']' : '=', e - p);
	if (!q) return INI_OTHER;
	while (q > p && (q[-1] == ' ' || q[-1] == '\t')) q--;
	while (p < q && (*p == ' ' || *p == '\t')) p++;
	lstrcpynA(name, p, (int)(q - p) + 1 < cap ? (int)(q - p) + 1 : cap);
	return kind;
}

/* Where a new line goes: after the key's line in the first section of that name, or after the section's own line
 * (key NULL, or not found). -1 = no such section. */
static int ini_after(const char *s, int n, const char *sec, const char *key)
{
	const char *end = s + n, *next;
	char name[64];
	int at = -1;
	// a UTF-8 file may start with a byte order mark
	for (const char *p = n >= 3 && !memcmp(s, "\xEF\xBB\xBF", 3) ? s + 3 : s; p < end; p = next) {
		int kind = ini_line(p, end, name, sizeof name, &next);
		if (kind == INI_SECTION) {
			if (at >= 0) break;
			if (!lstrcmpiA(name, sec)) at = (int)(next - s);
		} else if (kind == INI_KEY && at >= 0 && key && !lstrcmpiA(name, key)) return (int)(next - s);
	}
	return at;
}

/* Puts lines of the shipped ini (they end in \n) at that place, with the file's own line ends. The buffer has room. */
static void ini_put(char *s, int *n, int at, const char *text, int len, BOOL crlf)
{
	int lines = 0, w = at;
	BOOL open = at == *n && at > 0 && s[at - 1] != '\n';   // the file's last line has no line end yet
	for (int i = 0; i < len; i++) lines += text[i] == '\n';
	int grow = len + (crlf ? lines : 0) + (open ? (crlf ? 2 : 1) : 0);
	memmove(s + at + grow, s + at, *n - at);
	if (open) { if (crlf) s[w++] = '\r'; s[w++] = '\n'; }
	for (int i = 0; i < len; i++) {
		if (text[i] == '\n' && crlf) s[w++] = '\r';
		s[w++] = text[i];
	}
	*n += grow;
}

static BOOL ini_has(const char *path, const char *sec, const char *key, char *val, int cap)
{
	GetPrivateProfileStringA(sec, key, "\x01", val, cap, path);
	return val[0] != '\x01';
}

/* Sections an ini that is already there never gets new lines in:
 * [Patch]: an ini without its IniVersion is from before 1.5.0, and the installer replaces it once (lords2hd.iss).
 * [Multiplayer] while lotr2net.ini is still there: dplayx.dll moves in only the keys lords2hd.ini doesn't have. */
static BOOL ini_skip(const char *sec, BOOL fresh, BOOL lotr2net)
{
	return (!fresh && !lstrcmpiA(sec, "Patch")) || (lotr2net && !lstrcmpiA(sec, "Multiplayer"));
}

/* The new file reads as it should: every shipped key there before has the same value, and every new one the shipped
 * value (none in a section that gets no lines). */
static BOOL ini_verify(const char *ship, int shipN, const char *path, BOOL fresh, BOOL lotr2net)
{
	char sec[64] = "", name[64], was[256], now[256], def[256];
	const char *end = ship + shipN, *next;
	WritePrivateProfileStringA(NULL, NULL, NULL, path);   // (drops what Windows may have cached of it)
	for (const char *p = ship; p < end; p = next) {
		int kind = ini_line(p, end, name, sizeof name, &next);
		if (kind == INI_SECTION) lstrcpynA(sec, name, sizeof sec);
		if (kind != INI_KEY) continue;
		BOOL had = !fresh && ini_has(g_iniPath, sec, name, was, sizeof was);
		BOOL has = ini_has(path, sec, name, now, sizeof now);
		if (!had && ini_skip(sec, fresh, lotr2net)) { if (has) return FALSE; continue; }
		const char *v = (const char *)memchr(p, '=', next - p) + 1;
		lstrcpynA(def, v, (int)(next - v) < (int)sizeof def ? (int)(next - v) : (int)sizeof def);   // (without its \n)
		if (!has || strcmp(now, had ? was : def)) return FALSE;
	}
	return TRUE;
}

/* Writes the file beside the ini, checks it and puts it in the ini's place. NULL, or what went wrong. */
static const char *ini_replace(const char *s, int n, const char *ship, int shipN, BOOL fresh, BOOL lotr2net)
{
	char tmp[MAX_PATH + 8], real[2 * MAX_PATH];
	DWORD done = 0;
	if (!fresh && GetFileAttributesA(g_iniPath) & FILE_ATTRIBUTE_READONLY) return "it's read-only";
	snprintf(tmp, sizeof tmp, "%s.new", g_iniPath);
	HANDLE h = CreateFileA(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if (h == INVALID_HANDLE_VALUE) return "its folder can't be written to";
	const char *bad = NULL;
	// In a protected folder (Program Files) Windows may redirect an old game's files to a copy of the player's own
	// (VirtualStore), which would hide the ini there from then on.
	DWORD r = GetFinalPathNameByHandleA(h, real, sizeof real, FILE_NAME_NORMALIZED);
	if (r && r < sizeof real && strstr(real,"\\VirtualStore\\")) bad = "Windows redirects writes to its folder";
	else if (!WriteFile(h, s, n, &done, NULL) || done != (DWORD)n || !FlushFileBuffers(h)) bad = "the new one couldn't be written";
	CloseHandle(h);
	if (!bad && !ini_verify(ship, shipN, tmp, fresh, lotr2net)) bad = "the new one didn't read back right";
	if (!bad && !MoveFileExA(tmp, g_iniPath, MOVEFILE_WRITE_THROUGH | (fresh ? 0 : MOVEFILE_REPLACE_EXISTING)))
		bad = "it couldn't be replaced";
	if (bad) DeleteFileA(tmp);
	else WritePrivateProfileStringA(NULL, NULL, NULL, g_iniPath);
	return bad;
}

/* Returns how many settings were added (0 = the ini is up to date), or -1 if the ini was left alone because it
 * couldn't be read or changed. */
static int ini_add_missing(void)
{
	char *ship = malloc(sizeof kShippedIni), *s = NULL, names[1024] = "", path[MAX_PATH + 16];
	const char *bad = NULL, *next;
	int shipN = 0, n = 0, added = 0, changed = 0;
	if (!ship) return -1;
	for (const char *p = kShippedIni; *p; p++) if (*p != '\r') ship[shipN++] = *p;   // (a checkout's line ends vary)
	snprintf(path, sizeof path, "%s\\lotr2net.ini", g_gameDir);
	BOOL lotr2net = GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES, fresh = FALSE;

	HANDLE h = CreateFileA(g_iniPath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
	if (h == INVALID_HANDLE_VALUE) {
		fresh = GetLastError() == ERROR_FILE_NOT_FOUND;
		if (!fresh) bad = "it couldn't be read";
	}
	DWORD size = h == INVALID_HANDLE_VALUE ? 0 : GetFileSize(h, NULL), got = 0;
	if (size > INI_MAX) bad = "it's too large";   // (INVALID_FILE_SIZE too)
	// room for the whole shipped ini with \r\n, and a blank line before each section
	if (!bad && !(s = malloc(size + 2 * shipN + 256))) bad = "out of memory";
	if (!bad && size && (!ReadFile(h, s, size, &got, NULL) || got != size)) bad = "it couldn't be read";
	if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
	n = (int)got;
	if (!bad && n >= 2 && (!memcmp(s, "\xFF\xFE", 2) || !memcmp(s, "\xFE\xFF", 2) || memchr(s, 0, n))) bad = "it isn't plain text";

	if (!bad) {
		const char *nl = memchr(s, '\n', n), *end = ship + shipN, *notes = ship;
		BOOL crlf = !nl || (nl > s && nl[-1] == '\r'), skip = FALSE, whole = FALSE;
		char sec[64] = "", key[64] = "", name[64], val[256];   // key: the shipped key before, in this section
		for (const char *p = ship; p < end; p = next) {
			int kind = ini_line(p, end, name, sizeof name, &next);
			if (kind == INI_NOTE) continue;   // (it goes with the key below it)
			if (kind == INI_SECTION) {
				if (!sec[0] && fresh) ini_put(s, &n, n, ship, (int)(notes - ship), TRUE);   // what's above the first section
				lstrcpynA(sec, name, sizeof sec);
				key[0] = 0;
				skip = ini_skip(sec, fresh, lotr2net);
				whole = !skip && ini_after(s, n, sec, NULL) < 0;
				if (whole) {   // a section that isn't there goes in whole, notes and all, at the end
					const char *q = p, *stop = next, *nx;
					for (q = next; q < end; q = nx) {
						char nm[64];
						int k = ini_line(q, end, nm, sizeof nm, &nx);
						if (k == INI_SECTION) break;
						if (k != INI_BLANK) stop = nx;
						if (k == INI_KEY) {
							added++;
							if (strlen(names) + strlen(nm) + 3 < sizeof names) { if (names[0]) strcat(names, ", "); strcat(names, nm); }
						}
					}
					if (n && !(n >= 2 && s[n - 1] == '\n' && (s[n - 2] == '\n' || (n >= 3 && s[n - 2] == '\r' && s[n - 3] == '\n'))))
						ini_put(s, &n, n, "\n", 1, crlf);
					ini_put(s, &n, n, p, (int)(stop - p), crlf);
					changed = 1;
				}
			} else if (kind == INI_KEY) {
				if (!skip && !whole) {
					if (!ini_has(g_iniPath, sec, name, val, sizeof val)) {
						ini_put(s, &n, ini_after(s, n, sec, key[0] ? key : NULL), notes, (int)(next - notes), crlf);
						added++; changed = 1;
						if (strlen(names) + strlen(name) + 3 < sizeof names) { if (names[0]) strcat(names, ", "); strcat(names, name); }
					}
				}
				lstrcpynA(key, name, sizeof key);
			}
			notes = next;
		}
		if (changed) bad = ini_replace(s, n, ship, shipN, fresh, lotr2net);
	}
	if (bad) logf_("lords2hd.ini: left as it is: %s (settings it doesn't have use their defaults)", bad);
	else if (fresh) logf_("lords2hd.ini: there was none, written with the default settings");
	else if (added) logf_("lords2hd.ini: %d new setting(s) added, nothing else changed: %s", added, names);
	else if (changed) logf_("lords2hd.ini: new notes added, nothing else changed");
	free(s);
	free(ship);
	return bad ? -1 : added;
}
