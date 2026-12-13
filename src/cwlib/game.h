/*
 * This file is part of Chadwick
 * Copyright (c) 2002-2026, Dr T L Turocy (ted.turocy@gmail.com)
 *                          Chadwick Baseball Bureau (http://www.chadwick-bureau.com)
 *
 * FILE: src/cwlib/game.h
 * Declaration of game storage structures, and interface to manipulation
 * functions.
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

#ifndef CW_GAME_H
#define CW_GAME_H

/*
 * Structures and functions for manipulating games
 */

/*
 * CWInfo represents an 'info' record in a game; these are
 * (label, data) pairs of strings.
 */
typedef struct cw_info_struct {
  char *label, *data;
  struct cw_info_struct *prev, *next;
} CWInfo;

/*
 * A CWAppearance represents an appearance by a player in a game.
 * This represents both 'start,' and 'sub,' records in the file
 */
typedef struct cw_appearance_struct {
  char *player_id, *name;
  int team, slot, pos;
  struct cw_appearance_struct *prev, *next;
} CWAppearance;

/*
 * CWComment represents a comment in the game file.
 * Comments are attached to the event preceding them
 */

typedef struct cw_comment_struct {
  char *text;
  struct {
    char *person_id, *person_role, *umpire_id, *reason;
  } ejection;
  struct {
    char *inning, *position, *person_id;
  } umpchange;
  struct cw_comment_struct *prev, *next;
} CWComment;

typedef struct cw_event_struct {
  int inning, batting_team;
  char *batter, *count, *pitches, *event_text;
  /* These are used for badj and padj; if spaces, use roster file */
  char batter_hand, pitcher_hand, *pitcher_hand_id;
  /* These are used for ladj; ladj_slot = 0 means no adjustment */
  int ladj_align, ladj_slot;
  /* These are used for radj */
  int auto_base;
  char *auto_runner_id;
  /* These are used for presadj */
  char *presadj[4];
  CWAppearance *first_sub, *last_sub;
  CWComment *first_comment, *last_comment;
  struct cw_event_struct *prev, *next;
} CWEvent;

/*
 * CWData stores the data presented in a 'data,' or 'stat,' record in files.
 * This is kept flexible to allow for future expansion.
 */
typedef struct cw_data_struct {
  int num_data;
  char **data;
  struct cw_data_struct *prev, *next;
} CWData;

typedef struct cw_game_struct {
  char *game_id, *version;
  CWInfo *first_info, *last_info;
  CWAppearance *first_starter, *last_starter;
  CWEvent *first_event, *last_event;
  CWData *first_data, *last_data, *first_stat, *last_stat;
  CWData *first_line, *last_line;          /* linescores, for boxscore event files */
  CWData *first_evdata, *last_evdata;      /* event detail, for boxscore event files */
  CWComment *first_comment, *last_comment; /* for comments before first evt */
  char *failure;                           /* the first check the game failed, or NULL */
  int checked;                             /* nonzero once an iterator checks the game */
  struct cw_game_struct *prev, *next;
} CWGame;

/*
 * Allocates and initializes a new game with id 'game_id'.  Caller is
 * responsible for maintaining returned pointer
 */
CWGame *cw_game_create(char *game_id);

/*
 * Creates a game by reading from a file; returns a null pointer if
 * read is unsuccessful.  Generally used only by a CWScorebook.
 */
CWGame *cw_game_read(FILE *file);

/*
 * Writes 'game' to 'file'.
 */
void cw_game_write(CWGame *game, FILE *file);

/*
 * Cleans up internal memory allocation associated with 'game'.
 * Caller is responsible for free()ing the game itself
 */
void cw_game_cleanup(CWGame *game);

/*
 * Set the version number (for file format and game notation)
 */
void cw_game_set_version(CWGame *game, char *version);

/*
 * Add an info record to the game
 */
void cw_game_info_append(CWGame *game, char *label, char *data);

/*
 * Modify an info record
 */
void cw_game_info_set(CWGame *game, char *label, char *data);

/*
 * Scans the info records for 'label' and returns the associated data.
 * The pointer returned is internal to the CWGame structure, so it
 * should not be deleted, nor its contents changed.
 * The list is scanned from the tail first, to return the last seen
 * record in the case of multiple records.
 */
char *cw_game_info_lookup(CWGame *game, char *label);

/*
 * What an info accessor below found for a field:
 * CW_INFO_ABSENT  -- there is no record for the field, or its value is empty;
 * CW_INFO_UNKNOWN -- the value says the field is unknown ("unknown", or -1
 *                    for a number);
 * CW_INFO_INVALID -- the value is not valid for the field (the accessor
 *                    prints a warning);
 * CW_INFO_VALID   -- the value is valid.
 */
typedef enum cw_info_status_enum {
  CW_INFO_ABSENT,
  CW_INFO_UNKNOWN,
  CW_INFO_INVALID,
  CW_INFO_VALID
} CWInfoStatus;

/*
 * The value of an info field.  'text' is the value as written in the file
 * when the status is CW_INFO_VALID or CW_INFO_UNKNOWN, and NULL otherwise;
 * it is internal to the CWGame structure.  'value' is meaningful only when
 * the status is CW_INFO_VALID: the number, for a numeric field; the code,
 * for a field with a fixed set of values (1 for the first value listed
 * with the accessor, and so on); the start time as hours times 100 plus
 * minutes, as written (on a 12-hour clock when the time says AM or PM);
 * and 0 for the site.
 */
typedef struct cw_info_value_struct {
  CWInfoStatus status;
  char *text;
  int value;
} CWInfoValue;

/*
 * Accessors for the info fields.  Each looks up its field with
 * cw_game_info_lookup and checks the value; an invalid value gives a
 * warning each time it is read.
 */

/*
 * info,number: the game's number within the day, 0 for a single game and
 * 1, 2 and so on for the games of a doubleheader or tripleheader.  A game
 * with no info,number, or an unknown or invalid one, is a single game:
 * cw_game_read warns of it and sets the number to 0.
 */
int cw_game_info_number(CWGame *game);

/* info,site: a site code of five upper-case letters and digits */
CWInfoValue cw_game_info_site(CWGame *game);
/* info,starttime: H:MM or HH:MM, optionally followed by AM or PM in either case */
CWInfoValue cw_game_info_start_time(CWGame *game);
/* info,daynight: day (1), night (2) */
CWInfoValue cw_game_info_day_night(CWGame *game);
/* info,temp: degrees Fahrenheit, a whole number */
CWInfoValue cw_game_info_temperature(CWGame *game);
/* info,winddir: tolf (1), tocf (2), torf (3), ltor (4), fromlf (5),
 * fromcf (6), fromrf (7), rtol (8) */
CWInfoValue cw_game_info_wind_direction(CWGame *game);
/* info,windspeed: miles per hour, a whole number */
CWInfoValue cw_game_info_wind_speed(CWGame *game);
/* info,fieldcond: soaked (1), wet (2), damp (3), dry (4) */
CWInfoValue cw_game_info_field_condition(CWGame *game);
/* info,precip: none (1), drizzle (2), showers (3), rain (4), snow (5) */
CWInfoValue cw_game_info_precipitation(CWGame *game);
/* info,sky: sunny (1), cloudy (2), overcast (3), night (4), dome (5) */
CWInfoValue cw_game_info_sky(CWGame *game);
/* info,timeofgame: minutes, a whole number */
CWInfoValue cw_game_info_time_of_game(CWGame *game);
/* info,attendance: a whole number */
CWInfoValue cw_game_info_attendance(CWGame *game);

/*
 * Add a starter record to the game
 */
void cw_game_starter_append(CWGame *game, char *player_id, char *name, int team, int slot,
                            int pos);

/*
 * Find the starter record for the 'slot' in the batting order for 'team'
 */
CWAppearance *cw_game_starter_find(CWGame *game, int team, int slot);

/*
 * Find the starter record for the player at position 'pos'
 */
CWAppearance *cw_game_starter_find_by_position(CWGame *game, int team, int pos);

/*
 * Add an event record to the game
 */
void cw_game_event_append(CWGame *game, int inning, int batting_team, char *batter, char *count,
                          char *pitches, char *event_text);

/*
 * Truncate the game before an event
 */
void cw_game_truncate(CWGame *game, CWEvent *event);

/*
 * Add a substitute record to the game
 */
void cw_game_substitute_append(CWGame *game, char *playerID, char *name, int team, int slot,
                               int pos);

/*
 * Add a data record to the game
 */
void cw_game_data_append(CWGame *game, int num_data, char **data);

/*
 * Set pitcher's earned run data record
 */
void cw_game_data_set_er(CWGame *game, char *playerID, int er);

/*
 * Add a stat record to the game
 */
void cw_game_stat_append(CWGame *game, int num_data, char **data);

/*
 * Add a event detail record to the game
 */
void cw_game_evdata_append(CWGame *game, int num_data, char **data);

/*
 * Add a comment to the game
 */
void cw_game_comment_append(CWGame *game, char *comment);

/*
 * Replace all instances of player ID 'key_old' with 'key_new' in the game.
 */
void cw_game_replace_player(CWGame *game, char *key_old, char *key_new);

/*
 * Print a warning about 'game', formatted as for printf().
 */
__attribute__((format(printf, 2, 3))) void cw_game_warn(CWGame *game, const char *format, ...);

/*
 * As cw_atoi(), for 's' in a 'record' record of 'game', with a warning.
 */
int cw_game_atoi(CWGame *game, char *s, const char *record);

/*
 * Safely extract an integer value from a CWData object of 'game'.  Returns -1
 * (interpreted as a null value) if the requested index is invalid
 */
int cw_data_get_item_int(CWGame *game, CWData *data, int index);

/*
 * As cw_data_get_item_int(), for a count that may be marked as incomplete
 * with an 'i' suffix; sets *incomplete to whether it is (see cw_atoi_incomplete).
 */
int cw_data_get_item_count(CWGame *game, CWData *data, int index, int *incomplete);

/*
 * Record that 'game' failed a check, for the reason formatted as for
 * printf().  Only the first failure recorded is kept.
 */
__attribute__((format(printf, 2, 3))) void cw_game_fail(CWGame *game, const char *format, ...);

/*
 * Returns nonzero if 'app', a starter or substitute whose position may be at
 * most 'max_pos', has a valid team, slot and position.
 */
int cw_game_appearance_valid(CWAppearance *app, int max_pos);

/*
 * Examine game for internal (in)consistency, warning about each problem.
 * Returns zero if a problem found.
 */
int cw_game_lint(CWGame *game);

/*
 * Add a comment to the event
 */
void cw_event_comment_append(CWEvent *event, char *comment);

/*
 * Pitch outcome classification functions:
 * Returns 1 if pitch belongs to the category and 0 otherwise.
 */
int cw_pitch_thrown(char c);
int cw_pitch_ball_thrown(char c);
int cw_pitch_ball_called(char c);
int cw_pitch_ball_intentional(char c);
int cw_pitch_ball_pitchout(char c);
int cw_pitch_ball_hit_batter(char c);
int cw_pitch_ball_other(char c);
int cw_pitch_strike_thrown(char c);
int cw_pitch_strike_called(char c);
int cw_pitch_strike_swinging(char c);
int cw_pitch_strike_foul(char c);
int cw_pitch_strike_inplay(char c);
int cw_pitch_strike_other(char c);

/*
 * Count the number of pitches in a pitch string matching the criterion.
 * The criterion function should return 1 if a pitch matches the criterion and 0 otherwise.
 */
int cw_pitch_count_pitches(char *pitches, int (*criterion)(char));

/*
 * Some named constants to encode DiamondWare-specific conventions
 */
#define DWARE_TEAM_AWAY 0
#define DWARE_TEAM_HOME 1

#define DWARE_BASE_BATTER 0
#define DWARE_BASE_FIRST 1
#define DWARE_BASE_SECOND 2
#define DWARE_BASE_THIRD 3
#define DWARE_BASE_COUNT 4

#define DWARE_POS_P 1
#define DWARE_POS_C 2
#define DWARE_POS_MAX 9
#define DWARE_POS_DH 10
#define DWARE_POS_PH 11
#define DWARE_POS_PR 12

#endif /* CW_GAME_H */
