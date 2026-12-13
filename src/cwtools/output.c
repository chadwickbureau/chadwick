/*
 * This file is part of Chadwick
 * Copyright (c) 2002-2026, Dr T L Turocy (ted.turocy@gmail.com)
 *                          Chadwick Baseball Bureau (http://www.chadwick-bureau.com)
 *
 * FILE: src/cwtools/output.c
 * An in-memory text output buffer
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

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "output.h"

CWOutput *cw_output_create(void)
{
  CWOutput *output = (CWOutput *) malloc(sizeof(CWOutput));

  if (output == NULL) {
    fprintf(stderr, "Error: could not allocate memory for output\n");
    exit(1);
  }
  output->text = NULL;
  output->length = 0;
  output->capacity = 0;
  return output;
}

void cw_output_cleanup(CWOutput *output)
{
  free(output->text);
  free(output);
}

void cw_output_grow(CWOutput *output, size_t needed)
{
  size_t capacity = (output->capacity > 0) ? output->capacity : 65536;
  char *text;

  while (output->length + needed >= capacity) {
    capacity *= 2;
  }
  text = (char *) realloc(output->text, capacity);
  if (text == NULL) {
    fprintf(stderr, "Error: could not allocate memory for output\n");
    exit(1);
  }
  output->text = text;
  output->capacity = capacity;
}

int cw_output_vprintf(CWOutput *output, const char *format, va_list args)
{
  va_list retry;
  int length;

  cw_output_reserve(output, 256);
  va_copy(retry, args);
  length =
    vsnprintf(output->text + output->length, output->capacity - output->length, format, args);
  if (length < 0) {
    va_end(retry);
    fprintf(stderr, "Error: could not format output\n");
    exit(1);
  }
  if ((size_t) length >= output->capacity - output->length) {
    cw_output_reserve(output, (size_t) length);
    vsnprintf(output->text + output->length, output->capacity - output->length, format, retry);
  }
  va_end(retry);
  output->length += (size_t) length;
  return length;
}

int cw_output_printf(CWOutput *output, const char *format, ...)
{
  va_list args;
  int length;

  va_start(args, format);
  length = cw_output_vprintf(output, format, args);
  va_end(args);
  return length;
}

void cw_output_write(CWOutput *output, FILE *file)
{
  if (output->length > 0) {
    fwrite(output->text, 1, output->length, file);
  }
}

void cw_output_clear(CWOutput *output)
{
  output->length = 0;
}
