/*
 * This file is part of Chadwick
 * Copyright (c) 2002-2026, Dr T L Turocy (ted.turocy@gmail.com)
 *                          Chadwick Baseball Bureau (http://www.chadwick-bureau.com)
 *                          Sean Forman, Sports Reference LLC
 *                          XML Team Solutions, Inc.
 *
 * FILE: src/cwtools/cwbox.c
 * Chadwick boxscore generator program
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
#include "xmlwrite.h"
#include "output.h"

/*************************************************************************
 * Global variables for command-line options
 *************************************************************************/

int max_field = 0;
int fields[] = {0};

int use_xml = 0;
int use_sportsml = 0;

char program_name[] = "cwbox";

extern char year[], first_date[], last_date[], game_id[];
extern char data_dir[1024];
extern int ascii;
extern int quiet;

XMLDoc *doc = NULL;

void cwbox_print_field_list(void)
{
  exit(0);
}

void (*cwtools_print_field_list)(void) = cwbox_print_field_list;

void cwbox_print_welcome_message(char *argv0)
{
  fprintf(stderr, "\nChadwick boxscore generator, version " VERSION);
  fprintf(stderr, "\n  Type '%s -h' for help.\n", argv0);
  fprintf(
    stderr,
    "Copyright (c) 2002-2026\nDr T L Turocy, Chadwick Baseball Bureau (ted.turocy@gmail.com)\n");
  fprintf(stderr, "This is free software, "
                  "subject to the terms of the GNU GPL license.\n\n");
}

void (*cwtools_print_welcome_message)(char *) = cwbox_print_welcome_message;

void cwbox_print_help(void)
{
  fprintf(stderr, "\n\ncwbox generates boxscores from play-by-play files\n");
  fprintf(stderr, "Usage: cwbox [options] eventfile...\n");
  fprintf(stderr, "options:\n");
  fprintf(stderr, "  -h        print this help\n");
  fprintf(stderr, "  -i id     only process game given by id\n");
  fprintf(stderr, "  -y year   Year to process (for teamyyyy and aaayyyy.ros).\n");
  fprintf(stderr,
          "  -D dir    Directory to find team and roster files (default is current directory)\n");
  fprintf(stderr, "  -s start  Earliest date to process (mmdd).\n");
  fprintf(stderr, "  -e end    Last date to process (mmdd).\n");
  fprintf(stderr, "  -X        output boxscores as XML.\n");
  fprintf(stderr, "  -S        output boxscores as SportsML.\n");
  fprintf(stderr, "  -Q        operate quietly; do not output progress messages\n");
  exit(0);
}

void (*cwtools_print_help)(void) = cwbox_print_help;

int cwbox_parse_command_line(int argc, char *argv[])
{
  int i;
  year[0] = '\0';

  for (i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "-a")) {
      ascii = 1;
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
        strncpy(year, argv[i], 4);
        year[4] = '\0';
      }
    }
    else if (!strcmp(argv[i], "-D")) {
      if (++i < argc) {
        strncpy(data_dir, argv[i], sizeof(data_dir) - 1);
        data_dir[sizeof(data_dir) - 1] = '\0';
      }
    }
    /* This part is cwbox-specific */
    else if (!strcmp(argv[i], "-X")) {
      use_xml = 1;
    }
    else if (!strcmp(argv[i], "-S")) {
      use_sportsml = 1;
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

int (*cwtools_parse_command_line)(int, char *argv[]) = cwbox_parse_command_line;

/*
 * Output the header for the boxscore (teams, date)
 */
void cwbox_print_header(CWOutput *output, CWGame *game, CWRoster *visitors, CWRoster *home)
{
  int g_month, g_day, g_year;
  int number = cw_game_info_number(game);
  CWInfoValue daynight;

  sscanf(cw_game_info_lookup(game, "date"), "%d/%d/%d", &g_year, &g_month, &g_day);
  if (number == 0) {
    cw_output_printf(output, "     Game of %d/%d/%d -- %s at %s", g_month, g_day, g_year,
                     (visitors) ? visitors->city : cw_game_info_lookup(game, "visteam"),
                     (home) ? home->city : cw_game_info_lookup(game, "hometeam"));
  }
  else {
    cw_output_printf(output, "     Game of %d/%d/%d, game %d -- %s at %s", g_month, g_day, g_year,
                     number, (visitors) ? visitors->city : cw_game_info_lookup(game, "visteam"),
                     (home) ? home->city : cw_game_info_lookup(game, "hometeam"));
  }

  daynight = cw_game_info_day_night(game);
  if (daynight.status == CW_INFO_VALID) {
    cw_output_printf(output, (daynight.value == 1) ? " (D)\n" : " (N)\n");
  }
  else {
    cw_output_printf(output, "\n");
  }

  cw_output_printf(output, "\n");
}

char positions[][3] = {"", "p", "c", "1b", "2b", "3b", "ss", "lf", "cf", "rf", "dh", "ph", "pr"};

static const char *cwbox_position_name(int position)
{
  if (position < 0 || position >= (int) (sizeof(positions) / sizeof(positions[0]))) {
    return "?";
  }
  return positions[position];
}

/*
 * Output one player's batting line
 */
void cwbox_print_player(CWOutput *output, CWBoxPlayer *player, CWRoster *roster)
{
  CWPlayer *bio = NULL;
  char name[256], posstr[256], outstr[256];
  int pos;

  if (roster) {
    bio = cw_roster_player_find(roster, player->player_id);
  }
  if (bio) {
    snprintf(name, sizeof(name), "%s %c", bio->last_name, bio->first_name[0]);
  }
  else {
    snprintf(name, sizeof(name), "%s", player->name);
  }

  posstr[0] = '\0';
  for (pos = 0; pos < player->positions.count; pos++) {
    size_t len = strlen(posstr);
    snprintf(posstr + len, sizeof(posstr) - len, "%s%s", (len > 0) ? "-" : "",
             cwbox_position_name(player->positions.entries[pos]));
  }

  if (strlen(posstr) <= 10) {
    if (strlen(posstr) + strlen(name) > 18) {
      /* Truncate the name so that name, position fits in 18 characters */
      snprintf(outstr, sizeof(outstr), "%.*s, %s", (int) (18 - strlen(posstr)), name, posstr);
    }
    else {
      snprintf(outstr, sizeof(outstr), "%s, %s", name, posstr);
    }
  }
  else {
    /* When there are a lot of positions, can't do much sensibly... */
    snprintf(outstr, sizeof(outstr), "%s, %s,...", name,
             cwbox_position_name(player->positions.entries[0]));
  }

  if (player->batting->bi != -1) {
    cw_output_printf(output, "%-20s %2d %2d %2d %2d", outstr, player->batting->ab,
                     player->batting->r, player->batting->h, player->batting->bi);
  }
  else {
    cw_output_printf(output, "%-20s %2d %2d %2d   ", outstr, player->batting->ab,
                     player->batting->r, player->batting->h);
  }
}

/*
 * Output one pitcher's pitching line.
 * The parameter 'note_count' keeps track of how many apparatus notes
 * have been emitted (for pitchers who do not record an out in an inning)
 */
void cwbox_print_pitcher(CWOutput *output, CWGame *game, CWBoxPitcher *pitcher, CWRoster *roster,
                         int *note_count)
{
  char *markers[] = {"*", "+", "#"};
  CWPlayer *bio = NULL;
  char name[256];
  int i;

  if (roster) {
    bio = cw_roster_player_find(roster, pitcher->player_id);
  }
  if (bio) {
    snprintf(name, sizeof(name), "%s %c", bio->last_name, bio->first_name[0]);
  }
  else {
    snprintf(name, sizeof(name), "%s", pitcher->name);
  }

  if (cw_game_info_lookup(game, "wp") &&
      !strcmp(cw_game_info_lookup(game, "wp"), pitcher->player_id)) {
    strncat(name, " (W)", sizeof(name) - strlen(name) - 1);
  }
  else if (cw_game_info_lookup(game, "lp") &&
           !strcmp(cw_game_info_lookup(game, "lp"), pitcher->player_id)) {
    strncat(name, " (L)", sizeof(name) - strlen(name) - 1);
  }
  else if (cw_game_info_lookup(game, "save") &&
           !strcmp(cw_game_info_lookup(game, "save"), pitcher->player_id)) {
    strncat(name, " (S)", sizeof(name) - strlen(name) - 1);
  }

  if (pitcher->pitching->xbinn > 0 && pitcher->pitching->xb > 0) {
    for (i = 0; i <= *note_count / 3; i++) {
      strncat(name, markers[*note_count % 3], sizeof(name) - strlen(name) - 1);
    }
    *note_count += 1;
  }

  cw_output_printf(output, "%-20s %2d.%1d %2d %2d", name, pitcher->pitching->outs / 3,
                   pitcher->pitching->outs % 3, pitcher->pitching->h, pitcher->pitching->r);

  if (pitcher->pitching->er != -1) {
    cw_output_printf(output, " %2d", pitcher->pitching->er);
  }
  else {
    cw_output_printf(output, "   ");
  }

  if (pitcher->pitching->bb != -1) {
    cw_output_printf(output, " %2d", pitcher->pitching->bb);
  }
  else {
    cw_output_printf(output, "   ");
  }

  if (pitcher->pitching->so != -1) {
    cw_output_printf(output, " %2d\n", pitcher->pitching->so);
  }
  else {
    cw_output_printf(output, "   \n");
  }
}

/*
 * Derive a player name from an appearance record in a game.
 * Used when roster file is not available.
 */
char *cwbox_game_find_name(CWGame *game, char *player_id)
{
  CWAppearance *app;
  CWEvent *event;

  for (app = game->first_starter; app != NULL; app = app->next) {
    if (!strcmp(app->player_id, player_id)) {
      return app->name;
    }
  }

  for (event = game->first_event; event != NULL; event = event->next) {
    for (app = event->first_sub; app != NULL; app = app->next) {
      if (!strcmp(app->player_id, player_id)) {
        return app->name;
      }
    }
  }
  return NULL;
}

/*
 * Output the pitching apparatus (listing pitchers who do not record an
 * out in an inning).
 */
void cwbox_print_pitcher_apparatus(CWOutput *output, CWBoxscore *boxscore)
{
  int i, t, count = 0;
  char *markers[] = {"*", "+", "#"};

  for (t = 0; t <= 1; t++) {
    CWBoxPitcher *pitcher = cw_box_get_starting_pitcher(boxscore, t);
    while (pitcher != NULL) {
      if (pitcher->pitching->xbinn > 0 && pitcher->pitching->xb > 0) {
        cw_output_printf(output, "  ");
        for (i = 0; i <= count / 3; i++) {
          cw_output_printf(output, "%s", markers[count % 3]);
        }
        cw_output_printf(output, " Pitched to %d batter%s in %d", pitcher->pitching->xb,
                         (pitcher->pitching->xb == 1) ? "" : "s", pitcher->pitching->xbinn);
        if (pitcher->pitching->xbinn % 10 == 1 && pitcher->pitching->xbinn != 11) {
          cw_output_printf(output, "st\n");
        }
        else if (pitcher->pitching->xbinn % 10 == 2 && pitcher->pitching->xbinn != 12) {
          cw_output_printf(output, "nd\n");
        }
        else if (pitcher->pitching->xbinn % 10 == 3 && pitcher->pitching->xbinn != 13) {
          cw_output_printf(output, "rd\n");
        }
        else {
          cw_output_printf(output, "th\n");
        }
        count += 1;
      }
      pitcher = pitcher->next;
    }
  }
}

/*
 * Output the linescore and total runs for both teams
 */
void cwbox_print_linescore(CWOutput *output, CWGame *game, CWBoxscore *boxscore,
                           CWRoster *visitors, CWRoster *home)
{
  int i, t;

  for (t = 0; t <= 1; t++) {
    int runs = 0;

    if (t == 0) {
      cw_output_printf(output, "%-17s",
                       (visitors) ? visitors->city : cw_game_info_lookup(game, "visteam"));
    }
    else {
      cw_output_printf(output, "%-17s",
                       (home) ? home->city : cw_game_info_lookup(game, "hometeam"));
    }
    for (i = 1; i < 50; i++) {
      if (boxscore->linescore[i][0] < 0 && boxscore->linescore[i][1] < 0) {
        break;
      }

      if (boxscore->linescore[i][t] >= 10) {
        cw_output_printf(output, "(%d)", boxscore->linescore[i][t]);
        runs += boxscore->linescore[i][t];
      }
      else if (boxscore->linescore[i][t] >= 0) {
        cw_output_printf(output, "%d", boxscore->linescore[i][t]);
        runs += boxscore->linescore[i][t];
      }
      else {
        cw_output_printf(output, "x");
      }

      if (i % 3 == 0) {
        cw_output_printf(output, " ");
      }
    }

    if ((i - 1) % 3 != 0) {
      cw_output_printf(output, " ");
    }

    cw_output_printf(output, "-- %2d\n", runs);
  }

  if (boxscore->outs_at_end != 3) {
    if (!boxscore->walk_off) {
      cw_output_printf(output, "  %d out%s when game ended.\n", boxscore->outs_at_end,
                       (boxscore->outs_at_end == 1) ? "" : "s");
    }
    else {
      cw_output_printf(output, "  %d out%s when winning run was scored.\n", boxscore->outs_at_end,
                       (boxscore->outs_at_end == 1) ? "" : "s");
    }
  }
}

/*
 * Output the count of double plays by team
 */
void cwbox_print_double_play(CWOutput *output, CWGame *game, CWBoxscore *boxscore,
                             CWRoster *visitors, CWRoster *home)
{
  if (boxscore->dp[0] == 0 && boxscore->dp[1] == 0) {
    return;
  }

  cw_output_printf(output, "DP -- ");
  if (boxscore->dp[0] > 0 && boxscore->dp[1] == 0) {
    cw_output_printf(output, "%s %d\n",
                     (visitors) ? visitors->city : cw_game_info_lookup(game, "visteam"),
                     boxscore->dp[0]);
  }
  else if (boxscore->dp[0] == 0 && boxscore->dp[1] > 0) {
    cw_output_printf(output, "%s %d\n",
                     (home) ? home->city : cw_game_info_lookup(game, "hometeam"), boxscore->dp[1]);
  }
  else {
    cw_output_printf(output, "%s %d, %s %d\n",
                     (visitors) ? visitors->city : cw_game_info_lookup(game, "visteam"),
                     boxscore->dp[0], (home) ? home->city : cw_game_info_lookup(game, "hometeam"),
                     boxscore->dp[1]);
  }
}

/*
 * Output the count of triple plays by team
 */
void cwbox_print_triple_play(CWOutput *output, CWGame *game, CWBoxscore *boxscore,
                             CWRoster *visitors, CWRoster *home)
{
  if (boxscore->tp[0] == 0 && boxscore->tp[1] == 0) {
    return;
  }

  cw_output_printf(output, "TP -- ");
  if (boxscore->tp[0] > 0 && boxscore->tp[1] == 0) {
    cw_output_printf(output, "%s %d\n",
                     (visitors) ? visitors->city : cw_game_info_lookup(game, "visteam"),
                     boxscore->tp[0]);
  }
  else if (boxscore->tp[0] == 0 && boxscore->tp[1] > 0) {
    cw_output_printf(output, "%s %d\n",
                     (home) ? home->city : cw_game_info_lookup(game, "hometeam"), boxscore->tp[1]);
  }
  else {
    cw_output_printf(output, "%s %d, %s %d\n",
                     (visitors) ? visitors->city : cw_game_info_lookup(game, "visteam"),
                     boxscore->tp[0], (home) ? home->city : cw_game_info_lookup(game, "hometeam"),
                     boxscore->tp[1]);
  }
}

/*
 * Output the number of runners left on base
 */
void cwbox_print_lob(CWOutput *output, CWGame *game, CWBoxscore *boxscore, CWRoster *visitors,
                     CWRoster *home)
{
  if (boxscore->lob[0] == 0 && boxscore->lob[1] == 0) {
    return;
  }

  cw_output_printf(output, "LOB -- %s %d, %s %d\n",
                   (visitors) ? visitors->city : cw_game_info_lookup(game, "visteam"),
                   boxscore->lob[0], (home) ? home->city : cw_game_info_lookup(game, "hometeam"),
                   boxscore->lob[1]);
}

/*
 * Generic output for list of events (2B, 3B, WP, etc.)
 */
void cwbox_print_player_apparatus(CWOutput *output, CWGame *game, CWBoxEvent *list, int index,
                                  char *label, CWRoster *visitors, CWRoster *home)
{
  CWBoxEvent *event = list;
  int comma = 0;
  if (list == NULL) {
    return;
  }
  cw_output_printf(output, "%s -- ", label);
  while (event != NULL) {
    CWBoxEvent *search_event = event;
    CWPlayer *bio = NULL;
    char *name = NULL;
    int count = 0;
    if (event->mark > 0) {
      event = event->next;
      continue;
    }
    while (search_event != NULL) {
      if (!strcmp(event->players[index], search_event->players[index])) {
        count++;
        search_event->mark = 1;
      }
      search_event = search_event->next;
    }
    if (visitors) {
      bio = cw_roster_player_find(visitors, event->players[index]);
    }
    if (!bio && home) {
      bio = cw_roster_player_find(home, event->players[index]);
    }
    if (!bio) {
      name = cwbox_game_find_name(game, event->players[index]);
    }
    if (comma) {
      cw_output_printf(output, ", ");
    }
    if (count == 1) {
      if (bio) {
        cw_output_printf(output, "%s %c", bio->last_name, bio->first_name[0]);
      }
      else if (name) {
        cw_output_printf(output, "%s", name);
      }
      else {
        cw_output_printf(output, "%s", event->players[index]);
      }
    }
    else {
      if (bio) {
        cw_output_printf(output, "%s %c %d", bio->last_name, bio->first_name[0], count);
      }
      else if (name) {
        cw_output_printf(output, "%s %d", name, count);
      }
      else {
        cw_output_printf(output, "%s %d", event->players[index], count);
      }
    }
    comma = 1;
  }
  cw_output_printf(output, "\n");
  event = list;
  while (event != NULL) {
    event->mark = 0;
    event = event->next;
  }
}

/*
 * Output HBP apparatus
 */
void cwbox_print_hbp_apparatus(CWOutput *output, CWGame *game, CWBoxEvent *list,
                               CWRoster *visitors, CWRoster *home)
{
  CWBoxEvent *event = list;
  int comma = 0;
  if (list == NULL) {
    return;
  }
  cw_output_printf(output, "HBP -- ");
  while (event != NULL) {
    CWBoxEvent *search_event = event;
    CWPlayer *batter = NULL, *pitcher = NULL;
    char *batter_name, *pitcher_name;
    int count = 0;
    if (event->mark > 0) {
      event = event->next;
      continue;
    }
    while (search_event != NULL) {
      if (!strcmp(event->players[0], search_event->players[0]) &&
          !strcmp(event->players[1], search_event->players[1])) {
        count++;
        search_event->mark = 1;
      }
      search_event = search_event->next;
    }
    if (visitors) {
      batter = cw_roster_player_find(visitors, event->players[0]);
    }
    if (!batter && home) {
      batter = cw_roster_player_find(home, event->players[0]);
    }
    if (!batter) {
      batter_name = cwbox_game_find_name(game, event->players[0]);
    }

    if (visitors) {
      pitcher = cw_roster_player_find(visitors, event->players[1]);
    }
    if (!pitcher && home) {
      pitcher = cw_roster_player_find(home, event->players[1]);
    }
    if (!pitcher) {
      pitcher_name = cwbox_game_find_name(game, event->players[1]);
    }

    if (comma) {
      cw_output_printf(output, ", ");
    }
    if (count == 1) {
      if (pitcher) {
        cw_output_printf(output, "by %s %c ", pitcher->last_name, pitcher->first_name[0]);
      }
      else if (pitcher_name) {
        cw_output_printf(output, "by %s ", pitcher_name);
      }
      else {
        cw_output_printf(output, "by %s ", event->players[1]);
      }
      if (batter) {
        cw_output_printf(output, "(%s %c)", batter->last_name, batter->first_name[0]);
      }
      else if (batter_name) {
        cw_output_printf(output, "(%s)", batter_name);
      }
      else {
        cw_output_printf(output, "(%s)", event->players[0]);
      }
    }
    else {
      if (pitcher) {
        cw_output_printf(output, "by %s %c ", pitcher->last_name, pitcher->first_name[0]);
      }
      else if (pitcher_name) {
        cw_output_printf(output, "by %s ", pitcher_name);
      }
      else {
        cw_output_printf(output, "by %s ", event->players[1]);
      }
      if (batter) {
        cw_output_printf(output, "(%s %c)", batter->last_name, batter->first_name[0]);
      }
      else if (batter_name) {
        cw_output_printf(output, "(%s)", batter_name);
      }
      else {
        cw_output_printf(output, "(%s)", event->players[0]);
      }
      cw_output_printf(output, " %d", count);
    }
    comma = 1;
  }
  cw_output_printf(output, "\n");
  event = list;
  while (event != NULL) {
    event->mark = 0;
    event = event->next;
  }
}

/*
 * Output the time of game
 */
void cwbox_print_timeofgame(CWOutput *output, CWGame *game)
{
  CWInfoValue timeofgame = cw_game_info_time_of_game(game);

  if (timeofgame.status == CW_INFO_VALID && timeofgame.value > 0) {
    cw_output_printf(output, "T -- %d:%02d\n", timeofgame.value / 60, timeofgame.value % 60);
  }
}

/*
 * Output the attendance
 */
void cwbox_print_attendance(CWOutput *output, CWGame *game)
{
  CWInfoValue attendance = cw_game_info_attendance(game);

  if (attendance.status == CW_INFO_VALID) {
    cw_output_printf(output, "A -- %d\n", attendance.value);
  }
}

/*
 * Output the apparatus (the list of events and other miscellaneous
 * game information).
 */
void cwbox_print_apparatus(CWOutput *output, CWGame *game, CWBoxscore *boxscore,
                           CWRoster *visitors, CWRoster *home)
{
  cwbox_print_player_apparatus(output, game, boxscore->err_list, 0, "E", visitors, home);
  cwbox_print_double_play(output, game, boxscore, visitors, home);
  cwbox_print_triple_play(output, game, boxscore, visitors, home);
  cwbox_print_lob(output, game, boxscore, visitors, home);
  cwbox_print_player_apparatus(output, game, boxscore->b2_list, 0, "2B", visitors, home);
  cwbox_print_player_apparatus(output, game, boxscore->b3_list, 0, "3B", visitors, home);
  cwbox_print_player_apparatus(output, game, boxscore->hr_list, 0, "HR", visitors, home);
  cwbox_print_player_apparatus(output, game, boxscore->sb_list, 0, "SB", visitors, home);
  cwbox_print_player_apparatus(output, game, boxscore->cs_list, 0, "CS", visitors, home);
  cwbox_print_player_apparatus(output, game, boxscore->sh_list, 0, "SH", visitors, home);
  cwbox_print_player_apparatus(output, game, boxscore->sf_list, 0, "SF", visitors, home);
  cwbox_print_hbp_apparatus(output, game, boxscore->hp_list, visitors, home);
  cwbox_print_player_apparatus(output, game, boxscore->wp_list, 0, "WP", visitors, home);
  cwbox_print_player_apparatus(output, game, boxscore->bk_list, 0, "Balk", visitors, home);
  cwbox_print_player_apparatus(output, game, boxscore->pb_list, 1, "PB", visitors, home);
  cwbox_print_timeofgame(output, game);
  cwbox_print_attendance(output, game);
}

/*
 * Output the boxscore in plaintext
 */
void cwbox_print_text(CWOutput *output, CWGame *game, CWBoxscore *boxscore, CWRoster *visitors,
                      CWRoster *home)
{
  int t, note_count = 0;
  int slots[2] = {1, 1};
  CWBoxPlayer *players[2] = {0, 0};
  int ab[2] = {0, 0}, r[2] = {0, 0}, h[2] = {0, 0}, bi[2] = {0, 0};

  players[0] = cw_box_get_starter(boxscore, 0, 1);
  players[1] = cw_box_get_starter(boxscore, 1, 1);

  cwbox_print_header(output, game, visitors, home);

  cw_output_printf(output, "  %-18s AB  R  H RBI    %-18s AB  R  H RBI\n",
                   (visitors) ? visitors->city : cw_game_info_lookup(game, "visteam"),
                   (home) ? home->city : cw_game_info_lookup(game, "hometeam"));

  while (slots[0] <= 9 || slots[1] <= 9) {
    for (t = 0; t <= 1; t++) {
      if (slots[t] <= 9) {
        cwbox_print_player(output, players[t], (t == 0) ? visitors : home);
        ab[t] += players[t]->batting->ab;
        r[t] += players[t]->batting->r;
        h[t] += players[t]->batting->h;
        if (players[t]->batting->bi != -1) {
          bi[t] += players[t]->batting->bi;
        }
        else {
          bi[t] = -1;
        }
        players[t] = players[t]->next;
        if (players[t] == NULL) {
          /* In some National Association games, teams played with 8
	   * players.  This generalization allows for printing
	   * boxscores when some batting slots are empty.
	   */
          while (slots[t] <= 9 && players[t] == NULL) {
            slots[t]++;
            if (slots[t] <= 9) {
              players[t] = cw_box_get_starter(boxscore, t, slots[t]);
            }
          }
        }
      }
      else {
        cw_output_printf(output, "%-32s", "");
      }

      cw_output_printf(output, "   ");
    }
    cw_output_printf(output, "\n");
  }

  cw_output_printf(output, "%-20s -- -- -- -- %-22s -- -- -- --\n", "", "");

  if (bi[0] == -1 || bi[1] == -1) {
    cw_output_printf(output, "%-20s %2d %2d %2d    %-22s %2d %2d %2d   \n", "", ab[0], r[0], h[0],
                     "", ab[1], r[1], h[1]);
  }
  else {
    cw_output_printf(output, "%-20s %2d %2d %2d %2d %-22s %2d %2d %2d %2d\n", "", ab[0], r[0],
                     h[0], bi[0], "", ab[1], r[1], h[1], bi[1]);
  }
  cw_output_printf(output, "\n");

  cwbox_print_linescore(output, game, boxscore, visitors, home);

  cw_output_printf(output, "\n");

  for (t = 0; t <= 1; t++) {
    CWBoxPitcher *pitcher = cw_box_get_starting_pitcher(boxscore, t);
    if (t == 0) {
      cw_output_printf(output, "  %-18s   IP  H  R ER BB SO\n",
                       (visitors) ? visitors->city : cw_game_info_lookup(game, "visteam"));
    }
    else {
      cw_output_printf(output, "  %-18s   IP  H  R ER BB SO\n",
                       (home) ? home->city : cw_game_info_lookup(game, "hometeam"));
    }
    while (pitcher != NULL) {
      cwbox_print_pitcher(output, game, pitcher, (t == 0) ? visitors : home, &note_count);
      pitcher = pitcher->next;
    }
    if (t == 0) {
      cw_output_printf(output, "\n");
    }
  }
  cwbox_print_pitcher_apparatus(output, boxscore);
  cw_output_printf(output, "\n");

  cwbox_print_apparatus(output, game, boxscore, visitors, home);

  cw_output_printf(output, "\f");
}

extern void cwbox_print_xml(CWOutput *, CWGame *, CWBoxscore *, CWRoster *, CWRoster *);
extern void cwbox_print_sportsml(CWOutput *, XMLDoc *, CWGame *, CWBoxscore *, CWRoster *,
                                 CWRoster *);

void cwbox_process_game(CWOutput *output, CWGame *game, CWRoster *visitors, CWRoster *home)
{
  CWBoxscore *boxscore;

  if (!cw_game_lint(game)) {
    fprintf(stderr, "WARNING: Sanity check fails for game %s, skipping...\n", game->game_id);
    return;
  }

  boxscore = cw_box_create(game);
  if (boxscore == NULL) {
    return;
  }

  if (!visitors) {
    fprintf(stderr, "WARNING: In game %s, could not find roster for visiting team.\n",
            game->game_id);
  }

  if (!home) {
    fprintf(stderr, "WARNING: In game %s, could not find roster for home team.\n", game->game_id);
  }

  if (use_xml) {
    cwbox_print_xml(output, game, boxscore, visitors, home);
  }
  else if (use_sportsml) {
    cwbox_print_sportsml(output, doc, game, boxscore, visitors, home);
  }
  else {
    cwbox_print_text(output, game, boxscore, visitors, home);
  }

  cw_box_cleanup(boxscore);
  free(boxscore);
}

void (*cwtools_process_game)(CWOutput *, CWGame *, CWRoster *, CWRoster *) = cwbox_process_game;

void cwbox_initialize(CWOutput *output)
{
  if (use_sportsml) {
    doc = xml_document_create(output, "sports-content-set");
  }
}

void (*cwtools_initialize)(CWOutput *) = cwbox_initialize;

void cwbox_cleanup(CWOutput *output)
{
  if (use_sportsml) {
    xml_document_cleanup(doc);
  }
}

void (*cwtools_cleanup)(CWOutput *) = cwbox_cleanup;
