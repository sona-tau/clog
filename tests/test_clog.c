#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "test.h"
#include "clog.h"
#include "dynarr.h"

/* --- stdout capture helpers -------------------------------------------- */

static FILE *capture_begin(int *saved_fd) {
	FILE *tmp = tmpfile();
	*saved_fd = dup(STDOUT_FILENO);
	dup2(fileno(tmp), STDOUT_FILENO);
	return tmp;
}

static void capture_end(FILE *tmp, int saved_fd, char *buf, size_t size) {
	fflush(stdout);
	dup2(saved_fd, STDOUT_FILENO);
	close(saved_fd);
	rewind(tmp);
	if (fgets(buf, (int)size, tmp) == NULL) buf[0] = '\0';
	fclose(tmp);
}

/* --- monoid tests ------------------------------------------------------- */

static void test_init_empty(void) {
	CLog log = clog_log_init();
	ASSERT_NOT_NULL(log);
	ASSERT_EQ(da_length(log), (size_t)0);
	clog_log_free(log);
}

static void test_append_count(void) {
	CLog log = clog_log_init();
	clogm(CLOG_INF, log, "one");
	clogm(CLOG_DBG, log, "two");
	clogm(CLOG_ERR, log, "three");
	ASSERT_EQ(da_length(log), (size_t)3);
	clog_log_free(log);
}

static void test_entry_fields(void) {
	CLog log = clog_log_init();
	clogm(CLOG_WRN, log, "hello");
	ClogEntry *e = &log[0];
	ASSERT_EQ(e->level, CLOG_WRN);
	ASSERT_STR_EQ(e->msg, "hello");
	ASSERT_NOT_NULL(e->file);
	ASSERT_NOT_NULL(e->func);
	ASSERT(e->line > 0);
	ASSERT(e->ts[0] != '\0');
	clog_log_free(log);
}

static void test_msg_truncation(void) {
	CLog log = clog_log_init();
	char big[CLOG_MSG_MAX + 64];
	memset(big, 'a', sizeof(big) - 1);
	big[sizeof(big) - 1] = '\0';
	clogm(CLOG_INF, log, big);
	ASSERT_EQ(strlen(log[0].msg), (size_t)(CLOG_MSG_MAX - 1));
	clog_log_free(log);
}

/* --- format tests ------------------------------------------------------- */

static void test_jsonl_fields(void) {
	clog_set_fmt(CLOG_FMT_JSONL);
	int saved; char buf[4096];
	FILE *tmp = capture_begin(&saved);
	clog(CLOG_ERR, "boom");
	capture_end(tmp, saved, buf, sizeof(buf));

	ASSERT_NOT_NULL(strstr(buf, "\"level\":\"ERR\""));
	ASSERT_NOT_NULL(strstr(buf, "\"msg\":\"boom\""));
	ASSERT_NOT_NULL(strstr(buf, "\"ts\":\""));
	ASSERT_NOT_NULL(strstr(buf, "\"file\":\""));
	ASSERT_NOT_NULL(strstr(buf, "\"func\":\""));
	clog_set_fmt(CLOG_FMT_JSONL);
}

static void test_jsonl_escaping(void) {
	clog_set_fmt(CLOG_FMT_JSONL);
	int saved; char buf[4096];
	FILE *tmp = capture_begin(&saved);
	clog(CLOG_INF, "say \"hello\"");
	capture_end(tmp, saved, buf, sizeof(buf));

	ASSERT_NOT_NULL(strstr(buf, "say \\\"hello\\\""));
	clog_set_fmt(CLOG_FMT_JSONL);
}

static void test_text_fields(void) {
	clog_set_fmt(CLOG_FMT_TEXT);
	int saved; char buf[4096];
	FILE *tmp = capture_begin(&saved);
	clog(CLOG_INF, "hello world");
	capture_end(tmp, saved, buf, sizeof(buf));

	ASSERT_NOT_NULL(strstr(buf, "INF"));
	ASSERT_NOT_NULL(strstr(buf, "hello world"));
	clog_set_fmt(CLOG_FMT_JSONL);
}

static void test_print_smoke(void) {
	clog_set_fmt(CLOG_FMT_JSONL);
	CLog log = clog_log_init();
	clogm(CLOG_INF, log, "a");
	clogm(CLOG_WRN, log, "b");
	int saved; char buf[4096];
	FILE *tmp = capture_begin(&saved);
	clog_log_print(log);
	capture_end(tmp, saved, buf, sizeof(buf));

	ASSERT_NOT_NULL(strstr(buf, "\"level\":\"INF\""));
	clog_log_free(log);
	clog_set_fmt(CLOG_FMT_JSONL);
}

/* ----------------------------------------------------------------------- */

int main(void) {
	test_init_empty();
	test_append_count();
	test_entry_fields();
	test_msg_truncation();
	test_jsonl_fields();
	test_jsonl_escaping();
	test_text_fields();
	test_print_smoke();
	printf("test_clog: all tests passed\n");
	return 0;
}
