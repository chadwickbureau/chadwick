/*
 * This file is part of Chadwick
 * Copyright (c) 2002-2026, Dr T L Turocy (ted.turocy@gmail.com)
 *                          Chadwick Baseball Bureau (http://www.chadwick-bureau.com)
 *
 * FILE: src/cwlib/parse.c
 * Implementation of event parser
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

#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "parse.h"
#include "util.h"

/**************************************************************************
 * Data access on CWEventData objects
 **************************************************************************/

void cw_event_data_copy(CWEventData *dest, CWEventData *src)
{
  int i;

  dest->event_type = src->event_type;
  for (i = 0; i < 4; i++) {
    dest->advance[i] = src->advance[i];
    dest->rbi_flag[i] = src->rbi_flag[i];
    dest->fc_flag[i] = src->fc_flag[i];
    dest->primary_out_flag[i] = src->primary_out_flag[i];
    dest->muff_flag[i] = src->muff_flag[i];
    memcpy(dest->play[i], src->play[i], CW_MAX_PLAY);
  }

  dest->sh_flag = src->sh_flag;
  dest->sf_flag = src->sf_flag;
  dest->dp_flag = src->dp_flag;
  dest->gdp_flag = src->gdp_flag;
  dest->tp_flag = src->tp_flag;
  dest->wp_flag = src->wp_flag;
  dest->pb_flag = src->pb_flag;
  dest->foul_flag = src->foul_flag;
  dest->bunt_flag = src->bunt_flag;
  dest->force_flag = src->force_flag;

  for (i = 0; i < 4; i++) {
    dest->sb_flag[i] = src->sb_flag[i];
    dest->cs_flag[i] = src->cs_flag[i];
    dest->po_flag[i] = src->po_flag[i];
  }

  dest->fielded_by = src->fielded_by;
  dest->num_putouts = src->num_putouts;
  dest->num_assists = src->num_assists;
  dest->num_errors = src->num_errors;
  dest->num_touches = src->num_touches;

  for (i = 0; i < CW_MAX_PUTOUTS; i++) {
    dest->putouts[i] = src->putouts[i];
  }

  for (i = 0; i < CW_MAX_ASSISTS; i++) {
    dest->assists[i] = src->assists[i];
  }

  for (i = 0; i < CW_MAX_ERRORS; i++) {
    dest->errors[i] = src->errors[i];
    dest->error_types[i] = src->error_types[i];
  }

  for (i = 0; i < CW_MAX_TOUCHES; i++) {
    dest->touches[i] = src->touches[i];
  }

  dest->batted_ball_type = src->batted_ball_type;
  strcpy(dest->hit_location, src->hit_location);
}

int cw_event_is_batter(CWEventData *event)
{
  /* This takes advantage of the event numberings; logic would need changed
   * should those number assignments change
   */
  return (event->event_type == CW_EVENT_GENERICOUT || event->event_type == CW_EVENT_STRIKEOUT ||
          (event->event_type >= CW_EVENT_WALK && event->event_type <= CW_EVENT_HOMERUN));
}

int cw_event_is_official_ab(CWEventData *event)
{
  if (!cw_event_is_batter(event)) {
    return 0;
  }

  if (event->sh_flag || event->sf_flag || event->event_type == CW_EVENT_WALK ||
      event->event_type == CW_EVENT_INTENTIONALWALK || event->event_type == CW_EVENT_HITBYPITCH ||
      event->event_type == CW_EVENT_INTERFERENCE) {
    return 0;
  }

  return 1;
}

int cw_event_runner_put_out(CWEventData *event, int base)
{
  return ((event->play[base][0] != '\0' && !strstr(event->play[base], "E")) ? 1 : 0);
}

int cw_event_outs_on_play(CWEventData *event)
{
  return (cw_event_runner_put_out(event, 0) + cw_event_runner_put_out(event, 1) +
          cw_event_runner_put_out(event, 2) + cw_event_runner_put_out(event, 3));
}

int cw_event_runs_on_play(CWEventData *event)
{
  return (((event->advance[0] >= 4) ? 1 : 0) + ((event->advance[1] >= 4) ? 1 : 0) +
          ((event->advance[2] >= 4) ? 1 : 0) + ((event->advance[3] >= 4) ? 1 : 0));
}

int cw_event_credits_double_play(CWEventData *event)
{
  return event->dp_flag && !event->tp_flag;
}

int cw_event_credits_triple_play(CWEventData *event)
{
  return event->tp_flag;
}

int cw_event_rbi_on_play(CWEventData *event)
{
  return (((event->rbi_flag[0] > 0) ? 1 : 0) + ((event->rbi_flag[1] > 0) ? 1 : 0) +
          ((event->rbi_flag[2] > 0) ? 1 : 0) + ((event->rbi_flag[3] > 0) ? 1 : 0));
}

/*
 * CWParserState holds the state of the parser as it proceeds through
 * the event string.
 * - 'sym' holds the last-read character from input_string;
 * - input_pos stores the index of the next character to be read
 * - 'token' contains the last-read token; see the various routines
 *   below for how this is used
 */
typedef struct {
  char sym;
  char *inputString;
  unsigned int inputPos;
  char *token;
  /* Nonzero once a fixed-size list of the event overflowed */
  int overflow;
  /* Nonzero once any part of the event failed to parse */
  int invalid;
} CWParserState;

/*
 * Private auxiliary function to initialize parser state
 *
 * This performs pre-processing normalisation on the input play string:
 *   - All letters are converted to uppercase
 *   - The symbols '#', '!' and '?' have no semantic meaning for parsing
 *     purposes and so are stripped. '#' and '!' are purely decorative;
 *     '?' historically marked a "dubious play" (Project Scoresheet
 *     notation) or, in older and now-archaic usage, an unknown fielder.
 *     Chadwick no longer distinguishes either case.
 *   - The strings SBH and CSH are mapped to SB4 and CS4 for subsequent
 *     processing convenience.
 */
static void cw_parse_initialize(CWParserState *state, const char *input)
{
  size_t read_pos;
  size_t write_pos = 0;
  char *c;

  size_t input_len = strlen(input);
  state->inputString = (char *) malloc(2 * input_len + 4);
  for (read_pos = 0; input[read_pos] != '\0'; read_pos++) {
    unsigned char ch = (unsigned char) input[read_pos];

    if (ch != '#' && ch != '!' && ch != '?') {
      state->inputString[write_pos++] = (char) toupper(ch);
    }
  }
  state->inputString[write_pos] = '\0';

  /* Preprocessing to turn SBH and CSH strings into SB4 and CS4. */
  for (c = strstr(state->inputString, "SBH"); c; c = strstr(c + 3, "SBH")) {
    *(c + 2) = '4';
  }
  for (c = strstr(state->inputString, "CSH"); c; c = strstr(c + 3, "CSH")) {
    *(c + 2) = '4';
  }

  state->overflow = 0;
  state->invalid = 0;
  state->token = state->inputString + write_pos + 1;
  state->token[0] = '\0';

  state->sym = state->inputString[0];
  state->inputPos = 1;
}

/*
 * Private auxiliary function to cleanup parser
 */
static void cw_parse_cleanup(CWParserState *state)
{
  free(state->inputString);
  state->inputString = NULL;
  state->token = NULL;
}

/*
 * Advance parser to the next character
 */
static char cw_parse_nextsym(CWParserState *state)
{
  if (state->sym != '\0') {
    state->sym = state->inputString[state->inputPos++];
  }
  return state->sym;
}

/*
 * Return the next character, without advancing the parser
 */
static char cw_parse_peek(CWParserState *state)
{
  if (state->inputPos >= strlen(state->inputString)) {
    return ' ';
  }
  return state->inputString[state->inputPos];
}

/*
 * Report a parse error; returns 0 (so as to be able to call it in
 * 'return cw_parse_invalid(state)' conveniently
 *
 * Use the term "invalid" instead of "error," since "error" already
 * means something in baseball!
 */
static int cw_parse_invalid(CWParserState *state)
{
  state->invalid = 1;
  return 0;
}

/*
 * isfielder -- return 1 if parameter corresponds to a fielder, 0 if not
 */
static int isfielder(char fielder)
{
  return (fielder >= '1' && fielder <= '9');
}

static void cw_parse_add_putout(CWParserState *state, CWEventData *event, int fielder)
{
  if (event->num_putouts >= CW_MAX_PUTOUTS) {
    state->overflow = 1;
    return;
  }
  event->putouts[event->num_putouts++] = fielder;
}

static void cw_parse_add_assist(CWParserState *state, CWEventData *event, int fielder)
{
  if (event->num_assists >= CW_MAX_ASSISTS) {
    state->overflow = 1;
    return;
  }
  event->assists[event->num_assists++] = fielder;
}

static void cw_parse_add_error(CWParserState *state, CWEventData *event, int fielder, char type)
{
  if (event->num_errors >= CW_MAX_ERRORS) {
    state->overflow = 1;
    return;
  }
  event->errors[event->num_errors] = fielder;
  event->error_types[event->num_errors++] = type;
}

/* Records a fielder as touching the ball, unless he was the last to do so */
static void cw_parse_add_touch(CWParserState *state, CWEventData *event, int fielder)
{
  if (event->num_touches > 0 && event->touches[event->num_touches - 1] == fielder) {
    return;
  }
  if (event->num_touches >= CW_MAX_TOUCHES) {
    state->overflow = 1;
    return;
  }
  event->touches[event->num_touches++] = fielder;
}

/* Sets the play for a base; a play that does not fit is not stored */
static void cw_parse_set_play(CWParserState *state, CWEventData *event, int base, const char *play)
{
  if (strlen(play) >= CW_MAX_PLAY) {
    state->overflow = 1;
    return;
  }
  strcpy(event->play[base], play);
}

/* Removes the first putout (and the first touch), which an event listed implicitly */
static void cw_event_drop_first_putout(CWEventData *event)
{
  int i;

  if (event->num_putouts == 0) {
    return;
  }
  for (i = 0; i < CW_MAX_PUTOUTS - 1; i++) {
    event->putouts[i] = event->putouts[i + 1];
  }
  event->putouts[CW_MAX_PUTOUTS - 1] = 0;
  event->num_putouts--;
}

static void cw_event_drop_first_touch(CWEventData *event)
{
  int i;

  if (event->num_touches == 0) {
    return;
  }
  for (i = 0; i < event->num_touches - 1; i++) {
    event->touches[i] = event->touches[i + 1];
  }
  event->touches[--event->num_touches] = 0;
}

static void cw_event_set_last_error_type(CWEventData *event, char type)
{
  if (event->num_errors > 0) {
    event->error_types[event->num_errors - 1] = type;
  }
}

/* Adds an assist to a credit's list unless the fielder is already in it */
static void cw_parse_note_assist(int *assists, int *num_assists, int fielder)
{
  int i;

  for (i = 0; i < *num_assists; i++) {
    if (assists[i] == fielder) {
      return;
    }
  }
  assists[(*num_assists)++] = fielder;
}

static void cw_parse_credit_assists(CWParserState *state, CWEventData *event, const int *assists,
                                    int num_assists)
{
  int i;

  for (i = 0; i < num_assists; i++) {
    cw_parse_add_assist(state, event, assists[i]);
  }
}

/*
 * Private auxiliary function to initialize event fields
 */
static void cw_parse_event_initialize(CWEventData *event)
{
  int i;
  event->event_type = CW_EVENT_UNKNOWN;
  for (i = 0; i <= 3; i++) {
    event->advance[i] = 0;
    event->rbi_flag[i] = 0;
    event->fc_flag[i] = 0;
    event->primary_out_flag[i] = 0;
    event->muff_flag[i] = 0;
    strcpy(event->play[i], "");
  }
  for (i = 1; i <= 3; i++) {
    event->sb_flag[i] = 0;
    event->cs_flag[i] = 0;
    event->po_flag[i] = 0;
  }
  event->sh_flag = 0;
  event->sf_flag = 0;
  event->dp_flag = 0;
  event->gdp_flag = 0;
  event->tp_flag = 0;
  event->wp_flag = 0;
  event->pb_flag = 0;
  event->foul_flag = 0;
  event->bunt_flag = 0;
  event->force_flag = 0;
  event->fielded_by = 0;
  event->num_putouts = 0;
  event->num_assists = 0;
  event->num_errors = 0;
  event->num_touches = 0;
  for (i = 0; i < CW_MAX_PUTOUTS; i++) {
    event->putouts[i] = 0;
  }
  for (i = 0; i < CW_MAX_ASSISTS; i++) {
    event->assists[i] = 0;
  }
  for (i = 0; i < CW_MAX_ERRORS; i++) {
    event->errors[i] = 0;
    event->error_types[i] = 'N';
  }
  for (i = 0; i < CW_MAX_TOUCHES; i++) {
    event->touches[i] = 0;
  }
  event->batted_ball_type = ' ';
  event->inferred_batted_ball_type = ' ';
  strcpy(event->hit_location, "");
}

/*
 * Read in a primary event (a string of consecutive letters)
 */
static void cw_parse_primary_event(CWParserState *state)
{
  char *c = state->token;

  while (state->sym >= 'A' && state->sym <= 'Z') {
    *(c++) = state->sym;
    cw_parse_nextsym(state);
  }

  *c = '\0';
}

/*
 * cw_parse_hit_fielder: read and process fielded by for base hit
 *
 * at entry: state->sym should be digit beginning fielder list
 * at exit:  state->sym points to first character after fielder list
 *
 * Notes:
 * - Using bevent convention, fielded by is set to first fielder listed
 */

static void cw_parse_hit_fielder(CWParserState *state, CWEventData *event)
{
  if (isdigit(state->sym)) {
    event->fielded_by = state->sym - '0';
  }

  while (isfielder(state->sym) || state->sym == '0') {
    cw_parse_nextsym(state);
  }
}

/*
 * parse_fielding_credit: read a fielding credit, assign PO/A/E as appropriate
 *
 * at entry: state->sym should be digit beginning fielding credit
 * at exit:  state->sym points to first character after fielding credit
 *           returns 0 if batter out, nonzero if batter safe on muffed throw
 * Notes:
 * - prev is the "previous" fielder, as in cases like '64(1)3/GDP';
 *   here, prev would equal '4' on the second call, to essentially turn
 *   the string into '64(1)43/GDP'
 * - Will handle strings starting in 'E'
 */
static int cw_parse_fielding_credit(CWParserState *state, CWEventData *event, char prev)
{
  char *play = state->token;
  char lastChar = state->sym;
  /* These track the assists on this play; players can only receive one
   * assist per play.  Fielders are digits, so there are at most
   * CW_MAX_ASSISTS distinct ones. */
  int assists[CW_MAX_ASSISTS], num_assists = 0;

  if (state->sym == 'E') {
    cw_parse_nextsym(state);
    if (!isfielder(state->sym)) {
      return cw_parse_invalid(state);
    }
    if (isdigit(state->sym) && event->event_type != CW_EVENT_INTERFERENCE) {
      /* Special case: C.B-1(E2) shouldn't generate a second error. */
      cw_parse_add_error(state, event, state->sym - '0', 'F');
    }
    *(play++) = 'E';
    *(play++) = state->sym;
    *(play) = '\0';
    cw_parse_nextsym(state);
    return 1;
  }

  if (prev != ' ' && prev != state->sym) {
    cw_parse_note_assist(assists, &num_assists, prev - '0');
    *(play++) = prev;
  }

  *(play++) = state->sym;

  while (1) {
    cw_parse_nextsym(state);

    if (state->sym >= '1' && state->sym <= '9') {
      if (isdigit(lastChar)) {
        cw_parse_note_assist(assists, &num_assists, lastChar - '0');
        cw_parse_add_touch(state, event, lastChar - '0');
      }
      *(play++) = state->sym;
      lastChar = state->sym;
    }
    else if (state->sym == 'E') {
      if (isdigit(lastChar)) {
        cw_parse_note_assist(assists, &num_assists, lastChar - '0');
      }
      *(play++) = 'E';
      cw_parse_nextsym(state);
      if (!isdigit(state->sym)) {
        return cw_parse_invalid(state);
      }
      cw_parse_add_error(state, event, state->sym - '0', 'D');
      *(play++) = state->sym;
      *(play) = '\0';
      cw_parse_nextsym(state);

      cw_parse_credit_assists(state, event, assists, num_assists);
      return 1;
    }
    else {
      if (isdigit(lastChar)) {
        cw_parse_add_putout(state, event, lastChar - '0');
        cw_parse_add_touch(state, event, lastChar - '0');
      }
      *(play) = '\0';

      cw_parse_credit_assists(state, event, assists, num_assists);
      return 0;
    }
  }
}

/*
 * cw_parse_flag: read in a flag
 *
 * at entry: state->sym should be '/'
 * at exit:  state->sym points to first character after flag
 *           text of flag (without the slash) stored in state->token
 */
static void cw_parse_flag(CWParserState *state)
{
  char *c = state->token;

  while (1) {
    cw_parse_nextsym(state);
    if (state->sym != '/' && state->sym != '.' && state->sym != '(' && state->sym != ')' &&
        state->sym != '#' && state->sym != '!' && state->sym != '+' && state->sym != '-' &&
        state->sym != 0) {
      (*c++) = state->sym;
    }
    else {
      break;
    }
  }

  *c = '\0';
}

static int cw_parse_advance_modifier(CWParserState *state, CWEventData *event, int safe,
                                     int baseFrom, int baseTo)
{
  int i, num_errors;
  int is_error = 0;

  if (isfielder(state->sym) || state->sym == 'E') {
    if (state->sym == 'E') {
      is_error = 1;
    }
    if (cw_parse_fielding_credit(state, event, ' ')) {
      is_error = 1;
      if (!safe) {
        safe = 1;
        event->muff_flag[baseFrom] = 1;
        if (event->advance[baseFrom] < 5) {
          /* This guards against things like 3XH(UR)(5E2).  The (UR)
           * already implies the runner must be safe, so the advancement
           * will already be set.
           */
          event->advance[baseFrom] = baseTo;
        }
        if (baseFrom == 0 && event->event_type == CW_EVENT_STRIKEOUT) {
          /* Special case: for K.BX1(2E3) and the like, need to remove
           * the implied putout for the catcher (which is always
           * listed first in the putout list
           */
          cw_event_drop_first_putout(event);
          cw_event_drop_first_touch(event);
        }
        for (i = baseFrom; i >= 0; i--) {
          event->rbi_flag[i] = -1;
        }
      }
    }
    else if (baseFrom == 0 && event->event_type == CW_EVENT_STRIKEOUT) {
      /* Special case: batter put out listed explicitly in advancement.
       * If an earlier modifier made the batter safe, the implied catcher
       * putout has already been removed; this credit is a subsequent,
       * actual putout (as in K+WP.BX3(E2/TH)(2)). */
      if (!safe) {
        cw_event_drop_first_putout(event);
        cw_event_drop_first_touch(event);
      }
      event->advance[baseFrom] = 0;
    }

    if (state->token[0] != 'E') {
      cw_parse_set_play(state, event, baseFrom, state->token);
    }
    else {
      for (i = baseFrom; i >= 0; i--) {
        event->rbi_flag[i] = -1;
      }
    }

    if (state->sym == '/') {
      cw_parse_flag(state);
      if (!strcmp(state->token, "TH") || !strcmp(state->token, "TH1") ||
          !strcmp(state->token, "TH2") || !strcmp(state->token, "TH3") ||
          !strcmp(state->token, "THH")) {
        if (is_error) {
          /* /TH flag occasionally appears at the end of an out credit.
           * Without this check, an earlier error in the string would
           * get flagged incorrectly as a throwing error.
           */
          cw_event_set_last_error_type(event, 'T');
        }
      }
      else if (!strcmp(state->token, "INT") || !strcmp(state->token, "BINT") ||
               !strcmp(state->token, "OBS") ||
               /* accept interference and obstruction flags */
               !strcmp(state->token, "G") || !strcmp(state->token, "U") ||
               /* a few fielder's choice plays have these modifiers on the putout */
               !strcmp(state->token, "AP") ||
               /* 1X3(15/AP) appears in 2005SFN.EVN; appeal play? */
               !strcmp(state->token, "BR") ||
               /* 1X2(6/BR) appears in NYA195605132 */
               !strcmp(state->token, "FO")) {
        /* 1X2(6E4/FO) appears in LAN201509150 */
      }
      else {
        return cw_parse_invalid(state);
      }
    }

    if (state->sym == '(') {
      cw_parse_nextsym(state);
      if (!cw_parse_advance_modifier(state, event, safe, baseFrom, baseTo)) {
        return 0;
      }
    }

    /* This loop is here to tolerate weird things, like '2XH(9S)', which
     * appears in 1989 files */
    while (state->sym != ')' && state->sym != '\0') {
      cw_parse_nextsym(state);
    }
  }
  else {
    cw_parse_primary_event(state);

    /* (NORBI) is archaic; only appears in two places in 1983 files */
    if (!strcmp(state->token, "NR") || !strcmp(state->token, "NORBI")) {
      event->rbi_flag[baseFrom] = 0;
    }
    else if (!strcmp(state->token, "RBI") && event->advance[baseFrom] >= 4) {
      /* rbi_flag == 2 means (RBI) is actually present, overriding some
       * rare cases of ambiguity */
      event->rbi_flag[baseFrom] = 2;
    }
    else if (!strcmp(state->token, "UR")) {
      event->advance[baseFrom] = 5;
    }
    else if (!strcmp(state->token, "TUR")) {
      event->advance[baseFrom] = 6;
    }
    else if (!strcmp(state->token, "WP")) {
      event->wp_flag = 1;
      event->rbi_flag[baseFrom] = 0;
    }
    else if (!strcmp(state->token, "PB")) {
      event->pb_flag = 1;
      event->rbi_flag[baseFrom] = 0;
    }
    else if (!strcmp(state->token, "TH")) {
      if (state->sym >= '1' && state->sym <= '3') {
        cw_parse_nextsym(state);
      }
      /* just silently accept throw flags for now */
    }
    else if (!strcmp(state->token, "THH") || !strcmp(state->token, "INT")) {
      /* silently accept interference flag */
    }
    else if (!strcmp(state->token, "SB")) {
      /* A SB has been awarded once (in 2025) on a BK primary event,
       * making stolen bases in the secondary event grammatically legal
       */
      if (baseFrom >= 1 && baseFrom <= 3) {
        event->sb_flag[baseFrom] = 1;
      }
      if ((state->sym >= '2' && state->sym <= '4') || state->sym == 'H') {
        cw_parse_nextsym(state);
      }
    }
    else if (!strcmp(state->token, "CS")) {
      /* A caught stealing written on a runner's advance, as in
       * W.1X3(CS3(15)), is treated like a wrapper around the fielding credit on the
       * out (or attempted out).
       */
      if (safe || baseFrom < 1 || baseFrom > 3 || state->sym - '0' != baseTo ||
          event->play[baseFrom][0] != '\0' || event->cs_flag[baseFrom] ||
          event->po_flag[baseFrom]) {
        return cw_parse_invalid(state);
      }
      if (cw_parse_nextsym(state) != '(') {
        return cw_parse_invalid(state);
      }
      cw_parse_nextsym(state);
      if (!isfielder(state->sym) && state->sym != 'E') {
        return cw_parse_invalid(state);
      }
      num_errors = event->num_errors;
      if (!cw_parse_advance_modifier(state, event, safe, baseFrom, baseTo)) {
        return 0;
      }
      event->cs_flag[baseFrom] = 1;
      /* As for a caught stealing as the primary event, an error on the
       * attempt is not a fielding error on a batted ball */
      for (i = num_errors; i < event->num_errors; i++) {
        if (event->error_types[i] == 'F') {
          event->error_types[i] = 'D';
        }
      }
    }
    else {
      return cw_parse_invalid(state);
    }
  }

  if (state->sym == ')') {
    cw_parse_nextsym(state);
    return 1;
  }
  else {
    return cw_parse_invalid(state);
  }
}

static char locations[][20] = {
  "1", "13", "15", "1S", "2", "2F", "23", "23F", "25", "25F", "3SF", "3F", "3DF", "3S", "3", "3D",
  "34S", "34", "34D", "4S", "4", "4D", "4MS", "4M", "4MD", "6MS", "6M", "6MD", "6S", "6", "6D",
  "56S", "56", "56D", "5S", "5", "5D", "5SF", "5F", "5DF", "7LSF", "7LS", "7S", "78S", "8S", "89S",
  "9S", "9LS", "9LSF", "7LF", "7L", "7", "78", "8", "89", "9", "9L", "9LF", "7LDF", "7LD", "7D",
  "78D", "8D", "89D", "9D", "9LD", "9LDF", "78XD", "8XD", "89XD",
  /* the following locations are nonstandard or archaic, but
   * appear in existing Retrosheet data */
  "13S", "15S", "2LF", "2RF", "2L", "2R", "3L", "46", "5L", "7LDW", "7DW", "78XDW", "8XDW",
  "89XDW", "9DW", "9LDW", "7LMF", "7LM", "7M", "78M", "8LM", "8M", "8RM", "89M", "9M", "9LM",
  "9LMF", "8LS", "8RS", "8LD", "8RD", "8LXD", "8RXD", "8LXDW", "8RXDW", ""};

/*
 * cw_apply_event_flag: process a single flag from a play string
 *
 * Flags that state a trajectory outright (/F, /G, /BP, GDP, a
 * location-trajectory code like F8, etc.) set batted_ball_type
 * directly.  Flags that merely assume one (/SF, /FO, /IF) set
 * inferred_batted_ball_type instead, so that cw_parse_sanity_check()
 * can apply them only if nothing else in the play string was
 * explicit about the trajectory.
 */
static void cw_apply_event_flag(CWEventData *event, const char *flag)
{
  if (!strcmp(flag, "/SH")) {
    event->sh_flag = 1;
    event->bunt_flag = 1;
  }
  else if (!strcmp(flag, "/SF")) {
    event->sf_flag = 1;
    event->inferred_batted_ball_type = 'F';
  }
  else if (!strcmp(flag, "/DP")) {
    event->dp_flag = 1;
  }
  else if (!strcmp(flag, "/GDP")) {
    event->dp_flag = 1;
    event->gdp_flag = 1;
    event->batted_ball_type = 'G';
  }
  else if (!strcmp(flag, "/LDP")) {
    event->dp_flag = 1;
    event->batted_ball_type = 'L';
  }
  else if (!strcmp(flag, "/FDP")) {
    event->dp_flag = 1;
    event->batted_ball_type = 'F';
  }
  else if (!strcmp(flag, "/BGDP")) {
    event->bunt_flag = 1;
    event->dp_flag = 1;
    event->gdp_flag = 1;
    event->batted_ball_type = 'G';
  }
  else if (!strcmp(flag, "/BPDP")) {
    event->bunt_flag = 1;
    event->dp_flag = 1;
    event->batted_ball_type = 'P';
  }
  else if (!strcmp(flag, "/BFDP")) {
    /* grammatically this would be bunt-fly double play, but it is
       interpreted as bunt-foul double play */
    event->bunt_flag = 1;
    event->dp_flag = 1;
    event->batted_ball_type = 'P';
    event->foul_flag = 1;
  }
  else if (!strcmp(flag, "/TP")) {
    event->tp_flag = 1;
  }
  else if (!strcmp(flag, "/GTP")) {
    event->tp_flag = 1;
    event->batted_ball_type = 'G';
  }
  else if (!strcmp(flag, "/LTP")) {
    event->tp_flag = 1;
    event->batted_ball_type = 'L';
  }
  else if (!strcmp(flag, "/FL")) {
    event->foul_flag = 1;
  }
  else if (!strcmp(flag, "/FO")) {
    event->force_flag = 1;
    event->inferred_batted_ball_type = 'G';
  }
  else if ((!strcmp(flag, "/TH") || !strcmp(flag, "/TH1") || !strcmp(flag, "/TH2") ||
            !strcmp(flag, "/TH3") || !strcmp(flag, "/THH")) &&
           (event->event_type == CW_EVENT_ERROR || event->event_type == CW_EVENT_PICKOFFERROR)) {
    event->error_types[0] = 'T';
  }
  else if (!strcmp(flag, "/B")) {
    event->bunt_flag = 1;
  }
  else if (!strcmp(flag, "/BG")) {
    event->bunt_flag = 1;
    event->batted_ball_type = 'G';
  }
  else if (!strcmp(flag, "/BP")) {
    event->bunt_flag = 1;
    event->batted_ball_type = 'P';
  }
  else if (!strcmp(flag, "/BF")) {
    event->bunt_flag = 1;
    event->batted_ball_type = 'F';
  }
  else if (!strcmp(flag, "/BL")) {
    event->bunt_flag = 1;
    event->batted_ball_type = 'L';
  }
  else if (!strcmp(flag, "/F")) {
    event->batted_ball_type = 'F';
  }
  else if (!strcmp(flag, "/G")) {
    event->batted_ball_type = 'G';
  }
  else if (!strcmp(flag, "/L")) {
    event->batted_ball_type = 'L';
  }
  else if (!strcmp(flag, "/P")) {
    event->batted_ball_type = 'P';
  }
  else if (!strcmp(flag, "/IF")) {
    event->inferred_batted_ball_type = 'P';
  }
  else if (strlen(flag) >= 3) {
    char traj = flag[(flag[1] == 'B') ? 2 : 1];
    if (traj == 'G' || traj == 'F' || traj == 'P' || traj == 'L') {
      const char *loc = (flag[1] == 'B') ? flag + 3 : flag + 2;
      int i = 0;
      for (i = 0; strcmp(locations[i], "") != 0; i++) {
        if (!strcmp(locations[i], loc)) {
          event->batted_ball_type = traj;
          strcpy(event->hit_location, locations[i]);
          if (locations[i][strlen(locations[i]) - 1] == 'F') {
            event->foul_flag = 1;
          }
          if (flag[1] == 'B') {
            event->bunt_flag = 1;
          }
          break;
        }
      }
    }
    else {
      const char *loc = (flag[1] == 'B') ? flag + 2 : flag + 1;
      int i = 0;
      for (i = 0; strcmp(locations[i], "") != 0; i++) {
        if (!strcmp(locations[i], loc)) {
          strcpy(event->hit_location, locations[i]);
          if (locations[i][strlen(locations[i]) - 1] == 'F') {
            event->foul_flag = 1;
          }
          if (flag[1] == 'B') {
            event->bunt_flag = 1;
          }
          break;
        }
      }
    }
  }
  else {
    int i = 0;
    for (i = 0; strcmp(locations[i], "") != 0; i++) {
      if (!strcmp(locations[i], flag + 1)) {
        strcpy(event->hit_location, locations[i]);
        break;
      }
    }
  }
}

static void cw_parse_flags(CWParserState *state, CWEventData *event)
{
  do {
    char *flag = &state->inputString[state->inputPos - 1];
    char *flag_end;
    char delimiter;

    do {
      cw_parse_nextsym(state);
    } while (state->sym != '/' && state->sym != '.' && state->sym != '+' && state->sym != '-' &&
             state->sym != 0);

    flag_end = &state->inputString[state->inputPos - 1];
    delimiter = *flag_end;
    *flag_end = '\0';
    cw_apply_event_flag(event, flag);
    *flag_end = delimiter;
  } while (state->sym != '.' && state->sym != 0);
}

/*
 * cw_parse_balk: process a balk event
 *
 * at entry: state->sym should be character after 'BK' token
 * at exit:  state->sym points to first character after 'BK' token
 *
 * Notes:
 * - Very few flags may make sense on a balk: /OBS (obstruction) is the
 *   only one currently supported
 */
static int cw_parse_balk(CWParserState *state, CWEventData *event, int flags)
{
  while (flags && state->sym == '/') {
    cw_parse_flag(state);

    if (!strcmp(state->token, "OBS")) {
      /* Silently accept obstruction flag. */
    }
  }

  return 1;
}

/*
 * cw_parse_credit_flags: read the flags after the fielding credit of a
 * caught stealing or pickoff, as in PO3(E5/OBS) or CS2(2E4/TH)
 *
 * at entry: state->sym should be the first character after the fielding credit
 * at exit:  state->sym points to first character after the last flag
 *           returns nonzero if a throw flag was read
 *
 * Notes:
 * - A throw flag marks the error in the credit as a throwing error.
 * - Other flags, such as /OBS and /INT, are accepted silently, as they are
 *   on the flags of most events.
 */
static int cw_parse_credit_flags(CWParserState *state)
{
  int thrown = 0;

  while (state->sym == '/') {
    cw_parse_flag(state);
    if (!strcmp(state->token, "TH") || !strcmp(state->token, "TH1") ||
        !strcmp(state->token, "TH2") || !strcmp(state->token, "TH3") ||
        !strcmp(state->token, "THH")) {
      thrown = 1;
    }
  }
  return thrown;
}

static int cw_parse_caught_stealing(CWParserState *state, CWEventData *event, int flags);
static int cw_parse_pickoff(CWParserState *state, CWEventData *event, int flags);
static int cw_parse_pickoff_stolen_base(CWParserState *state, CWEventData *event, int flags);
static int cw_parse_pickoff_caught_stealing(CWParserState *state, CWEventData *event, int flags);

static int cw_parse_stolen_base(CWParserState *state, CWEventData *event, int flags)
{
  if (state->sym == '2') {
    event->sb_flag[1] = 1;
    event->advance[1] = 2;
    cw_parse_nextsym(state);
  }
  else if (state->sym == '3') {
    event->sb_flag[2] = 1;
    event->advance[2] = 3;
    cw_parse_nextsym(state);
  }
  else if (state->sym == '4') {
    /* SBH is converted to SB4 in initialization */
    event->sb_flag[3] = 1;
    event->advance[3] = 4;
    cw_parse_nextsym(state);
    /* special case: accept archaic SBH(UR) or SBH(TUR) */
    if (state->sym == '(') {
      event->advance[3] = 5;
      cw_parse_nextsym(state);
      if (state->sym == 'T') {
        event->advance[3] = 6;
        cw_parse_nextsym(state);
      }
      if (state->sym != 'U') {
        return cw_parse_invalid(state);
      }
      cw_parse_nextsym(state);
      if (state->sym != 'R') {
        return cw_parse_invalid(state);
      }
      cw_parse_nextsym(state);
      if (state->sym != ')') {
        return cw_parse_invalid(state);
      }
      cw_parse_nextsym(state);
    }
  }
  else {
    return cw_parse_invalid(state);
  }

  if (state->sym == ';') {
    cw_parse_nextsym(state);
    cw_parse_primary_event(state);

    if (!strcmp(state->token, "SB")) {
      cw_parse_stolen_base(state, event, 0);
    }
    else if (!strcmp(state->token, "CS")) {
      /* Chadwick extension.  Under modern rules, one cannot have
       * both a SB and a CS on the same play; however, there are instances
       * in early history where this was done.  So we permit it,
       * with the "primary" event being whichever is listed first.
       */
      cw_parse_caught_stealing(state, event, 0);
    }
    else if (!strcmp(state->token, "POCS")) {
      cw_parse_pickoff_caught_stealing(state, event, 0);
    }
    else if (!strcmp(state->token, "POSB")) {
      cw_parse_pickoff_stolen_base(state, event, 0);
    }
    else if (!strcmp(state->token, "PO")) {
      cw_parse_pickoff(state, event, 0);
    }
    else {
      return cw_parse_invalid(state);
    }
  }

  while (flags && state->sym == '/') {
    cw_parse_flag(state);

    /* Accept flags silently.  Most common is /INT, though some
     * files may also have the relay notations /R and /U.
     */
  }

  return 1;
}

static int cw_parse_caught_stealing(CWParserState *state, CWEventData *event, int flags)
{
  int runner;

  if (state->sym >= '2' && state->sym <= '4') {
    /* CSH is converted to CS4 in initialization */
    event->cs_flag[runner = state->sym - '1'] = 1;
  }
  else {
    return cw_parse_invalid(state);
  }

  while (cw_parse_nextsym(state) == '(') {
    cw_parse_nextsym(state);
    if (isfielder(state->sym)) {
      if (cw_parse_fielding_credit(state, event, ' ')) {
        event->advance[runner] = runner + 1;
        event->muff_flag[runner] = 1;
        cw_parse_set_play(state, event, runner, state->token);
        if (cw_parse_credit_flags(state)) {
          cw_event_set_last_error_type(event, 'T');
        }
      }
      else {
        cw_parse_set_play(state, event, runner, state->token);
        cw_parse_credit_flags(state);
      }
    }
    else if (state->sym == 'E') {
      cw_parse_fielding_credit(state, event, ' ');
      event->advance[runner] = runner + 1;
      event->muff_flag[runner] = 1;
      cw_parse_set_play(state, event, runner, state->token);
      if (cw_parse_credit_flags(state)) {
        cw_event_set_last_error_type(event, 'T');
      }
    }
    else if (isalpha(state->sym)) {
      cw_parse_primary_event(state);

      if (!strcmp(state->token, "UR") && event->advance[runner] == 4) {
        event->advance[runner] = 5;
      }
      else if (!strcmp(state->token, "TUR") && event->advance[runner] == 4) {
        event->advance[runner] = 6;
      }
      else {
        return cw_parse_invalid(state);
      }

      if (state->sym != ')') {
        return cw_parse_invalid(state);
      }
    }
  }

  if (state->sym == ';') {
    /* Two caught stealings can happen, though they're rare */
    cw_parse_nextsym(state);
    cw_parse_primary_event(state);

    if (!strcmp(state->token, "CS")) {
      cw_parse_caught_stealing(state, event, 0);
    }
    else if (!strcmp(state->token, "SB")) {
      /* Chadwick extension.  Under modern rules, one cannot have
       * both a SB and a CS on the same play; however, there are instances
       * in early history where this was done.  So we permit it,
       * with the "primary" event being whichever is listed first.
       */
      cw_parse_stolen_base(state, event, 0);
    }
    else if (!strcmp(state->token, "POCS")) {
      cw_parse_pickoff_caught_stealing(state, event, 0);
    }
    else if (!strcmp(state->token, "POSB")) {
      cw_parse_pickoff_stolen_base(state, event, 0);
    }
    else if (!strcmp(state->token, "PO")) {
      cw_parse_pickoff(state, event, 0);
    }
    else {
      return cw_parse_invalid(state);
    }
  }

  while (flags && state->sym == '/') {
    cw_parse_flag(state);

    if (!strcmp(state->token, "DP")) {
      event->dp_flag = 1;
    }
    else {
      /* silently accept other flags */
    }
  }

  if (event->num_errors > 0) {
    int i;

    for (i = 0; i < event->num_errors; i++) {
      if (event->error_types[0] == 'F') {
        event->error_types[0] = 'D';
      }
    }
  }

  return 1;
}

/*
 * cw_parse_safe_on_error: process an error event
 *
 * at entry: state->sym should be character after 'E' token
 * at exit:  state->sym points to '.' or end of string, as appropriate
 *
 * Notes:
 * - Does not accept question mark for fielder
 * - Generates a fielded by credit (since that's what bevent does)
 * - Assumes infielders make errors on grounders, outfielders on flies
 *   (this is currently a bug in bevent, which puts a batted ball type
 *   of 'G' for all errors)
 * - Implied advancement of batter is to first base
 */
static int cw_parse_safe_on_error(CWParserState *state, CWEventData *event, int flags)
{
  event->advance[0] = 1;

  /* Chadwick extension: accept E0 for reached on error, unknown fielder */
  if (state->sym < '0' || state->sym > '9') {
    return cw_parse_invalid(state);
  }

  cw_parse_add_error(state, event, (state->sym - '0'), 'F');
  event->fielded_by = (state->sym - '0');
  event->inferred_batted_ball_type = (state->sym <= '6') ? 'G' : 'F';
  cw_parse_nextsym(state);

  if (flags && state->sym == '/') {
    cw_parse_flags(state, event);
  }
  return 1;
}

/*
 * cw_parse_fielders_choice: process a fielder's choice event
 *
 * at entry: state->sym should be character after 'FC' token
 * at exit:  state->sym points to '.' or end of string, as appropriate
 *
 * Notes:
 * - Fielder's choice plays are assumed to be grounders unless specified
 * - Implied advance for batters is first base
 */
static int cw_parse_fielders_choice(CWParserState *state, CWEventData *event, int flags)
{
  event->advance[0] = 1;
  event->inferred_batted_ball_type = 'G';

  if (state->sym >= '1' && state->sym <= '9') {
    event->fielded_by = (state->sym - '0');
    cw_parse_nextsym(state);
  }

  if (flags && state->sym == '/') {
    cw_parse_flags(state, event);
  }

  return 1;
}

/*
 * cw_parse_foul_error: process a foul ball error event
 *
 * at entry: state->sym should be character after 'FLE' token
 * at exit:  state->sym points to end of string
 *
 * Notes:
 * - Foul flag is not set, since bevent does not set it (?)
 * - Ball fielded is generated, since bevent generates it
 */
static int cw_parse_foul_error(CWParserState *state, CWEventData *event, int flags)
{
  if (state->sym >= '1' && state->sym <= '9') {
    cw_parse_add_error(state, event, (state->sym - '0'), 'F');
    event->fielded_by = (state->sym - '0');
    cw_parse_nextsym(state);
  }
  else {
    return cw_parse_invalid(state);
  }

  if (flags && state->sym == '/') {
    /* Most likely a trajectory code */
    cw_parse_flags(state, event);
  }

  return 1;
}

/*
 * Parse the parenthesis notation for a force play.
 * Returns the base parsed (zero for batter), or a negative
 * number if an error occurs
 */
static int cw_parse_out_base(CWParserState *state)
{
  int base;

  cw_parse_nextsym(state);
  if (state->sym != '1' && state->sym != '2' && state->sym != '3' && state->sym != 'B') {
    cw_parse_invalid(state);
    return -1;
  }
  base = (state->sym == 'B') ? 0 : (state->sym - '0');

  cw_parse_nextsym(state);
  if (state->sym != ')') {
    cw_parse_invalid(state);
    return -1;
  }
  cw_parse_nextsym(state);

  return base;
}

static int cw_parse_generic_out(CWParserState *state, CWEventData *event, int flags)
{
  /* lastFielder keeps track of the fielder who made the previous putout,
     so as to generate correct credit on plays like 54(1)3/GDP */
  char lastFielder = ' ';
  int safe;
  int forcePlay = -1;

  if (state->sym != '9' || cw_parse_peek(state) != '9') {
    /* In June 2020, DWS modified BEVENT so that generic outs
     * starting with 99 now return fielded_by = 0 instead of fielded_by = 9
     */
    event->fielded_by = (state->sym - '0');
  }
  event->advance[0] = 1;

  while (isfielder(state->sym)) {
    int putouts_before = event->num_putouts;
    int assists_before = event->num_assists;
    int touches_before = event->num_touches;

    safe = cw_parse_fielding_credit(state, event, lastFielder);

    if (!strcmp(state->token, "99")) {
      /* "99" is the placeholder for a wholly unknown fielding
       * credit.  Roll back whatever cw_parse_fielding_credit() recorded
       * for it and leave the batted ball type uninferred. */
      int i;
      for (i = putouts_before; i < event->num_putouts; i++) {
        event->putouts[i] = 0;
      }
      for (i = assists_before; i < event->num_assists; i++) {
        event->assists[i] = 0;
      }
      for (i = touches_before; i < event->num_touches; i++) {
        event->touches[i] = 0;
      }
      event->num_putouts = putouts_before;
      event->num_assists = assists_before;
      event->num_touches = touches_before;
    }

    if (state->sym == '(') {
      int base = cw_parse_out_base(state);
      if (base < 0) {
        return 0;
      }
      if (forcePlay == -1) {
        if (base > 0) {
          forcePlay = 1;
        }
        else {
          forcePlay = 0;
        }
      }

      event->advance[base] = (safe) ? base + 1 : 0;
      if (safe) {
        event->muff_flag[base] = 1;
      }
      event->fc_flag[base] = 1;
      event->primary_out_flag[base] = 1;
      if (event->inferred_batted_ball_type == ' ' && strcmp(state->token, "99") != 0) {
        if (strlen(state->token) > 1 || base > 0) {
          /* Assumption: more than one fielder implies ground ball,
	         * unless overridden later by a flag; also, getting the first
	         * out on a non-batter implies a bounce */
          event->inferred_batted_ball_type = 'G';
        }
        else if (strlen(state->token) == 1 && base == 0) {
          event->inferred_batted_ball_type = 'F';
        }
      }

      cw_parse_set_play(state, event, base, state->token);
      lastFielder = state->token[strlen(state->token) - 1];
    }
    else {
      if (strcmp(state->token, "99") != 0) {
        if (strlen(state->token) > 1 || lastFielder != ' ') {
          /* Assumption: more than one fielder implies ground ball,
	         * unless overridden later by a flag */
          event->inferred_batted_ball_type = 'G';
        }
        else {
          event->inferred_batted_ball_type = 'F';
        }
      }

      cw_parse_set_play(state, event, 0, state->token);
      event->advance[0] = (safe) ? 1 : 0;
      if (safe) {
        event->muff_flag[0] = 1;
      }
      break;
    }
  }

  if (state->sym == '+' || state->sym == '-') {
    /* Ignore hard/soft-hit ball modifiers */
    cw_parse_nextsym(state);
  }

  if (flags && state->sym == '/') {
    cw_parse_flags(state, event);
  }

  /* For 10.18(g) tracking.
   * When the force notation is used, but the first play puts out the
   * batter, we assume that the ball was caught in the air, and therefore
   * runner responsibility should not be handed off.
   * The exception to this is reverse-force GDPs, so we check for that.
   */
  if (forcePlay == 0 && !strstr(state->inputString, "/GDP")) {
    int i;

    for (i = 1; i <= 3; i++) {
      event->fc_flag[i] = 0;
      event->primary_out_flag[i] = 0;
    }
  }

  return 1;
}

/*
 * cw_parse_hit_by_pitch: process a hit-by-pitch event
 *
 * at entry: state->sym should be character after 'HP'/'HBP' token
 * at exit:  state->sym points to first character after 'HP'/'HBP' token
 *
 * Notes:
 * - Only flag that is currently accepted is /REV
 * - Sets advancement of batter to 1, which is implied by primary event
 * - A stolen base is permitted as a compound primary (one scoring decision in 1908)
 */
static int cw_parse_hit_by_pitch(CWParserState *state, CWEventData *event, int flags)
{
  event->advance[0] = 1;

  if (state->sym == '+') {
    cw_parse_nextsym(state);
    cw_parse_primary_event(state);

    if (!strcmp(state->token, "SB")) {
      if (!cw_parse_stolen_base(state, event, 0)) {
        return 0;
      }
    }
    else {
      return cw_parse_invalid(state);
    }
  }

  while (flags && state->sym == '/') {
    cw_parse_flag(state);

    if (!strcmp(state->token, "REV")) {
      /* Silently accept review flag. */
    }
  }
  return 1;
}

/*
 * cw_parse_interference: process a catcher's interference event
 *
 * at entry: state->sym should be first character after 'C' token
 * at exit:  p-state->sym points to '.' or end of string, as appropriate
 *
 * Notes:
 * - An explicit fielding credit may be C/En or C/mEn, as this code is
 *   used as a catchall for batters being awarded first (per the guidance in
 *   OBR rule 9).
 * - The fielding credit must be the first flag.  Subsequent flags use the
 *   standard flag parser.
 */
static int cw_parse_interference(CWParserState *state, CWEventData *event, int flags)
{
  event->advance[0] = 1;

  if (state->sym != '/') {
    return cw_parse_invalid(state);
  }

  cw_parse_flag(state);
  if (strlen(state->token) == 2 && state->token[0] == 'E' && state->token[1] >= '1' &&
      state->token[1] <= '9') {
    cw_parse_add_error(state, event, state->token[1] - '0', 'N');
  }
  else if (strlen(state->token) == 3 && state->token[0] >= '1' && state->token[0] <= '9' &&
           state->token[1] == 'E' && state->token[2] >= '1' && state->token[2] <= '9') {
    cw_parse_add_assist(state, event, state->token[0] - '0');
    cw_parse_add_error(state, event, state->token[2] - '0', 'N');
  }
  else {
    return cw_parse_invalid(state);
  }
  event->error_types[0] = 'F';

  if (flags && state->sym == '/') {
    cw_parse_flags(state, event);
  }

  return 1;
}

/*
 * cw_parse_indifference: process a defensive indifference event
 *
 * at entry: state->sym should be character after 'DI' token
 * at exit:  state->sym points to first character after 'DI' token
 *
 * Notes:
 * - Nothing to do here; DI doesn't take flags
 */
static int cw_parse_indifference(CWParserState *state, CWEventData *event, int flags)
{
  return 1;
}

/*
 * cw_parse_other_advance: process an other advance/out advancing event
 *
 * at entry: state->sym should be character after 'OA'/'OBA' token
 * at exit:  state->sym points to '.' or end of string, as appropriate
 *
 * Notes:
 * - flags are unusual with this event; /AP, /BINT, /INT, /OBA, /DP, /TP,
 *   and /TH (with an optional base number) are accepted.
 */
static int cw_parse_other_advance(CWParserState *state, CWEventData *event, int flags)
{
  while (flags && state->sym == '/') {
    cw_parse_flag(state);

    if (!strcmp(state->token, "DP")) {
      event->dp_flag = 1;
    }
    else if (!strcmp(state->token, "BINT") || !strcmp(state->token, "INT") ||
             !strcmp(state->token, "AP") || !strcmp(state->token, "MREV") ||
             !strcmp(state->token, "UREV") || !strcmp(state->token, "NDP") ||
             !strcmp(state->token, "OBS")) {
      /* no action required on these flags */
    }
    else if (!strcmp(state->token, "TP")) {
      event->tp_flag = 1;
    }
    else if (!strcmp(state->token, "TH") || !strcmp(state->token, "TH1") ||
             !strcmp(state->token, "TH2") || !strcmp(state->token, "TH3") ||
             !strcmp(state->token, "THH")) {
      /* throw notation on the primary event; no action required */
    }
    else if (state->token[0] == 'R') {
      /* accept "relay" notation flags silently */
    }
    else {
      return cw_parse_invalid(state);
    }
  }
  return 1;
}

/*
 * cw_parse_passed_ball: process a passed ball event
 *
 * at entry: state->sym should be character after 'PB' token
 * at exit:  state->sym points to first character after 'PB' token
 *
 * Notes:
 * - The only meaningful flag for PB is /DP
 */
static int cw_parse_passed_ball(CWParserState *state, CWEventData *event, int flags)
{
  event->pb_flag = 1;

  while (flags && state->sym == '/') {
    cw_parse_flag(state);

    if (!strcmp(state->token, "DP")) {
      event->dp_flag = 1;
    }
  }

  return 1;
}

/*
 * cw_parse_pickoff_stolen_base: process a pickoff-stolen base event
 *
 * at entry: state->sym should be character after 'POSB' token
 * at exit:  state->sym points to '.' or end of string, as appropriate
 */
static int cw_parse_pickoff_stolen_base(CWParserState *state, CWEventData *event, int flags)
{
  return cw_parse_stolen_base(state, event, flags);
}

/*
 * cw_parse_pickoff_caught_stealing: process a pickoff-caught stealing event
 *
 * at entry: state->sym should be character after 'POCS' token
 * at exit:  state->sym points to '.' or end of string, as appropriate
 */
static int cw_parse_pickoff_caught_stealing(CWParserState *state, CWEventData *event, int flags)
{
  if (state->sym < '2' || state->sym > '4') {
    return cw_parse_invalid(state);
  }
  event->po_flag[state->sym - '1'] = 1;
  return cw_parse_caught_stealing(state, event, flags);
}

static int cw_parse_pickoff(CWParserState *state, CWEventData *event, int flags)
{
  int runner, safe;

  if (state->sym >= '1' && state->sym <= '3') {
    runner = state->sym - '0';
  }
  else {
    return cw_parse_invalid(state);
  }
  event->po_flag[runner] = 1;

  if (cw_parse_nextsym(state) != '(') {
    return cw_parse_invalid(state);
  }
  cw_parse_nextsym(state);
  if (isfielder(state->sym)) {
    safe = cw_parse_fielding_credit(state, event, ' ');
    cw_parse_set_play(state, event, runner, state->token);
    if (cw_parse_credit_flags(state) && safe) {
      cw_event_set_last_error_type(event, 'T');
    }
  }
  else if (state->sym == 'E') {
    cw_parse_fielding_credit(state, event, ' ');
    cw_parse_set_play(state, event, runner, state->token);

    if (cw_parse_credit_flags(state)) {
      cw_event_set_last_error_type(event, 'T');
    }
    /* By convention, the assumption is that errors on pitcher or
     * catcher are throwing errors; others are assumed to be muffs,
     * if not explicitly marked otherwise.  A flag other than a throw
     * flag (such as /OBS) does not mark it otherwise. */
    else if (event->num_errors > 0 &&
             (event->errors[event->num_errors - 1] == 1 ||
              event->errors[event->num_errors - 1] == 2) &&
             event->error_types[event->num_errors - 1] == 'F') {
      cw_event_set_last_error_type(event, 'T');
    }
    else {
      cw_event_set_last_error_type(event, 'D');
    }
  }
  else {
    return cw_parse_invalid(state);
  }

  if (state->sym == ')') {
    cw_parse_nextsym(state);
  }
  else {
    return cw_parse_invalid(state);
  }

  if (flags && state->sym == '/') {
    /* Most likely flag is /DP */
    cw_parse_flags(state, event);
  }

  return 1;
}

/*
 * cw_parse_base_hit: process a base hit event ('S', 'D', 'T', 'H', 'HR')
 *
 * at entry: state->sym should be character after hit token
 * at exit:  state->sym points to '.' or end of string, as appropriate
 *
 * Notes:
 */
static int cw_parse_base_hit(CWParserState *state, CWEventData *event, int flags)
{
  if (isfielder(state->sym) || state->sym == '0') {
    cw_parse_hit_fielder(state, event);
  }

  if (flags && state->sym == '/') {
    cw_parse_flags(state, event);
  }

  return 1;
}

static int cw_parse_ground_rule_double(CWParserState *state, CWEventData *event, int flags)
{
  while (state->sym >= '1' && state->sym <= '9') {
    /* Some newer event files have fielders after the DGR, which seems
     * like it ought not be possible -- but oh well!
     * bevent does not give a 'fielded by' credit for this case.
     */
    cw_parse_nextsym(state);
  }

  if (flags && state->sym == '/') {
    cw_parse_flags(state, event);
  }

  return 1;
}

static int cw_parse_strikeout(CWParserState *state, CWEventData *event, int flags)
{
  if (state->sym >= '1' && state->sym <= '9') {
    int safe = cw_parse_fielding_credit(state, event, ' ');
    event->advance[0] = (safe) ? 1 : 0;
    event->muff_flag[0] = (safe) ? 1 : 0;
    cw_parse_set_play(state, event, 0, state->token);
  }
  else {
    /* just a bare strikeout */
    cw_parse_set_play(state, event, 0, "2");
    cw_parse_add_putout(state, event, 2);
    cw_parse_add_touch(state, event, 2);
  }

  if (state->sym == '+') {
    cw_parse_nextsym(state);
    cw_parse_primary_event(state);

    if (!strcmp(state->token, "WP")) {
      event->wp_flag = 1;
    }
    else if (!strcmp(state->token, "PB")) {
      event->pb_flag = 1;
    }
    else if (!strcmp(state->token, "PO")) {
      cw_parse_pickoff(state, event, 0);
    }
    else if (!strcmp(state->token, "POCS")) {
      cw_parse_pickoff_caught_stealing(state, event, 0);
    }
    else if (!strcmp(state->token, "POSB")) {
      cw_parse_pickoff_stolen_base(state, event, 0);
    }
    else if (!strcmp(state->token, "SB")) {
      cw_parse_stolen_base(state, event, 0);
    }
    else if (!strcmp(state->token, "CS")) {
      cw_parse_caught_stealing(state, event, 0);
    }
    else if (!strcmp(state->token, "DI")) {
      cw_parse_indifference(state, event, 0);
    }
    else if (!strcmp(state->token, "OA") || !strcmp(state->token, "OBA")) {
      /* we don't need to do anything special for K+OA */
    }
    else if (!strcmp(state->token, "E")) {
      if (state->sym < '1' || state->sym > '9') {
        return cw_parse_invalid(state);
      }
      cw_parse_add_error(state, event, state->sym - '0', 'F');
      cw_parse_nextsym(state);
    }
    else {
      return cw_parse_invalid(state);
    }
  }

  while (flags && state->sym == '/') {
    cw_parse_flag(state);

    if ((!strcmp(state->token, "TH") || !strcmp(state->token, "TH1") ||
         !strcmp(state->token, "TH2") || !strcmp(state->token, "TH3") ||
         !strcmp(state->token, "THH")) &&
        event->num_errors > 0) {
      event->error_types[0] = 'T';
    }
    else if (!strcmp(state->token, "DP")) {
      event->dp_flag = 1;
    }
    else if (!strcmp(state->token, "TP")) {
      event->tp_flag = 1;
    }
    else if (!strcmp(state->token, "B") || !strcmp(state->token, "BF") ||
             !strcmp(state->token, "BG") || !strcmp(state->token, "BP")) {
      event->bunt_flag = 1;
    }
    else if (!strcmp(state->token, "F")) {
      /* Until 2013 (and Chadwick 0.6.2 and later), BEVENT incorrectly
	 treated this as a bunt fly.  This was grammatically correct,
	 but not what this flag meant in this special case.  So, we
	 no longer give a fly ball batted_ball_type in this instance. */
    }
    else if (!strcmp(state->token, "FL")) {
      event->foul_flag = 1;
    }
    else if (!strcmp(state->token, "L")) {
      /* Until 2013 (and Chadwick 0.6.2 and later), BEVENT incorrectly
	 treated this as a line drive.  This was grammatically correct,
	 but a bit odd.  Now, we accept the flag but take no action. */
    }
    else {
      /* Do nothing.  In theory, there shouldn't be any other flags other
       * than the list above.  In practice, there are in the Retrosheet
       * files; some are just inconsistencies in scoring, others are just
       * plain weird.  Rather than enumerate them, best practice
       * at the moment simply seems to be to accept them silently.
       */
    }
  }

  return 1;
}

static int cw_parse_walk(CWParserState *state, CWEventData *event, int flags)
{
  event->advance[0] = 1;

  if (state->sym == '+') {
    cw_parse_nextsym(state);
    cw_parse_primary_event(state);

    if (!strcmp(state->token, "WP")) {
      event->wp_flag = 1;
    }
    else if (!strcmp(state->token, "PB")) {
      event->pb_flag = 1;
    }
    else if (!strcmp(state->token, "PO")) {
      if (!cw_parse_pickoff(state, event, 0)) {
        return 0;
      }
    }
    else if (!strcmp(state->token, "POSB")) {
      if (!cw_parse_pickoff_stolen_base(state, event, 0)) {
        return 0;
      }
    }
    else if (!strcmp(state->token, "POCS")) {
      if (!cw_parse_pickoff_caught_stealing(state, event, 0)) {
        return 0;
      }
    }
    else if (!strcmp(state->token, "SB")) {
      if (!cw_parse_stolen_base(state, event, 0)) {
        return 0;
      }
    }
    else if (!strcmp(state->token, "CS")) {
      if (!cw_parse_caught_stealing(state, event, 0)) {
        return 0;
      }
    }
    else if (!strcmp(state->token, "DI")) {
      if (!cw_parse_indifference(state, event, 0)) {
        return 0;
      }
    }
    else if (!strcmp(state->token, "OA")) {
      /* we don't need to do anything special for W+OA */
    }
    else if (!strcmp(state->token, "E")) {
      if (state->sym < '1' || state->sym > '9') {
        return cw_parse_invalid(state);
      }
      cw_parse_add_error(state, event, state->sym - '0', 'F');
      cw_parse_nextsym(state);
    }
  }

  while (flags && state->sym == '/') {
    cw_parse_flag(state);

    if ((!strcmp(state->token, "TH") || !strcmp(state->token, "TH1") ||
         !strcmp(state->token, "TH2") || !strcmp(state->token, "TH3") ||
         !strcmp(state->token, "THH")) &&
        event->num_errors > 0) {
      event->error_types[0] = 'T';
    }
    else if (!strcmp(state->token, "DP")) {
      event->dp_flag = 1;
    }
    else {
      /* Accept other flags on walks as well */
    }
  }

  return 1;
}

/*
 * cw_parse_wild_pitch: process a wild pitch event
 *
 * at entry: state->sym should be character after 'WP' token
 * at exit:  state->sym points to first character after 'WP' token
 *
 * Notes:
 * - The only meaningful flag for WP is /DP (yes, there has been a
 *   wild pitch that resulted in a double play!)
 */
static int cw_parse_wild_pitch(CWParserState *state, CWEventData *event, int flags)
{
  event->wp_flag = 1;

  while (flags && state->sym == '/') {
    cw_parse_flag(state);

    if (!strcmp(state->token, "DP")) {
      event->dp_flag = 1;
    }
  }

  return 1;
}

static int cw_parse_runner_advance(CWParserState *state, CWEventData *event)
{
  int baseFrom = 0, baseTo = 0, safe = 0;

  if ((state->sym < '1' || state->sym > '3') && state->sym != 'B') {
    return cw_parse_invalid(state);
  }
  baseFrom = (state->sym == 'B') ? 0 : (state->sym - '0');

  cw_parse_nextsym(state);
  if (state->sym != '-' && state->sym != 'X') {
    return cw_parse_invalid(state);
  }
  safe = (state->sym == '-') ? 1 : 0;

  cw_parse_nextsym(state);
  if ((state->sym < '1' || state->sym > '3') && state->sym != 'H') {
    return cw_parse_invalid(state);
  }
  baseTo = (state->sym == 'H') ? 4 : (state->sym - '0');

  if (safe) {
    /* This logic takes care of possibility of plays like
     * CSH(1E2)(UR).3-H, where advancement is already implied, and
     * marked as unearned */
    if (baseTo < 4 || event->advance[baseFrom] < 4) {
      event->advance[baseFrom] = baseTo;
    }
    if (baseTo == 4 && cw_event_is_batter(event) && !event->gdp_flag &&
        (event->event_type != CW_EVENT_ERROR || baseFrom == 3) &&
        event->event_type != CW_EVENT_STRIKEOUT && event->rbi_flag[baseFrom] != -1) {
      event->rbi_flag[baseFrom] = 1;
    }
  }
  else {
    event->advance[baseFrom] = 0;
    if (event->event_type == CW_EVENT_FIELDERSCHOICE) {
      event->fc_flag[baseFrom] = 1;
    }
  }

  cw_parse_nextsym(state);
  while (state->sym == '(') {
    cw_parse_nextsym(state);
    if (!cw_parse_advance_modifier(state, event, safe, baseFrom, baseTo)) {
      return 0;
    }
    /* A modifier can change an attempted out into a safe advance.  Carry
     * that result into a following modifier so an explicit later out is
     * not confused with the strikeout's implied catcher putout. */
    safe = (event->advance[baseFrom] != 0);
  }
  return 1;
}

static int cw_parse_advancement(CWParserState *state, CWEventData *event)
{
  do {
    cw_parse_nextsym(state);
    if (!cw_parse_runner_advance(state, event)) {
      return 0;
    }
  } while (state->sym == ';');

  return (state->sym == '\0');
}

/*
 * Cleanup and so forth
 */
void cw_parse_sanity_check(CWEventData *event)
{
  int base;

  /* An explicit trajectory (from a flag like /F, /BG, or a location
   * code like F8) always takes precedence over one merely inferred
   * from fielding credits or from flags such as /SF, /FO, /IF that
   * assume rather than state a trajectory. */
  if (event->batted_ball_type == ' ') {
    event->batted_ball_type = event->inferred_batted_ball_type;
  }

  if (event->event_type == CW_EVENT_SINGLE && event->advance[0] == 0 &&
      !strcmp(event->play[0], "")) {
    event->advance[0] = 1;
  }
  else if (event->event_type == CW_EVENT_DOUBLE && event->advance[0] == 0 &&
           !strcmp(event->play[0], "")) {
    event->advance[0] = 2;
  }
  if (event->event_type == CW_EVENT_TRIPLE && event->advance[0] == 0 &&
      !strcmp(event->play[0], "")) {
    event->advance[0] = 3;
  }
  if (event->event_type == CW_EVENT_HOMERUN && event->advance[0] == 0 &&
      !strcmp(event->play[0], "")) {
    event->advance[0] = 4;
    event->rbi_flag[0] = 1;
  }

  if (event->event_type == CW_EVENT_STRIKEOUT) {
    if (!strcmp(event->play[0], "2") && event->advance[0] > 0) {
      strcpy(event->play[0], "");
      cw_event_drop_first_putout(event);
    }
  }

  if (event->event_type == CW_EVENT_WALK) {
    event->rbi_flag[0] = 0;
    event->rbi_flag[1] = 0;
    event->rbi_flag[2] = 0;
  }

  if (event->event_type == CW_EVENT_FOULERROR) {
    event->foul_flag = 1;
    if (event->batted_ball_type == ' ') {
      if (event->errors[0] >= 7) {
        event->batted_ball_type = 'F';
      }
      else {
        event->batted_ball_type = 'P';
      }
    }
  }
  else if (!cw_event_is_batter(event)) {
    int i;
    for (i = 0; i < event->num_errors; i++) {
      if (event->error_types[i] == 'F') {
        event->error_types[i] = 'D';
      }
    }
  }

  for (base = 0; base <= 3; base++) {
    if (event->rbi_flag[base] == -1) {
      event->rbi_flag[base] = 0;
    }

    if (strcmp(event->play[base], "") != 0 && !strstr(event->play[base], "E")) {
      /* This patches up instances like BXH(832)(E8) */
      event->advance[base] = 0;
    }

    if (strstr(event->play[base], "99")) {
      /* If fielding credits on any play are listed as unknown, then
       * no fielding credits should be awarded.
       */
      int i;
      for (i = 0; i < event->num_putouts; event->putouts[i++] = 0)
        ;
      for (i = 0; i < event->num_assists; event->assists[i++] = 0)
        ;
      event->num_putouts = 0;
      event->num_assists = 0;
    }
  }

  /* The following implements rules for default batted ball types based
   * upon defensive fielding credit */
  if (event->event_type == CW_EVENT_GENERICOUT && strcmp(event->play[0], "99") != 0) {
    if (strlen(event->play[0]) == 1 && !event->dp_flag && !event->tp_flag && !event->bunt_flag &&
        event->batted_ball_type == ' ') {
      event->batted_ball_type = 'F';
    }
    else if (strlen(event->play[0]) >= 1 && event->batted_ball_type == ' ') {
      event->batted_ball_type = 'G';
    }
  }

  if (event->event_type == CW_EVENT_SINGLE && event->bunt_flag && event->batted_ball_type == ' ') {
    event->batted_ball_type = 'G';
  }

  if (event->sh_flag) {
    event->batted_ball_type = 'G';
  }
}

typedef struct {
  int event_code;
  char event_string[5];
  int (*parse_func)(CWParserState *, CWEventData *, int);
} cw_parse_table_entry;

int cw_parse_event(char *text, CWEventData *event)
{
  static cw_parse_table_entry primary_table[] = {
    {CW_EVENT_BALK, "BK", cw_parse_balk},
    {CW_EVENT_INTERFERENCE, "C", cw_parse_interference},
    {CW_EVENT_CAUGHTSTEALING, "CS", cw_parse_caught_stealing},
    {CW_EVENT_DOUBLE, "D", cw_parse_base_hit},
    {CW_EVENT_DOUBLE, "DGR", cw_parse_ground_rule_double},
    {CW_EVENT_INDIFFERENCE, "DI", cw_parse_indifference},
    {CW_EVENT_ERROR, "E", cw_parse_safe_on_error},
    {CW_EVENT_FIELDERSCHOICE, "FC", cw_parse_fielders_choice},
    {CW_EVENT_FOULERROR, "FLE", cw_parse_foul_error},
    {CW_EVENT_HOMERUN, "H", cw_parse_base_hit},
    {CW_EVENT_HITBYPITCH, "HP", cw_parse_hit_by_pitch},
    {CW_EVENT_HOMERUN, "HR", cw_parse_base_hit},
    {CW_EVENT_INTENTIONALWALK, "I", cw_parse_walk},
    {CW_EVENT_INTENTIONALWALK, "IW", cw_parse_walk},
    {CW_EVENT_STRIKEOUT, "K", cw_parse_strikeout},
    {CW_EVENT_OTHERADVANCE, "OA", cw_parse_other_advance},
    {CW_EVENT_PASSEDBALL, "PB", cw_parse_passed_ball},
    {CW_EVENT_PICKOFF, "PO", cw_parse_pickoff},
    {CW_EVENT_PICKOFF, "POCS", cw_parse_pickoff_caught_stealing},
    {CW_EVENT_STOLENBASE, "POSB", cw_parse_pickoff_stolen_base},
    {CW_EVENT_SINGLE, "S", cw_parse_base_hit},
    {CW_EVENT_STOLENBASE, "SB", cw_parse_stolen_base},
    {CW_EVENT_TRIPLE, "T", cw_parse_base_hit},
    {CW_EVENT_WALK, "W", cw_parse_walk},
    {CW_EVENT_WILDPITCH, "WP", cw_parse_wild_pitch},
    {CW_EVENT_GENERICOUT, "", cw_parse_generic_out},
  };

  int i;
  CWParserState state;

  cw_parse_initialize(&state, text);
  cw_parse_event_initialize(event);
  cw_parse_primary_event(&state);

  if (state.token[0] == '\0') {
    event->event_type = CW_EVENT_GENERICOUT;
    if (!cw_parse_generic_out(&state, event, 1)) {
      cw_parse_cleanup(&state);
      return 0;
    }
  }
  else {
    for (i = 0; strcmp(primary_table[i].event_string, "") != 0; i++) {
      if (!strcmp(primary_table[i].event_string, state.token)) {
        event->event_type = primary_table[i].event_code;
        if (!(*primary_table[i].parse_func)(&state, event, 1)) {
          cw_parse_cleanup(&state);
          return 0;
        }
        break;
      }
    }

    if (!strcmp(primary_table[i].event_string, "")) {
      cw_parse_cleanup(&state);
      return 0;
    }
  }

  if (state.sym == '.') {
    if (!cw_parse_advancement(&state, event)) {
      cw_parse_cleanup(&state);
      return 0;
    }
  }

  if (state.sym == '+' || state.sym == '-' || state.sym == '#') {
    cw_parse_nextsym(&state);
  }

  if (state.sym != '\0' || state.overflow || state.invalid) {
    cw_parse_invalid(&state);
    cw_parse_cleanup(&state);
    return 0;
  }

  cw_parse_sanity_check(event);
  cw_parse_cleanup(&state);
  return 1;
}
