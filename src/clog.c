#include "clog.h"
#include "dynarr.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static ClogFmt g_fmt = CLOG_FMT_JSONL;

/// Set the global output format. Defaults to CLOG_FMT_JSONL.
void clog_set_fmt(ClogFmt fmt) { g_fmt = fmt; }

/* --- helpers ------------------------------------------------------------ */

static const char *level_str(ClogLevel level) {
	switch (level) {
		case CLOG_INF: return "INF";
		case CLOG_DBG: return "DBG";
		case CLOG_WRN: return "WRN";
		case CLOG_ERR: return "ERR";
		default:       return "???";
	}
}

static const char *level_color(ClogLevel level) {
	switch (level) {
		case CLOG_INF: return "\033[36m";   /* cyan     */
		case CLOG_DBG: return "\033[37m";   /* white    */
		case CLOG_WRN: return "\033[33m";   /* yellow   */
		case CLOG_ERR: return "\033[1;31m"; /* bold red */
		default:       return "";
	}
}

/// Fill ts[26] with the current local time in ANSI C format, newline stripped.
static void get_ts(char ts[26]) {
	time_t t = time(NULL);
	const char *s = ctime(&t);
	strncpy(ts, s, 25);
	ts[25] = '\0';
	if (ts[24] == '\n') ts[24] = '\0';
}

/// Write a JSON-escaped string to stdout without surrounding quotes.
static void write_json_str(const char *s) {
	for (; *s; s++) {
		switch (*s) {
			case '"':  fputs("\\\"", stdout); break;
			case '\\': fputs("\\\\", stdout); break;
			case '\n': fputs("\\n",  stdout); break;
			case '\r': fputs("\\r",  stdout); break;
			case '\t': fputs("\\t",  stdout); break;
			default:
				if ((unsigned char)*s < 0x20) {
					printf("\\u%04x", (unsigned char)*s);
				} else {
					putchar(*s);
				}
		}
	}
}

/// Print a single ClogEntry to stdout using the active format.
static void print_entry(const ClogEntry *e) {
	const char *lvl = level_str(e->level);
	switch (g_fmt) {
		case CLOG_FMT_JSONL:
			printf("{\"ts\":\"");
			write_json_str(e->ts);
			printf("\",\"level\":\"%s\",\"file\":\"", lvl);
			write_json_str(e->file);
			printf("\",\"line\":%u,\"func\":\"", e->line);
			write_json_str(e->func);
			printf("\",\"msg\":\"");
			write_json_str(e->msg);
			printf("\"}\n");
			break;
		case CLOG_FMT_TEXT:
			printf("%s:%u:%s %s %s %s\n", e->file, e->line, e->func, e->ts, lvl, e->msg);
			break;
		case CLOG_FMT_TEXT_COLOR:
			printf("%s:%u:%s %s %s%s\033[0m %s\n", e->file, e->line, e->func, e->ts, level_color(e->level), lvl, e->msg);
			break;
		default:
			fprintf(stderr, "Incorrect CLog format has been set: %d\n", g_fmt);
			exit(EXIT_FAILURE);
	}
}

/// Build a ClogEntry from the given fields, capturing the current timestamp.
static ClogEntry make_entry(ClogLevel level, const char *file, unsigned int line, const char *func, const char *msg) {
	ClogEntry e;
	e.level = level;
	get_ts(e.ts);
	e.file = file;
	e.line = line;
	e.func = func;
	strncpy(e.msg, msg, CLOG_MSG_MAX - 1);
	e.msg[CLOG_MSG_MAX - 1] = '\0';
	return e;
}

/* --- lifecycle ---------------------------------------------------------- */

/// Allocate and return a new empty CLog (dynamic array of ClogEntry).
CLog clog_log_init(void) {
	return da_new(ClogEntry);
}

/// Free a CLog and all its entries.
void clog_log_free(CLog log) {
	da_free(log);
}

/// Print all entries in log to stdout using the active format.
void clog_log_print(const CLog log) {
	size_t n = da_length(log);
	for (size_t i = 0; i < n; i++) {
		print_entry(&log[i]);
	}
}

/* --- write -------------------------------------------------------------- */

/// Immediately print a log entry to stdout. Called via the clog() macro.
void _clog_write_imm(ClogLevel level, const char *file, unsigned int line, const char *func, const char *msg) {
	ClogEntry e = make_entry(level, file, line, func, msg);
	print_entry(&e);
}

/// Append a log entry to a CLog. Called via the clogm() macro.
void _clog_write_log(CLog *log, ClogLevel level, const char *file, unsigned int line, const char *func, const char *msg) {
	ClogEntry e = make_entry(level, file, line, func, msg);
	CLog arr = *log;
	da_append(arr, e);
	*log = arr;
}
