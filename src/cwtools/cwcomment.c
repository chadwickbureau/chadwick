/*
 * This file is part of Chadwick
 * Copyright (c) 2002-2026, Dr T L Turocy (ted.turocy@gmail.com)
 *                          Chadwick Baseball Bureau (http://www.chadwick-bureau.com)
 *
 * FILE: src/cwtools/cwcomment.c
 * Chadwick comment extractor program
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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "cwlib/chadwick.h"
#include "buffer.h"

/*************************************************************************
 * Global variables for command-line options
 *************************************************************************/

extern int ascii;

/* Fields to display (-f) */
int fields[10] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1};

int max_field = 9;

char program_name[20] = "cwcomment";

int print_header = 0;

/*************************************************************************
 * Functions to output fields
 *************************************************************************/

/*
 * typedef to declare the pointer-to-function type
 */
typedef int (*field_func)(CWBuffer *, CWGameIterator *, int beginning, CWComment *);

/*
 * preprocessor directive for conveniently declaring function signature
 */

#define DECLARE_FIELDFUNC(funcname)                                                               \
  int funcname(CWBuffer *buffer, CWGameIterator *gameiter, int beginning, CWComment *comment)

/* Field 0 */
DECLARE_FIELDFUNC(cwcomment_game_id)
{
  return cw_buffer_emit_string(buffer, gameiter->game->game_id, 12);
}

/* Field 1 */
DECLARE_FIELDFUNC(cwcomment_event_number)
{
  if (beginning) {
    return cw_buffer_emit_int(buffer, 0, 3);
  }
  else {
    return cw_buffer_emit_int(buffer,
                              (!strcmp(gameiter->event->event_text, "NP"))
                                ? gameiter->state->event_count
                                : gameiter->state->event_count + 1,
                              3);
  }
}

/* Field 2 */
DECLARE_FIELDFUNC(cwcomment_comment)
{
  int chars = 0;
  CWComment *com;

  cw_buffer_begin_field(buffer);
  if (ascii) {
    chars += cw_buffer_emit(buffer, "\"");
  }

  for (com = comment; com; com = com->next) {
    if (com != comment) {
      chars += cw_buffer_emit(buffer, " ");
    }
    chars += cw_buffer_emit(buffer, "%s", com->text);
    if (com->ejection.person_id || com->umpchange.person_id) {
      break;
    }
  }
  if (ascii) {
    chars += cw_buffer_emit(buffer, "\"");
  }
  cw_buffer_end_field(buffer);

  return chars;
}

/* Field 3 */
DECLARE_FIELDFUNC(cwcomment_eject_person_id)
{
  return cw_buffer_emit(buffer, "\"%s\"",
                        (comment->ejection.person_id) ? (comment->ejection.person_id) : "");
}

/* Field 4 */
DECLARE_FIELDFUNC(cwcomment_eject_person_role_cd)
{
  return cw_buffer_emit(buffer, "\"%s\"",
                        (comment->ejection.person_role) ? (comment->ejection.person_role) : "");
}

/* Field 5 */
DECLARE_FIELDFUNC(cwcomment_eject_umpire_id)
{
  return cw_buffer_emit(buffer, "\"%s\"",
                        (comment->ejection.umpire_id) ? (comment->ejection.umpire_id) : "");
}

/* Field 6 */
DECLARE_FIELDFUNC(cwcomment_eject_reason)
{
  return cw_buffer_emit(buffer, "\"%s\"",
                        (comment->ejection.reason) ? (comment->ejection.reason) : "");
}

/* Field 7 */
DECLARE_FIELDFUNC(cwcomment_umpchange_inning)
{
  return cw_buffer_emit(buffer, "%s",
                        (comment->umpchange.inning) ? (comment->umpchange.inning) : "");
}

/* Field 8 */
DECLARE_FIELDFUNC(cwcomment_umpchange_position)
{
  return cw_buffer_emit(buffer, "\"%s\"",
                        (comment->umpchange.position) ? (comment->umpchange.position) : "");
}

/* Field 9 */
DECLARE_FIELDFUNC(cwcomment_umpchange_person_id)
{
  return cw_buffer_emit(buffer, "\"%s\"",
                        (comment->umpchange.person_id) ? (comment->umpchange.person_id) : "");
}

/*
 * convenient structure to hold all information relating to a field
 * together in one place
 */
typedef struct field_struct {
  field_func f;
  char *header, *description;
} field_struct;

static field_struct field_data[] = {
  /* 0 */ {cwcomment_game_id, "GAME_ID", "game id"},
  /* 1 */ {cwcomment_event_number, "EVENT_ID", "event num"},
  /* 2 */ {cwcomment_comment, "COMMENT_TX", "comment text"},
  /* 3 */ {cwcomment_eject_person_id, "EJECT_PERSON_ID", "ID of person ejected"},
  /* 4 */ {cwcomment_eject_person_role_cd, "EJECT_PERSON_ROLE_CD", "role of person ejected"},
  /* 5 */ {cwcomment_eject_umpire_id, "EJECT_UMPIRE_ID", "ID of ejecting umpire"},
  /* 6 */ {cwcomment_eject_reason, "EJECT_REASON_TX", "reason for ejection"},
  /* 7 */ {cwcomment_umpchange_inning, "UMPCHANGE_INN_CT", "inning of umpire change"},
  /* 8 */ {cwcomment_umpchange_position, "UMPCHANGE_POS_CD", "position umpire assumed"},
  /* 9 */
  {cwcomment_umpchange_person_id, "UMPCHANGE_PERSON_ID", "ID of umpire assuming position"}};

void cwcomment_process_game(CWGame *game, CWRoster *visitors, CWRoster *home)
{
  CWBuffer buf;
  char output_line[4096];
  int i;
  CWGameIterator *gameiter = cw_gameiter_create(game);
  CWComment *comment = NULL;

  if (gameiter->game->first_comment != NULL) {
    comment = gameiter->game->first_comment;
    while (comment) {
      cw_buffer_init(&buf, output_line, sizeof(output_line), ascii, ',');
      for (i = 0; i <= max_field; i++) {
        if (fields[i]) {
          (*field_data[i].f)(&buf, gameiter, 1, comment);
        }
      }
      if (buf.truncated) {
        fprintf(stderr, "Error: output buffer truncated for game %s\n", game->game_id);
        exit(1);
      }
      printf("%s\n", output_line);
      if (comment->ejection.person_id || comment->umpchange.person_id) {
        comment = comment->next;
      }
      else {
        while (comment) {
          comment = comment->next;
          if (comment && (comment->ejection.person_id || comment->umpchange.person_id)) {
            break;
          }
        }
      }
    }
  }

  while (gameiter->event != NULL) {
    comment = gameiter->event->first_comment;
    while (comment) {
      cw_buffer_init(&buf, output_line, sizeof(output_line), ascii, ',');
      for (i = 0; i <= max_field; i++) {
        if (fields[i]) {
          (*field_data[i].f)(&buf, gameiter, 0, comment);
        }
      }
      if (buf.truncated) {
        fprintf(stderr, "Error: output buffer truncated for game %s\n", game->game_id);
        exit(1);
      }
      printf("%s\n", output_line);
      if (comment->ejection.person_id || comment->umpchange.person_id) {
        comment = comment->next;
      }
      else {
        while (comment) {
          comment = comment->next;
          if (comment && (comment->ejection.person_id || comment->umpchange.person_id)) {
            break;
          }
        }
      }
    }
    cw_gameiter_next(gameiter);
  }

  cw_gameiter_cleanup(gameiter);
  free(gameiter);
}

void (*cwtools_process_game)(CWGame *, CWRoster *, CWRoster *) = cwcomment_process_game;

void cwcomment_print_help(void)
{
  fprintf(stderr,
          "\n\ncwcomment generates files suitable for use by dBase or Lotus-like programs\n");
  fprintf(stderr, "Each record contains one comment from the event file.\n");
  fprintf(stderr, "Usage: cwcomment [options] eventfile...\n");
  fprintf(stderr, "options:\n");
  fprintf(stderr, "  -h        print this help\n");
  fprintf(stderr, "  -i id     only process game given by id\n");
  fprintf(stderr, "  -y year   Year to process (for teamyyyy and aaayyyy.ros).\n");
  fprintf(stderr,
          "  -D dir    Directory to find team and roster files (default is current directory)\n");
  fprintf(stderr, "  -s start  Earliest date to process (mmdd).\n");
  fprintf(stderr, "  -e end    Last date to process (mmdd).\n");
  fprintf(stderr, "  -a        generate Ascii-delimited format files (default)\n");
  fprintf(stderr, "  -ft       generate Fortran format files\n");
  fprintf(stderr, "  -m        use master player file instead of local roster files\n");
  fprintf(stderr, "  -f flist  give list of fields to output\n");
  fprintf(stderr, "              Default is 0-9.\n");
  fprintf(stderr, "  -d        print list of field numbers and descriptions\n\n");
  fprintf(stderr, "  -Q        operate quietly; do not output progress messages\n");
  fprintf(stderr, "  -n        print field names in first row of output\n\n");

  exit(0);
}

void (*cwtools_print_help)(void) = cwcomment_print_help;

void cwcomment_print_field_list(void)
{
  int i;

  fprintf(stderr, "\nThese are the available fields and the numbers to use with the -f option\n");
  fprintf(stderr, "to name them.  All are included by default.\n");
  fprintf(stderr, "\n");
  fprintf(stderr, "number  field\n");
  fprintf(stderr, "------  -----\n");
  for (i = 0; i <= max_field; i++) {
    fprintf(stderr, "%-2d      %s\n", i, field_data[i].description);
  }
  fprintf(stderr, "\n");
  exit(0);
}

void (*cwtools_print_field_list)(void) = cwcomment_print_field_list;

void cwcomment_print_welcome_message(char *argv0)
{
  fprintf(stderr, "\nChadwick comment extractor, version " VERSION);
  fprintf(stderr, "\n  Type '%s -h' for help.\n", argv0);
  fprintf(
    stderr,
    "Copyright (c) 2002-2026\nDr T L Turocy, Chadwick Baseball Bureau (ted.turocy@gmail.com)\n");
  fprintf(stderr, "This is free software, "
                  "subject to the terms of the GNU GPL license.\n\n");
}

void (*cwtools_print_welcome_message)(char *) = cwcomment_print_welcome_message;

void cwcomment_initialize(void)
{
  int i;
  char output_line[4096];
  CWBuffer buf;

  if (!ascii || !print_header) {
    return;
  }

  cw_buffer_init(&buf, output_line, sizeof(output_line), ascii, ',');

  for (i = 0; i <= max_field; i++) {
    if (fields[i]) {
      cw_buffer_emit(&buf, "\"%s\"", field_data[i].header);
    }
  }

  if (buf.truncated) {
    fprintf(stderr, "Error: output buffer truncated while generating header\n");
    exit(1);
  }

  printf("%s", output_line);
  printf("\n");
}

void (*cwtools_initialize)(void) = cwcomment_initialize;

void cwcomment_cleanup(void)
{
}

void (*cwtools_cleanup)(void) = cwcomment_cleanup;

extern char year[5];
extern char first_date[5];
extern char last_date[5];
extern char game_id[20];
extern char data_dir[1024];
extern int quiet;

extern void cwtools_parse_field_list(char *text, int max_field, int *fields);

int cwcomment_parse_command_line(int argc, char *argv[])
{
  int i;
  strcpy(year, "");

  for (i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "-a")) {
      ascii = 1;
    }
    else if (!strcmp(argv[i], "-d")) {
      (*cwtools_print_welcome_message)(argv[0]);
      (*cwtools_print_field_list)();
    }
    else if (!strcmp(argv[i], "-e")) {
      if (++i < argc) {
        strncpy(last_date, argv[i], 4);
      }
    }
    else if (!strcmp(argv[i], "-h")) {
      (*cwtools_print_welcome_message)(argv[0]);
      (*cwtools_print_help)();
    }
    else if (!strcmp(argv[i], "-Q")) {
      quiet = 1;
    }
    else if (!strcmp(argv[i], "-i")) {
      if (++i < argc) {
        strncpy(game_id, argv[i], 19);
      }
    }
    else if (!strcmp(argv[i], "-f")) {
      if (++i < argc) {
        cwtools_parse_field_list(argv[i], max_field, fields);
      }
    }
    else if (!strcmp(argv[i], "-n")) {
      print_header = 1;
    }
    else if (!strcmp(argv[i], "-ft")) {
      ascii = 0;
    }
    else if (!strcmp(argv[i], "-s")) {
      if (++i < argc) {
        strncpy(first_date, argv[i], 4);
      }
    }
    else if (!strcmp(argv[i], "-y")) {
      if (++i < argc) {
        strncpy(year, argv[i], 5);
      }
    }
    else if (!strcmp(argv[i], "-D")) {
      if (++i < argc) {
        strncpy(data_dir, argv[i], sizeof(data_dir) - 1);
        data_dir[sizeof(data_dir) - 1] = '\0';
      }
    }
    else if (argv[i][0] == '-') {
      fprintf(stderr, "*** Invalid option '%s'.\n", argv[i]);
      exit(1);
    }
    else {
      break;
    }
  }

  return i;
}

int (*cwtools_parse_command_line)(int, char *argv[]) = cwcomment_parse_command_line;
