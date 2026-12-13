.. _cwtools.commandline:

Command-line options
=====================

All six Chadwick tools share a common set of command-line options
controlling their behavior. These are detailed in the following
table. Options which are not available for every tool are noted in
their descriptions; see the documentation for the individual tool for
its full set of options.

.. list-table:: Common command-line options and their effects
   :header-rows: 1
   :widths: 10,40

   * - Switch
     - Description
   * - ``-a``
     - Generate ASCII comma-delimited files (default). This option
       does not affect :program:`cwbox`.
   * - ``-d``
     - Print a list of the available fields and descriptions (for use
       with ``-f``). Not available for :program:`cwbox`.
   * - ``-D dir``
     - Directory in which to find team and roster files (``TEAMyyyy``
       and ``aaayyyy.ROS``), instead of the current directory.
   * - ``-e mmdd``
     - The latest date to process (inclusive)
   * - ``-f flist``
     - List of fields to output. The default list can be viewed with
       ``-h``; the list of available fields can be viewed with ``-d``.
       Not available for :program:`cwbox`.
   * - ``-ft``
     - Generate FORTRAN format files. This option does not affect
       :program:`cwbox`.
   * - ``-h``
     - Prints description and usage information for the tool.
   * - ``-i *gameid*``
     - Only process the game with ID ``gameid``
   * - ``-n``
     - If in ASCII mode (the default), the first row of the output is
       a comma-separated list of column headers. Not available for
       :program:`cwbox`.
   * - ``-Q``
     - Operate quietly; do not print progress messages.
   * - ``-s mmdd``
     - The earliest date to process (inclusive)
   * - ``-y``
     - Specifies the year to use (four digits)

Errors and warnings
-------------------

Problems in the input are reported on standard error, one line each.

A **warning** reports a problem in a game, and what was skipped or
assumed because of it; the game is written. For example::

   WARNING: In ANA202404050, invalid play string at event 3 (event "Q8", stort001 batting); game state from this play on may be incorrect.

An **error** omits the game from the output, and the tool goes on to the
next game. Only a game with no date, or an invalid one, is omitted::

   ERROR: In ANA202404050, no date; omitting this game.

Neither affects the exit status.
