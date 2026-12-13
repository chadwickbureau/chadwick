# [0.12.0] - 2026-12-13

## Added
- DiamondWare now allows caught stealing to be written as a modifier on a runner's advance, as in
  `W.1X3(CS3(15))` or `K+SB2/DP.1X3(CS3(265))`.
- Flags after the fielding credit in a pickoff, pickoff-caught stealing or caught stealing,
  as in `PO3(E5/OBS)` or `CS2(2E4/OBS)`, are accepted.
- A play marked both as a double play and as a triple play, as in `/GDP/TP`,
  is credited as a GDP to the batter but a TP to the defense.
- `cwbox -S` reports each player's fielding statistics by position. (#1)
- In a boxscore event file, a `bline` RBI or a `tline` team earned-run count marked as
  incomplete with an `i` suffix, as in `2i`, is read as the number and kept marked as incomplete.

## Changed
- All tools buffer each game's output and write the output only on completion of processing the game.
  This changes the order in which output and any warnings are emitted.
- Warnings are emitted as one line per warning, in a standardised format.
- Invalid boxscore files are translated on a best-effort basis with problematic records omitted (with
  warnings issues), rather than simply omitting the whole game.
- Parsing of play notation is generally more tolerant of unexpected flags.

## Fixed
- In `cwdaily`, stats of a pitcher who left the game and then re-entered the lineup appeared
  on each of his lineup stints, so summing his stats would lead to double-counting his pitching
  for the game.
- Player IDs of baserunners, and of the pitcher and catcher charged with them, were held in
  fixed buffers characters, so a longer ID was truncated.
- Made boxscore event file validation more strict (#3)
- Interpret position sequences in boxscore event files ordinally; missing or duplicated sequences
  are reported as warnings.
- In a boxscore event file, a `phline` or `prline` record that came before the player's `dline`
  records lost the player's `ph` or `pr` entry in his list of positions.
- In a boxscore event file, `dline`, `phline` and `prline` records were matched to a player
  without regard to their team, incorrectly crediting a player who appeared for both teams.
- `cwbox -X` wrote the `pb` attribute of a fielding entry according to an unrelated entry in the
  player's list of positions; it is now written for the catcher's fielding entry.
- Unified handling of determining which pitches belong to the current event after a non-batter
  event: all pitches after the last ".", or all pitches in the event if no "." is present.
- A game with no `info,number`, or an invalid one, is assumed to be a single game on the day.
- Unify validation of `info,*` fields into single function calls, with defined fallbacks in case of
  absence or invalid values.
- An integer value out of range made every later integer value in the run read as invalid.
- An integer value with anything besides the number in it, such as `3"` or `1 `, was read as the
  number without a warning; it now gives a warning.
- The modern rule on awarding a game pitched (or game finished) - the pitcher must throw a pitch
  or some other game action must occur - is now implemented consistently.
- A game started at a position is credited to the players in the field on defense when the first
  action takes place.
- Standardise on definition of inherited runners and inherited runners scored as used by StatsAPI.

# [0.11.0] - 2026-09-10

## Behaviour changes
- The command-line option for "quiet mode" is now `-Q` instead of `-q`, as the latter is
  used by `BEVENT`/`BGAME` for interactive selection of games to process.
- Add command line switches `-dsf`/`-dsp`/`-dnf`/`-dnp` to `cwgame` to match `BGAME`.
  `cwgame` continues to differ from `BGAME` in using "YYYYMMDD" as the default format, while
  BGAME still uses YYMMDD.
- In `cwevent`, runner advancement types 6 and 7 (for automatic runners) have been
  removed.  Instead, new flags for whether a runner is the result of an autoamtic runner
  placement are now provided.
- In `cwgame`, field 84 has been added to report the value of `info,oscorer`, and
  field 85 has been added to report the value of the new `info,gametype` field.
  To match current `BGAME` behaviour, game type is not reported by default.
  Any game that does not have an `info,gametype` record is assumed to be "regular".
- Pitch types A (automatic strike) and V (automatic ball) are no longer
  counted towards pitches/strikes.
- In `cwevent`, the extended fields `UNKNOWN_OUT_EXC_FL` and
  `UNKNOWN_PLAY_EXC_FL` are now quoted explicitly to be consistent with
  all other flag fields.
- In `cwgame`, warnings on empty values for attendance and timeofgame has been
  removed.  These are now output as 0 (instead of -1) to restore `BGAME`
  compatibility.
- In `cwgame`, "unknown" in now an accepted value for `info,temp` and `info,windspeed`.
  "unknown" values are output as 0 for `BGAME` compatibility.
- In `cwevent`, the implementation of the batter/runner "fate" extended fields was
  entirely incorrect.  This has been corrected.  (#45)
- In handling rosters, treat blank or null values for batting or throwing side
  as if they were explicit question marks.
- In `cwgame`, output nulls for computed team totals from boxscore files whenever any
  player's totals are null.
- Parsing of C/ now accepts additional flags, to account for the fact this is used for
  runners reading first on obstruction and also for shift/positioning violations.
- Support for archaic flag /SAC (as a synonym for /SH) has been removed.
- The `cwevent` extended fields indicating force outs also treat as a force any out reported
  in the primary portion of the event string if marked as a double play with /DP.
  This handles cases where a /GDP is not awarded due to interferences.  (#13)
- With boxscore event files, pinch-hitting and pinch-running are correctly added to the list
  of a player's positions. (#7)
- The extended `cwevent` fields reporting runner position correct report pinch-runners as
  position 12 instead of position 0.  (#11)
- Added command-line switch `-D` to allow referring to TEAM and roster files in a directory
  different from the current one.  (#51)
- Support for the use of "?" as a "missing fielder" placeholder has been removed; this has been
  deprecated by Retrosheet for a very long time.  Play strings are normalised to strip out (and
  therefore simply ignore) the presence of any stray "?" characters, to accommodate a handful of
  cases still in the Retrosheet corpus.
- Corrected handling of unknown-fielding-credit ("99") primary outs; these default to a null
  batted ball type (previously these were being emitted as ground balls)
- On unknown fielding credit plays, do not award touches to the right fielder (only used in
  sequencing the rendering of double/triple plays in boxscores)

# [0.10.0] - 2023-01-02

## New features
- Provides support for the `presadj` record type introduced by
  Retrosheet in the December 2022 release.  This record reassigns
  responsibility for a runner to a specified pitcher, in cases in
  which the pitcher charged with a runner scoring was different than
  the one who would be under the modern rule.

## Bug fixes
- When a player has multiple identities in the game due to the DH+pitcher rule,
  ensure his baserunning stats are credited to his identity in the
  batting order
- Corrects a regression in which pitchers were being charged with an earned
  run when an automatic runner scored.
- When an automatic runner was retired on a FC and the subsequent batter
  homered (or otherwise scored on the ball he hit into play), the
  batter would also be shown as an automatic runner.  This has been
  corrected.


# [0.9.5] - 2022-05-04

## Bug fixes
- The use of runner code 7 for an automatic tiebreaker runner who scored,
  which was introduced in 0.8.1, was never implemented correctly, and so
  no advancement or fate records were emitted with this code.
  This corrects the typo which led to this problem, and the output
  is now correct.


# [0.9.4] - 2022-04-21

## Bug fixes
- Patch behaviour of function to identify a player's lineup slot, to
  preference the identity in the batting order of a pitcher who is
  DHing for himself.


# [0.9.3] - 2022-04-08

## Behaviour changes
- The new DH rule for the 2022 season allows a starting pitcher to DH for
  himself.  Per the text of the rule, such a player has two identities in the
  lineup, one in his role as the DH in the batting order, and another as the
  pitcher in batting order slot zero (in DiamondWare terminology).
  DiamondWare files follow this convention by listing the player with two
  start records.  This version separates the statistical tabulation for the
  two identities, with batting (and non-pitcher fielding) statistics for
  such a player appearing in his record in the batting order, and his
  pitching (and pitcher fielding) statistics appearing in his slot-zero entry.


# [0.9.2] - 2022-01-10

## New features
- `cwevent` has been extended with a new field `COUNT_TX`, which reports
  the count string as it appears in the event file.  Null values for
  balls or strikes in the count are reported as zero in `BALLS_CT` and
  `STRIKES_CT` for compatibility with `BEVENT`.  This field allows for
  the diagnosis of missing count data (which is represented by a "?"
  in the count string.


# [0.9.1] - 2021-10-20

## Bug fixes
- Corrects a regression in which automatic runners for the extra-inning
  tiebreaker were not being included in LOB calcuations.
- Corrects the help message for `cwcomment` to list the default fields
  (these are now 0-9 as of the additions made for 0.9.0)


# [0.9.0] - 2021-01-04

## New features
- With the 2020 release, Retrosheet has introduced two new metadata
  fields representing the scheduled number of innings and the
  tiebreaker rule in effect (if any).  These currently appear only in
  the 2020 event files.  These are now extracted by two new extended
  fields in `cwgame`.
- `cwcomment` has been extended with new fields which record the
  contents of ejection and umpire change record, which in Retrosheet
  files are embedded in the comments.

## Behaviour changes
- Previously, `cwcomment` catenated all comments in a sequence into
  one record.  To support the addition of ejection and umpire change
  record extraction, this behaviour has changed.  Ejection and umpire
  change comments are not catenated to previous/subsequent comments.
  However, a series of comments which do not contain these special
  record type is still catenated as before.

## Bug fixes
- Fixed crash which would occur if running `cwcomment` on a boxscore
  file.


# [0.8.1] - 2020-07-17

## Behaviour changes
- The record type `radj` is now a synonym for the `cw:itb` extension
  for placing automatic runners on base in the tiebreaker.
- A new runner advancement code 7 has been introduced.  This marks
  the case in which an automatic runner placed on base via an radj
  record scores.  This run is always unearned.
  In the event an automatic runner is put out due to batter action,
  the subsequent runner becomes considered the automatic runner,
  just as with the rules for tracking pitcher responsibility for
  baserunners.

## Bug fixes
- Day of week was not being correctly reported by `cwgame` for games
  taking place prior to 1900; in some cases this could lead to
  core dumps due to accessing memory improperly.  This has been fixed
  and the new algorithm is valid for any Gregorian calendar date.
- `cwgame` was not reporting runs, hits, errors, LOB, or number of
  innings for games in the boxscore file format; these were all
  being reported as zero.  This has been fixed.

## Deprecations and removals
- The `cw:itb` record type is now considered deprecated in favour of
  `radj`.  Support for `cw:itb` will be removed at some point in future.


# [0.8.0] - 2020-06-09

## Behaviour changes
- cwevent now reports FLD_CD = 0 on generic outs coded as "99"
  (unknown fielding credits).  This is to match a change to the
  behaviour of BEVENT release in summer 2020.
- Fielding credits on any play containing "99" are now suppressed,
  including such constructions as `CS2(299)`.

## Bug fixes
- badj records are used to compute the batting hand of responsible
  batters who are removed with two strikes and then charged with the
  a strikeout in the plate appearance.
- padj records were not being respected when computing the batting
  hand of switch-hitters.
- Fixed bug in `cwbox` in which having more than 6 pitchers who were
  removed without retiring a batter in an inning would lead to a
  crash.
- Made `cwbox -X` and `cwbox -S` robust to the absence of the team
  file or a roster file by implementing sensible defaults.

## Enhancements
- Implemented `-n` switch for `cwcomment` to print column headers.

## Deprecations and removals
- Support for the `KE` (strikeout + error) primary event type was
  removed.  This was a very old Retrosheet code that has been
  deprecated long ago and has not appeared in any released files
  for years.
