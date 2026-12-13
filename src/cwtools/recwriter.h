/*
 * This file is part of Chadwick
 * Copyright (c) 2002-2026, Dr T L Turocy (ted.turocy@gmail.com)
 *                          Chadwick Baseball Bureau (https://www.chadwick-bureau.com)
 *
 * FILE: src/cwtools/recwriter.h
 * A writer of records of delimited or fixed-width fields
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

#ifndef CWTOOLS_RECWRITER_H
#define CWTOOLS_RECWRITER_H

#include <stdarg.h>
#include <stddef.h>
#include <string.h>

#include "output.h"

/*
 * A writer of a record of fields to an output, either separated by a
 * delimiter, with strings quoted, or in fixed-width columns.
 */
typedef struct cw_recwriter_struct {
  CWOutput *output;
  int need_sep;
  int field_open;
  int use_delimiter;
  char delimiter;
} CWRecordWriter;

/*
 * Start a record written to 'output'.
 */
static inline void cw_recwriter_init(CWRecordWriter *writer, CWOutput *output, int use_delimiter,
                                     char delimiter)
{
  writer->output = output;
  writer->need_sep = 0;
  writer->field_open = 0;
  writer->use_delimiter = use_delimiter;
  writer->delimiter = delimiter;
}

/*
 * Write the delimiter, if one is due before the next field.  Room for it
 * must have been reserved.
 */
static inline void cw_recwriter_separate(CWRecordWriter *writer)
{
  if (writer->use_delimiter && writer->need_sep && !writer->field_open) {
    writer->output->text[writer->output->length++] = writer->delimiter;
  }
  if (!writer->field_open) {
    writer->need_sep = 1;
  }
}

static inline int cw_recwriter_emit(CWRecordWriter *writer, const char *fmt, ...)
{
  va_list ap;
  int n;

  cw_output_reserve(writer->output, 1);
  cw_recwriter_separate(writer);
  va_start(ap, fmt);
  n = cw_output_vprintf(writer->output, fmt, ap);
  va_end(ap);
  return n;
}

static inline void cw_recwriter_begin_field(CWRecordWriter *writer)
{
  if (writer->use_delimiter && writer->need_sep) {
    cw_output_reserve(writer->output, 1);
    writer->output->text[writer->output->length++] = writer->delimiter;
  }
  writer->need_sep = 0;
  writer->field_open = 1;
}

static inline void cw_recwriter_end_field(CWRecordWriter *writer)
{
  writer->field_open = 0;
  writer->need_sep = 1;
}

static inline int cw_recwriter_emit_string(CWRecordWriter *writer, const char *s, int width)
{
  if (s == NULL) {
    s = "";
  }
  size_t len = strlen(s);
  size_t pad =
    (!writer->use_delimiter && width > 0 && (size_t) width > len) ? (size_t) width - len : 0;
  cw_output_reserve(writer->output, len + pad + 3);
  cw_recwriter_separate(writer);
  char *start = writer->output->text + writer->output->length;
  char *current = start;
  if (writer->use_delimiter) {
    *current++ = '"';
  }
  memcpy(current, s, len);
  current += len;
  if (writer->use_delimiter) {
    *current++ = '"';
  }
  else {
    memset(current, ' ', pad);
    current += pad;
  }
  writer->output->length += (size_t) (current - start);
  return (int) (current - start);
}

static inline int cw_recwriter_emit_string_rjust(CWRecordWriter *writer, const char *s, int width)
{
  if (writer->use_delimiter) {
    return cw_recwriter_emit(writer, "\"%s\"", s ? s : "");
  }
  else {
    return cw_recwriter_emit(writer, "%*s", width, s ? s : "");
  }
}

static inline int cw_recwriter_emit_char(CWRecordWriter *writer, char c)
{
  if (writer->use_delimiter) {
    return cw_recwriter_emit(writer, "\"%c\"", c);
  }
  else {
    return cw_recwriter_emit(writer, "%c", c);
  }
}

static inline int cw_recwriter_emit_char_unquoted(CWRecordWriter *writer, char c)
{
  return cw_recwriter_emit(writer, "%c", c);
}

static inline int cw_recwriter_emit_char_rjust(CWRecordWriter *writer, char c, int width)
{
  if (writer->use_delimiter) {
    return cw_recwriter_emit(writer, "\"%c\"", c);
  }
  else {
    return cw_recwriter_emit(writer, "%*c", width, c);
  }
}

static inline int cw_recwriter_emit_int(CWRecordWriter *writer, int value, int width)
{
  if (width > 20) {
    return cw_recwriter_emit(writer, "%*d", width, value);
  }
  cw_output_reserve(writer->output, 40);
  cw_recwriter_separate(writer);
  char tmp[12];
  int n = 0;
  unsigned u = value < 0 ? 0u - (unsigned) value : (unsigned) value;
  do {
    tmp[n++] = (char) ('0' + u % 10);
    u /= 10;
  } while (u);
  if (value < 0) {
    tmp[n++] = '-';
  }
  int pad = (!writer->use_delimiter && width > n) ? width - n : 0;
  char *start = writer->output->text + writer->output->length;
  char *current = start;
  while (pad--) {
    *current++ = ' ';
  }
  while (n) {
    *current++ = tmp[--n];
  }
  writer->output->length += (size_t) (current - start);
  return (int) (current - start);
}

static inline int cw_recwriter_emit_flag(CWRecordWriter *writer, int flag)
{
  return cw_recwriter_emit_char(writer, flag ? 'T' : 'F');
}

static inline int cw_recwriter_emit_flag_rjust(CWRecordWriter *writer, int flag, int width)
{
  return cw_recwriter_emit_char_rjust(writer, flag ? 'T' : 'F', width);
}

#endif /* CWTOOLS_RECWRITER_H */
