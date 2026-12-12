// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>


/// The sample data of the UiShowcase Data, Text and Windows pages. Everything here is made up.
///
/// The Data and Text pages show an invented import of a week of weather-station readings: datasets are read in steps
/// (fetch, index, parse, chart, merge) by local and remote workers, and two of the files fail their checks. The table,
/// the tree and the log are all derived from these tables, so they agree. The Windows page shows a made-up notes app,
/// whose notes are at the end.
namespace ShowcaseSampleData
{
  inline constexpr plUiStringView kStateFilters[] = {"All states", "Running", "Pending", "Done", "Cached", "Failed", "Skipped"};

  /// One row of the step list in the state it has while the import runs (at 01:48). A negative time means none yet.
  struct ActionRow
  {
    const char* m_szModule; ///< the dataset
    const char* m_szKind;   ///< the step
    const char* m_szFile;   ///< relative to the dataset folder readings\<dataset>\, with forward slashes
    const char* m_szState;
    float m_fSeconds;
    const char* m_szAgent;
  };

  inline constexpr ActionRow kActions[40] = {
    {"Stations", "Fetch", "stations.json", "Done", 0.42f, "local"},
    {"Stations", "Index", "stations.index", "Done", 3.81f, "local"},
    {"Stations", "Parse", "batch_1.csv", "Cached", 0.02f, "cache"},
    {"Stations", "Parse", "batch_2.csv", "Cached", 0.02f, "cache"},
    {"Stations", "Parse", "north/harbour.csv", "Done", 2.14f, "worker-01"},
    {"Stations", "Parse", "north/lighthouse.csv", "Done", 1.76f, "worker-02"},
    {"Stations", "Merge", "stations.db", "Done", 4.92f, "local"},
    {"Rainfall", "Index", "rainfall.index", "Done", 4.10f, "local"},
    {"Rainfall", "Parse", "batch_1.csv", "Cached", 0.03f, "cache"},
    {"Rainfall", "Parse", "batch_2.csv", "Done", 6.31f, "worker-01"},
    {"Rainfall", "Parse", "south/estuary.csv", "Done", 3.02f, "worker-03"},
    {"Rainfall", "Parse", "south/water_meadow.csv", "Done", 2.87f, "worker-04"},
    {"Rainfall", "Merge", "rainfall.db", "Done", 5.40f, "local"},
    {"Temperature", "Index", "temperature.index", "Done", 5.22f, "local"},
    {"Temperature", "Parse", "batch_1.csv", "Cached", 0.03f, "cache"},
    {"Temperature", "Parse", "batch_2.csv", "Cached", 0.02f, "cache"},
    {"Temperature", "Parse", "west/cliffs.csv", "Done", 4.48f, "worker-02"},
    {"Temperature", "Parse", "east/saltmarsh.csv", "Failed", 2.91f, "worker-03"},
    {"Temperature", "Chart", "charts/daily_range.svg", "Done", 1.95f, "worker-05"},
    {"Temperature", "Chart", "charts/monthly_mean.svg", "Cached", 0.02f, "cache"},
    {"Temperature", "Merge", "temperature.db", "Pending", -1.0f, "-"},
    {"Wind", "Index", "wind.index", "Done", 3.36f, "local"},
    {"Wind", "Parse", "north/headland.csv", "Done", 5.07f, "worker-01"},
    {"Wind", "Parse", "north/pier.csv", "Running", 3.2f, "worker-04"},
    {"Wind", "Parse", "east/dunes.csv", "Failed", 1.64f, "worker-02"},
    {"Wind", "Merge", "wind.db", "Pending", -1.0f, "-"},
    {"Tides", "Parse", "batch_1.csv", "Cached", 0.02f, "cache"},
    {"Tides", "Parse", "harbour/gauge.csv", "Done", 2.25f, "worker-05"},
    {"Tides", "Merge", "tides.db", "Done", 2.08f, "local"},
    {"Pollen", "Index", "pollen.index", "Done", 4.67f, "local"},
    {"Pollen", "Parse", "batch_1.csv", "Running", 7.9f, "worker-03"},
    {"Pollen", "Parse", "meadows/grass.csv", "Cached", 0.03f, "cache"},
    {"Pollen", "Merge", "pollen.db", "Pending", -1.0f, "-"},
    {"Sunshine", "Parse", "batch_1.csv", "Running", 5.4f, "worker-01"},
    {"Sunshine", "Parse", "hills/ridge.csv", "Cached", 0.02f, "cache"},
    {"Sunshine", "Merge", "sunshine.db", "Pending", -1.0f, "-"},
    {"Humidity", "Parse", "batch_1.csv", "Running", 1.1f, "local"},
    {"Humidity", "Parse", "coast/bay.csv", "Pending", -1.0f, "-"},
    {"Humidity", "Merge", "humidity.db", "Pending", -1.0f, "-"},
    {"Reports", "Chart", "weekly_summary.svg", "Pending", -1.0f, "-"},
  };

  /// The import's output without colour. ColorizeLogLine() in ShowcaseModel.h adds the ANSI escapes.
  inline constexpr const char* kLog[60] = {
    "Skylark Import 1.4.0  Coastal Weather | week 46 | full check",
    "Catalog: readings\\catalog.toml",
    "Workers: 5 remote workers with 48 slots, 16 local jobs",
    "Checker: schema 3.2 with station limits",
    "Step graph: 412 steps, 372 up to date, 40 scheduled",
    "------ Import started: Coastal Weather, week 46 ------",
    "[ 1/40] Fetch    Stations  stations.json  0.42 s",
    "[ 2/40] Index    Stations  stations.index  3.81 s",
    "[ 3/40] Parse    Stations  batch_1.csv  cache hit",
    "[ 4/40] Parse    Stations  batch_2.csv  cache hit",
    "[ 5/40] Parse    Stations  north\\harbour.csv  @worker-01  2.14 s",
    "[ 6/40] Parse    Stations  north\\lighthouse.csv  @worker-02  1.76 s",
    "readings\\stations\\north\\lighthouse.csv(212,27): warning W4267: 'pressure': value rounded to a whole hPa",
    "[ 7/40] Merge    Stations  stations.db  4.92 s",
    "   Wrote readings\\stations.db, 1204 rows",
    "[ 8/40] Index    Rainfall  rainfall.index  4.10 s",
    "[ 9/40] Parse    Rainfall  batch_1.csv  cache hit",
    "[10/40] Parse    Rainfall  batch_2.csv  @worker-01  6.31 s",
    "[11/40] Parse    Rainfall  south\\estuary.csv  @worker-03  3.02 s",
    "[12/40] Parse    Rainfall  south\\water_meadow.csv  @worker-04  2.87 s",
    "[13/40] Merge    Rainfall  rainfall.db  5.40 s",
    "   Wrote readings\\rainfall.db, 2816 rows",
    "[14/40] Index    Temperature  temperature.index  5.22 s",
    "[15/40] Parse    Temperature  batch_1.csv  cache hit",
    "[16/40] Parse    Temperature  batch_2.csv  cache hit",
    "[17/40] Parse    Temperature  west\\cliffs.csv  @worker-02  4.48 s",
    "readings\\temperature\\west\\cliffs.csv(533,18): warning W4244: 'air_temp': reading arrived 6 hours late, kept with a flag",
    "[18/40] Chart    Temperature  charts\\daily_range.svg  @worker-05  1.95 s",
    "[19/40] Chart    Temperature  charts\\monthly_mean.svg  cache hit",
    "[20/40] Parse    Temperature  east\\saltmarsh.csv  @worker-03  FAILED  2.91 s",
    "readings\\temperature\\east\\saltmarsh.csv(148,31): error E2065: 'air_temp': 'n/a' is not a number",
    "[21/40] Index    Wind  wind.index  3.36 s",
    "[22/40] Parse    Wind  north\\headland.csv  @worker-01  5.07 s",
    "[23/40] Parse    Tides  batch_1.csv  cache hit",
    "[24/40] Parse    Wind  east\\dunes.csv  @worker-02  FAILED  1.64 s",
    "readings\\wind\\east\\dunes.csv(96,44): error E2664: 'gust (km/h)': 412 is above the station's limit (180)",
    "readings\\wind\\limits.toml(41,8): note: see the limits of station 'dunes'",
    "[25/40] Parse    Tides  harbour\\gauge.csv  @worker-05  2.25 s",
    "readings\\tides\\harbour\\gauge.csv(77,52): warning W4100: 'comment': the column is empty in every row",
    "[26/40] Merge    Tides  tides.db  2.08 s",
    "   Wrote readings\\tides.db, 672 rows",
    "[27/40] Index    Pollen  pollen.index  4.67 s",
    "[28/40] Parse    Pollen  meadows\\grass.csv  cache hit",
    "[29/40] Parse    Sunshine  hills\\ridge.csv  cache hit",
    "[30/40] Parse    Humidity  batch_1.csv  4.40 s",
    "[31/40] Parse    Wind  north\\pier.csv  @worker-04  3.90 s",
    "[32/40] Parse    Sunshine  batch_1.csv  @worker-01  7.20 s",
    "[33/40] Parse    Pollen  batch_1.csv  @worker-03  9.60 s",
    "Skipped  Temperature  temperature.db  (1 input failed)",
    "Skipped  Wind  wind.db  (1 input failed)",
    "Skipped  5 more steps that depend on failed outputs",
    "",
    "------ Import failed: Coastal Weather ------",
    "Failed steps:",
    "   Temperature  east\\saltmarsh.csv(148): error E2065",
    "   Wind  east\\dunes.csv(96): error E2664",
    "22 run, 9 cache hits, 7 skipped, 372 up to date",
    "2 error(s), 3 warning(s)",
    "Remote: 14 steps on 5 workers. Local: 8 steps.",
    "Elapsed 02:07.4",
  };

  /// A node of the Data page's column tree, listed depth first.
  struct TreeRow
  {
    std::uint32_t m_uiDepth;
    const char* m_szName;
    const char* m_szType;
    const char* m_szSize;
    bool m_bOpen;
  };

  inline constexpr TreeRow kTree[15] = {
    {0, "Coastal Weather", "Catalog", "9 datasets", true},
    {1, "Stations", "Dataset", "214 files", true},
    {2, "north", "Folder", "9 files", true},
    {3, "harbour.csv", "Readings", "18.4 KB", false},
    {3, "lighthouse.csv", "Readings", "6.1 KB", false},
    {2, "south", "Folder", "18 files", false},
    {1, "Temperature", "Dataset", "388 files", true},
    {2, "east", "Folder", "22 files", true},
    {3, "saltmarsh.csv", "Readings", "31.7 KB", false},
    {3, "limits.toml", "Settings", "4.8 KB", false},
    {2, "west", "Folder", "41 files", false},
    {1, "Wind", "Dataset", "96 files", false},
    {1, "Tides", "Dataset", "58 files", false},
    {1, "Pollen", "Dataset", "132 files", false},
    {1, "Sunshine", "Dataset", "87 files", false},
  };

  /// The Data page's filtered list: a name and the group the segmented filter uses.
  struct ListRow
  {
    const char* m_szName;
    const char* m_szTag;
  };

  inline constexpr plUiStringView kListGroups[] = {"All", "Weather", "Coast", "Reports"};
  inline constexpr ListRow kList[18] = {
    {"Rainfall", "Weather"},
    {"Temperature", "Weather"},
    {"Wind", "Weather"},
    {"Humidity", "Weather"},
    {"Sunshine", "Weather"},
    {"Pressure", "Weather"},
    {"Cloud cover", "Weather"},
    {"Tides", "Coast"},
    {"Wave height", "Coast"},
    {"Sea temperature", "Coast"},
    {"Salinity", "Coast"},
    {"Shoreline", "Coast"},
    {"Daily summary", "Reports"},
    {"Weekly digest", "Reports"},
    {"Monthly charts", "Reports"},
    {"Station health", "Reports"},
    {"Storm warnings", "Reports"},
    {"Yearly archive", "Reports"},
  };

  /// The Text page's text edit content: the limits file of the Temperature dataset.
  inline constexpr const char* kDatasetSettings =
    "# limits.toml of the Temperature dataset\n"
    "[dataset]\n"
    "name = \"Temperature\"\n"
    "source = \"readings/temperature\"\n"
    "schedule = \"daily at 06:00\"\n"
    "\n"
    "[limits]\n"
    "air_temp_min = -30.0\n"
    "air_temp_max = 45.0\n"
    "max_late_hours = 6\n"
    "flag_late_readings = true\n"
    "\n"
    "[charts]\n"
    "outputs = [\"daily_range\", \"monthly_mean\"]\n";

  /// One card on a note's board.
  struct NoteCard
  {
    const char* m_szTitle;
    const char* m_szText;
  };

  /// A note of the Windows page's notes app: a board of five cards around the note's own card. Cards 0 to 2 hang off
  /// the note, card 3 off card 0 and card 4 off card 2.
  struct Note
  {
    const char* m_szTitle;
    const char* m_szEdited; ///< when it was last edited, as the note list shows it
    NoteCard m_Cards[5];
  };

  /// The notebooks a note can be in.
  inline constexpr plUiStringView kNotebooks[] = {"Personal", "Work", "Shared"};

  /// The notes, in list and tab order. The first is the Inbox, which stays open and cannot be deleted.
  inline constexpr Note kNotes[6] = {
    {"Inbox", "Today",
      {
        {"Call the plumber", "The kitchen tap drips again. Mornings before ten are best."},
        {"Gift for Sam", "Something for the new flat. A plant, or the print from the market."},
        {"Library books", "Two are due back on the 21st. Renew the atlas if it is not finished."},
        {"Tap washer", "Take the old one to the shop to match the size."},
        {"Renew online", "The card number is on the back of the library card."},
      }},
    {"Weekend trip", "Today",
      {
        {"Getting there", "The 08:12 train gets in before lunch. Seats are booked in coach 4, and the return leaves on Sunday at 17:40."},
        {"Where to stay", "Two nights at the guest house by the harbour. Check-in is from three; ask for a room that faces the water."},
        {"Things to see", "The Saturday market, the lighthouse walk and the old town. Keep Sunday morning free in case it rains."},
        {"Tickets", "Save the tickets offline before leaving. The rail card needs renewing by Friday."},
        {"Dinner", "Book the fish restaurant for Saturday at seven, a table for four."},
      }},
    {"Reading list", "Yesterday",
      {
        {"Reading now", "Halfway through the history of maps. Two chapters a night finishes it by the end of the month."},
        {"Up next", "The short story collection from the library, due back on the 21st."},
        {"Recommended", "Three titles from the book club. Ask who has a copy to lend before buying one."},
        {"Notes so far", "The chapter on coastlines is the best one. Copy out the passage about tide tables."},
        {"To buy", "The gardening handbook, second hand if there is one."},
      }},
    {"Garden plan", "Tuesday",
      {
        {"Raised beds", "Two beds along the south fence, each 1.2 m by 2.4 m."},
        {"Seeds to sow", "Beans and salad leaves now, squash once the frost has passed."},
        {"Jobs this month", "Mend the water butt, turn the compost and cut back the hedge."},
        {"Timber", "Six untreated boards and eight corner posts."},
        {"Tools to borrow", "The long-handled lopper and the ladder from next door."},
      }},
    {"Recipes to try", "Monday",
      {
        {"Weeknights", "The lentil soup and the one-pan rice. Both keep for two days."},
        {"Baking", "A seeded loaf. Start the dough the evening before."},
        {"For guests", "Roast vegetables with the herb sauce, then a lemon tart."},
        {"Shopping", "Red lentils, stock, an onion and a tin of tomatoes."},
        {"Make ahead", "The tart case can be baked the day before."},
      }},
    {"Birthday ideas", "12 May",
      {
        {"The day", "Saturday the 14th. A picnic if it is dry, the cafe if it is not."},
        {"Guests", "Eight so far, and two still to reply."},
        {"Cake", "Chocolate and orange, enough for twelve."},
        {"If it rains", "The cafe holds its back room until Thursday."},
        {"Candles", "Twelve, and a box of matches."},
      }},
  };
} // namespace ShowcaseSampleData
