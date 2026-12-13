/*
 * This file is part of Chadwick
 * Copyright (c) 2002-2026, Dr T L Turocy (ted.turocy@gmail.com)
 *                          Chadwick Baseball Bureau (http://www.chadwick-bureau.com)
 *                          Sean Forman, Sports Reference LLC
 *                          XML Team Solutions, Inc.
 *
 * FILE: src/cwtools/cwboxxml.c
 * Chadwick boxscore generator program, XML output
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
#include <string.h>

#include "cwlib/chadwick.h"
#include "output.h"

/*
 * Output the linescore data
 */
void cwbox_xml_linescore(CWOutput *output, CWBoxscore *boxscore)
{
  int i;

  cw_output_printf(output,
                   "  <linescore "
                   "away_runs=\"%d\" away_hits=\"%d\" away_errors=\"%d\" "
                   "home_runs=\"%d\" home_hits=\"%d\" home_errors=\"%d\">\n",
                   boxscore->score[0], boxscore->hits[0], boxscore->errors[0], boxscore->score[1],
                   boxscore->hits[1], boxscore->errors[1]);

  for (i = 1; i < 50; i++) {
    if (boxscore->linescore[i][0] < 0 && boxscore->linescore[i][1] < 0) {
      break;
    }

    if (boxscore->linescore[i][1] >= 0) {
      cw_output_printf(output, "    <inning_line_score away=\"%d\" home=\"%d\" inning=\"%d\"/>\n",
                       boxscore->linescore[i][0], boxscore->linescore[i][1], i);
    }
    else {
      cw_output_printf(output, "    <inning_line_score away=\"%d\" home=\"x\" inning=\"%d\"/>\n",
                       boxscore->linescore[i][0], i);
    }
  }
  cw_output_printf(output, "  </linescore>\n");
}

/*
 * Output one player's boxscore entry
 */
void cwbox_xml_player(CWOutput *output, CWGame *game, CWBoxPlayer *player, int slot, int seq,
                      CWRoster *roster)
{
  int pos;

  CWPlayer *bio = cw_roster_player_find(roster, player->player_id);
  cw_output_printf(output,
                   "    <player id=\"%s\" lname=\"%s\" fname=\"%s\" "
                   "slot=\"%d\" seq=\"%d\" ",
                   player->player_id, (bio) ? bio->last_name : "", (bio) ? bio->first_name : "",
                   slot, seq);

  cw_output_printf(output, "pos=\"");
  if (player->ph_inn > 0 && player->positions.entries[0] != 11) {
    cw_output_printf(output, "h");
  }
  else if (player->pr_inn > 0 && player->positions.entries[0] != 12) {
    cw_output_printf(output, "r");
  }
  for (pos = 0; pos < player->positions.count; pos++) {
    if (player->positions.entries[pos] == 10) {
      cw_output_printf(output, "d");
    }
    else if (player->positions.entries[pos] == 11) {
      cw_output_printf(output, "h");
    }
    else if (player->positions.entries[pos] == 12) {
      cw_output_printf(output, "r");
    }
    else {
      cw_output_printf(output, "%d", player->positions.entries[pos]);
    }
  }
  cw_output_printf(output, "\" ");

  if (player->ph_inn > 0) {
    cw_output_printf(output, "ph_inning=\"%d\" ", player->ph_inn);
  }
  else if (player->pr_inn > 0) {
    cw_output_printf(output, "pr_inning=\"%d\" ", player->pr_inn);
  }

  cw_output_printf(output, ">\n");

  if (slot > 0) {
    cw_output_printf(output,
                     "      <batting ab=\"%d\" r=\"%d\" h=\"%d\" d=\"%d\" "
                     "t=\"%d\" hr=\"%d\" bi=\"%d\" bi2out=\"%d\" ",
                     player->batting->ab, player->batting->r, player->batting->h,
                     player->batting->b2, player->batting->b3, player->batting->hr,
                     player->batting->bi, player->batting->bi2out);
    cw_output_printf(output,
                     "bb=\"%d\" ibb=\"%d\" so=\"%d\" gdp=\"%d\" "
                     "hp=\"%d\" sh=\"%d\" sf=\"%d\" ",
                     player->batting->bb, player->batting->ibb, player->batting->so,
                     player->batting->gdp, player->batting->hp, player->batting->sh,
                     player->batting->sf);
    cw_output_printf(output, "sb=\"%d\" cs=\"%d\" ", player->batting->sb, player->batting->cs);
    if (cw_game_info_lookup(game, "gwrbi") &&
        !strcmp(player->player_id, cw_game_info_lookup(game, "gwrbi"))) {
      cw_output_printf(output, "gwrbi=\"1\" ");
    }
    cw_output_printf(output, "/>\n");
  }

  for (pos = 1; pos < 10; pos++) {
    if (player->fielding[pos] == NULL) {
      continue;
    }

    cw_output_printf(output, "      <fielding pos=\"%d\" ", pos);
    cw_output_printf(output, "outs=\"%d\" po=\"%d\" a=\"%d\" e=\"%d\" dp=\"%d\" tp=\"%d\" ",
                     player->fielding[pos]->outs, player->fielding[pos]->po,
                     player->fielding[pos]->a, player->fielding[pos]->e, player->fielding[pos]->dp,
                     player->fielding[pos]->tp);
    if (pos == 2) {
      cw_output_printf(output, "pb=\"%d\" ", player->fielding[pos]->pb);
    }
    cw_output_printf(output, "bip=\"%d\" bf=\"%d\" ", player->fielding[pos]->bip,
                     player->fielding[pos]->bf);
    cw_output_printf(output, "/>\n");
  }
  cw_output_printf(output, "    </player>\n");
}

/*
 * Output the boxscore entries for players on team 't'
 */
void cwbox_xml_batting(CWOutput *output, CWGame *game, CWBoxscore *boxscore, int t,
                       CWRoster *roster)
{
  int slot;

  cw_output_printf(
    output,
    "  <players team=\"%s\" lob=\"%d\" dp=\"%d\" tp=\"%d\" risp_ab=\"%d\" risp_h=\"%d\">\n",
    (roster) ? roster->team_id : "", boxscore->lob[t], boxscore->dp[t], boxscore->tp[t],
    boxscore->risp_ab[t], boxscore->risp_h[t]);

  for (slot = 0; slot <= 9; slot++) {
    CWBoxPlayer *player = cw_box_get_starter(boxscore, t, slot);
    int seq = 1;

    while (player != NULL) {
      cwbox_xml_player(output, game, player, slot, seq++, roster);
      player = player->next;
    }
  }

  cw_output_printf(output, "  </players>\n");
}

/*
 * Output the pitching lines for team 't'
 */
void cwbox_xml_pitching(CWOutput *output, CWGame *game, CWBoxscore *boxscore, int t,
                        CWRoster *roster)
{
  CWBoxPitcher *pitcher = cw_box_get_starting_pitcher(boxscore, t);
  int seq = 1;

  cw_output_printf(output, "  <pitching team=\"%s\">\n", (roster) ? roster->team_id : "");

  while (pitcher != NULL) {
    CWPlayer *bio = cw_roster_player_find(roster, pitcher->player_id);
    cw_output_printf(output, "    <pitcher id=\"%s\" lname=\"%s\" fname=\"%s\" ",
                     pitcher->player_id, (bio) ? bio->last_name : "",
                     (bio) ? bio->first_name : "");
    /* FIXME: A pitcher gets a shutout if he records all outs for a team,
     * even if not the starting pitcher! */
    cw_output_printf(
      output, "gs=\"%d\" cg=\"%d\" sho=\"%d\" gf=\"%d\" ", (pitcher->prev == NULL) ? 1 : 0,
      (pitcher->prev == NULL && pitcher->next == NULL) ? 1 : 0,
      (pitcher->prev == NULL && pitcher->next == NULL && pitcher->pitching->r == 0) ? 1 : 0,
      (pitcher->prev != NULL && pitcher->next == NULL) ? 1 : 0);
    cw_output_printf(output,
                     "outs=\"%d\" ab=\"%d\" bf=\"%d\" h=\"%d\" r=\"%d\" "
                     "er=\"%d\" hr=\"%d\" ",
                     pitcher->pitching->outs, pitcher->pitching->ab, pitcher->pitching->bf,
                     pitcher->pitching->h, pitcher->pitching->r, pitcher->pitching->er,
                     pitcher->pitching->hr);
    cw_output_printf(output,
                     "bb=\"%d\" ibb=\"%d\" so=\"%d\" wp=\"%d\" "
                     "bk=\"%d\" hb=\"%d\" ",
                     pitcher->pitching->bb, pitcher->pitching->ibb, pitcher->pitching->so,
                     pitcher->pitching->wp, pitcher->pitching->bk, pitcher->pitching->hb);
    cw_output_printf(output, "gb=\"%d\" fb=\"%d\" ", pitcher->pitching->gb, pitcher->pitching->fb);

    if (pitcher->pitching->xbinn > 0) {
      cw_output_printf(output, "xb=\"%d\" xbinn=\"%d\" ", pitcher->pitching->xb,
                       pitcher->pitching->xbinn);
    }

    if (cw_game_info_lookup(game, "pitches") &&
        !strcmp(cw_game_info_lookup(game, "pitches"), "pitches")) {
      cw_output_printf(output, "pitch=\"%d\" strike=\"%d\" ", pitcher->pitching->pitches,
                       pitcher->pitching->strikes);
    }

    if (cw_game_info_lookup(game, "wp") &&
        !strcmp(pitcher->player_id, cw_game_info_lookup(game, "wp"))) {
      cw_output_printf(output, "dec=\"W\" ");
    }
    else if (cw_game_info_lookup(game, "lp") &&
             !strcmp(pitcher->player_id, cw_game_info_lookup(game, "lp"))) {
      cw_output_printf(output, "dec=\"L\" ");
    }
    else if (cw_game_info_lookup(game, "save") &&
             !strcmp(pitcher->player_id, cw_game_info_lookup(game, "save"))) {
      cw_output_printf(output, "dec=\"S\" ");
    }

    cw_output_printf(output, "/>\n");
    seq++;
    pitcher = pitcher->next;
  }

  cw_output_printf(output, "  </pitching>\n");
}

/*
 * Generic output for batting event entries
 */
void cwbox_xml_batting_events(CWOutput *output, CWBoxEvent *list, char *mainlabel, char *itemlabel)
{
  CWBoxEvent *event = list;
  if (event == NULL) {
    return;
  }

  cw_output_printf(output, "  <%s>\n", mainlabel);
  while (event != NULL) {
    cw_output_printf(output,
                     "    <%s batter=\"%s\" pitcher=\"%s\" "
                     "inning=\"%d\" half=\"%d\"/>\n",
                     itemlabel, event->players[0], event->players[1], event->inning,
                     event->half_inning);
    event = event->next;
  }
  cw_output_printf(output, "  </%s>\n", mainlabel);
}

/*
 * Specialized output for home run events
 */
void cwbox_xml_homeruns(CWOutput *output, CWBoxEvent *list)
{
  CWBoxEvent *event = list;
  if (event == NULL) {
    return;
  }

  cw_output_printf(output, "  <homeruns>\n");
  while (event != NULL) {
    cw_output_printf(output,
                     "    <homerun batter=\"%s\" pitcher=\"%s\" "
                     "inning=\"%d\" half=\"%d\" "
                     "runners=\"%d\" outs=\"%d\" location=\"%s\"/>\n",
                     event->players[0], event->players[1], event->inning, event->half_inning,
                     event->runners, event->outs, event->location);
    event = event->next;
  }
  cw_output_printf(output, "  </homeruns>\n");
}

/*
 * Generic output for stolen base events
 */
void cwbox_xml_steal_events(CWOutput *output, CWBoxEvent *list, char *mainlabel, char *itemlabel)
{
  CWBoxEvent *event = list;
  if (event == NULL) {
    return;
  }

  cw_output_printf(output, "  <%s>\n", mainlabel);
  while (event != NULL) {
    cw_output_printf(output,
                     "    <%s runner=\"%s\" pitcher=\"%s\" catcher=\"%s\" "
                     "inning=\"%d\" half=\"%d\" base=\"%d\" pickoff=\"%d\"/>\n",
                     itemlabel, event->players[0], event->players[1],
                     (event->players[2]) ? event->players[2] : "", event->inning,
                     event->half_inning, (event->runners >= 0) ? (event->runners + 1) : -1,
                     event->pickoff);
    event = event->next;
  }
  cw_output_printf(output, "  </%s>\n", mainlabel);
}

/*
 * Output pickoff events
 */
void cwbox_xml_pickoff_events(CWOutput *output, CWBoxEvent *list)
{
  CWBoxEvent *event = list;
  if (event == NULL) {
    return;
  }

  cw_output_printf(output, "  <pickoffs>\n");
  while (event != NULL) {
    cw_output_printf(output,
                     "    <pickoff runner=\"%s\" fielder=\"%s\" "
                     "inning=\"%d\" half=\"%d\" base=\"%d\" pickoff=\"%d\"/>\n",
                     event->players[0], event->players[1], event->inning, event->half_inning,
                     event->runners, event->pickoff);
    event = event->next;
  }
  cw_output_printf(output, "  </pickoffs>\n");
}

/*
 * Output wild pitch events
 */
void cwbox_xml_wildpitch_events(CWOutput *output, CWBoxEvent *list)
{
  CWBoxEvent *event = list;
  if (event == NULL) {
    return;
  }

  cw_output_printf(output, "  <wildpitches>\n");
  while (event != NULL) {
    cw_output_printf(output,
                     "    <wildpitch pitcher=\"%s\" catcher=\"%s\" "
                     "inning=\"%d\" half=\"%d\"/>\n",
                     event->players[0], event->players[1], event->inning, event->half_inning);
    event = event->next;
  }
  cw_output_printf(output, "  </wildpitches>\n");
}

/*
 * Output passed ball events
 */
void cwbox_xml_passedball_events(CWOutput *output, CWBoxEvent *list)
{
  CWBoxEvent *event = list;
  if (event == NULL) {
    return;
  }

  cw_output_printf(output, "  <passedballs>\n");
  while (event != NULL) {
    cw_output_printf(output,
                     "    <passedball pitcher=\"%s\" catcher=\"%s\" "
                     "inning=\"%d\" half=\"%d\"/>\n",
                     event->players[0], event->players[1], event->inning, event->half_inning);
    event = event->next;
  }
  cw_output_printf(output, "  </passedballs>\n");
}

/*
 * Output double plays and triple plays
 */
void cwbox_xml_multiplay_events(CWOutput *output, CWBoxEvent *list, char *mainlabel,
                                char *itemlabel)
{
  CWBoxEvent *event = list;
  if (event == NULL) {
    return;
  }

  cw_output_printf(output, "  <%s>\n", mainlabel);
  while (event != NULL) {
    int i;

    cw_output_printf(output, "    <%s inning=\"%d\" half=\"%d\" ", itemlabel, event->inning,
                     event->half_inning);
    for (i = 0; event->players[i] != NULL; i++) {
      cw_output_printf(output, "player%d=\"%s\" ", i + 1, event->players[i]);
    }
    cw_output_printf(output, "/>\n");
    event = event->next;
  }
  cw_output_printf(output, "  </%s>\n", mainlabel);
}

/* The text of an info value, or "" when it is absent or invalid */
static const char *cwbox_info_text(CWInfoValue value)
{
  return (value.text != NULL) ? value.text : "";
}

/*
 * Outputs the boxscore in XML format
 */
void cwbox_print_xml(CWOutput *output, CWGame *game, CWBoxscore *boxscore, CWRoster *visitors,
                     CWRoster *home)
{
  cw_output_printf(output,
                   "<boxscore game_id=\"%s\" date=\"%s\" site=\"%s\" "
                   "visitor=\"%s\" visitor_city=\"%s\" visitor_name=\"%s\" "
                   "home=\"%s\" home_city=\"%s\" home_name=\"%s\" ",
                   game->game_id, cw_game_info_lookup(game, "date"),
                   cwbox_info_text(cw_game_info_site(game)), (visitors) ? visitors->team_id : "",
                   (visitors) ? visitors->city : "", (visitors) ? visitors->nickname : "",
                   (home) ? home->team_id : "", (home) ? home->city : "",
                   (home) ? home->nickname : "");

  cw_output_printf(
    output,
    "start_time=\"%s\" day_night=\"%s\" "
    "temperature=\"%s\" wind_direction=\"%s\" wind_speed=\"%s\" "
    "field_condition=\"%s\" precip=\"%s\" sky=\"%s\" "
    "time_of_game=\"%s\" attendance=\"%s\" ",
    cwbox_info_text(cw_game_info_start_time(game)), cwbox_info_text(cw_game_info_day_night(game)),
    cwbox_info_text(cw_game_info_temperature(game)),
    cwbox_info_text(cw_game_info_wind_direction(game)),
    cwbox_info_text(cw_game_info_wind_speed(game)),
    cwbox_info_text(cw_game_info_field_condition(game)),
    cwbox_info_text(cw_game_info_precipitation(game)), cwbox_info_text(cw_game_info_sky(game)),
    cwbox_info_text(cw_game_info_time_of_game(game)),
    cwbox_info_text(cw_game_info_attendance(game)));

  if (cw_game_info_lookup(game, "umphome")) {
    cw_output_printf(output, "umpire_hp=\"%s\" ", cw_game_info_lookup(game, "umphome"));
  }
  if (cw_game_info_lookup(game, "ump1b")) {
    cw_output_printf(output, "umpire_1b=\"%s\" ", cw_game_info_lookup(game, "ump1b"));
  }
  if (cw_game_info_lookup(game, "ump2b")) {
    cw_output_printf(output, "umpire_2b=\"%s\" ", cw_game_info_lookup(game, "ump2b"));
  }
  if (cw_game_info_lookup(game, "ump3b")) {
    cw_output_printf(output, "umpire_3b=\"%s\" ", cw_game_info_lookup(game, "ump3b"));
  }
  if (cw_game_info_lookup(game, "umplf")) {
    cw_output_printf(output, "umpire_lf=\"%s\" ", cw_game_info_lookup(game, "umplf"));
  }
  if (cw_game_info_lookup(game, "umprf")) {
    cw_output_printf(output, "umpire_rf=\"%s\" ", cw_game_info_lookup(game, "umprf"));
  }

  if (boxscore->outs_at_end != 3) {
    cw_output_printf(output, "walk_off=\"%d\" outs_at_end=\"%d\" ", boxscore->walk_off,
                     boxscore->outs_at_end);
  }

  if (cw_game_info_lookup(game, "htbf") && !strcmp(cw_game_info_lookup(game, "htbf"), "true")) {
    cw_output_printf(output, "htbf=\"1\" ");
  }

  cw_output_printf(output, ">\n");

  cwbox_xml_linescore(output, boxscore);

  cwbox_xml_batting(output, game, boxscore, 0, visitors);
  cwbox_xml_batting(output, game, boxscore, 1, home);
  cwbox_xml_pitching(output, game, boxscore, 0, visitors);
  cwbox_xml_pitching(output, game, boxscore, 1, home);

  cwbox_xml_batting_events(output, boxscore->b2_list, "doubles", "double");
  cwbox_xml_batting_events(output, boxscore->b3_list, "triples", "triple");
  cwbox_xml_homeruns(output, boxscore->hr_list);
  cwbox_xml_batting_events(output, boxscore->ibb_list, "intentionalwalks", "intentionalwalk");
  cwbox_xml_batting_events(output, boxscore->hp_list, "hitbypitches", "hitbypitch");
  cwbox_xml_batting_events(output, boxscore->sh_list, "sacbunts", "sacbunt");
  cwbox_xml_batting_events(output, boxscore->sf_list, "sacflies", "sacfly");

  cwbox_xml_steal_events(output, boxscore->sb_list, "stolenbases", "stolenbase");
  cwbox_xml_steal_events(output, boxscore->cs_list, "caughtstealings", "caughtstealing");
  cwbox_xml_pickoff_events(output, boxscore->po_list);

  cwbox_xml_wildpitch_events(output, boxscore->wp_list);
  cwbox_xml_passedball_events(output, boxscore->pb_list);
  cwbox_xml_multiplay_events(output, boxscore->dp_list, "doubleplays", "doubleplay");
  cwbox_xml_multiplay_events(output, boxscore->tp_list, "tripleplays", "tripleplay");

  cw_output_printf(output, "</boxscore>\n\n");
}
