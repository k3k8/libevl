/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2019 Philippe Gerum  <rpm@xenomai.org>
 */

#include <errno.h>
#include <error.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>
#include <ctype.h>
#include <libgen.h>
#include <getopt.h>
#include <stdbool.h>
#include <sys/wait.h>
#include <evl/evl.h>
#include <evl/control-abi.h>

static char *find_install_dir(const char *arg0, const char *subdir)
{
	char *exepath, *bindir, *ipath;
	int ret;

	exepath = malloc(PATH_MAX + 1);
	if (exepath == NULL)
		error(1, ENOMEM, "malloc");

	ret = readlink("/proc/self/exe", exepath, PATH_MAX);
	if (ret < 0)
		error(1, errno, "readlink");

	exepath[ret] = '\0';
	bindir = dirname(exepath);
	ret = asprintf(&ipath, "%s/%s", dirname(bindir), subdir);
	if (ret < 0)
		error(1, errno, "malloc");

	return ipath;
}

static bool find_word(const char *path, const char *word)
{
	char *line = NULL, *w, *p;
	bool found = false;
	size_t len;
	FILE *fp;

	fp = fopen(path, "r");
	if (fp == NULL)
		return false;

	while (getline(&line, &len, fp) > 0) {
		for (w = strtok_r(line, " \t\n", &p); w;
		     w = strtok_r(NULL, " \t\n", &p)) {
			if (!strcmp(w, word)) {
				found = true;
				goto out;
			}
		}
	}
out:
	free(line);
	fclose(fp);

	return found;
}

static bool match_string(const char *path, const char *s)
{
	char buf[BUFSIZ];
	size_t len;
	FILE *fp;

	fp = fopen(path, "r");
	if (fp == NULL)
		return false;

	len = fread(buf, 1, sizeof(buf), fp);
	fclose(fp);

	return len < 1 ? false : memmem(buf, len, s, strlen(s)) != NULL;
}

static void detect_vm(const char *cmd)
{
	static const char *const no_vm_probe[] = {
		"check", "help", "net", "ps", "start", "stop", "trace", NULL
	};
	const char *p = getenv("EVL_ON_VM");
	const char *const *n;
	int status;

	for (n = no_vm_probe; *n; n++) {
		if (!strcmp(cmd, *n))
			return;
	}

	if (p && *p)
		return;

	status = system("systemd-detect-virt --vm --quiet 2>/dev/null");
	/* '127' means that could not find detect-virt. Eeek, I know. */
	if (status != -1 && WIFEXITED(status) && WEXITSTATUS(status) != 127) {
		if (WEXITSTATUS(status) == 0)
			setenv("EVL_ON_VM", "y", 1);
		return;
	}

	if (find_word("/proc/cpuinfo", "hypervisor") ||
		match_string("/proc/device-tree/compatible", "linux,dummy-virt"))
		setenv("EVL_ON_VM", "y", 1);
}

static void usage(void)
{
	fprintf(stderr, "usage: evl [options] [<command> [<args>]]\n");
        fprintf(stderr, "-P --prefix=<path>   set command path prefix\n");
        fprintf(stderr, "-v -V --version      print library and required ABI versions\n");
        fprintf(stderr, "-h --help            this help\n");
}

#define short_optlist "+P:Vvh"

static const struct option options[] = {
	{
		.name = "prefix",
		.has_arg = required_argument,
		.val = 'P'
	},
	{
		.name = "version",
		.has_arg = no_argument,
		.val = 'V'
	},
	{
		.name = "version",
		.has_arg = no_argument,
		.val = 'v'
	},
	{
		.name = "help",
		.has_arg = no_argument,
		.val = 'h'
	},
	{ /* Sentinel */ }
};

int main(int argc, char *const argv[])
{
	char *cmddir = NULL, *searchpath, **cmdargv, *cmd, *evlcmd, *testdir;
	const char *arg0 = argv[0];
	int ret, c, n, cmdargc;

	opterr = 0;

	do {
		c = getopt_long(argc, argv, short_optlist, options, NULL);
		switch (c) {
		case 0:
		case 'P':
			cmddir = optarg;
			break;
		case 'v':
		case 'V':
			printf("%s [requires ABI %d]\n",
				evl_get_version().version_string,
				EVL_ABI_PREREQ);
			exit(0);
		case 'h':
			cmd = "help";
			break;
		case '?':
			usage();
			return 2;
		default:
			break;
		}
	} while (c != EOF && c != '?');

	if (optind >= argc) {
		cmd = "help";
		optind = argc - 1;
		usage();
	} else {
		cmd = argv[optind];
	}

	ret = asprintf(&evlcmd, "evl-%s", cmd);
	if (ret < 0)
		error(1, ENOMEM, "%s", arg0);

	if (cmddir == NULL)
		cmddir = find_install_dir(arg0, CMDDIR);

	ret = asprintf(&searchpath, "%s:%s", getenv("PATH"), cmddir);
	if (ret < 0)
		error(1, ENOMEM, "%s", arg0);

	ret = asprintf(&testdir, "%s/tests", cmddir);
	if (ret < 0)
		error(1, ENOMEM, "%s", arg0);

	setenv("EVL_CMDDIR", cmddir, 1);
	setenv("EVL_TESTDIR", testdir, 1);
	setenv("EVL_SYSDIR", "/sys/devices/virtual", 1);
	/* Prefer tracefs over debugfs (obsolete) mountpoint. */
	if (!access("/sys/kernel/tracing/evl", F_OK))
		setenv("EVL_TRACEDIR", "/sys/kernel/tracing", 1);
	else
		setenv("EVL_TRACEDIR", "/sys/kernel/debug/tracing", 1);
	detect_vm(cmd);
	setenv("PATH", searchpath, 1);

	cmdargv = malloc(sizeof(char *) * (argc - optind + 1));
	if (cmdargv == NULL)
		error(1, ENOMEM, "malloc");
	cmdargv[0] = evlcmd;
	for (n = optind + 1, cmdargc = 1; n < argc; n++)
		cmdargv[cmdargc++] = argv[n];
	cmdargv[cmdargc++] = NULL;

	execvp(evlcmd, cmdargv);
	fprintf(stderr, "evl: no '%s' command. Try 'evl --help'.\n", cmd);

	return 1;
}
