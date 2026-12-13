/*
 * This file is part of Chadwick
 * Copyright (c) 2002-2026, T. L. Turocy, Chadwick Baseball Bureau (ted.turocy@gmail.com)
 *                          Sean Forman, Sports Reference LLC
 *                          XML Team Solutions, Inc.
 *
 * FILE: src/cwlib/lint.c
 * Implement sanity checking for game data.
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
#include <string.h>

#include "chadwick.h"

static void cw_game_vfail(CWGame *game, const char *format, va_list args)
{
  va_list size_args;
  int length;

  if (game->failure != NULL) {
    return;
  }
  va_copy(size_args, args);
  length = vsnprintf(NULL, 0, format, size_args);
  va_end(size_args);
  game->failure = (char *) malloc((size_t) length + 1);
  vsnprintf(game->failure, (size_t) length + 1, format, args);
}

void cw_game_fail(CWGame *game, const char *format, ...)
{
  va_list args;

  va_start(args, format);
  cw_game_vfail(game, format, args);
  va_end(args);
}

/*
 * Warn about a problem with the current event, formatted as for printf().
 */
__attribute__((format(printf, 2, 3))) static void cw_gameiter_warn(CWGameIterator *gameiter,
                                                                   const char *format, ...)
{
  va_list args;
  char reason[256];

  va_start(args, format);
  vsnprintf(reason, sizeof(reason), format, args);
  va_end(args);
  gameiter->problems++;
  cw_game_warn(gameiter->game,
               "%s at event %d (event \"%s\", %s batting); game state from this play on may be "
               "incorrect",
               reason, gameiter->state->event_count + 1, gameiter->event->event_text,
               gameiter->event->batter);
}

int cw_game_appearance_valid(CWAppearance *app, int max_pos)
{
  return (app->slot >= 0 && app->slot <= 9 && app->team >= 0 && app->team <= 1 && app->pos >= 1 &&
          app->pos <= max_pos);
}

int cw_gameiter_check_appearance(CWGameIterator *gameiter, CWAppearance *app, int max_pos)
{
  if (cw_game_appearance_valid(app, max_pos)) {
    return 1;
  }
  if (gameiter->checks) {
    gameiter->problems++;
    cw_game_warn(gameiter->game,
                 "invalid team %d, slot %d or position %d for player '%s'; skipping this record",
                 app->team, app->slot, app->pos, app->player_id);
  }
  return 0;
}

void cw_gameiter_check_event(CWGameIterator *gameiter)
{
  CWEventData *event_data = gameiter->event_data;
  CWGameState *state = gameiter->state;
  int src, dest;

  if (!gameiter->checks) {
    return;
  }

  if (!gameiter->parse_ok) {
    cw_gameiter_warn(gameiter, "invalid play string");
    return;
  }

  if (event_data->dp_flag && cw_event_outs_on_play(event_data) < 2) {
    cw_gameiter_warn(gameiter, "fewer than two outs on play marked DP");
    return;
  }

  if (event_data->tp_flag && cw_event_outs_on_play(event_data) < 3) {
    cw_gameiter_warn(gameiter, "fewer than three outs on play marked TP");
    return;
  }

  for (src = 1; src <= 3; src++) {
    if (!cw_gamestate_base_occupied(state, src) &&
        (event_data->advance[src] != 0 || cw_event_runner_put_out(event_data, src))) {
      cw_gameiter_warn(gameiter, "advancement from empty base %d", src);
      return;
    }
  }

  for (dest = 1; dest <= 3; dest++) {
    if (!cw_gamestate_base_occupied(state, dest)) {
      continue;
    }

    for (src = 0; src < dest; src++) {
      int srcAdv = event_data->advance[src];
      int destAdv = event_data->advance[dest];

      if (srcAdv >= destAdv && !cw_event_runner_put_out(event_data, dest) && destAdv < 4 &&
          state->outs + cw_event_outs_on_play(event_data) < 3) {
        cw_gameiter_warn(gameiter, "runner on %d overtaken by runner on %d", dest, src);
        return;
      }
    }
  }
}

int cw_game_lint(CWGame *game)
{
  CWGameIterator *gameiter;
  int problems;

  game->checked = 0;
  gameiter = cw_gameiter_create(game);
  while (gameiter->event != NULL) {
    cw_gameiter_next(gameiter);
  }
  problems = gameiter->problems;
  cw_gameiter_cleanup(gameiter);
  free(gameiter);
  return problems == 0;
}
