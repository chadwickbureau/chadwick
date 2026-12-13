/*
 * This file is part of Chadwick
 * Copyright (c) 2002-2026, Dr T L Turocy (ted.turocy@gmail.com)
 *                          Chadwick Baseball Bureau (http://www.chadwick-bureau.com)
 *
 * FILE: src/cwtools/output.h
 * An in-memory text output buffer
 *
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
 */

#ifndef CWTOOLS_OUTPUT_H
#define CWTOOLS_OUTPUT_H

#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>

/*
 * An in-memory text output buffer.
 */
typedef struct cw_output {
  char *text;
  size_t length, capacity;
} CWOutput;

/*
 * Create an empty output.
 */
CWOutput *cw_output_create(void);

/*
 * Free the memory held by 'output'.  The CWOutput structure itself is freed.
 */
void cw_output_cleanup(CWOutput *output);

/*
 * Append text, formatted as for printf(), to what 'output' has collected.
 * Returns the number of characters appended.
 */
#if defined(__GNUC__) || defined(__clang__)
__attribute__((format(printf, 2, 3)))
#endif
int cw_output_printf(CWOutput *output, const char *format, ...);

/*
 * As cw_output_printf(), with the arguments in 'args'.
 */
#if defined(__GNUC__) || defined(__clang__)
__attribute__((format(printf, 2, 0)))
#endif
int cw_output_vprintf(CWOutput *output, const char *format, va_list args);

/*
 * Enlarge 'output' to hold at least 'needed' more characters and a
 * terminating null.
 */
void cw_output_grow(CWOutput *output, size_t needed);

/*
 * Make room in 'output' for at least 'needed' more characters and a
 * terminating null, to be written at 'output->text + output->length'.
 */
static inline void cw_output_reserve(CWOutput *output, size_t needed)
{
  if (output->length + needed >= output->capacity) {
    cw_output_grow(output, needed);
  }
}

/*
 * Write what 'output' has collected to 'file'.
 */
void cw_output_write(CWOutput *output, FILE *file);

/*
 * Discard what 'output' has collected.
 */
void cw_output_clear(CWOutput *output);

#endif /* CWTOOLS_OUTPUT_H */
