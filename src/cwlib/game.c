/*
 * This file is part of Chadwick
 * Copyright (c) 2002-2026, Dr T L Turocy (ted.turocy@gmail.com)
 *                          Chadwick Baseball Bureau (http://www.chadwick-bureau.com)
 *
 * FILE: src/cwlib/game.c
 * Implementation of game manipulation routines
press *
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
#include <string.h>
#include <ctype.h>

#include "util.h"
#include "game.h"
#include "file.h"
#include "parse.h"

void cw_game_warn(CWGame *game, const char *format, ...)
{
  va_list args;

  fprintf(stderr, "WARNING: In %s, ", game->game_id);
  va_start(args, format);
  vfprintf(stderr, format, args);
  va_end(args);
  fprintf(stderr, ".\n");
}

static void cw_game_warn_number(CWGame *game, char *s, const char *record, int value, int status)
{
  if (status == CW_ATOI_INVALID) {
    cw_game_warn(game, "invalid integer value '%s' in %s record; using no value", s, record);
  }
  else if (status == CW_ATOI_EXTRA) {
    cw_game_warn(game, "integer value '%s' in %s record has extra text; using %d", s, record,
                 value);
  }
}

int cw_game_atoi(CWGame *game, char *s, const char *record)
{
  int status;
  int value = cw_atoi(s, &status);

  cw_game_warn_number(game, s, record, value, status);
  return value;
}

int cw_data_get_item_int(CWGame *game, CWData *data, int index)
{
  if (index < 0 || index >= data->num_data) {
    return -1;
  }
  return cw_game_atoi(game, data->data[index], data->data[0]);
}

int cw_data_get_item_count(CWGame *game, CWData *data, int index, int *incomplete)
{
  int status, value;

  if (index < 0 || index >= data->num_data) {
    *incomplete = 0;
    return -1;
  }
  value = cw_atoi_incomplete(data->data[index], incomplete, &status);
  cw_game_warn_number(game, data->data[index], data->data[0], value, status);
  return value;
}

CWGame *cw_game_create(char *game_id)
{
  CWGame *game = (CWGame *) malloc(sizeof(CWGame));

  XCOPY(game->game_id, game_id)
  game->version = NULL;
  game->first_info = NULL;
  game->last_info = NULL;
  game->first_starter = NULL;
  game->last_starter = NULL;
  game->first_event = NULL;
  game->last_event = NULL;
  game->first_data = NULL;
  game->last_data = NULL;
  game->first_stat = NULL;
  game->last_stat = NULL;
  game->first_line = NULL;
  game->last_line = NULL;
  game->first_evdata = NULL;
  game->last_evdata = NULL;
  game->first_comment = NULL;
  game->last_comment = NULL;
  game->failure = NULL;
  game->checked = 0;
  game->prev = NULL;
  game->next = NULL;

  return game;
}

/*
 * Private auxiliary function to clean up memory from tag list
 */
static void cw_game_cleanup_tags(CWGame *game)
{
  CWInfo *info = game->first_info;
  while (info != NULL) {
    CWInfo *next_info = info->next;
    free(info->label);
    free(info->data);
    free(info);
    info = next_info;
  }

  game->first_info = NULL;
  game->last_info = NULL;
}

/*
 * Private auxiliary function to clean up memory from starters list
 */
static void cw_game_cleanup_starters(CWGame *game)
{
  CWAppearance *starter = game->first_starter;

  while (starter != NULL) {
    CWAppearance *next_starter = starter->next;
    free(starter->player_id);
    free(starter->name);
    free(starter);
    starter = next_starter;
  }

  game->first_starter = NULL;
  game->last_starter = NULL;
}

/*
 * Private auxiliary function to clean up memory from events list
 * 'event' is the event at which to start; if a null pointer,
 * remove all events from the game.
 */
static void cw_game_cleanup_events(CWGame *game, CWEvent *event)
{
  int i;

  if (event->prev != NULL) {
    event->prev->next = NULL;
  }
  else {
    game->first_event = NULL;
  }
  game->last_event = event->prev;

  while (event != NULL) {
    CWEvent *next_event = event->next;
    CWAppearance *sub = event->first_sub;
    CWComment *comment = event->first_comment;
    free(event->batter);
    free(event->count);
    free(event->pitches);
    free(event->event_text);
    if (event->pitcher_hand_id) {
      free(event->pitcher_hand_id);
    }
    if (event->auto_runner_id) {
      free(event->auto_runner_id);
    }
    for (i = 1; i <= 3; i++) {
      XFREE(event->presadj[i])
    }
    while (sub != NULL) {
      CWAppearance *next_sub = sub->next;
      free(sub->player_id);
      free(sub->name);
      free(sub);
      sub = next_sub;
    }
    while (comment != NULL) {
      CWComment *next_comment = comment->next;
      free(comment->text);
      XFREE(comment->ejection.person_id)
      XFREE(comment->ejection.person_role)
      XFREE(comment->ejection.umpire_id)
      XFREE(comment->ejection.reason)
      XFREE(comment->umpchange.inning)
      XFREE(comment->umpchange.position)
      XFREE(comment->umpchange.person_id)
      free(comment);
      comment = next_comment;
    }
    free(event);
    event = next_event;
  }
}

/*
 * Private auxiliary function to clean up memory from data list
 */
static void cw_game_cleanup_data(CWGame *game)
{
  CWData *data = game->first_data;
  while (data != NULL) {
    int i;
    CWData *next_data = data->next;

    for (i = 0; i < data->num_data; free(data->data[i++]))
      ;
    free(data->data);
    data = next_data;
  }

  game->first_data = NULL;
  game->last_data = NULL;
}

/*
 * Private auxiliary function to clean up memory from data list
 */
static void cw_game_cleanup_stat(CWGame *game)
{
  CWData *data = game->first_stat;
  while (data != NULL) {
    int i;
    CWData *next_data = data->next;

    for (i = 0; i < data->num_data; free(data->data[i++]))
      ;
    free(data->data);
    data = next_data;
  }

  game->first_stat = NULL;
  game->last_stat = NULL;
}

/*
 * Private auxiliary function to clean up memory from evdata list
 */
static void cw_game_cleanup_evdata(CWGame *game)
{
  CWData *data = game->first_evdata;
  while (data != NULL) {
    int i;
    CWData *next_data = data->next;

    for (i = 0; i < data->num_data; free(data->data[i++]))
      ;
    free(data->data);
    data = next_data;
  }

  game->first_evdata = NULL;
  game->last_evdata = NULL;
}

/*
 * Private auxiliary function to clean up memory from data list
 */
static void cw_game_cleanup_line(CWGame *game)
{
  CWData *data = game->first_line;
  while (data != NULL) {
    int i;
    CWData *next_data = data->next;

    for (i = 0; i < data->num_data; free(data->data[i++]))
      ;
    free(data->data);
    data = next_data;
  }

  game->first_line = NULL;
  game->last_line = NULL;
}

void cw_game_cleanup(CWGame *game)
{
  cw_game_cleanup_tags(game);
  cw_game_cleanup_starters(game);
  if (game->first_event != NULL) {
    cw_game_cleanup_events(game, game->first_event);
    game->first_event = NULL;
  }
  cw_game_cleanup_data(game);
  cw_game_cleanup_stat(game);
  cw_game_cleanup_line(game);
  cw_game_cleanup_evdata(game);

  free(game->failure);
  game->failure = NULL;
  free(game->version);
  game->version = NULL;
  free(game->game_id);
  game->game_id = NULL;
}

void cw_game_set_version(CWGame *game, char *version)
{
  XCOPY(game->version, version)
}

void cw_game_info_append(CWGame *game, char *label, char *data)
{
  CWInfo *info = (CWInfo *) malloc(sizeof(CWInfo));
  XCOPY(info->label, label)
  XCOPY(info->data, data)
  info->prev = game->last_info;
  info->next = NULL;

  if (game->first_info == NULL) {
    game->first_info = info;
  }
  else {
    game->last_info->next = info;
  }
  game->last_info = info;
}

void cw_game_info_set(CWGame *game, char *label, char *data)
{
  CWInfo *info = game->first_info;

  while (info != NULL) {
    if (!strcmp(info->label, label)) {
      free(info->data);
      XCOPY(info->data, data)
      return;
    }
    else {
      info = info->next;
    }
  }

  cw_game_info_append(game, label, data);
}

/*
 * Returns a pointer to a string containing the data associated with
 * 'label', or NULL if not found.
 * The caller should copy the data for manipulation elsewhere.
 * The list of tags is searched from the end, as the convention in
 * the DiamondWare library seems to be that, in the case of duplicated
 * tags (which happens often with edit dates), the *last* one is the one
 * which is reported.
 */
char *cw_game_info_lookup(CWGame *game, char *label)
{
  CWInfo *info;
  for (info = game->last_info; info; info = info->prev) {
    if (!strcmp(info->label, label)) {
      return info->data;
    }
  }

  return NULL;
}

void cw_game_starter_append(CWGame *game, char *player_id, char *name, int team, int slot, int pos)
{
  CWAppearance *starter = (CWAppearance *) malloc(sizeof(CWAppearance));
  XCOPY(starter->player_id, player_id)
  XCOPY(starter->name, name)
  starter->team = team;
  starter->slot = slot;
  starter->pos = pos;
  starter->prev = game->last_starter;
  starter->next = NULL;

  if (game->first_starter == NULL) {
    game->first_starter = starter;
  }
  else {
    game->last_starter->next = starter;
  }
  game->last_starter = starter;
}

CWAppearance *cw_game_starter_find(CWGame *game, int team, int slot)
{
  CWAppearance *starter = game->first_starter;
  while (starter != NULL) {
    if (starter->team == team && starter->slot == slot) {
      return starter;
    }
    starter = starter->next;
  }

  return NULL;
}

CWAppearance *cw_game_starter_find_by_position(CWGame *game, int team, int pos)
{
  CWAppearance *starter = game->first_starter;
  while (starter != NULL) {
    if (starter->team == team && starter->pos == pos) {
      return starter;
    }
    starter = starter->next;
  }

  return NULL;
}

void cw_game_event_append(CWGame *game, int inning, int batting_team, char *batter, char *count,
                          char *pitches, char *event_text)
{
  CWEvent *event = (CWEvent *) malloc(sizeof(CWEvent));
  event->inning = inning;
  event->batting_team = batting_team;
  XCOPY(event->batter, batter)
  XCOPY(event->count, count)
  XCOPY(event->pitches, pitches)
  XCOPY(event->event_text, event_text)
  event->batter_hand = ' ';
  event->pitcher_hand = ' ';
  event->pitcher_hand_id = NULL;
  event->ladj_align = 0;
  event->ladj_slot = 0;
  event->auto_base = 0;
  event->auto_runner_id = NULL;
  event->prev = game->last_event;
  event->next = NULL;
  event->presadj[0] = NULL;
  event->presadj[1] = NULL;
  event->presadj[2] = NULL;
  event->presadj[3] = NULL;
  event->first_sub = NULL;
  event->last_sub = NULL;
  event->first_comment = NULL;
  event->last_comment = NULL;

  if (game->first_event == NULL) {
    game->first_event = event;
  }
  else {
    game->last_event->next = event;
  }
  game->last_event = event;
}

void cw_game_truncate(CWGame *game, CWEvent *event)
{
  cw_game_cleanup_events(game, event);
}

void cw_game_substitute_append(CWGame *game, char *player_id, char *name, int team, int slot,
                               int pos)
{
  CWAppearance *sub = (CWAppearance *) malloc(sizeof(CWAppearance));
  XCOPY(sub->player_id, player_id)
  XCOPY(sub->name, name)
  sub->team = team;
  sub->slot = slot;
  sub->pos = pos;
  sub->prev = game->last_event->last_sub;
  sub->next = NULL;
  if (game->last_event->last_sub) {
    game->last_event->last_sub->next = sub;
  }
  else {
    game->last_event->first_sub = sub;
  }
  game->last_event->last_sub = sub;
}

void cw_game_data_append(CWGame *game, int num_data, char **data)
{
  int i;
  CWData *d = (CWData *) malloc(sizeof(CWData));

  d->num_data = num_data;
  d->data = (char **) malloc(sizeof(char *) * num_data);
  d->next = NULL;

  for (i = 0; i < num_data; i++) {
    XCOPY(d->data[i], data[i])
  }

  if (game->first_data) {
    game->last_data->next = d;
  }
  else {
    game->first_data = d;
  }
  d->prev = game->last_data;
  game->last_data = d;
}

void cw_game_data_set_er(CWGame *game, char *playerID, int er)
{
  char *foo[3];
  char buffer[10];
  CWData *data = game->first_data;

  while (data != NULL) {
    if (data->num_data >= 3 && !strcmp(data->data[0], "er") && !strcmp(data->data[1], playerID)) {
      free(data->data[2]);
      data->data[2] = (char *) malloc(10 * sizeof(char));
      sprintf(data->data[2], "%d", er);
      return;
    }
    data = data->next;
  }

  foo[0] = "er";
  foo[1] = playerID;
  foo[2] = buffer;
  sprintf(foo[2], "%d", er);
  cw_game_data_append(game, 3, foo);
}

void cw_game_stat_append(CWGame *game, int num_data, char **data)
{
  int i;
  CWData *d = (CWData *) malloc(sizeof(CWData));

  d->num_data = num_data;
  d->data = (char **) malloc(sizeof(char *) * num_data);
  d->next = NULL;

  for (i = 0; i < num_data; i++) {
    XCOPY(d->data[i], data[i])
  }

  if (game->first_stat) {
    game->last_stat->next = d;
  }
  else {
    game->first_stat = d;
  }
  d->prev = game->last_stat;
  game->last_stat = d;
}

void cw_game_evdata_append(CWGame *game, int num_data, char **data)
{
  int i;
  CWData *d = (CWData *) malloc(sizeof(CWData));

  d->num_data = num_data;
  d->data = (char **) malloc(sizeof(char *) * num_data);
  d->next = NULL;

  for (i = 0; i < num_data; i++) {
    XCOPY(d->data[i], data[i])
  }

  if (game->first_evdata) {
    game->last_evdata->next = d;
  }
  else {
    game->first_evdata = d;
  }
  d->prev = game->last_evdata;
  game->last_evdata = d;
}

void cw_game_line_append(CWGame *game, int num_data, char **data)
{
  int i;
  CWData *d = (CWData *) malloc(sizeof(CWData));

  d->num_data = num_data;
  d->data = (char **) malloc(sizeof(char *) * num_data);
  d->next = NULL;

  for (i = 0; i < num_data; i++) {
    XCOPY(d->data[i], data[i])
  }

  if (game->first_line) {
    game->last_line->next = d;
  }
  else {
    game->first_line = d;
  }
  d->prev = game->last_line;
  game->last_line = d;
}

void cw_game_comment_append(CWGame *game, char *text)
{
  CWComment *comment = (CWComment *) malloc(sizeof(CWComment));
  char *tok = NULL;

  XCOPY(comment->text, text)
  if (strstr(comment->text, "ej,") == comment->text) {
    tok = strtok(&(text[3]), ",");
    XCOPY(comment->ejection.person_id, tok)
    tok = strtok(NULL, ",");
    XCOPY(comment->ejection.person_role, tok)
    tok = strtok(NULL, ",");
    XCOPY(comment->ejection.umpire_id, tok)
    tok = strtok(NULL, ",");
    XCOPY(comment->ejection.reason, tok)
  }
  else {
    comment->ejection.person_id = NULL;
    comment->ejection.person_role = NULL;
    comment->ejection.umpire_id = NULL;
    comment->ejection.reason = NULL;
  }
  if (strstr(comment->text, "umpchange,") == comment->text) {
    tok = strtok(&(text[10]), ",");
    XCOPY(comment->umpchange.inning, tok)
    tok = strtok(NULL, ",");
    XCOPY(comment->umpchange.position, tok)
    tok = strtok(NULL, ",");
    XCOPY(comment->umpchange.person_id, tok)
  }
  else {
    comment->umpchange.inning = NULL;
    comment->umpchange.position = NULL;
    comment->umpchange.person_id = NULL;
  }
  comment->next = NULL;

  if (game->first_event == NULL) {
    comment->prev = game->last_comment;
    if (game->last_comment) {
      game->last_comment->next = comment;
    }
    else {
      game->first_comment = comment;
    }
    game->last_comment = comment;
  }
  else {
    comment->prev = game->last_event->last_comment;
    if (game->last_event->last_comment) {
      game->last_event->last_comment->next = comment;
    }
    else {
      game->last_event->first_comment = comment;
    }
    game->last_event->last_comment = comment;
  }
}

void cw_game_replace_player(CWGame *game, char *key_old, char *key_new)
{
  CWAppearance *sub;
  CWData *data;
  CWEvent *event;

  for (sub = game->first_starter; sub != NULL; sub = sub->next) {
    if (!strcmp(sub->player_id, key_old)) {
      free(sub->player_id);
      XCOPY(sub->player_id, key_new)
    }
  }

  for (event = game->first_event; event != NULL; event = event->next) {
    if (!strcmp(event->batter, key_old)) {
      free(event->batter);
      XCOPY(event->batter, key_new)
    }

    for (sub = event->first_sub; sub != NULL; sub = sub->next) {
      if (!strcmp(sub->player_id, key_old)) {
        free(sub->player_id);
        XCOPY(sub->player_id, key_new)
      }
    }
  }

  for (data = game->first_data; data != NULL; data = data->next) {
    if (data->num_data >= 3 && !strcmp(data->data[0], "er") && !strcmp(data->data[1], key_old)) {
      free(data->data[1]);
      XCOPY(data->data[1], key_new)
    }
  }

  if (cw_game_info_lookup(game, "wp") != NULL &&
      !strcmp(cw_game_info_lookup(game, "wp"), key_old)) {
    cw_game_info_set(game, "wp", key_new);
  }
  if (cw_game_info_lookup(game, "lp") != NULL &&
      !strcmp(cw_game_info_lookup(game, "lp"), key_old)) {
    cw_game_info_set(game, "lp", key_new);
  }
  if (cw_game_info_lookup(game, "save") != NULL &&
      !strcmp(cw_game_info_lookup(game, "save"), key_old)) {
    cw_game_info_set(game, "save", key_new);
  }
}

static void cw_game_warn_invalid_record(CWGame *game, char *line)
{
  cw_game_warn(game, "skipping invalid record '%s'", line);
}

static CWGame *cw_game_read_record(FILE *file)
{
  CWRecordReader r;
  CWTokenizer tok;
  char *tok0;
  fpos_t filepos;
  char batHand = ' ', batHandBatter[1024], pitHand = ' ', pitHandPitcher[1024];
  char autoRunner[1024];
  char presadj[4][1024];
  int i, ladjAlign = 0, ladjSlot = 0, autoBase = 0;
  CWGame *game;
  char *line_copy;

  for (i = 1; i <= 3; i++) {
    strcpy(presadj[i], "");
  }

  cw_record_reader_init(&r, file);
  if (cw_record_reader_next(&r) != 1) {
    return NULL;
  }

  {
    char *line = (char *) cw_record_reader_line(&r);
    cw_tokenizer_init(&tok, line);
    tok0 = cw_tokenizer_next(&tok);
    if (tok0 && !strcmp(tok0, "id")) {
      char *game_id = cw_tokenizer_next(&tok);
      if (game_id) {
        game = cw_game_create(game_id);
      }
      else {
        return NULL;
      }
    }
    else {
      return NULL;
    }
  }

  while (1) {
    fgetpos(file, &filepos);
    if (cw_record_reader_next(&r) != 1) {
      break;
    }
    char *line = (char *) cw_record_reader_line(&r);
    line_copy = strdup(line);
    cw_tokenizer_init(&tok, line);
    tok0 = cw_tokenizer_next(&tok);

    if (!tok0 || !strcmp(tok0, "id")) {
      fsetpos(file, &filepos);
      free(line_copy);
      break;
    }
    else if (!strcmp(tok0, "version")) {
      char *version = cw_tokenizer_next(&tok);
      if (version) {
        cw_game_set_version(game, version);
      }
      else {
        cw_game_warn_invalid_record(game, line_copy);
      }
    }
    else if (!strcmp(tok0, "info")) {
      char *field = cw_tokenizer_next(&tok);
      char *value = cw_tokenizer_next(&tok);
      if (field) {
        cw_game_info_append(game, field, (value) ? value : "");
      }
      else {
        cw_game_warn_invalid_record(game, line_copy);
      }
    }
    else if (!strcmp(tok0, "start")) {
      char *player_id = cw_tokenizer_next(&tok);
      char *name = cw_tokenizer_next(&tok);
      char *team = cw_tokenizer_next(&tok);
      char *slot = cw_tokenizer_next(&tok);
      char *pos = cw_tokenizer_next(&tok);
      if (player_id && name && team && slot && pos) {
        cw_game_starter_append(game, player_id, name, cw_game_atoi(game, team, tok0),
                               cw_game_atoi(game, slot, tok0), cw_game_atoi(game, pos, tok0));
      }
      else {
        cw_game_warn_invalid_record(game, line_copy);
      }
    }
    else if (!strcmp(tok0, "play")) {
      char *inning = cw_tokenizer_next(&tok);
      char *batting_team = cw_tokenizer_next(&tok);
      char *batter = cw_tokenizer_next(&tok);
      char *count = cw_tokenizer_next(&tok);
      char *pitches = cw_tokenizer_next(&tok);
      char *play = cw_tokenizer_next(&tok);
      if (inning && batting_team && batter && count && pitches && play) {
        cw_game_event_append(game, cw_game_atoi(game, inning, tok0),
                             cw_game_atoi(game, batting_team, tok0), batter, count, pitches, play);

        if (batHand != ' ' && !strcmp(batHandBatter, batter)) {
          game->last_event->batter_hand = batHand;
        }
        else {
          /* Once batter changes, clear this out */
          batHand = ' ';
          strcpy(batHandBatter, "");
        }

        if (pitHand != ' ') {
          game->last_event->pitcher_hand = pitHand;
          XCOPY(game->last_event->pitcher_hand_id, pitHandPitcher)
          if (!cw_event_is_no_play(play)) {
            /* padj applies to the next non-NP play */
            pitHand = ' ';
            strcpy(pitHandPitcher, "");
          }
        }

        if (ladjSlot != 0) {
          game->last_event->ladj_align = ladjAlign;
          game->last_event->ladj_slot = ladjSlot;
          ladjAlign = 0;
          ladjSlot = 0;
        }

        if (autoBase != 0) {
          game->last_event->auto_base = autoBase;
          XCOPY(game->last_event->auto_runner_id, autoRunner)
          autoBase = 0;
          strcpy(autoRunner, "");
        }

        for (i = 1; i <= 3; i++) {
          if (strcmp(presadj[i], "") != 0) {
            XCOPY(game->last_event->presadj[i], presadj[i])
            strcpy(presadj[i], "");
          }
        }
      }
      else {
        cw_game_warn_invalid_record(game, line_copy);
      }
    }
    else if (!strcmp(tok0, "sub")) {
      char *player_id = cw_tokenizer_next(&tok);
      char *name = cw_tokenizer_next(&tok);
      char *team = cw_tokenizer_next(&tok);
      char *slot = cw_tokenizer_next(&tok);
      char *pos = cw_tokenizer_next(&tok);
      if (player_id && name && team && slot && pos) {
        if (game->last_event == NULL) {
          /* A substitution is attached to the play it precedes */
          cw_game_warn_invalid_record(game, line_copy);
          free(line_copy);
          continue;
        }
        cw_game_substitute_append(game, player_id, name, cw_game_atoi(game, team, tok0),
                                  cw_game_atoi(game, slot, tok0), cw_game_atoi(game, pos, tok0));
        if (cw_atoi(pos, NULL) == 1 && pitHand != ' ' && strcmp(player_id, pitHandPitcher) != 0) {
          /* A pending padj is for the pitcher being relieved, so it no
           * longer applies once a different pitcher takes the mound. */
          pitHand = ' ';
          strcpy(pitHandPitcher, "");
        }
      }
      else {
        cw_game_warn_invalid_record(game, line_copy);
      }
    }
    else if (!strcmp(tok0, "com")) {
      char *comment = cw_tokenizer_next(&tok);
      if (comment) {
        cw_game_comment_append(game, comment);
      }
      else {
        cw_game_warn_invalid_record(game, line_copy);
      }
    }
    else if (!strcmp(tok0, "data")) {
      char *data[256];
      for (i = 0; i < 256; i++) {
        data[i] = cw_tokenizer_next(&tok);
        if (!data[i]) {
          cw_game_data_append(game, i, data);
          break;
        }
      }
    }
    else if (!strcmp(tok0, "stat")) {
      char *data[256];
      for (i = 0; i < 256; i++) {
        data[i] = cw_tokenizer_next(&tok);
        if (!data[i] || isspace(data[i][0])) {
          cw_game_stat_append(game, i, data);
          break;
        }
      }
    }
    else if (!strcmp(tok0, "event")) {
      char *data[256];
      for (i = 0; i < 256; i++) {
        data[i] = cw_tokenizer_next(&tok);
        if (!data[i] || isspace(data[i][0])) {
          cw_game_evdata_append(game, i, data);
          break;
        }
      }
    }
    else if (!strcmp(tok0, "line")) {
      char *data[256];
      for (i = 0; i < 256; i++) {
        data[i] = cw_tokenizer_next(&tok);
        if (!data[i] || data[i][0] == '\0') {
          cw_game_line_append(game, i, data);
          break;
        }
      }
    }
    else if (!strcmp(tok0, "badj")) {
      char *batter = cw_tokenizer_next(&tok);
      char *bats = cw_tokenizer_next(&tok);
      if (batter && bats) {
        CW_STRLCPY(batHandBatter, batter);
        batHand = bats[0];
      }
      else {
        cw_game_warn_invalid_record(game, line_copy);
      }
    }
    else if (!strcmp(tok0, "padj")) {
      char *pitcher = cw_tokenizer_next(&tok);
      char *throws = cw_tokenizer_next(&tok);
      if (pitcher && throws) {
        CW_STRLCPY(pitHandPitcher, pitcher);
        pitHand = throws[0];
      }
      else {
        cw_game_warn_invalid_record(game, line_copy);
      }
    }
    else if (!strcmp(tok0, "ladj")) {
      char *align = cw_tokenizer_next(&tok);
      char *slot = cw_tokenizer_next(&tok);
      if (align && slot) {
        ladjAlign = cw_game_atoi(game, align, tok0);
        ladjSlot = cw_game_atoi(game, slot, tok0);
      }
      else {
        cw_game_warn_invalid_record(game, line_copy);
      }
    }
    else if (!strcmp(tok0, "cw:itb") || !strcmp(tok0, "radj")) {
      /* For backwards-compatibility, we also accept the old
       * Chadwick extension record for this.  It had the same
       * semantics as the radj record introduced by Dave Smith
       * for the 2020 season.
       */
      char *runner = cw_tokenizer_next(&tok);
      char *base = cw_tokenizer_next(&tok);
      if (runner && base) {
        CW_STRLCPY(autoRunner, runner);
        autoBase = cw_game_atoi(game, base, tok0);
      }
      else {
        cw_game_warn_invalid_record(game, line_copy);
      }
    }
    else if (!strcmp(tok0, "presadj")) {
      char *pitcher = cw_tokenizer_next(&tok);
      char *base_str = cw_tokenizer_next(&tok);
      if (pitcher && base_str) {
        int base = cw_game_atoi(game, base_str, tok0);
        if (base >= 1 && base <= 3) {
          CW_STRLCPY(presadj[base], pitcher);
        }
        else {
          cw_game_warn_invalid_record(game, line_copy);
        }
      }
      else {
        cw_game_warn_invalid_record(game, line_copy);
      }
    }
    else {
      cw_game_warn_invalid_record(game, line_copy);
    }
    free(line_copy);
  }
  cw_record_reader_cleanup(&r);
  return game;
}

/*
 * Code throughout the library and the tools indexes into the game's date as
 * if it were YYYY/MM/DD, so every game that is read must have one in that
 * form.  Like the DiamondWare tools, this accepts a month and day without a
 * leading zero ("2025/6/5") and ignores text after the day.  The date is
 * rewritten in the standard form.  Returns 0 if the game has no usable date.
 */
static int cw_game_date_normalize(CWGame *game)
{
  const char *date = cw_game_info_lookup(game, "date");
  CWInfo *info;
  int year, month, day;
  char normal[16];

  if (date == NULL || sscanf(date, "%4d/%2d/%2d", &year, &month, &day) != 3) {
    return 0;
  }
  if (year < 1000 || month < 1 || month > 12 || day < 1 || day > 31) {
    return 0;
  }
  snprintf(normal, sizeof(normal), "%04d/%02d/%02d", year, month, day);
  if (strcmp(date, normal) != 0) {
    /* The last date record is the one cw_game_info_lookup reports */
    for (info = game->last_info; info; info = info->prev) {
      if (!strcmp(info->label, "date")) {
        free(info->data);
        XCOPY(info->data, normal)
        break;
      }
    }
  }
  return 1;
}

static CWInfoValue cw_info_value(CWInfoStatus status, char *text, int value)
{
  CWInfoValue result;

  result.status = status;
  result.text = text;
  result.value = value;
  return result;
}

static int cw_game_info_find(CWGame *game, char *label, CWInfoValue *result)
{
  char *text = cw_game_info_lookup(game, label);

  if (text == NULL || text[0] == '\0') {
    *result = cw_info_value(CW_INFO_ABSENT, NULL, 0);
    return 0;
  }
  if (!strcmp(text, "unknown")) {
    *result = cw_info_value(CW_INFO_UNKNOWN, text, 0);
    return 0;
  }
  *result = cw_info_value(CW_INFO_VALID, text, 0);
  return 1;
}

/* Warns of an invalid value, which is replaced with 'fallback' */
static CWInfoValue cw_game_info_invalid(CWGame *game, char *label, const char *text,
                                        const char *fallback)
{
  cw_game_warn(game, "invalid info,%s '%s'; using %s", label, text, fallback);
  return cw_info_value(CW_INFO_INVALID, NULL, 0);
}

/*
 * A whole number of zero or more, which may have spaces around it; -1 is
 * unknown.  An invalid value is replaced with 'fallback'.
 */
static CWInfoValue cw_game_info_integer(CWGame *game, char *label, const char *fallback)
{
  CWInfoValue result;
  const char *p;
  int digits = 0, status;

  if (!cw_game_info_find(game, label, &result)) {
    return result;
  }
  if (!strcmp(result.text, "-1")) {
    return cw_info_value(CW_INFO_UNKNOWN, result.text, 0);
  }
  for (p = result.text; isspace((unsigned char) *p); p++) {
  }
  for (; isdigit((unsigned char) *p); p++) {
    digits++;
  }
  for (; isspace((unsigned char) *p); p++) {
  }
  if (digits == 0 || *p != '\0') {
    return cw_game_info_invalid(game, label, result.text, fallback);
  }
  result.value = cw_atoi(result.text, &status);
  if (status == CW_ATOI_INVALID) {
    return cw_game_info_invalid(game, label, result.text, fallback);
  }
  cw_game_warn_number(game, result.text, "info", result.value, status);
  return result;
}

/*
 * One of the values in 'choices', a NULL-terminated list whose first entry,
 * "unknown", has code 0; the value's code is its place in the list.
 */
static CWInfoValue cw_game_info_choice(CWGame *game, char *label, const char *const choices[])
{
  CWInfoValue result;
  int i;

  if (!cw_game_info_find(game, label, &result)) {
    return result;
  }
  for (i = 1; choices[i] != NULL; i++) {
    if (!strcmp(result.text, choices[i])) {
      result.value = i;
      return result;
    }
  }
  return cw_game_info_invalid(game, label, result.text, "unknown");
}

CWInfoValue cw_game_info_site(CWGame *game)
{
  CWInfoValue result;
  int i;

  if (!cw_game_info_find(game, "site", &result)) {
    return result;
  }
  for (i = 0; i < 5; i++) {
    if (!isupper((unsigned char) result.text[i]) && !isdigit((unsigned char) result.text[i])) {
      return cw_game_info_invalid(game, "site", result.text, "unknown");
    }
  }
  if (result.text[5] != '\0') {
    return cw_game_info_invalid(game, "site", result.text, "unknown");
  }
  return result;
}

CWInfoValue cw_game_info_start_time(CWGame *game)
{
  CWInfoValue result;
  const char *p;
  int hour = 0, minute = 0, digits = 0;

  if (!cw_game_info_find(game, "starttime", &result)) {
    return result;
  }
  for (p = result.text; isdigit((unsigned char) *p) && digits < 2; p++, digits++) {
    hour = hour * 10 + (*p - '0');
  }
  if (digits == 0 || *p != ':' || !isdigit((unsigned char) p[1]) ||
      !isdigit((unsigned char) p[2])) {
    return cw_game_info_invalid(game, "starttime", result.text, "unknown");
  }
  minute = (p[1] - '0') * 10 + (p[2] - '0');
  p += 3;
  if (*p != '\0' &&
      ((toupper((unsigned char) p[0]) != 'A' && toupper((unsigned char) p[0]) != 'P') ||
       toupper((unsigned char) p[1]) != 'M' || p[2] != '\0')) {
    return cw_game_info_invalid(game, "starttime", result.text, "unknown");
  }
  if (hour > 23 || minute > 59) {
    return cw_game_info_invalid(game, "starttime", result.text, "unknown");
  }
  result.value = hour * 100 + minute;
  return result;
}

CWInfoValue cw_game_info_day_night(CWGame *game)
{
  static const char *const choices[] = {"unknown", "day", "night", NULL};
  return cw_game_info_choice(game, "daynight", choices);
}

CWInfoValue cw_game_info_temperature(CWGame *game)
{
  return cw_game_info_integer(game, "temp", "unknown");
}

CWInfoValue cw_game_info_wind_direction(CWGame *game)
{
  static const char *const choices[] = {"unknown", "tolf",   "tocf",   "torf", "ltor",
                                        "fromlf",  "fromcf", "fromrf", "rtol", NULL};
  return cw_game_info_choice(game, "winddir", choices);
}

CWInfoValue cw_game_info_wind_speed(CWGame *game)
{
  return cw_game_info_integer(game, "windspeed", "unknown");
}

CWInfoValue cw_game_info_field_condition(CWGame *game)
{
  static const char *const choices[] = {"unknown", "soaked", "wet", "damp", "dry", NULL};
  return cw_game_info_choice(game, "fieldcond", choices);
}

CWInfoValue cw_game_info_precipitation(CWGame *game)
{
  static const char *const choices[] = {"unknown", "none", "drizzle", "showers",
                                        "rain",    "snow", NULL};
  return cw_game_info_choice(game, "precip", choices);
}

CWInfoValue cw_game_info_sky(CWGame *game)
{
  static const char *const choices[] = {"unknown", "sunny", "cloudy", "overcast",
                                        "night",   "dome",  NULL};
  return cw_game_info_choice(game, "sky", choices);
}

CWInfoValue cw_game_info_time_of_game(CWGame *game)
{
  return cw_game_info_integer(game, "timeofgame", "unknown");
}

CWInfoValue cw_game_info_attendance(CWGame *game)
{
  return cw_game_info_integer(game, "attendance", "unknown");
}

int cw_game_info_number(CWGame *game)
{
  CWInfoValue number = cw_game_info_integer(game, "number", "a single game");

  return (number.status == CW_INFO_VALID) ? number.value : 0;
}

static void cw_game_info_number_normalize(CWGame *game)
{
  CWInfoValue number = cw_game_info_integer(game, "number", "a single game");
  CWInfo *info;

  switch (number.status) {
  case CW_INFO_VALID:
    return;
  case CW_INFO_ABSENT:
    cw_game_warn(game, "no info,number; using a single game");
    break;
  case CW_INFO_UNKNOWN:
    cw_game_warn(game, "unknown info,number '%s'; using a single game", number.text);
    break;
  case CW_INFO_INVALID:
    /* cw_game_info_integer has warned */
    break;
  }
  /* The last number record is the one cw_game_info_lookup reports */
  for (info = game->last_info; info; info = info->prev) {
    if (!strcmp(info->label, "number")) {
      free(info->data);
      XCOPY(info->data, "0")
      return;
    }
  }
  cw_game_info_append(game, "number", "0");
}

/*
 * Reads the next game, omitting (with an error) any game that has no usable
 * date.  Returns NULL at the end of the file.
 */
CWGame *cw_game_read(FILE *file)
{
  CWGame *game;

  while ((game = cw_game_read_record(file)) != NULL) {
    const char *date;

    if (cw_game_date_normalize(game)) {
      cw_game_info_number_normalize(game);
      return game;
    }
    date = cw_game_info_lookup(game, "date");
    if (date == NULL) {
      fprintf(stderr, "ERROR: In %s, no date; omitting this game.\n", game->game_id);
    }
    else {
      fprintf(stderr, "ERROR: In %s, invalid date '%s'; omitting this game.\n", game->game_id,
              date);
    }
    cw_game_cleanup(game);
    free(game);
  }
  return NULL;
}

static void cw_game_write_header(CWGame *game, FILE *file)
{
  CWInfo *info = game->first_info;

  fprintf(file, "id,%s\n", game->game_id);
  fprintf(file, "version,%s\n", game->version);

  while (info != NULL) {
    /*
     * Use explicit quotes around the data if either a comma appears
     * in the data, or to be output-compatible with existing tools
     */
    if (strstr(info->data, ",") || !strcmp(info->label, "inputprogvers") ||
        !strcmp(info->label, "umphome") || !strcmp(info->label, "ump1b") ||
        !strcmp(info->label, "ump2b") || !strcmp(info->label, "ump3b") ||
        !strcmp(info->label, "umplf") || !strcmp(info->label, "umprf") ||
        !strcmp(info->label, "scorer") || !strcmp(info->label, "translator") ||
        !strcmp(info->label, "inputter")) {
      fprintf(file, "info,%s,\"%s\"\n", info->label, info->data);
    }
    else {
      fprintf(file, "info,%s,%s\n", info->label, info->data);
    }
    info = info->next;
  }
}

static void cw_game_write_starters(CWGame *game, FILE *file)
{
  CWAppearance *starter = game->first_starter;

  while (starter != NULL) {
    fprintf(file, "start,%s,\"%s\",%d,%d,%d\n", starter->player_id, starter->name, starter->team,
            starter->slot, starter->pos);
    starter = starter->next;
  }
}

static void cw_game_write_comments(CWGame *game, FILE *file)
{
  CWComment *comment = game->first_comment;

  while (comment != NULL) {
    fprintf(file, "com,\"%s\"\n", comment->text);
    comment = comment->next;
  }
}

static void cw_game_write_events(CWGame *game, FILE *file)
{
  CWEvent *event = game->first_event;

  while (event != NULL) {
    if (event->batter_hand != ' ') {
      fprintf(file, "badj,%s,%c\n", event->batter, event->batter_hand);
    }
    if (event->pitcher_hand != ' ') {
      fprintf(file, "padj,%s,%c\n", event->pitcher_hand_id, event->pitcher_hand);
    }
    if (event->ladj_slot != 0) {
      fprintf(file, "ladj,%d,%d\n", event->ladj_align, event->ladj_slot);
    }
    if (event->auto_base != 0) {
      fprintf(file, "radj,%s,%d\n", event->auto_runner_id, event->auto_base);
    }
    fprintf(file, "play,%d,%d,%s,%s,%s,%s\n", event->inning, event->batting_team, event->batter,
            event->count, event->pitches, event->event_text);
    if (event->first_sub != NULL) {
      CWAppearance *sub = event->first_sub;
      while (sub != NULL) {
        fprintf(file, "sub,%s,\"%s\",%d,%d,%d\n", sub->player_id, sub->name, sub->team, sub->slot,
                sub->pos);
        sub = sub->next;
      }
    }
    if (event->first_comment != NULL) {
      CWComment *comment = event->first_comment;
      while (comment != NULL) {
        fprintf(file, "com,\"%s\"\n", comment->text);
        comment = comment->next;
      }
    }
    event = event->next;
  }
}

static void cw_game_write_stat(CWGame *game, FILE *file)
{
  CWData *data = game->first_stat;

  while (data != NULL) {
    int i;

    fprintf(file, "stat");
    for (i = 0; i < data->num_data; i++) {
      fprintf(file, ",%s", data->data[i]);
    }
    fprintf(file, "\n");
    data = data->next;
  }
}

static void cw_game_write_line(CWGame *game, FILE *file)
{
  CWData *data = game->first_line;

  while (data != NULL) {
    int i;

    fprintf(file, "line");
    for (i = 0; i < data->num_data; i++) {
      fprintf(file, ",%s", data->data[i]);
    }
    fprintf(file, "\n");
    data = data->next;
  }
}

static void cw_game_write_data(CWGame *game, FILE *file)
{
  CWData *data = game->first_data;

  while (data != NULL) {
    int i;

    fprintf(file, "data");
    for (i = 0; i < data->num_data; i++) {
      fprintf(file, ",%s", data->data[i]);
    }
    fprintf(file, "\n");
    data = data->next;
  }
}

void cw_game_write(CWGame *game, FILE *file)
{
  cw_game_write_header(game, file);
  cw_game_write_starters(game, file);
  cw_game_write_comments(game, file);
  cw_game_write_events(game, file);
  cw_game_write_stat(game, file);
  cw_game_write_line(game, file);
  cw_game_write_data(game, file);
}

void cw_event_comment_append(CWEvent *event, char *text)
{
  CWComment *comment = (CWComment *) malloc(sizeof(CWComment));
  XCOPY(comment->text, text)
  comment->next = NULL;
  comment->prev = event->last_comment;
  if (event->last_comment) {
    event->last_comment->next = comment;
  }
  else {
    event->first_comment = comment;
  }
  event->last_comment = comment;
}

int cw_pitch_thrown(char c)
{
  return (cw_pitch_ball_thrown(c) | cw_pitch_strike_thrown(c)) ? 1 : 0;
}

int cw_pitch_ball_thrown(char c)
{
  return (c == 'B' || c == 'H' || c == 'I' || c == 'P') ? 1 : 0;
}

int cw_pitch_ball_called(char c)
{
  return (c == 'B') ? 1 : 0;
}

int cw_pitch_ball_intentional(char c)
{
  return (c == 'I') ? 1 : 0;
}

int cw_pitch_ball_pitchout(char c)
{
  return (c == 'P') ? 1 : 0;
}

int cw_pitch_ball_hit_batter(char c)
{
  return (c == 'H') ? 1 : 0;
}

int cw_pitch_ball_other(char c)
{
  return (c == 'V') ? 1 : 0;
}

int cw_pitch_strike_thrown(char c)
{
  return (c == 'C' || c == 'F' || c == 'K' || c == 'L' || c == 'M' || c == 'O' || c == 'Q' ||
          c == 'R' || c == 'S' || c == 'T' || c == 'X' || c == 'Y')
           ? 1
           : 0;
}

int cw_pitch_strike_called(char c)
{
  return (c == 'C') ? 1 : 0;
}

int cw_pitch_strike_swinging(char c)
{
  return (c == 'S' || c == 'M' || c == 'Q') ? 1 : 0;
}

int cw_pitch_strike_foul(char c)
{
  return (c == 'F' || c == 'L' || c == 'O' || c == 'T' || c == 'R') ? 1 : 0;
}

int cw_pitch_strike_inplay(char c)
{
  return (c == 'X' || c == 'Y') ? 1 : 0;
}

int cw_pitch_strike_other(char c)
{
  return (c == 'A' || c == 'K') ? 1 : 0;
}

int cw_pitch_count_pitches(char *pitches, int (*criterion)(char))
{
  int count;
  for (count = 0; *pitches; count += criterion(*pitches++))
    ;
  return count;
}
