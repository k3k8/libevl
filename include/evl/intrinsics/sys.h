/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2018 Philippe Gerum  <rpm@xenomai.org>
 */

#ifndef _EVL_INTRINSINCS_SYS_H
#define _EVL_INTRINSINCS_SYS_H

#include <stdarg.h>
#include <evl/compiler.h>

struct evl_element_ids;

#ifdef __cplusplus
extern "C" {
#endif

int evli_init(void);

unsigned int evli_detect_fpu(void);

int evli_create_element(const char *type, const char *name,
			void *attrs, int clone_flags,
			struct evl_element_ids *eids);

int evli_open_element_vargs(const char *type, int oflags,
			const char *fmt, va_list ap);

int evli_open_element(const char *type, int oflags,
		const char *fmt, ...) __check_printf(3, 4);

int evli_open_raw(const char *type);

#ifdef __cplusplus
}
#endif

#endif /* _EVL_INTRINSINCS_SYS_H */
