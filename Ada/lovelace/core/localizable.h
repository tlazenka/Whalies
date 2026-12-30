/*
 * The texts of Ada Lovelace teaches SQL, in English.
 *
 * hub sync writes this file from Localizable.xcstrings, at the top of the repository. A text is changed there. POTSLOP/STRINGS.md says how.
 *
 * Each is its number and the text, so a compiler can see whether a call has what the text needs. One that depends on a number has a form
 * for one, and one for any other number. -1 is the number of a name that is the same in every language.
 */
#ifndef ADA_LOCALIZABLE_H
#define ADA_LOCALIZABLE_H

enum {
    AT_ADVICE_A_TEXT,
    AT_ADVICE_AGAIN,
    AT_ADVICE_AMBIGUOUS,
    AT_ADVICE_ARGUMENTS,
    AT_ADVICE_BEFORE_IT,
    AT_ADVICE_BEGINS_WITH,
    AT_ADVICE_BRACKET_OPEN,
    AT_ADVICE_DID_YOU_MEAN,
    AT_ADVICE_DID_YOU_MEAN_A_FUNCTION,
    AT_ADVICE_EXTRA_COMMA,
    AT_ADVICE_GROUPS,
    AT_ADVICE_HAVING,
    AT_ADVICE_INCOMPLETE,
    AT_ADVICE_JSON_PATH,
    AT_ADVICE_MATCH_HYPHEN,
    AT_ADVICE_MATCH_INCOMPLETE,
    AT_ADVICE_MATCH_NEEDS_A_TEXT,
    AT_ADVICE_MATCH_ONLY_WITH_INDEX,
    AT_ADVICE_MATCH_QUOTE_OPEN,
    AT_ADVICE_MATCH_SIGN,
    AT_ADVICE_MATCH_STAR,
    AT_ADVICE_MATCH_UNREADABLE,
    AT_ADVICE_MISSING_COMMA,
    AT_ADVICE_NEEDS_A_MATCH,
    AT_ADVICE_NEEDS_A_VALUE,
    AT_ADVICE_NEEDS_JSON,
    AT_ADVICE_NO_TABLES,
    AT_ADVICE_NOT_JSON,
    AT_ADVICE_ONLY_ONCE,
    AT_ADVICE_QUOTE_OPEN,
    AT_ADVICE_SAME_COLUMNS,
    AT_ADVICE_SECOND_STATEMENT,
    AT_ADVICE_SINGLE_QUOTES,
    AT_ADVICE_STAR_NEEDS_FROM,
    AT_ADVICE_TABLES,
    AT_ADVICE_TOO_LONG,
    AT_ADVICE_UNREADABLE,
    AT_ADVICE_WITHOUT_QUOTES,
    AT_ANSWER_COLUMN_IS,
    AT_ANSWER_COLUMNS,
    AT_ANSWER_CORRECT,
    AT_ANSWER_INTERFACE_CHANGED,
    AT_ANSWER_LINE_IS,
    AT_ANSWER_NO_COLUMNS,
    AT_ANSWER_NO_ROW,
    AT_ANSWER_ONLY_AFTER,
    AT_ANSWER_ONLY_READS,
    AT_ANSWER_ORDER,
    AT_ANSWER_OTHER_CHANGE,
    AT_ANSWER_OTHER_DATA,
    AT_ANSWER_RESTORED,
    AT_ANSWER_RETURNING,
    AT_ANSWER_ROWS_CHANGED,
    AT_ANSWER_ROWS_NOW,
    AT_ANSWER_STOPS,
    AT_ANSWER_STORED,
    AT_ANSWER_TABLE_CHANGED,
    AT_ANSWER_TEXT_IS,
    AT_ANSWER_TOO_FEW,
    AT_ANSWER_TOO_MANY,
    AT_ANSWER_WRONG_COLUMN,
    AT_ANSWER_WRONG_ORDER,
    AT_ANSWER_WRONG_ROWS,
    AT_ANSWER_WRONG_VALUE,
    AT_ANSWER_WRONG_VALUES,
    AT_BUILDER_ACCENT,
    AT_BUILDER_ALL_GAMES,
    AT_BUILDER_BACKDROP,
    AT_BUILDER_CHANGED_SINCE,
    AT_BUILDER_CHARTS,
    AT_BUILDER_EVENTS,
    AT_BUILDER_EXAMPLE,
    AT_BUILDER_FIELD,
    AT_BUILDER_FOOT,
    AT_BUILDER_IN_ALL_GAMES,
    AT_BUILDER_IN_THE_DOCUMENT,
    AT_BUILDER_IN_THE_EVENT,
    AT_BUILDER_INK,
    AT_BUILDER_IS_CHART,
    AT_BUILDER_IS_EVENT,
    AT_BUILDER_IS_LOOK,
    AT_BUILDER_IS_SCREEN,
    AT_BUILDER_LABELS,
    AT_BUILDER_LINES,
    AT_BUILDER_LOOK,
    AT_BUILDER_NEW_TITLE,
    AT_BUILDER_NO_COLOUR,
    AT_BUILDER_NO_DOCUMENTS,
    AT_BUILDER_NO_ROWS,
    AT_BUILDER_NUMBER,
    AT_BUILDER_ONLY_READS,
    AT_BUILDER_PAPER,
    AT_BUILDER_PATTERN,
    AT_BUILDER_TEXT,
    AT_BUILDER_WITHOUT_EVENTS,
    AT_BUILDER_WITHOUT_STATISTICS,
    AT_BUILDER_YES_OR_NO,
    AT_COMMAND_ADD_READER,
    AT_COMMAND_ADD_TO_SCRUBAPPED,
    AT_COMMAND_BOOKS,
    AT_COMMAND_CANCEL,
    AT_COMMAND_CLEAR,
    AT_COMMAND_CLOSE,
    AT_COMMAND_CONTENTS,
    AT_COMMAND_COPY,
    AT_COMMAND_DISCARD,
    AT_COMMAND_DONE,
    AT_COMMAND_EDIT,
    AT_COMMAND_EVENTS,
    AT_COMMAND_FILTER,
    AT_COMMAND_HELP,
    AT_COMMAND_HINT,
    AT_COMMAND_KEEP_BOTH,
    AT_COMMAND_LEAVE,
    AT_COMMAND_LEAVE_FIRST,
    AT_COMMAND_LIST,
    AT_COMMAND_NEW_TABLE,
    AT_COMMAND_NEXT,
    AT_COMMAND_NEXT_HINT,
    AT_COMMAND_NEXT_SHEET,
    AT_COMMAND_NO,
    AT_COMMAND_OPEN,
    AT_COMMAND_OTHER,
    AT_COMMAND_PIECE,
    AT_COMMAND_PLAY,
    AT_COMMAND_PREVIOUS,
    AT_COMMAND_REDO,
    AT_COMMAND_REMOVE,
    AT_COMMAND_REMOVE_READER,
    AT_COMMAND_RESTORE,
    AT_COMMAND_RESTORE_ALL,
    AT_COMMAND_RUN,
    AT_COMMAND_SAVE,
    AT_COMMAND_SEARCH,
    AT_COMMAND_STOP,
    AT_COMMAND_STREAM,
    AT_COMMAND_SUMMARY,
    AT_COMMAND_UNDO,
    AT_COMMAND_USE_MINE,
    AT_COMMAND_USE_THEIRS,
    AT_COMMAND_YES,
    AT_DESK_ADA,
    AT_EVENT_GONE,
    AT_EVENT_MANY,
    AT_EVENT_WHICH,
    AT_EXAMPLE_AND,
    AT_EXAMPLE_NEAR,
    AT_EXAMPLE_NOT,
    AT_EXAMPLE_PHRASE,
    AT_EXAMPLE_STAR,
    AT_EXAMPLE_WORD,
    AT_FIELD_LINE,
    AT_FIELD_SELECT,
    AT_FIELD_STATEMENT,
    AT_FIELD_WORDS,
    AT_FILTER_BAR,
    AT_FILTER_CHORD,
    AT_FILTER_LOUDNESS,
    AT_FILTER_MELODY,
    AT_FILTER_NOTE,
    AT_FILTER_SESSION,
    AT_FILTER_STEP,
    AT_FILTER_STREAM,
    AT_FILTER_VOICE,
    AT_HELP_ANY_CLEAR,
    AT_HELP_ANY_CLOSE,
    AT_HELP_ANY_CLOSE_THE_EXPLORER,
    AT_HELP_ANY_EDIT,
    AT_HELP_ANY_LEAVE_THE_ROOM,
    AT_HELP_ANY_NEW_LINE,
    AT_HELP_ANY_NEXT_WINDOW,
    AT_HELP_ANY_POSTGRES,
    AT_HELP_ANY_STOP,
    AT_HELP_ANY_TO_THE_VALUES,
    AT_HELP_ANY_WORDS,
    AT_HELP_CONTENTS_NAME,
    AT_HELP_DESKTOP_ARROWS_ENTER,
    AT_HELP_DESKTOP_CONTENTS,
    AT_HELP_DESKTOP_ESC,
    AT_HELP_DESKTOP_F1_AND_ON,
    AT_HELP_DESKTOP_IS,
    AT_HELP_DESKTOP_KEYBOARD_SIGN,
    AT_HELP_DESKTOP_LEAVE,
    AT_HELP_DESKTOP_MUSIC,
    AT_HELP_DESKTOP_NAME,
    AT_HELP_ENGINE_CLEAR,
    AT_HELP_ENGINE_CLOSE,
    AT_HELP_ENGINE_IS,
    AT_HELP_ENGINE_NAME,
    AT_HELP_ENGINE_PREVIOUS,
    AT_HELP_ENGINE_RUN,
    AT_HELP_EVENT_IS,
    AT_HELP_EVENT_NAME,
    AT_HELP_EVENT_TITLE,
    AT_HELP_EXAMPLES_IS,
    AT_HELP_EXAMPLES_NAME,
    AT_HELP_EXPLORER_ENTER,
    AT_HELP_EXPLORER_FILTER,
    AT_HELP_EXPLORER_IS,
    AT_HELP_EXPLORER_NAME,
    AT_HELP_EXPLORER_NEXT,
    AT_HELP_EXPLORER_PREVIOUS,
    AT_HELP_EXPLORER_SQL,
    AT_HELP_EXPLORER_STREAM,
    AT_HELP_EXPLORER_UP_DOWN,
    AT_HELP_FILTER_ARROWS_ENTER,
    AT_HELP_FILTER_CLOSE,
    AT_HELP_FILTER_IS,
    AT_HELP_FILTER_NAME,
    AT_HELP_GAME_BY_ONE_TICK,
    AT_HELP_GAME_CLOSE,
    AT_HELP_GAME_EVENTS,
    AT_HELP_GAME_IS,
    AT_HELP_GAME_LINE_OF_A_STREAM,
    AT_HELP_GAME_NAME,
    AT_HELP_GAME_OTHER,
    AT_HELP_GAME_PLAY,
    AT_HELP_GAME_TITLE,
    AT_HELP_GROUP_BUILDER,
    AT_HELP_GROUP_GENERAL,
    AT_HELP_GROUP_LOG,
    AT_HELP_GROUP_MUSIC,
    AT_HELP_GROUP_NOTES_AND_ENGINE,
    AT_HELP_GROUP_ROOM,
    AT_HELP_GROUP_SHELF,
    AT_HELP_HELP_ARROWS_ENTER,
    AT_HELP_HELP_CLOSE,
    AT_HELP_HELP_CONTENTS,
    AT_HELP_HELP_CTRL_QUESTION_MARK,
    AT_HELP_HELP_IS,
    AT_HELP_HELP_NAME,
    AT_HELP_HELP_PAGE_UP_PAGE_DOWN,
    AT_HELP_HELP_PREVIOUS,
    AT_HELP_KEYBOARD_CTRL,
    AT_HELP_KEYBOARD_CTRL_A_C_X_V,
    AT_HELP_KEYBOARD_CTRL_Z_CTRL_Y,
    AT_HELP_KEYBOARD_IS,
    AT_HELP_KEYBOARD_KEYBOARD_SIGN,
    AT_HELP_KEYBOARD_NAME,
    AT_HELP_KEYBOARD_SIGNS,
    AT_HELP_LINE_CANCEL,
    AT_HELP_LINE_IS,
    AT_HELP_LINE_KEEP_BOTH,
    AT_HELP_LINE_NAME,
    AT_HELP_LINE_SAVE,
    AT_HELP_LINE_USE_MINE,
    AT_HELP_LINE_USE_THEIRS,
    AT_HELP_MUSIC_A_VALUE,
    AT_HELP_MUSIC_BACKSPACE,
    AT_HELP_MUSIC_CLEAR,
    AT_HELP_MUSIC_HOME_END,
    AT_HELP_MUSIC_IS,
    AT_HELP_MUSIC_LEFT_RIGHT,
    AT_HELP_MUSIC_NAME,
    AT_HELP_MUSIC_PIECE,
    AT_HELP_MUSIC_PLAY,
    AT_HELP_MUSIC_SQL,
    AT_HELP_MUSIC_THE_KEYS,
    AT_HELP_MUSIC_UP_DOWN,
    AT_HELP_NOTE_CIRCLES,
    AT_HELP_NOTE_CLOSE,
    AT_HELP_NOTE_IS,
    AT_HELP_NOTE_NAME,
    AT_HELP_NOTES_ARROWS_ENTER,
    AT_HELP_NOTES_CLOSE,
    AT_HELP_NOTES_IS,
    AT_HELP_NOTES_NAME,
    AT_HELP_PAINTING_IS,
    AT_HELP_PAINTING_NAME,
    AT_HELP_PART_DELETE,
    AT_HELP_PART_ENTER,
    AT_HELP_PART_IS,
    AT_HELP_PART_LEFT_RIGHT,
    AT_HELP_PART_NAME,
    AT_HELP_PART_REMOVE,
    AT_HELP_PART_RESTORE,
    AT_HELP_PART_TITLE,
    AT_HELP_PART_UP_DOWN,
    AT_HELP_POSTGRES_CLOSE,
    AT_HELP_POSTGRES_COPY,
    AT_HELP_POSTGRES_IS,
    AT_HELP_QUOTATION_IS,
    AT_HELP_QUOTATION_NAME,
    AT_HELP_READERS_ADD,
    AT_HELP_READERS_IS,
    AT_HELP_READERS_NAME,
    AT_HELP_READERS_REMOVE,
    AT_HELP_RESULT_ADD_TO_SCRUBAPPED,
    AT_HELP_RESULT_IS,
    AT_HELP_RESULT_NAME,
    AT_HELP_RESULT_PAGE_UP_PAGE_DOWN,
    AT_HELP_ROW_IS,
    AT_HELP_ROW_NAME,
    AT_HELP_ROW_NEXT,
    AT_HELP_ROW_PREVIOUS,
    AT_HELP_SCENE_CLOSE,
    AT_HELP_SCENE_ENTER,
    AT_HELP_SCENE_FIELDS,
    AT_HELP_SCENE_IS,
    AT_HELP_SCENE_NAME,
    AT_HELP_SCENE_SQL,
    AT_HELP_SCENE_UP_DOWN,
    AT_HELP_SCENES_CLOSE,
    AT_HELP_SCENES_DELETE,
    AT_HELP_SCENES_IS,
    AT_HELP_SCENES_NAME,
    AT_HELP_SCENES_NEW_TABLE,
    AT_HELP_SCENES_RESTORE_ALL,
    AT_HELP_SCENES_UP_DOWN,
    AT_HELP_SCRUBAPPED_ARROWS,
    AT_HELP_SCRUBAPPED_CLOSE,
    AT_HELP_SCRUBAPPED_EDIT,
    AT_HELP_SCRUBAPPED_IS,
    AT_HELP_SCRUBAPPED_PAGE_UP_PAGE_DOWN,
    AT_HELP_SCRUBAPPED_SQL,
    AT_HELP_SHEET_IS,
    AT_HELP_SHEET_NAME,
    AT_HELP_SHEET_NEXT_SHEET,
    AT_HELP_SHEET_PAGE_UP_PAGE_DOWN,
    AT_HELP_SHEET_UP_DOWN,
    AT_HELP_SHELF_BOOKS,
    AT_HELP_SHELF_CLOSE,
    AT_HELP_SHELF_IS,
    AT_HELP_SHELF_NAME,
    AT_HELP_SHELF_PAGE_UP_PAGE_DOWN,
    AT_HELP_SHELF_SEARCH,
    AT_HELP_SHELF_SQL,
    AT_HELP_SHELF_UP_DOWN,
    AT_HELP_SQL_HINT,
    AT_HELP_SQL_IS,
    AT_HELP_SQL_NEXT,
    AT_HELP_SQL_NEXT_HINT,
    AT_HELP_SQL_RUN,
    AT_HELP_STREAM_FILTER,
    AT_HELP_STREAM_HOME_END,
    AT_HELP_STREAM_IS,
    AT_HELP_STREAM_LIST,
    AT_HELP_STREAM_NAME,
    AT_HELP_STREAM_OPEN,
    AT_HELP_STREAM_SQL,
    AT_HELP_STREAM_SUMMARY,
    AT_HELP_STREAM_UP_DOWN,
    AT_HELP_TABLES_IS,
    AT_HELP_TABLES_NAME,
    AT_HELP_TEXT_CLOSE,
    AT_HELP_TEXT_IS,
    AT_HELP_TEXT_NAME,
    AT_HELP_TEXT_NEXT,
    AT_HELP_TEXT_PREVIOUS,
    AT_HELP_THING_A_VALUE,
    AT_HELP_THING_CIRCLES,
    AT_HELP_THING_FIELDS,
    AT_HELP_THING_HANDLE,
    AT_HELP_THING_HEADER,
    AT_HELP_THING_KEYBOARD_SIGN,
    AT_HELP_THING_LINE_OF_A_STREAM,
    AT_HELP_THING_SCROLL_BAR,
    AT_HELP_THING_THE_KEYS,
    AT_HELP_THING_WORDS,
    AT_HELP_TUNE_IS,
    AT_HELP_TUNE_NAME,
    AT_HELP_TUNE_OPEN,
    AT_HELP_TUNE_PLAY,
    AT_HELP_UNDO_HANDLE,
    AT_HELP_UNDO_IS,
    AT_HELP_UNDO_NAME,
    AT_HELP_UNDO_REDO,
    AT_HELP_UNDO_TITLE,
    AT_HELP_UNDO_UNDO,
    AT_HELP_WINDOWS_CONTENTS,
    AT_HELP_WINDOWS_HEADER,
    AT_HELP_WINDOWS_IS,
    AT_HELP_WINDOWS_NAME,
    AT_HELP_WINDOWS_SCROLL_BAR,
    AT_ICON_ADA_SAYS,
    AT_ICON_BUILDER_SAYS,
    AT_ICON_CULLEN_ENGINE_SAYS,
    AT_ICON_CULLEN_NOTES_SAYS,
    AT_ICON_CULLEN_SAYS,
    AT_ICON_ENGINE_SAYS,
    AT_ICON_EXPLORER_SAYS,
    AT_ICON_MUSIC_SAYS,
    AT_ICON_NOTES_SAYS,
    AT_ICON_ROOM,
    AT_ICON_ROOM_SAYS,
    AT_ICON_SCRUBAPPED_SAYS,
    AT_ICON_SHELF,
    AT_ICON_SHELF_SAYS,
    AT_IN_CHORD_FIFTH,
    AT_IN_CHORD_FLAT_FIFTH,
    AT_IN_CHORD_FLAT_NINTH,
    AT_IN_CHORD_FOURTH,
    AT_IN_CHORD_MAJOR_SEVENTH,
    AT_IN_CHORD_MAJOR_THIRD,
    AT_IN_CHORD_MINOR_THIRD,
    AT_IN_CHORD_NINTH,
    AT_IN_CHORD_ROOT,
    AT_IN_CHORD_SEVENTH,
    AT_IN_CHORD_SHARP_FIFTH,
    AT_IN_CHORD_SIXTH,
    AT_INTERVAL_DOWN,
    AT_INTERVAL_FIFTH,
    AT_INTERVAL_FOURTH,
    AT_INTERVAL_MAJOR_SECOND,
    AT_INTERVAL_MAJOR_SEVENTH,
    AT_INTERVAL_MAJOR_SIXTH,
    AT_INTERVAL_MAJOR_THIRD,
    AT_INTERVAL_MINOR_SECOND,
    AT_INTERVAL_MINOR_SEVENTH,
    AT_INTERVAL_MINOR_SIXTH,
    AT_INTERVAL_MINOR_THIRD,
    AT_INTERVAL_OCTAVE,
    AT_INTERVAL_OCTAVE_AND,
    AT_INTERVAL_OCTAVES,
    AT_INTERVAL_OCTAVES_AND,
    AT_INTERVAL_SAME,
    AT_INTERVAL_TRITONE,
    AT_INTERVAL_UP,
    AT_KEY_ARROWS,
    AT_KEY_ARROWS_ENTER,
    AT_KEY_BACKSPACE,
    AT_KEY_CTRL,
    AT_KEY_CTRL_A_C_X_V,
    AT_KEY_CTRL_P,
    AT_KEY_CTRL_QUESTION_MARK,
    AT_KEY_CTRL_Y,
    AT_KEY_CTRL_Z,
    AT_KEY_CTRL_Z_CTRL_Y,
    AT_KEY_DELETE,
    AT_KEY_DOWN,
    AT_KEY_ENTER,
    AT_KEY_ESC,
    AT_KEY_F1_AND_ON,
    AT_KEY_HOME_END,
    AT_KEY_LEFT_RIGHT,
    AT_KEY_PAGE_UP_PAGE_DOWN,
    AT_KEY_RIGHT,
    AT_KEY_SHIFT_ENTER,
    AT_KEY_TAB,
    AT_KEY_UP,
    AT_KEY_UP_DOWN,
    AT_LIST_COMMA,
    AT_LIST_LAST,
    AT_LOG_EMPTY,
    AT_MUSIC_BAR,
    AT_MUSIC_KEY,
    AT_MUSIC_ROLL,
    AT_MUSIC_WHEN,
    AT_NAME_PRINTER,
    AT_NAME_YOU,
    AT_NOTE_BAR,
    AT_NOTE_CHORD,
    AT_NOTE_FIRST,
    AT_NOTE_IN_THE_CHORD,
    AT_NOTE_LASTS,
    AT_NOTE_LOUDNESS,
    AT_NOTE_NO_NAME,
    AT_NOTE_NO_OTHER,
    AT_NOTE_NOTE,
    AT_NOTE_OF_127,
    AT_NOTE_PITCH,
    AT_NOTE_PLACE,
    AT_NOTE_SECONDS,
    AT_NOTE_STEP,
    AT_NOTE_VOICE,
    AT_NOTE_WITH_IT,
    AT_POSTGRES_ACCENTS,
    AT_POSTGRES_ARROW,
    AT_POSTGRES_AT_ONCE_NOTHING,
    AT_POSTGRES_AT_ONCE_REPLACES,
    AT_POSTGRES_AT_ONCE_VERSION,
    AT_POSTGRES_CONDITION_AFTER,
    AT_POSTGRES_CONDITION_CONVERTED,
    AT_POSTGRES_CONDITION_COUNTED,
    AT_POSTGRES_DOUBLE_QUOTES,
    AT_POSTGRES_ENGLISH,
    AT_POSTGRES_ENTRY,
    AT_POSTGRES_EXPLAIN,
    AT_POSTGRES_FIRST,
    AT_POSTGRES_FIRST_WORD,
    AT_POSTGRES_FUNCTION,
    AT_POSTGRES_GLOB,
    AT_POSTGRES_HAS_NO,
    AT_POSTGRES_HIGHLIGHT,
    AT_POSTGRES_IIF,
    AT_POSTGRES_IN_THAT,
    AT_POSTGRES_IS,
    AT_POSTGRES_IS_NOT,
    AT_POSTGRES_KEYWORD,
    AT_POSTGRES_LIKE,
    AT_POSTGRES_LIMIT,
    AT_POSTGRES_MATCH,
    AT_POSTGRES_NEAR,
    AT_POSTGRES_NEEDS_NO_NAME,
    AT_POSTGRES_NO_NAMES,
    AT_POSTGRES_NOT_GROUPED,
    AT_POSTGRES_NOTHING_YET,
    AT_POSTGRES_NULL_FIRST,
    AT_POSTGRES_NULL_LAST,
    AT_POSTGRES_ONE_EQUALS,
    AT_POSTGRES_OR_IGNORE,
    AT_POSTGRES_PATH,
    AT_POSTGRES_QUOTED_NAME,
    AT_POSTGRES_RANK,
    AT_POSTGRES_ROWID,
    AT_POSTGRES_SAME,
    AT_POSTGRES_SAME_WEIGHT,
    AT_POSTGRES_SEARCH_IN_BRACKETS,
    AT_POSTGRES_SIGN_AND,
    AT_POSTGRES_SIGN_ANY,
    AT_POSTGRES_SIGN_NOT,
    AT_POSTGRES_SIGN_OR,
    AT_POSTGRES_SIGN_SIDE,
    AT_POSTGRES_SNIPPET,
    AT_POSTGRES_STAR_SHOWS_INDEX,
    AT_POSTGRES_STRING_AGG,
    AT_POSTGRES_T_OR_F,
    AT_POSTGRES_TITLE_WEIGHT,
    AT_POSTGRES_TO_NUMBER,
    AT_POSTGRES_WEIGHTS,
    AT_QUESTION_DISCARD,
    AT_QUESTION_LEAVE,
    AT_QUESTION_REMOVE,
    AT_QUESTION_RESTORE,
    AT_QUESTION_RESTORE_ALL,
    AT_QUESTION_STADIUM,
    AT_RESULT_DOCUMENTS_CHANGED,
    AT_RESULT_ERROR,
    AT_RESULT_MORE_ROWS,
    AT_RESULT_MORE_ROWS_HERE,
    AT_RESULT_NO_ROW_ADDED,
    AT_RESULT_NO_ROW_CHANGED,
    AT_RESULT_NO_ROW_DELETED,
    AT_RESULT_NO_ROWS,
    AT_RESULT_ROWS,
    AT_RESULT_ROWS_ADDED,
    AT_RESULT_ROWS_CHANGED,
    AT_RESULT_ROWS_DELETED,
    AT_RESULT_SELECT_A_ROW,
    AT_ROOM_ADD_A_READER,
    AT_ROOM_ALL_CORRECT,
    AT_ROOM_BEFORE,
    AT_ROOM_BUSY,
    AT_ROOM_CLOSED_BECAUSE,
    AT_ROOM_ENTER_SAVES,
    AT_ROOM_HAS_CHANGED,
    AT_ROOM_KEPT_BOTH,
    AT_ROOM_KEPT_THEIRS,
    AT_ROOM_KEPT_YOURS,
    AT_ROOM_LINE,
    AT_ROOM_LINE_HAS_CHANGED,
    AT_ROOM_NO_CHANGE,
    AT_ROOM_PROOF,
    AT_ROOM_PROOF_SHEET,
    AT_ROOM_SAME_TEXT,
    AT_ROOM_SAVED,
    AT_ROOM_THIS_IS_A_PROOF,
    AT_ROOM_THIS_IS_VERSION,
    AT_ROW_WHICH,
    AT_SAYS_ALL_CORRECT,
    AT_SAYS_ALL_VALUES,
    AT_SAYS_ANOTHER_PRINTING,
    AT_SAYS_BOOKS,
    AT_SAYS_CLOSE_TO_RETURN,
    AT_SAYS_CORRECT,
    AT_SAYS_DESKTOP,
    AT_SAYS_DRAG_A_HEADER,
    AT_SAYS_DRAG_A_TAB,
    AT_SAYS_DRAG_THE_FIELD,
    AT_SAYS_EDIT_THE_STATEMENT,
    AT_SAYS_ENTER_A_STATEMENT,
    AT_SAYS_ENTER_KEEPS,
    AT_SAYS_ENTER_OR_SELECT_A_TABLE,
    AT_SAYS_ENTER_WORDS,
    AT_SAYS_FILTERED,
    AT_SAYS_HAS_AN_ERROR,
    AT_SAYS_IS_AN_EXAMPLE,
    AT_SAYS_KEYS_IN_A_LIST,
    AT_SAYS_KEYS_IN_A_SCENE,
    AT_SAYS_KEYS_IN_THE_BUILDER,
    AT_SAYS_LINE_AND_VERSION,
    AT_SAYS_LINES_FOUND,
    AT_SAYS_LINES_LEFT,
    AT_SAYS_MELODY_BEGINS,
    AT_SAYS_MELODY_FOUND,
    AT_SAYS_MELODY_NOT_FOUND,
    AT_SAYS_NEXT,
    AT_SAYS_NO_LINES,
    AT_SAYS_NO_STATISTICS,
    AT_SAYS_NOT_CORRECT,
    AT_SAYS_NOT_SAVED,
    AT_SAYS_NOTES_FILTERED,
    AT_SAYS_PIECE,
    AT_SAYS_PIECE_WITH_AUTHOR,
    AT_SAYS_PRESS_IN_THE_GAME,
    AT_SAYS_QUESTIONS_ANSWERED,
    AT_SAYS_ROOM_CLOSED,
    AT_SAYS_SELECT_A_CHART,
    AT_SAYS_SELECT_A_FIELD,
    AT_SAYS_SELECT_A_PART,
    AT_SAYS_SELECT_A_ROW,
    AT_SAYS_SELECT_A_TOPIC,
    AT_SAYS_SELECT_A_VALUE,
    AT_SAYS_SELECT_CONTENTS,
    AT_SAYS_SELECT_WHAT,
    AT_SAYS_SESSION_AFTER,
    AT_SAYS_SESSION_DIVERGES,
    AT_SAYS_STEP,
    AT_SAYS_STREAM,
    AT_SAYS_STREAM_FILTERED,
    AT_SAYS_STREAM_LATEST,
    AT_SAYS_TEXTS_OF_A_BOOK,
    AT_SAYS_TWO_HAVE_CHANGED,
    AT_SESSION_WHICH,
    AT_SHELF_MORE_LINES,
    AT_SHELF_NO_WORD,
    AT_SHELF_NOTHING,
    AT_STREAM_NOW,
    AT_STREAM_OPEN_QUESTION,
    AT_STREAM_QUESTION,
    AT_STREAM_QUESTIONS_LEFT,
    AT_TABLE_ANALYTICS,
    AT_TABLE_FIELD,
    AT_TABLE_GAME,
    AT_TABLE_KIND,
    AT_TABLE_SESSION,
    AT_TABLE_STORY,
    AT_TABLE_UI,
    AT_VALUE_NO,
    AT_VALUE_YES,
    AT_WHICH_OF,
    AT_WINDOW_PREVIEW,
    AT_WINDOW_PROPERTIES_NAME,
    AT_WINDOW_STREAMS_NAME,
    TEXTS
};

#define TEXT_ADVICE_A_TEXT AT_ADVICE_A_TEXT, "If it is a text, it goes in single quotes: '%s'."
#define TEXT_ADVICE_AGAIN AT_ADVICE_AGAIN, "Try again."
#define TEXT_ADVICE_AMBIGUOUS AT_ADVICE_AMBIGUOUS, "More than one table has this column. The name of the table goes before it: analytics.%s."
#define TEXT_ADVICE_ARGUMENTS AT_ADVICE_ARGUMENTS, "Check what is between the brackets, and the commas there."
#define TEXT_ADVICE_BEFORE_IT AT_ADVICE_BEFORE_IT, "The statement can't be read from %1$s on. Before it, did you mean %2$s?"
#define TEXT_ADVICE_BEGINS_WITH AT_ADVICE_BEGINS_WITH, "A statement begins with a command, such as SELECT."
#define TEXT_ADVICE_BRACKET_OPEN AT_ADVICE_BRACKET_OPEN, "A bracket isn't closed."
#define TEXT_ADVICE_DID_YOU_MEAN AT_ADVICE_DID_YOU_MEAN, "Did you mean %s?"
#define TEXT_ADVICE_DID_YOU_MEAN_A_FUNCTION AT_ADVICE_DID_YOU_MEAN_A_FUNCTION, "Did you mean %s()?"
#define TEXT_ADVICE_EXTRA_COMMA AT_ADVICE_EXTRA_COMMA, "There is an extra comma before %s."
#define TEXT_ADVICE_GROUPS AT_ADVICE_GROUPS, "WHERE is applied to single rows, before they are grouped. HAVING, after GROUP BY, is applied to groups."
#define TEXT_ADVICE_HAVING AT_ADVICE_HAVING, "HAVING is applied to groups, so it needs GROUP BY."
#define TEXT_ADVICE_INCOMPLETE AT_ADVICE_INCOMPLETE, "The statement is incomplete: something has to follow %s."
#define TEXT_ADVICE_JSON_PATH AT_ADVICE_JSON_PATH, "A path begins with $ and has a dot before each name, as in '$.note'."
#define TEXT_ADVICE_MATCH_HYPHEN AT_ADVICE_MATCH_HYPHEN, "MATCH reads what is beside a hyphen or a colon as the name of a column. The whole word goes in double quotes, as in '\"heart-shaped\"'."
#define TEXT_ADVICE_MATCH_INCOMPLETE AT_ADVICE_MATCH_INCOMPLETE, "The text between the quotes of MATCH is incomplete."
#define TEXT_ADVICE_MATCH_NEEDS_A_TEXT AT_ADVICE_MATCH_NEEDS_A_TEXT, "MATCH needs a text, in single quotes: '%s'."
#define TEXT_ADVICE_MATCH_ONLY_WITH_INDEX AT_ADVICE_MATCH_ONLY_WITH_INDEX, "MATCH can only be used with an index, and this table isn't one. The name after FROM and after WHERE has to be the same index."
#define TEXT_ADVICE_MATCH_QUOTE_OPEN AT_ADVICE_MATCH_QUOTE_OPEN, "A double quote between the quotes of MATCH isn't closed."
#define TEXT_ADVICE_MATCH_SIGN AT_ADVICE_MATCH_SIGN, "MATCH can't read %s. Letters and digits are words, and other signs have a meaning. A word with such a sign goes in double quotes: '\"don''t\"'."
#define TEXT_ADVICE_MATCH_STAR AT_ADVICE_MATCH_STAR, "The star is written at the end of a word, as in 'art*'."
#define TEXT_ADVICE_MATCH_UNREADABLE AT_ADVICE_MATCH_UNREADABLE, "MATCH can't read the text between its quotes."
#define TEXT_ADVICE_MISSING_COMMA AT_ADVICE_MISSING_COMMA, "A comma may be missing before %s."
#define TEXT_ADVICE_NEEDS_A_MATCH AT_ADVICE_NEEDS_A_MATCH, "This function needs a MATCH in the same index."
#define TEXT_ADVICE_NEEDS_A_VALUE AT_ADVICE_NEEDS_A_VALUE, "This column needs a value in every row."
#define TEXT_ADVICE_NEEDS_JSON AT_ADVICE_NEEDS_JSON, "json_set, json_extract and json_each need JSON, as in the columns properties and document."
#define TEXT_ADVICE_NO_TABLES AT_ADVICE_NO_TABLES, "There is no table."
#define TEXT_ADVICE_NOT_JSON AT_ADVICE_NOT_JSON, "The document would not be valid JSON, so it was not changed."
#define TEXT_ADVICE_ONLY_ONCE AT_ADVICE_ONLY_ONCE, "This row is there already, and can be there only once. ON CONFLICT DO NOTHING leaves it as it is."
#define TEXT_ADVICE_QUOTE_OPEN AT_ADVICE_QUOTE_OPEN, "This quote isn't closed."
#define TEXT_ADVICE_SAME_COLUMNS AT_ADVICE_SAME_COLUMNS, "Both queries need the same number of columns."
#define TEXT_ADVICE_SECOND_STATEMENT AT_ADVICE_SECOND_STATEMENT, "A second one begins after the semicolon."
#define TEXT_ADVICE_SINGLE_QUOTES AT_ADVICE_SINGLE_QUOTES, "Double quotes are for names. A text goes in single ones: '%s'."
#define TEXT_ADVICE_STAR_NEEDS_FROM AT_ADVICE_STAR_NEEDS_FROM, "The star stands for the columns of a table. FROM says which: FROM analytics."
#define TEXT_ADVICE_TABLES AT_ADVICE_TABLES, "There is no table with this name. The tables are %s."
#define TEXT_ADVICE_TOO_LONG AT_ADVICE_TOO_LONG, "It goes through too many rows. Check for a JOIN without ON, or a recursion without an end."
#define TEXT_ADVICE_UNREADABLE AT_ADVICE_UNREADABLE, "The statement can't be read from %s on."
#define TEXT_ADVICE_WITHOUT_QUOTES AT_ADVICE_WITHOUT_QUOTES, "Without quotes it is the name of a column. A text goes in single quotes: '%s'."
#define TEXT_ANSWER_COLUMN_IS AT_ANSWER_COLUMN_IS, "In line %1$s the %2$s is %3$s now. It should be %4$s."
#define TEXT_ANSWER_COLUMNS AT_ANSWER_COLUMNS, "The result has %1$lld column, and the question asks for %2$lld.", "The result has %1$lld columns, and the question asks for %2$lld."
#define TEXT_ANSWER_CORRECT AT_ANSWER_CORRECT, "Correct."
#define TEXT_ANSWER_INTERFACE_CHANGED AT_ANSWER_INTERFACE_CHANGED, "The interface was changed. The question is still open."
#define TEXT_ANSWER_LINE_IS AT_ANSWER_LINE_IS, "Line %1$s is `%2$s` now. That is not what the question asks for."
#define TEXT_ANSWER_NO_COLUMNS AT_ANSWER_NO_COLUMNS, "The result has no columns, and the question asks for %lld."
#define TEXT_ANSWER_NO_ROW AT_ANSWER_NO_ROW, "No row matches, so nothing has changed. Check the condition after WHERE."
#define TEXT_ANSWER_ONLY_AFTER AT_ANSWER_ONLY_AFTER, "This is correct after the other reader's change. Without that change it isn't: %s"
#define TEXT_ANSWER_ONLY_READS AT_ANSWER_ONLY_READS, "This statement only reads. The question asks for a change, with %s."
#define TEXT_ANSWER_ORDER AT_ANSWER_ORDER, "The rows are correct, but not in the order that the question asks for."
#define TEXT_ANSWER_OTHER_CHANGE AT_ANSWER_OTHER_CHANGE, "Something was changed, but not what the question asks for."
#define TEXT_ANSWER_OTHER_DATA AT_ANSWER_OTHER_DATA, "The rows are correct here, but with other data they would not be. Select exactly what the question says."
#define TEXT_ANSWER_RESTORED AT_ANSWER_RESTORED, "The rows have been restored."
#define TEXT_ANSWER_RETURNING AT_ANSWER_RETURNING, "The change is correct. RETURNING is missing at the end."
#define TEXT_ANSWER_ROWS_CHANGED AT_ANSWER_ROWS_CHANGED, "%1$lld row was changed, and the question asks for %2$lld. WHERE says which.", "%1$lld rows were changed, and the question asks for %2$lld. WHERE says which."
#define TEXT_ANSWER_ROWS_NOW AT_ANSWER_ROWS_NOW, "There is %1$lld row now. There should be %2$lld.", "There are %1$lld rows now. There should be %2$lld."
#define TEXT_ANSWER_STOPS AT_ANSWER_STOPS, "The statement stops when it is run again: %s."
#define TEXT_ANSWER_STORED AT_ANSWER_STORED, "The answer that is stored for this question doesn't run: %s."
#define TEXT_ANSWER_TABLE_CHANGED AT_ANSWER_TABLE_CHANGED, "The table %s was changed. The question is still open."
#define TEXT_ANSWER_TEXT_IS AT_ANSWER_TEXT_IS, "The text is `%s` now. That is not what the question asks for."
#define TEXT_ANSWER_TOO_FEW AT_ANSWER_TOO_FEW, "%1$lld row is too few. There should be %2$lld.", "%1$lld rows are too few. There should be %2$lld."
#define TEXT_ANSWER_TOO_MANY AT_ANSWER_TOO_MANY, "%1$lld row is too many. There should be %2$lld.", "%1$lld rows are too many. There should be %2$lld."
#define TEXT_ANSWER_WRONG_COLUMN AT_ANSWER_WRONG_COLUMN, "The number of rows is correct, but column %1$lld, %2$s, is not what the question asks for."
#define TEXT_ANSWER_WRONG_ORDER AT_ANSWER_WRONG_ORDER, "The columns %1$s and %2$s are in the wrong order."
#define TEXT_ANSWER_WRONG_ROWS AT_ANSWER_WRONG_ROWS, "Every column has the correct values, but some are in the wrong rows."
#define TEXT_ANSWER_WRONG_VALUE AT_ANSWER_WRONG_VALUE, "The value is not correct."
#define TEXT_ANSWER_WRONG_VALUES AT_ANSWER_WRONG_VALUES, "The number of rows is correct, but the values are not."
#define TEXT_BUILDER_ACCENT AT_BUILDER_ACCENT, "Accent"
#define TEXT_BUILDER_ALL_GAMES AT_BUILDER_ALL_GAMES, "All games"
#define TEXT_BUILDER_BACKDROP AT_BUILDER_BACKDROP, "Backdrop"
#define TEXT_BUILDER_CHANGED_SINCE AT_BUILDER_CHANGED_SINCE, "another program has changed the document since"
#define TEXT_BUILDER_CHARTS AT_BUILDER_CHARTS, "Tables and charts"
#define TEXT_BUILDER_EVENTS AT_BUILDER_EVENTS, "Events"
#define TEXT_BUILDER_EXAMPLE AT_BUILDER_EXAMPLE, "No such event is in the log yet. This is an example."
#define TEXT_BUILDER_FIELD AT_BUILDER_FIELD, "Field"
#define TEXT_BUILDER_FOOT AT_BUILDER_FOOT, "Each change is an UPDATE of the table ui. The last one is shown here."
#define TEXT_BUILDER_IN_ALL_GAMES AT_BUILDER_IN_ALL_GAMES, "%s. Every event has it, in all games."
#define TEXT_BUILDER_IN_THE_DOCUMENT AT_BUILDER_IN_THE_DOCUMENT, "In the document"
#define TEXT_BUILDER_IN_THE_EVENT AT_BUILDER_IN_THE_EVENT, "%1$s, in the event “%2$s”"
#define TEXT_BUILDER_INK AT_BUILDER_INK, "Text is in the colour Ink. Each game has its own."
#define TEXT_BUILDER_IS_CHART AT_BUILDER_IS_CHART, "Table or chart of Scrubapped"
#define TEXT_BUILDER_IS_EVENT AT_BUILDER_IS_EVENT, "Event of the game"
#define TEXT_BUILDER_IS_LOOK AT_BUILDER_IS_LOOK, "Look of the game"
#define TEXT_BUILDER_IS_SCREEN AT_BUILDER_IS_SCREEN, "Screen, for all games"
#define TEXT_BUILDER_LABELS AT_BUILDER_LABELS, "Labels of the values"
#define TEXT_BUILDER_LINES AT_BUILDER_LINES, "Lines"
#define TEXT_BUILDER_LOOK AT_BUILDER_LOOK, "Look"
#define TEXT_BUILDER_NEW_TITLE AT_BUILDER_NEW_TITLE, "Events"
#define TEXT_BUILDER_NO_COLOUR AT_BUILDER_NO_COLOUR, "a colour has the form #F5C6D6"
#define TEXT_BUILDER_NO_DOCUMENTS AT_BUILDER_NO_DOCUMENTS, "The log has no documents."
#define TEXT_BUILDER_NO_ROWS AT_BUILDER_NO_ROWS, "The statement returns no rows, so this isn't shown in Scrubapped."
#define TEXT_BUILDER_NUMBER AT_BUILDER_NUMBER, "Number"
#define TEXT_BUILDER_ONLY_READS AT_BUILDER_ONLY_READS, "a table or chart can only read"
#define TEXT_BUILDER_PAPER AT_BUILDER_PAPER, "Paper"
#define TEXT_BUILDER_PATTERN AT_BUILDER_PATTERN, "Pattern"
#define TEXT_BUILDER_TEXT AT_BUILDER_TEXT, "Text"
#define TEXT_BUILDER_WITHOUT_EVENTS AT_BUILDER_WITHOUT_EVENTS, "Without events:"
#define TEXT_BUILDER_WITHOUT_STATISTICS AT_BUILDER_WITHOUT_STATISTICS, "Without statistics:"
#define TEXT_BUILDER_YES_OR_NO AT_BUILDER_YES_OR_NO, "Yes or no"
#define TEXT_COMMAND_ADD_READER AT_COMMAND_ADD_READER, "Add %s"
#define TEXT_COMMAND_ADD_TO_SCRUBAPPED AT_COMMAND_ADD_TO_SCRUBAPPED, "Add to Scrubapped"
#define TEXT_COMMAND_BOOKS AT_COMMAND_BOOKS, "Books"
#define TEXT_COMMAND_CANCEL AT_COMMAND_CANCEL, "Cancel"
#define TEXT_COMMAND_CLEAR AT_COMMAND_CLEAR, "Clear"
#define TEXT_COMMAND_CLOSE AT_COMMAND_CLOSE, "Close"
#define TEXT_COMMAND_CONTENTS AT_COMMAND_CONTENTS, "Contents"
#define TEXT_COMMAND_COPY AT_COMMAND_COPY, "Copy"
#define TEXT_COMMAND_DISCARD AT_COMMAND_DISCARD, "Discard"
#define TEXT_COMMAND_DONE AT_COMMAND_DONE, "Done"
#define TEXT_COMMAND_EDIT AT_COMMAND_EDIT, "Edit"
#define TEXT_COMMAND_EVENTS AT_COMMAND_EVENTS, "Events"
#define TEXT_COMMAND_FILTER AT_COMMAND_FILTER, "Filter"
#define TEXT_COMMAND_HELP AT_COMMAND_HELP, "Help"
#define TEXT_COMMAND_HINT AT_COMMAND_HINT, "Hint"
#define TEXT_COMMAND_KEEP_BOTH AT_COMMAND_KEEP_BOTH, "Keep both"
#define TEXT_COMMAND_LEAVE AT_COMMAND_LEAVE, "Leave"
#define TEXT_COMMAND_LEAVE_FIRST AT_COMMAND_LEAVE_FIRST, "Leave…"
#define TEXT_COMMAND_LIST AT_COMMAND_LIST, "List"
#define TEXT_COMMAND_NEW_TABLE AT_COMMAND_NEW_TABLE, "New table"
#define TEXT_COMMAND_NEXT AT_COMMAND_NEXT, "Next"
#define TEXT_COMMAND_NEXT_HINT AT_COMMAND_NEXT_HINT, "Next hint"
#define TEXT_COMMAND_NEXT_SHEET AT_COMMAND_NEXT_SHEET, "Next sheet"
#define TEXT_COMMAND_NO AT_COMMAND_NO, "No"
#define TEXT_COMMAND_OPEN AT_COMMAND_OPEN, "Open"
#define TEXT_COMMAND_OTHER AT_COMMAND_OTHER, "Other"
#define TEXT_COMMAND_PIECE AT_COMMAND_PIECE, "Piece"
#define TEXT_COMMAND_PLAY AT_COMMAND_PLAY, "Play"
#define TEXT_COMMAND_POSTGRES -1, "Postgres"
#define TEXT_COMMAND_PREVIOUS AT_COMMAND_PREVIOUS, "Previous"
#define TEXT_COMMAND_REDO AT_COMMAND_REDO, "Redo"
#define TEXT_COMMAND_REMOVE AT_COMMAND_REMOVE, "Remove"
#define TEXT_COMMAND_REMOVE_READER AT_COMMAND_REMOVE_READER, "Remove %s"
#define TEXT_COMMAND_RESTORE AT_COMMAND_RESTORE, "Restore"
#define TEXT_COMMAND_RESTORE_ALL AT_COMMAND_RESTORE_ALL, "Restore all"
#define TEXT_COMMAND_RUN AT_COMMAND_RUN, "Run"
#define TEXT_COMMAND_SAVE AT_COMMAND_SAVE, "Save"
#define TEXT_COMMAND_SEARCH AT_COMMAND_SEARCH, "Search"
#define TEXT_COMMAND_SQL -1, "SQL"
#define TEXT_COMMAND_STOP AT_COMMAND_STOP, "Stop"
#define TEXT_COMMAND_STREAM AT_COMMAND_STREAM, "Stream"
#define TEXT_COMMAND_SUMMARY AT_COMMAND_SUMMARY, "Summary"
#define TEXT_COMMAND_UNDO AT_COMMAND_UNDO, "Undo"
#define TEXT_COMMAND_USE_MINE AT_COMMAND_USE_MINE, "Use mine"
#define TEXT_COMMAND_USE_THEIRS AT_COMMAND_USE_THEIRS, "Use theirs"
#define TEXT_COMMAND_YES AT_COMMAND_YES, "Yes"
#define TEXT_DESK_ADA AT_DESK_ADA, "Ada Lovelace teaches SQL"
#define TEXT_DESK_CULLEN -1, "Counter and Countee"
#define TEXT_EVENT_GONE AT_EVENT_GONE, "This event is gone."
#define TEXT_EVENT_MANY AT_EVENT_MANY, "%lld event", "%lld events"
#define TEXT_EVENT_WHICH AT_EVENT_WHICH, "Event %lld of %lld"
#define TEXT_EXAMPLE_AND AT_EXAMPLE_AND, "with both words"
#define TEXT_EXAMPLE_NEAR AT_EXAMPLE_NEAR, "at most three words between"
#define TEXT_EXAMPLE_NOT AT_EXAMPLE_NOT, "with the one, but not the other"
#define TEXT_EXAMPLE_PHRASE AT_EXAMPLE_PHRASE, "with these words in a row"
#define TEXT_EXAMPLE_STAR AT_EXAMPLE_STAR, "with a word that begins like this"
#define TEXT_EXAMPLE_WORD AT_EXAMPLE_WORD, "lines with this word"
#define TEXT_FIELD_LINE AT_FIELD_LINE, "Enter the text of the line."
#define TEXT_FIELD_SELECT AT_FIELD_SELECT, "SELECT columns FROM table"
#define TEXT_FIELD_STATEMENT AT_FIELD_STATEMENT, "Enter a statement."
#define TEXT_FIELD_WORDS AT_FIELD_WORDS, "Enter words."
#define TEXT_FILTER_BAR AT_FILTER_BAR, "Bar is %lld"
#define TEXT_FILTER_CHORD AT_FILTER_CHORD, "Chord is %s"
#define TEXT_FILTER_LOUDNESS AT_FILTER_LOUDNESS, "Loudness is %lld"
#define TEXT_FILTER_MELODY AT_FILTER_MELODY, "Melody is %s"
#define TEXT_FILTER_NOTE AT_FILTER_NOTE, "Note is %s"
#define TEXT_FILTER_SESSION AT_FILTER_SESSION, "Session"
#define TEXT_FILTER_STEP AT_FILTER_STEP, "Step is %s"
#define TEXT_FILTER_STREAM AT_FILTER_STREAM, "Stream of session %s"
#define TEXT_FILTER_VOICE AT_FILTER_VOICE, "Voice is %s"
#define TEXT_HELP_ANY_CLEAR AT_HELP_ANY_CLEAR, "Removes the filter."
#define TEXT_HELP_ANY_CLOSE AT_HELP_ANY_CLOSE, "Closes the window."
#define TEXT_HELP_ANY_CLOSE_THE_EXPLORER AT_HELP_ANY_CLOSE_THE_EXPLORER, "Closes the Explorer."
#define TEXT_HELP_ANY_EDIT AT_HELP_ANY_EDIT, "Opens the event in the Builder."
#define TEXT_HELP_ANY_LEAVE_THE_ROOM AT_HELP_ANY_LEAVE_THE_ROOM, "Leaves the room."
#define TEXT_HELP_ANY_NEW_LINE AT_HELP_ANY_NEW_LINE, "Begins a new line."
#define TEXT_HELP_ANY_NEXT_WINDOW AT_HELP_ANY_NEXT_WINDOW, "Goes to the next window."
#define TEXT_HELP_ANY_POSTGRES AT_HELP_ANY_POSTGRES, "Shows the statement for Postgres."
#define TEXT_HELP_ANY_STOP AT_HELP_ANY_STOP, "Stops it."
#define TEXT_HELP_ANY_TO_THE_VALUES AT_HELP_ANY_TO_THE_VALUES, "Goes to the values of the event. Left and Right then change a value, and filter by it."
#define TEXT_HELP_ANY_WORDS AT_HELP_ANY_WORDS, "Words that can come next. Tab writes the first."
#define TEXT_HELP_CONTENTS_NAME AT_HELP_CONTENTS_NAME, "Contents"
#define TEXT_HELP_DESKTOP_ARROWS_ENTER AT_HELP_DESKTOP_ARROWS_ENTER, "Select an icon, and open it."
#define TEXT_HELP_DESKTOP_CONTENTS AT_HELP_DESKTOP_CONTENTS, "Opens the contents of the help."
#define TEXT_HELP_DESKTOP_ESC AT_HELP_DESKTOP_ESC, "Closes what is open, and then leaves the desk."
#define TEXT_HELP_DESKTOP_F1_AND_ON AT_HELP_DESKTOP_F1_AND_ON, "Open the icons."
#define TEXT_HELP_DESKTOP_IS AT_HELP_DESKTOP_IS, "Each icon opens a page of windows. The line at the top shows messages, and has these commands."
#define TEXT_HELP_DESKTOP_KEYBOARD_SIGN AT_HELP_DESKTOP_KEYBOARD_SIGN, "Shows or hides the keys on the screen."
#define TEXT_HELP_DESKTOP_LEAVE AT_HELP_DESKTOP_LEAVE, "Leaves the desk, after a confirmation."
#define TEXT_HELP_DESKTOP_MUSIC AT_HELP_DESKTOP_MUSIC, "Turns the music on or off."
#define TEXT_HELP_DESKTOP_NAME AT_HELP_DESKTOP_NAME, "Desktop"
#define TEXT_HELP_ENGINE_CLEAR AT_HELP_ENGINE_CLEAR, "Deletes the text."
#define TEXT_HELP_ENGINE_CLOSE AT_HELP_ENGINE_CLOSE, "Closes the Engine."
#define TEXT_HELP_ENGINE_IS AT_HELP_ENGINE_IS, "Runs any statement on the tables, and explains errors. The log can be read, but not changed."
#define TEXT_HELP_ENGINE_NAME AT_HELP_ENGINE_NAME, "Engine"
#define TEXT_HELP_ENGINE_PREVIOUS AT_HELP_ENGINE_PREVIOUS, "Shows the statement before this one. Ctrl N goes forward again."
#define TEXT_HELP_ENGINE_RUN AT_HELP_ENGINE_RUN, "Runs the statement."
#define TEXT_HELP_EVENT_IS AT_HELP_EVENT_IS, "The values of the selected event. Select a value to list the events that have it too. Drag it sideways to go through other values."
#define TEXT_HELP_EVENT_NAME AT_HELP_EVENT_NAME, "Event"
#define TEXT_HELP_EVENT_TITLE AT_HELP_EVENT_TITLE, "Properties of an event"
#define TEXT_HELP_EXAMPLES_IS AT_HELP_EXAMPLES_IS, "Ways to search, and what each of them finds. Select one to search with it."
#define TEXT_HELP_EXAMPLES_NAME AT_HELP_EXAMPLES_NAME, "Examples"
#define TEXT_HELP_EXPLORER_ENTER AT_HELP_EXPLORER_ENTER, "Filters by the value."
#define TEXT_HELP_EXPLORER_FILTER AT_HELP_EXPLORER_FILTER, "Lists the fields to filter by."
#define TEXT_HELP_EXPLORER_IS AT_HELP_EXPLORER_IS, "The events of the log as sentences, the latest first. Select one to see its properties."
#define TEXT_HELP_EXPLORER_NAME AT_HELP_EXPLORER_NAME, "Explorer"
#define TEXT_HELP_EXPLORER_NEXT AT_HELP_EXPLORER_NEXT, "Shows the next event."
#define TEXT_HELP_EXPLORER_PREVIOUS AT_HELP_EXPLORER_PREVIOUS, "Shows the previous event."
#define TEXT_HELP_EXPLORER_SQL AT_HELP_EXPLORER_SQL, "Opens the statement of the list in the Engine."
#define TEXT_HELP_EXPLORER_STREAM AT_HELP_EXPLORER_STREAM, "Shows the events as documents in order of time."
#define TEXT_HELP_EXPLORER_UP_DOWN AT_HELP_EXPLORER_UP_DOWN, "Select an event."
#define TEXT_HELP_FILTER_ARROWS_ENTER AT_HELP_FILTER_ARROWS_ENTER, "Select a field or a value, and take it."
#define TEXT_HELP_FILTER_CLOSE AT_HELP_FILTER_CLOSE, "Closes the list without a filter."
#define TEXT_HELP_FILTER_IS AT_HELP_FILTER_IS, "Select a field, and then one of its values. The number beside a value says how many events have it."
#define TEXT_HELP_FILTER_NAME AT_HELP_FILTER_NAME, "Filter"
#define TEXT_HELP_GAME_BY_ONE_TICK AT_HELP_GAME_BY_ONE_TICK, "Go back in the game by one tick, or on."
#define TEXT_HELP_GAME_CLOSE AT_HELP_GAME_CLOSE, "Stops the game, or closes the window."
#define TEXT_HELP_GAME_EVENTS AT_HELP_GAME_EVENTS, "Shows only the events of this stream: its own, and those before it diverged."
#define TEXT_HELP_GAME_IS AT_HELP_GAME_IS, "The game as it was at the event in front. A game that is being played is shown as it goes on. Press in the picture to play on from there. What is played is a session of its own, and the one that it leaves stays as it was: they are two streams. Both are shown at the same moment of the game, and Streams has a line for each stream, from where it diverges to its end."
#define TEXT_HELP_GAME_LINE_OF_A_STREAM AT_HELP_GAME_LINE_OF_A_STREAM, "Press it, or drag along it, to go to that moment of the stream."
#define TEXT_HELP_GAME_NAME AT_HELP_GAME_NAME, "Game"
#define TEXT_HELP_GAME_OTHER AT_HELP_GAME_OTHER, "Goes to the same moment in the other stream."
#define TEXT_HELP_GAME_PLAY AT_HELP_GAME_PLAY, "Plays the game again from there."
#define TEXT_HELP_GAME_TITLE AT_HELP_GAME_TITLE, "The game in the stream"
#define TEXT_HELP_GROUP_BUILDER AT_HELP_GROUP_BUILDER, "Builder"
#define TEXT_HELP_GROUP_GENERAL AT_HELP_GROUP_GENERAL, "General"
#define TEXT_HELP_GROUP_LOG AT_HELP_GROUP_LOG, "Log"
#define TEXT_HELP_GROUP_MUSIC AT_HELP_GROUP_MUSIC, "Music"
#define TEXT_HELP_GROUP_NOTES_AND_ENGINE AT_HELP_GROUP_NOTES_AND_ENGINE, "Notes and Engine"
#define TEXT_HELP_GROUP_ROOM AT_HELP_GROUP_ROOM, "Room"
#define TEXT_HELP_GROUP_SHELF AT_HELP_GROUP_SHELF, "Shelf"
#define TEXT_HELP_HELP_ARROWS_ENTER AT_HELP_HELP_ARROWS_ENTER, "Select a topic in the contents, and open it."
#define TEXT_HELP_HELP_CLOSE AT_HELP_HELP_CLOSE, "Closes the help."
#define TEXT_HELP_HELP_CONTENTS AT_HELP_HELP_CONTENTS, "Lists all topics."
#define TEXT_HELP_HELP_CTRL_QUESTION_MARK AT_HELP_HELP_CTRL_QUESTION_MARK, "Opens the contents, or closes the help."
#define TEXT_HELP_HELP_IS AT_HELP_HELP_IS, "The ? in a header opens the help about that window. The ? in the line at the top opens the contents."
#define TEXT_HELP_HELP_NAME AT_HELP_HELP_NAME, "Help"
#define TEXT_HELP_HELP_PAGE_UP_PAGE_DOWN AT_HELP_HELP_PAGE_UP_PAGE_DOWN, "Scroll the help."
#define TEXT_HELP_HELP_PREVIOUS AT_HELP_HELP_PREVIOUS, "Returns to the previous topic."
#define TEXT_HELP_KEYBOARD_CTRL AT_HELP_KEYBOARD_CTRL, "On a Mac, Command does the same."
#define TEXT_HELP_KEYBOARD_CTRL_A_C_X_V AT_HELP_KEYBOARD_CTRL_A_C_X_V, "Select all, copy, cut, paste."
#define TEXT_HELP_KEYBOARD_CTRL_Z_CTRL_Y AT_HELP_KEYBOARD_CTRL_Z_CTRL_Y, "Undo, Redo."
#define TEXT_HELP_KEYBOARD_IS AT_HELP_KEYBOARD_IS, "Keys appear on the screen where something can be written. A real keyboard writes in the same text."
#define TEXT_HELP_KEYBOARD_KEYBOARD_SIGN AT_HELP_KEYBOARD_KEYBOARD_SIGN, "In the line at the top. Shows these keys, or hides them."
#define TEXT_HELP_KEYBOARD_NAME AT_HELP_KEYBOARD_NAME, "Keyboard"
#define TEXT_HELP_KEYBOARD_SIGNS AT_HELP_KEYBOARD_SIGNS, "Shows digits and signs. abc shows letters."
#define TEXT_HELP_LINE_CANCEL AT_HELP_LINE_CANCEL, "Discards the change."
#define TEXT_HELP_LINE_IS AT_HELP_LINE_IS, "The selected line, to be corrected. If another reader has changed it too, both versions are shown."
#define TEXT_HELP_LINE_KEEP_BOTH AT_HELP_LINE_KEEP_BOTH, "Keeps both, with the names of their readers."
#define TEXT_HELP_LINE_NAME AT_HELP_LINE_NAME, "Line"
#define TEXT_HELP_LINE_SAVE AT_HELP_LINE_SAVE, "Saves the line for all readers."
#define TEXT_HELP_LINE_USE_MINE AT_HELP_LINE_USE_MINE, "Replaces it with your version."
#define TEXT_HELP_LINE_USE_THEIRS AT_HELP_LINE_USE_THEIRS, "Keeps the other version."
#define TEXT_HELP_MUSIC_A_VALUE AT_HELP_MUSIC_A_VALUE, "Shows only the notes that have the same one. A second value narrows that down."
#define TEXT_HELP_MUSIC_BACKSPACE AT_HELP_MUSIC_BACKSPACE, "Takes back the last key."
#define TEXT_HELP_MUSIC_CLEAR AT_HELP_MUSIC_CLEAR, "Shows all notes again."
#define TEXT_HELP_MUSIC_HOME_END AT_HELP_MUSIC_HOME_END, "Show the first note, or the last."
#define TEXT_HELP_MUSIC_IS AT_HELP_MUSIC_IS, "The notes of a piece as documents, in the order in which they are struck. While the piano plays, the note that it strikes comes in front. The scroll bar goes to another place. On a document are the values of its note, the staff, where notes that are struck with it are grey, and the keys that are down. The piano roll has pitch to the right and time upwards."
#define TEXT_HELP_MUSIC_LEFT_RIGHT AT_HELP_MUSIC_LEFT_RIGHT, "The same in this voice."
#define TEXT_HELP_MUSIC_NAME AT_HELP_MUSIC_NAME, "Music"
#define TEXT_HELP_MUSIC_PIECE AT_HELP_MUSIC_PIECE, "Shows the next piece, if there are several."
#define TEXT_HELP_MUSIC_PLAY AT_HELP_MUSIC_PLAY, "Plays the piece from the note in front."
#define TEXT_HELP_MUSIC_SQL AT_HELP_MUSIC_SQL, "Opens the statement of these notes in the Engine."
#define TEXT_HELP_MUSIC_THE_KEYS AT_HELP_MUSIC_THE_KEYS, "Can be struck. From five notes on, the piece is searched for that melody, in any key and with one mistake at most."
#define TEXT_HELP_MUSIC_UP_DOWN AT_HELP_MUSIC_UP_DOWN, "Show the note before, or the one after."
#define TEXT_HELP_NOTE_CIRCLES AT_HELP_NOTE_CIRCLES, "Select one to open its question. A filled one has been answered."
#define TEXT_HELP_NOTE_CLOSE AT_HELP_NOTE_CLOSE, "Returns to the list of notes."
#define TEXT_HELP_NOTE_IS AT_HELP_NOTE_IS, "The text of a note, and then its questions. The answer to a question is a statement, written in the window SQL."
#define TEXT_HELP_NOTE_NAME AT_HELP_NOTE_NAME, "Note"
#define TEXT_HELP_NOTES_ARROWS_ENTER AT_HELP_NOTES_ARROWS_ENTER, "Select a note, and open it."
#define TEXT_HELP_NOTES_CLOSE AT_HELP_NOTES_CLOSE, "Closes the list."
#define TEXT_HELP_NOTES_IS AT_HELP_NOTES_IS, "The lessons, in order. Each circle is a question, and a filled one has been answered."
#define TEXT_HELP_NOTES_NAME AT_HELP_NOTES_NAME, "Notes"
#define TEXT_HELP_PAINTING_IS AT_HELP_PAINTING_IS, "The painting that a row is about: the row under the mouse, or else the first that has one."
#define TEXT_HELP_PAINTING_NAME AT_HELP_PAINTING_NAME, "Painting"
#define TEXT_HELP_PART_DELETE AT_HELP_PART_DELETE, "Restores the original of the property."
#define TEXT_HELP_PART_ENTER AT_HELP_PART_ENTER, "Begins to write a text, and then keeps it. Esc cancels."
#define TEXT_HELP_PART_IS AT_HELP_PART_IS, "What can be changed about the selected part. A change is seen at once, and is an UPDATE of the table ui."
#define TEXT_HELP_PART_LEFT_RIGHT AT_HELP_PART_LEFT_RIGHT, "Change its value."
#define TEXT_HELP_PART_NAME AT_HELP_PART_NAME, "Part"
#define TEXT_HELP_PART_REMOVE AT_HELP_PART_REMOVE, "Removes a table or a chart, after a confirmation."
#define TEXT_HELP_PART_RESTORE AT_HELP_PART_RESTORE, "Restores the original of the part, after a confirmation."
#define TEXT_HELP_PART_TITLE AT_HELP_PART_TITLE, "Properties of a part"
#define TEXT_HELP_PART_UP_DOWN AT_HELP_PART_UP_DOWN, "Select a property."
#define TEXT_HELP_POSTGRES_CLOSE AT_HELP_POSTGRES_CLOSE, "Closes the window. So does F10."
#define TEXT_HELP_POSTGRES_COPY AT_HELP_POSTGRES_COPY, "Copies the statement."
#define TEXT_HELP_POSTGRES_IS AT_HELP_POSTGRES_IS, "The statement as it would be in Postgres. Differences are underlined, and explained below."
#define TEXT_HELP_POSTGRES_NAME -1, "Postgres"
#define TEXT_HELP_QUOTATION_IS AT_HELP_QUOTATION_IS, "What an author has written, with its source. The portrait shows the teacher at this desk."
#define TEXT_HELP_QUOTATION_NAME AT_HELP_QUOTATION_NAME, "Quotation"
#define TEXT_HELP_READERS_ADD AT_HELP_READERS_ADD, "Adds a reader, who corrects lines too."
#define TEXT_HELP_READERS_IS AT_HELP_READERS_IS, "The table in the room, seen from above. A black chair is taken. The number beside a name is the line where that reader is."
#define TEXT_HELP_READERS_NAME AT_HELP_READERS_NAME, "Readers"
#define TEXT_HELP_READERS_REMOVE AT_HELP_READERS_REMOVE, "Removes that reader."
#define TEXT_HELP_RESULT_ADD_TO_SCRUBAPPED AT_HELP_RESULT_ADD_TO_SCRUBAPPED, "Adds the result to Scrubapped, as a table."
#define TEXT_HELP_RESULT_IS AT_HELP_RESULT_IS, "What the statement has returned. Select a row to see all of its values. What the row is about is shown beside it."
#define TEXT_HELP_RESULT_NAME AT_HELP_RESULT_NAME, "Result"
#define TEXT_HELP_RESULT_PAGE_UP_PAGE_DOWN AT_HELP_RESULT_PAGE_UP_PAGE_DOWN, "Scroll the rows."
#define TEXT_HELP_ROW_IS AT_HELP_ROW_IS, "All values of one row of the result."
#define TEXT_HELP_ROW_NAME AT_HELP_ROW_NAME, "Row"
#define TEXT_HELP_ROW_NEXT AT_HELP_ROW_NEXT, "Shows the next row."
#define TEXT_HELP_ROW_PREVIOUS AT_HELP_ROW_PREVIOUS, "Shows the previous row."
#define TEXT_HELP_SCENE_CLOSE AT_HELP_SCENE_CLOSE, "Returns to where the Builder was opened."
#define TEXT_HELP_SCENE_ENTER AT_HELP_SCENE_ENTER, "Goes to its properties."
#define TEXT_HELP_SCENE_FIELDS AT_HELP_SCENE_FIELDS, "Can be dragged to another place."
#define TEXT_HELP_SCENE_IS AT_HELP_SCENE_IS, "What is being changed, as it looks in use. Select a part to see its properties. The last change is shown below, as an UPDATE."
#define TEXT_HELP_SCENE_NAME AT_HELP_SCENE_NAME, "Scene"
#define TEXT_HELP_SCENE_SQL AT_HELP_SCENE_SQL, "Opens the UPDATE in the Engine."
#define TEXT_HELP_SCENE_UP_DOWN AT_HELP_SCENE_UP_DOWN, "Select a part. With Shift, move a field."
#define TEXT_HELP_SCENES_CLOSE AT_HELP_SCENES_CLOSE, "Closes the list."
#define TEXT_HELP_SCENES_DELETE AT_HELP_SCENES_DELETE, "Removes a table or a chart, after a confirmation."
#define TEXT_HELP_SCENES_IS AT_HELP_SCENES_IS, "What can be changed: the look of each game, its events, its tables and charts, and the screens. A dot marks what has been changed."
#define TEXT_HELP_SCENES_NAME AT_HELP_SCENES_NAME, "Scenes"
#define TEXT_HELP_SCENES_NEW_TABLE AT_HELP_SCENES_NEW_TABLE, "Adds a table to Scrubapped."
#define TEXT_HELP_SCENES_RESTORE_ALL AT_HELP_SCENES_RESTORE_ALL, "Restores the originals of the whole game, after a confirmation."
#define TEXT_HELP_SCENES_UP_DOWN AT_HELP_SCENES_UP_DOWN, "Select a scene."
#define TEXT_HELP_SCRUBAPPED_ARROWS AT_HELP_SCRUBAPPED_ARROWS, "Select a table or a chart."
#define TEXT_HELP_SCRUBAPPED_CLOSE AT_HELP_SCRUBAPPED_CLOSE, "Closes the document."
#define TEXT_HELP_SCRUBAPPED_EDIT AT_HELP_SCRUBAPPED_EDIT, "Opens it in the Builder."
#define TEXT_HELP_SCRUBAPPED_IS AT_HELP_SCRUBAPPED_IS, "The statistics of the log, as a document of tables and charts. Each one is the result of a statement. The commands are for the one in the frame."
#define TEXT_HELP_SCRUBAPPED_NAME -1, "Scrubapped"
#define TEXT_HELP_SCRUBAPPED_PAGE_UP_PAGE_DOWN AT_HELP_SCRUBAPPED_PAGE_UP_PAGE_DOWN, "Scroll the document."
#define TEXT_HELP_SCRUBAPPED_SQL AT_HELP_SCRUBAPPED_SQL, "Opens its statement in the Engine."
#define TEXT_HELP_SHEET_IS AT_HELP_SHEET_IS, "A text with the mistakes of its printer. Select a line to correct it. Changed lines have a bar beside them. A black number is a line where another reader is."
#define TEXT_HELP_SHEET_NAME AT_HELP_SHEET_NAME, "Proof sheet"
#define TEXT_HELP_SHEET_NEXT_SHEET AT_HELP_SHEET_NEXT_SHEET, "Opens another text, once all lines are correct."
#define TEXT_HELP_SHEET_PAGE_UP_PAGE_DOWN AT_HELP_SHEET_PAGE_UP_PAGE_DOWN, "Scroll the sheet."
#define TEXT_HELP_SHEET_UP_DOWN AT_HELP_SHEET_UP_DOWN, "Select a line."
#define TEXT_HELP_SHELF_BOOKS AT_HELP_SHELF_BOOKS, "Lists the books again."
#define TEXT_HELP_SHELF_CLOSE AT_HELP_SHELF_CLOSE, "Closes the shelf. Esc returns to the books first."
#define TEXT_HELP_SHELF_IS AT_HELP_SHELF_IS, "The books, and a search in all of their texts. Select a book to list its texts, and a text or a line to read it."
#define TEXT_HELP_SHELF_NAME AT_HELP_SHELF_NAME, "Shelf"
#define TEXT_HELP_SHELF_PAGE_UP_PAGE_DOWN AT_HELP_SHELF_PAGE_UP_PAGE_DOWN, "Scroll the text, or the list."
#define TEXT_HELP_SHELF_SEARCH AT_HELP_SHELF_SEARCH, "Lists the lines that have these words."
#define TEXT_HELP_SHELF_SQL AT_HELP_SHELF_SQL, "Opens the statement of the list in the Engine."
#define TEXT_HELP_SHELF_UP_DOWN AT_HELP_SHELF_UP_DOWN, "Select a line. Enter then opens it."
#define TEXT_HELP_SQL_HINT AT_HELP_SQL_HINT, "Shows a hint below the question."
#define TEXT_HELP_SQL_IS AT_HELP_SQL_IS, "The statement for a question. Its result is compared with the correct one."
#define TEXT_HELP_SQL_NAME -1, "SQL"
#define TEXT_HELP_SQL_NEXT AT_HELP_SQL_NEXT, "Opens the next question, once the result is correct."
#define TEXT_HELP_SQL_NEXT_HINT AT_HELP_SQL_NEXT_HINT, "Shows another hint. The last one is a statement."
#define TEXT_HELP_SQL_RUN AT_HELP_SQL_RUN, "Runs the statement, and checks the result."
#define TEXT_HELP_STREAM_FILTER AT_HELP_STREAM_FILTER, "Lists the fields to filter by. The stream then has only the events that match, and stays up to date."
#define TEXT_HELP_STREAM_HOME_END AT_HELP_STREAM_HOME_END, "Show the first event, or the latest."
#define TEXT_HELP_STREAM_IS AT_HELP_STREAM_IS, "The events of the log as documents in order of time. The latest is in front, and the earlier ones are behind it. The scroll bar goes back to the first. New events come in front. After the latest event are the questions without an answer. Beside an event of Gray Whale is the game as it was then."
#define TEXT_HELP_STREAM_LIST AT_HELP_STREAM_LIST, "Shows the events as a list."
#define TEXT_HELP_STREAM_NAME AT_HELP_STREAM_NAME, "Stream"
#define TEXT_HELP_STREAM_OPEN AT_HELP_STREAM_OPEN, "Opens the question."
#define TEXT_HELP_STREAM_SQL AT_HELP_STREAM_SQL, "Opens the statement of the stream in the Engine."
#define TEXT_HELP_STREAM_SUMMARY AT_HELP_STREAM_SUMMARY, "Counts the events of the stream by kind, in the Engine."
#define TEXT_HELP_STREAM_UP_DOWN AT_HELP_STREAM_UP_DOWN, "Show the event before, or the one after."
#define TEXT_HELP_TABLES_IS AT_HELP_TABLES_IS, "The tables, each with a description and the names of its columns. Select one to see its rows."
#define TEXT_HELP_TABLES_NAME AT_HELP_TABLES_NAME, "Tables"
#define TEXT_HELP_TEXT_CLOSE AT_HELP_TEXT_CLOSE, "Returns to the list."
#define TEXT_HELP_TEXT_IS AT_HELP_TEXT_IS, "A poem or an essay from the shelf. The line that it was opened for is marked."
#define TEXT_HELP_TEXT_NAME AT_HELP_TEXT_NAME, "Text"
#define TEXT_HELP_TEXT_NEXT AT_HELP_TEXT_NEXT, "Shows the next printing."
#define TEXT_HELP_TEXT_PREVIOUS AT_HELP_TEXT_PREVIOUS, "Shows the previous printing, if there are several. Lines that differ are marked."
#define TEXT_HELP_THING_A_VALUE AT_HELP_THING_A_VALUE, "A value"
#define TEXT_HELP_THING_CIRCLES AT_HELP_THING_CIRCLES, "Circles"
#define TEXT_HELP_THING_FIELDS AT_HELP_THING_FIELDS, "Fields"
#define TEXT_HELP_THING_HANDLE AT_HELP_THING_HANDLE, "Handle"
#define TEXT_HELP_THING_HEADER AT_HELP_THING_HEADER, "Header"
#define TEXT_HELP_THING_KEYBOARD_SIGN AT_HELP_THING_KEYBOARD_SIGN, "Keyboard sign"
#define TEXT_HELP_THING_LINE_OF_A_STREAM AT_HELP_THING_LINE_OF_A_STREAM, "Line of a stream"
#define TEXT_HELP_THING_SCROLL_BAR AT_HELP_THING_SCROLL_BAR, "Scroll bar"
#define TEXT_HELP_THING_THE_KEYS AT_HELP_THING_THE_KEYS, "The keys"
#define TEXT_HELP_THING_WORDS AT_HELP_THING_WORDS, "Words"
#define TEXT_HELP_TUNE_IS AT_HELP_TUNE_IS, "The bars that a row is about. Time runs to the right, and pitch upwards. The notes of the row are black, and the others grey."
#define TEXT_HELP_TUNE_NAME AT_HELP_TUNE_NAME, "Tune"
#define TEXT_HELP_TUNE_OPEN AT_HELP_TUNE_OPEN, "Opens the music there, note by note."
#define TEXT_HELP_TUNE_PLAY AT_HELP_TUNE_PLAY, "Plays the music from there."
#define TEXT_HELP_UNDO_HANDLE AT_HELP_UNDO_HANDLE, "Drag it to any step. The text or the look follows."
#define TEXT_HELP_UNDO_IS AT_HELP_UNDO_IS, "Each change of a text is a step, and so is each change in the Builder."
#define TEXT_HELP_UNDO_NAME AT_HELP_UNDO_NAME, "Undo, Redo"
#define TEXT_HELP_UNDO_REDO AT_HELP_UNDO_REDO, "Goes forward one step."
#define TEXT_HELP_UNDO_TITLE AT_HELP_UNDO_TITLE, "Undo and Redo"
#define TEXT_HELP_UNDO_UNDO AT_HELP_UNDO_UNDO, "Goes back one step."
#define TEXT_HELP_WINDOWS_CONTENTS AT_HELP_WINDOWS_CONTENTS, "Opens the help about the window."
#define TEXT_HELP_WINDOWS_HEADER AT_HELP_WINDOWS_HEADER, "Drag it to move the window. Press it twice to put the window back. On a phone, hold it first."
#define TEXT_HELP_WINDOWS_IS AT_HELP_WINDOWS_IS, "A header has the name of the window and its commands. The window that was moved last is on top."
#define TEXT_HELP_WINDOWS_NAME AT_HELP_WINDOWS_NAME, "Windows"
#define TEXT_HELP_WINDOWS_SCROLL_BAR AT_HELP_WINDOWS_SCROLL_BAR, "Select an arrow, or drag the box."
#define TEXT_ICON_ADA_SAYS AT_ICON_ADA_SAYS, "Ada Lovelace teaches SQL."
#define TEXT_ICON_BUILDER_SAYS AT_ICON_BUILDER_SAYS, "Change how the games and the screens look."
#define TEXT_ICON_CULLEN_ENGINE_SAYS AT_ICON_CULLEN_ENGINE_SAYS, "Enter SQL and run it on the shelf."
#define TEXT_ICON_CULLEN_NOTES_SAYS AT_ICON_CULLEN_NOTES_SAYS, "Lessons on full text search, with questions."
#define TEXT_ICON_CULLEN_SAYS AT_ICON_CULLEN_SAYS, "Countee Cullen teaches full text search."
#define TEXT_ICON_ENGINE_SAYS AT_ICON_ENGINE_SAYS, "Enter SQL and run it on the log."
#define TEXT_ICON_EXPLORER_SAYS AT_ICON_EXPLORER_SAYS, "List the events in the log, and filter them."
#define TEXT_ICON_MUSIC_SAYS AT_ICON_MUSIC_SAYS, "The music of this desk, note by note."
#define TEXT_ICON_NOTES_SAYS AT_ICON_NOTES_SAYS, "Lessons on SQL, with questions."
#define TEXT_ICON_ROOM AT_ICON_ROOM, "Room"
#define TEXT_ICON_ROOM_SAYS AT_ICON_ROOM_SAYS, "Correct a proof sheet, together with other readers."
#define TEXT_ICON_SCRUBAPPED_SAYS AT_ICON_SCRUBAPPED_SAYS, "Statistics of the log, as tables and charts."
#define TEXT_ICON_SHELF AT_ICON_SHELF, "Shelf"
#define TEXT_ICON_SHELF_SAYS AT_ICON_SHELF_SAYS, "Search the poems and essays, and read them."
#define TEXT_IN_CHORD_FIFTH AT_IN_CHORD_FIFTH, "fifth"
#define TEXT_IN_CHORD_FLAT_FIFTH AT_IN_CHORD_FLAT_FIFTH, "flat fifth"
#define TEXT_IN_CHORD_FLAT_NINTH AT_IN_CHORD_FLAT_NINTH, "flat ninth"
#define TEXT_IN_CHORD_FOURTH AT_IN_CHORD_FOURTH, "fourth"
#define TEXT_IN_CHORD_MAJOR_SEVENTH AT_IN_CHORD_MAJOR_SEVENTH, "major seventh"
#define TEXT_IN_CHORD_MAJOR_THIRD AT_IN_CHORD_MAJOR_THIRD, "major third"
#define TEXT_IN_CHORD_MINOR_THIRD AT_IN_CHORD_MINOR_THIRD, "minor third"
#define TEXT_IN_CHORD_NINTH AT_IN_CHORD_NINTH, "ninth"
#define TEXT_IN_CHORD_ROOT AT_IN_CHORD_ROOT, "root"
#define TEXT_IN_CHORD_SEVENTH AT_IN_CHORD_SEVENTH, "seventh"
#define TEXT_IN_CHORD_SHARP_FIFTH AT_IN_CHORD_SHARP_FIFTH, "sharp fifth"
#define TEXT_IN_CHORD_SIXTH AT_IN_CHORD_SIXTH, "sixth"
#define TEXT_INTERVAL_DOWN AT_INTERVAL_DOWN, "down %1$lld, %2$s"
#define TEXT_INTERVAL_FIFTH AT_INTERVAL_FIFTH, "fifth"
#define TEXT_INTERVAL_FOURTH AT_INTERVAL_FOURTH, "fourth"
#define TEXT_INTERVAL_MAJOR_SECOND AT_INTERVAL_MAJOR_SECOND, "major second"
#define TEXT_INTERVAL_MAJOR_SEVENTH AT_INTERVAL_MAJOR_SEVENTH, "major seventh"
#define TEXT_INTERVAL_MAJOR_SIXTH AT_INTERVAL_MAJOR_SIXTH, "major sixth"
#define TEXT_INTERVAL_MAJOR_THIRD AT_INTERVAL_MAJOR_THIRD, "major third"
#define TEXT_INTERVAL_MINOR_SECOND AT_INTERVAL_MINOR_SECOND, "minor second"
#define TEXT_INTERVAL_MINOR_SEVENTH AT_INTERVAL_MINOR_SEVENTH, "minor seventh"
#define TEXT_INTERVAL_MINOR_SIXTH AT_INTERVAL_MINOR_SIXTH, "minor sixth"
#define TEXT_INTERVAL_MINOR_THIRD AT_INTERVAL_MINOR_THIRD, "minor third"
#define TEXT_INTERVAL_OCTAVE AT_INTERVAL_OCTAVE, "octave"
#define TEXT_INTERVAL_OCTAVE_AND AT_INTERVAL_OCTAVE_AND, "octave and %s"
#define TEXT_INTERVAL_OCTAVES AT_INTERVAL_OCTAVES, "%lld octave", "%lld octaves"
#define TEXT_INTERVAL_OCTAVES_AND AT_INTERVAL_OCTAVES_AND, "%1$lld octave and %2$s", "%1$lld octaves and %2$s"
#define TEXT_INTERVAL_SAME AT_INTERVAL_SAME, "the same note"
#define TEXT_INTERVAL_TRITONE AT_INTERVAL_TRITONE, "tritone"
#define TEXT_INTERVAL_UP AT_INTERVAL_UP, "up %1$lld, %2$s"
#define TEXT_KEY_ARROWS AT_KEY_ARROWS, "Arrows"
#define TEXT_KEY_ARROWS_ENTER AT_KEY_ARROWS_ENTER, "Arrows, Enter"
#define TEXT_KEY_BACKSPACE AT_KEY_BACKSPACE, "Backspace"
#define TEXT_KEY_CTRL AT_KEY_CTRL, "Ctrl"
#define TEXT_KEY_CTRL_A_C_X_V AT_KEY_CTRL_A_C_X_V, "Ctrl A, C, X, V"
#define TEXT_KEY_CTRL_P AT_KEY_CTRL_P, "Ctrl P"
#define TEXT_KEY_CTRL_QUESTION_MARK AT_KEY_CTRL_QUESTION_MARK, "Ctrl ?"
#define TEXT_KEY_CTRL_Y AT_KEY_CTRL_Y, "Ctrl Y"
#define TEXT_KEY_CTRL_Z AT_KEY_CTRL_Z, "Ctrl Z"
#define TEXT_KEY_CTRL_Z_CTRL_Y AT_KEY_CTRL_Z_CTRL_Y, "Ctrl Z, Ctrl Y"
#define TEXT_KEY_DELETE AT_KEY_DELETE, "Delete"
#define TEXT_KEY_DOWN AT_KEY_DOWN, "Down"
#define TEXT_KEY_ENTER AT_KEY_ENTER, "Enter"
#define TEXT_KEY_ESC AT_KEY_ESC, "Esc"
#define TEXT_KEY_F1_AND_ON AT_KEY_F1_AND_ON, "F1, F2 …"
#define TEXT_KEY_HOME_END AT_KEY_HOME_END, "Home, End"
#define TEXT_KEY_LEFT_RIGHT AT_KEY_LEFT_RIGHT, "Left, Right"
#define TEXT_KEY_PAGE_UP_PAGE_DOWN AT_KEY_PAGE_UP_PAGE_DOWN, "Page Up, Page Down"
#define TEXT_KEY_RIGHT AT_KEY_RIGHT, "Right"
#define TEXT_KEY_SHIFT_ENTER AT_KEY_SHIFT_ENTER, "Shift Enter"
#define TEXT_KEY_TAB AT_KEY_TAB, "Tab"
#define TEXT_KEY_UP AT_KEY_UP, "Up"
#define TEXT_KEY_UP_DOWN AT_KEY_UP_DOWN, "Up, Down"
#define TEXT_LIST_COMMA AT_LIST_COMMA, ", "
#define TEXT_LIST_LAST AT_LIST_LAST, ", and "
#define TEXT_LOG_EMPTY AT_LOG_EMPTY, "The log is empty."
#define TEXT_MUSIC_BAR AT_MUSIC_BAR, "Bar %lld"
#define TEXT_MUSIC_KEY AT_MUSIC_KEY, "Key: %s."
#define TEXT_MUSIC_ROLL AT_MUSIC_ROLL, "Piano roll"
#define TEXT_MUSIC_WHEN AT_MUSIC_WHEN, "%1$lld:%2$04.1f, bar %3$lld"
#define TEXT_NAME_PRINTER AT_NAME_PRINTER, "The printer"
#define TEXT_NAME_YOU AT_NAME_YOU, "You"
#define TEXT_NOTE_BAR AT_NOTE_BAR, "Bar"
#define TEXT_NOTE_CHORD AT_NOTE_CHORD, "Chord"
#define TEXT_NOTE_FIRST AT_NOTE_FIRST, "the first of its voice"
#define TEXT_NOTE_IN_THE_CHORD AT_NOTE_IN_THE_CHORD, "In the chord"
#define TEXT_NOTE_LASTS AT_NOTE_LASTS, "Lasts"
#define TEXT_NOTE_LOUDNESS AT_NOTE_LOUDNESS, "Loudness"
#define TEXT_NOTE_NO_NAME AT_NOTE_NO_NAME, "no name"
#define TEXT_NOTE_NO_OTHER AT_NOTE_NO_OTHER, "no other"
#define TEXT_NOTE_NOTE AT_NOTE_NOTE, "Note"
#define TEXT_NOTE_OF_127 AT_NOTE_OF_127, "%lld of 127"
#define TEXT_NOTE_PITCH AT_NOTE_PITCH, "%1$s, %2$.0f Hz"
#define TEXT_NOTE_PLACE AT_NOTE_PLACE, "%1$lld, beat %2$g"
#define TEXT_NOTE_SECONDS AT_NOTE_SECONDS, "%.2f seconds"
#define TEXT_NOTE_STEP AT_NOTE_STEP, "Step"
#define TEXT_NOTE_VOICE AT_NOTE_VOICE, "Voice"
#define TEXT_NOTE_WITH_IT AT_NOTE_WITH_IT, "With it"
#define TEXT_POSTGRES_ACCENTS AT_POSTGRES_ACCENTS, "Neither index has accents. In Postgres the search is written without them, too."
#define TEXT_POSTGRES_ARROW AT_POSTGRES_ARROW, "`->>` takes a field out of JSON in Postgres, as a text."
#define TEXT_POSTGRES_AT_ONCE_NOTHING AT_POSTGRES_AT_ONCE_NOTHING, "If two do this at once in Postgres, the second one waits until the first has finished, and then adds nothing."
#define TEXT_POSTGRES_AT_ONCE_REPLACES AT_POSTGRES_AT_ONCE_REPLACES, "If two do this at once in Postgres, the second one waits until the first has finished. Then it replaces what the first has written, as in SQLite."
#define TEXT_POSTGRES_AT_ONCE_VERSION AT_POSTGRES_AT_ONCE_VERSION, "If two do this at once in Postgres, the second one waits until the first has finished, and then checks the condition again. The version is another one by then, so nothing is changed."
#define TEXT_POSTGRES_CONDITION_AFTER AT_POSTGRES_CONDITION_AFTER, "In Postgres the condition after `%s` is true or false, and no number."
#define TEXT_POSTGRES_CONDITION_CONVERTED AT_POSTGRES_CONDITION_CONVERTED, "In Postgres a condition is true or false. `::int` converts it to 1 or 0."
#define TEXT_POSTGRES_CONDITION_COUNTED AT_POSTGRES_CONDITION_COUNTED, "In Postgres a condition is true or false, and no number. So it is counted, and not summed."
#define TEXT_POSTGRES_DOUBLE_QUOTES AT_POSTGRES_DOUBLE_QUOTES, "In Postgres double quotes are only for names. A text has single ones."
#define TEXT_POSTGRES_ENGLISH AT_POSTGRES_ENGLISH, "`'english'` removes the endings, and leaves out frequent words, such as `the`."
#define TEXT_POSTGRES_ENTRY AT_POSTGRES_ENTRY, "In Postgres `entry` is a view: `unnest` returns the words of the index."
#define TEXT_POSTGRES_EXPLAIN AT_POSTGRES_EXPLAIN, "In Postgres it is `EXPLAIN` alone, and the plan has other words."
#define TEXT_POSTGRES_FIRST AT_POSTGRES_FIRST, "The index in Postgres can't be searched for texts that begin with a word."
#define TEXT_POSTGRES_FIRST_WORD AT_POSTGRES_FIRST_WORD, "Postgres has no `^`. So every text in this index begins with an additional word, `%s`, and the search has it as well."
#define TEXT_POSTGRES_FUNCTION AT_POSTGRES_FUNCTION, "`%1$s` is `%2$s` in Postgres."
#define TEXT_POSTGRES_GLOB AT_POSTGRES_GLOB, "`GLOB` is `LIKE` in Postgres, where capitals make a difference: `%%` for `*`, and `_` for `?`."
#define TEXT_POSTGRES_HAS_NO AT_POSTGRES_HAS_NO, "Postgres has no `%s`."
#define TEXT_POSTGRES_HIGHLIGHT AT_POSTGRES_HIGHLIGHT, "`highlight` is `ts_headline` in Postgres, with `HighlightAll`."
#define TEXT_POSTGRES_IIF AT_POSTGRES_IIF, "Postgres has no `iif`. `CASE` is the same, and both have it."
#define TEXT_POSTGRES_IN_THAT AT_POSTGRES_IN_THAT, "In that %s."
#define TEXT_POSTGRES_IS AT_POSTGRES_IS, "In Postgres `IS` is only for `NULL`, true and false. For the rest it is `IS DISTINCT FROM`."
#define TEXT_POSTGRES_IS_NOT AT_POSTGRES_IS_NOT, "In Postgres `IS` is only for `NULL`, true and false. For the rest it is `IS NOT DISTINCT FROM`."
#define TEXT_POSTGRES_KEYWORD AT_POSTGRES_KEYWORD, "%s is a keyword in Postgres. As a name it has quotes."
#define TEXT_POSTGRES_LIKE AT_POSTGRES_LIKE, "In Postgres capitals make a difference to `LIKE`, and none to `ILIKE`."
#define TEXT_POSTGRES_LIMIT AT_POSTGRES_LIMIT, "In Postgres only the number of rows follows `LIMIT`. How many are left out before them is `OFFSET`."
#define TEXT_POSTGRES_MATCH AT_POSTGRES_MATCH, "`MATCH` is `@@` in Postgres, and `to_tsquery` reads the search."
#define TEXT_POSTGRES_NEAR AT_POSTGRES_NEAR, "Postgres has no `NEAR`. `<3>` is exactly three words on, so each distance is written by itself, in both orders."
#define TEXT_POSTGRES_NEEDS_NO_NAME AT_POSTGRES_NEEDS_NO_NAME, "In Postgres a `SELECT` in `FROM` needs no name since version 16. Before that it did."
#define TEXT_POSTGRES_NO_NAMES AT_POSTGRES_NO_NAMES, "In `%1$s` Postgres doesn't have the names from `SELECT`, such as `%2$s`, so the expression is repeated."
#define TEXT_POSTGRES_NOT_GROUPED AT_POSTGRES_NOT_GROUPED, "`%s` is neither grouped nor counted. SQLite takes it from one of the rows. In Postgres this is an error."
#define TEXT_POSTGRES_NOTHING_YET AT_POSTGRES_NOTHING_YET, "The statement for Postgres is shown here as soon as SQLite can read yours."
#define TEXT_POSTGRES_NULL_FIRST AT_POSTGRES_NULL_FIRST, "`%s` can be NULL. NULL is sorted first in SQLite and last in Postgres, unless the statement says where."
#define TEXT_POSTGRES_NULL_LAST AT_POSTGRES_NULL_LAST, "`%s` can be NULL. NULL is sorted last in SQLite and first in Postgres, unless the statement says where."
#define TEXT_POSTGRES_ONE_EQUALS AT_POSTGRES_ONE_EQUALS, "In Postgres it is one `=`. Two are an error."
#define TEXT_POSTGRES_OR_IGNORE AT_POSTGRES_OR_IGNORE, "`OR IGNORE` is `ON CONFLICT DO NOTHING` in Postgres. SQLite has this, too."
#define TEXT_POSTGRES_PATH AT_POSTGRES_PATH, "In Postgres the name of a field follows an arrow, and no path."
#define TEXT_POSTGRES_QUOTED_NAME AT_POSTGRES_QUOTED_NAME, "In Postgres a name that needs quotes has double ones."
#define TEXT_POSTGRES_RANK AT_POSTGRES_RANK, "`ts_rank` is high where `%s` is low, so it has `DESC`. The 1 gives short texts more weight, as in SQLite. The order is similar, and can differ."
#define TEXT_POSTGRES_ROWID AT_POSTGRES_ROWID, "Postgres has no `rowid`. A table that needs a number for each row has a column for it."
#define TEXT_POSTGRES_SAME AT_POSTGRES_SAME, "The statement is the same in Postgres."
#define TEXT_POSTGRES_SAME_WEIGHT AT_POSTGRES_SAME_WEIGHT, "`'{1, 1, 1, 1}'` gives the title the same weight as the text. Without it the title has ten times as much."
#define TEXT_POSTGRES_SEARCH_IN_BRACKETS AT_POSTGRES_SEARCH_IN_BRACKETS, "In Postgres a table takes no search in brackets. It is written after `WHERE`."
#define TEXT_POSTGRES_SIGN_AND AT_POSTGRES_SIGN_AND, "`AND` is `&`"
#define TEXT_POSTGRES_SIGN_ANY AT_POSTGRES_SIGN_ANY, "`*` is `:*`"
#define TEXT_POSTGRES_SIGN_NOT AT_POSTGRES_SIGN_NOT, "`NOT` is `& !`"
#define TEXT_POSTGRES_SIGN_OR AT_POSTGRES_SIGN_OR, "`OR` is `|`"
#define TEXT_POSTGRES_SIGN_SIDE AT_POSTGRES_SIGN_SIDE, "side by side is `<->`"
#define TEXT_POSTGRES_SNIPPET AT_POSTGRES_SNIPPET, "`snippet` is `ts_headline` in Postgres, and selects its words by another rule."
#define TEXT_POSTGRES_STAR_SHOWS_INDEX AT_POSTGRES_STAR_SHOWS_INDEX, "With a star, Postgres shows the index as well: the words of the line, and their places."
#define TEXT_POSTGRES_STRING_AGG AT_POSTGRES_STRING_AGG, "`string_agg` only takes texts. `::text` converts a number to one."
#define TEXT_POSTGRES_T_OR_F AT_POSTGRES_T_OR_F, "Postgres shows `t` or `f`, and not 1 or 0."
#define TEXT_POSTGRES_TITLE_WEIGHT AT_POSTGRES_TITLE_WEIGHT, "In Postgres a title has ten times the weight of the text by default."
#define TEXT_POSTGRES_TO_NUMBER AT_POSTGRES_TO_NUMBER, "`::numeric` converts it to a number."
#define TEXT_POSTGRES_WEIGHTS AT_POSTGRES_WEIGHTS, "In Postgres a column is a weight: `A` is the %1$s, and `D` the %2$s."
#define TEXT_QUESTION_DISCARD AT_QUESTION_DISCARD, "Discard the changes to this line?"
#define TEXT_QUESTION_LEAVE AT_QUESTION_LEAVE, "Leave the program?"
#define TEXT_QUESTION_REMOVE AT_QUESTION_REMOVE, "Remove this from Scrubapped?"
#define TEXT_QUESTION_RESTORE AT_QUESTION_RESTORE, "Restore the original of this part?"
#define TEXT_QUESTION_RESTORE_ALL AT_QUESTION_RESTORE_ALL, "Restore the original of everything here?"
#define TEXT_QUESTION_STADIUM AT_QUESTION_STADIUM, "Go back to the stadium?"
#define TEXT_RESULT_DOCUMENTS_CHANGED AT_RESULT_DOCUMENTS_CHANGED, "%lld document changed", "%lld documents changed"
#define TEXT_RESULT_ERROR AT_RESULT_ERROR, "Error"
#define TEXT_RESULT_MORE_ROWS AT_RESULT_MORE_ROWS, "%lld more row. LIMIT returns fewer.", "%lld more rows. LIMIT returns fewer."
#define TEXT_RESULT_MORE_ROWS_HERE AT_RESULT_MORE_ROWS_HERE, "%lld more row", "%lld more rows"
#define TEXT_RESULT_NO_ROW_ADDED AT_RESULT_NO_ROW_ADDED, "No row added to %s"
#define TEXT_RESULT_NO_ROW_CHANGED AT_RESULT_NO_ROW_CHANGED, "No row changed in %s"
#define TEXT_RESULT_NO_ROW_DELETED AT_RESULT_NO_ROW_DELETED, "No row deleted from %s"
#define TEXT_RESULT_NO_ROWS AT_RESULT_NO_ROWS, "No rows"
#define TEXT_RESULT_ROWS AT_RESULT_ROWS, "%lld row", "%lld rows"
#define TEXT_RESULT_ROWS_ADDED AT_RESULT_ROWS_ADDED, "%lld row added to %s", "%lld rows added to %s"
#define TEXT_RESULT_ROWS_CHANGED AT_RESULT_ROWS_CHANGED, "%lld row changed in %s", "%lld rows changed in %s"
#define TEXT_RESULT_ROWS_DELETED AT_RESULT_ROWS_DELETED, "%lld row deleted from %s", "%lld rows deleted from %s"
#define TEXT_RESULT_SELECT_A_ROW AT_RESULT_SELECT_A_ROW, "Select a row to see all of its values."
#define TEXT_ROOM_ADD_A_READER AT_ROOM_ADD_A_READER, "To add a reader, start the program a second time."
#define TEXT_ROOM_ALL_CORRECT AT_ROOM_ALL_CORRECT, "All lines are as in the book. The next sheet can be opened."
#define TEXT_ROOM_BEFORE AT_ROOM_BEFORE, "Before"
#define TEXT_ROOM_BUSY AT_ROOM_BUSY, "Another reader is writing now. Try again."
#define TEXT_ROOM_CLOSED_BECAUSE AT_ROOM_CLOSED_BECAUSE, "The reading room is a file beside the log, and this file can't be written to. So the room is closed."
#define TEXT_ROOM_ENTER_SAVES AT_ROOM_ENTER_SAVES, "Enter saves the line, and Escape cancels the change."
#define TEXT_ROOM_HAS_CHANGED AT_ROOM_HAS_CHANGED, "%1$s has changed line %2$lld."
#define TEXT_ROOM_KEPT_BOTH AT_ROOM_KEPT_BOTH, "Both versions are kept, each with the name of its reader."
#define TEXT_ROOM_KEPT_THEIRS AT_ROOM_KEPT_THEIRS, "The other version stays."
#define TEXT_ROOM_KEPT_YOURS AT_ROOM_KEPT_YOURS, "Your version has replaced the other one, which you had seen."
#define TEXT_ROOM_LINE AT_ROOM_LINE, "Line %lld"
#define TEXT_ROOM_LINE_HAS_CHANGED AT_ROOM_LINE_HAS_CHANGED, "%1$s has changed this line since you opened it. It is now version %2$lld."
#define TEXT_ROOM_NO_CHANGE AT_ROOM_NO_CHANGE, "The line already has this text."
#define TEXT_ROOM_PROOF AT_ROOM_PROOF, "Proof"
#define TEXT_ROOM_PROOF_SHEET AT_ROOM_PROOF_SHEET, "%s. Proof sheet"
#define TEXT_ROOM_SAME_TEXT AT_ROOM_SAME_TEXT, "%s has saved the same text just before you. It is there once."
#define TEXT_ROOM_SAVED AT_ROOM_SAVED, "Line %1$lld is saved. It is version %2$lld."
#define TEXT_ROOM_THIS_IS_A_PROOF AT_ROOM_THIS_IS_A_PROOF, "This is a proof: a sheet that the printer has set, with his mistakes still in it. Select a line that has one, and correct it. The other readers at the table do the same, and everybody sees at once what is written."
#define TEXT_ROOM_THIS_IS_VERSION AT_ROOM_THIS_IS_VERSION, "This is version %lld. Enter the line as it should be."
#define TEXT_ROW_WHICH AT_ROW_WHICH, "Row %lld of %lld"
#define TEXT_SAYS_ALL_CORRECT AT_SAYS_ALL_CORRECT, "All lines are as in the book. Select Next sheet."
#define TEXT_SAYS_ALL_VALUES AT_SAYS_ALL_VALUES, "All values of row %lld. Select an arrow for another row."
#define TEXT_SAYS_ANOTHER_PRINTING AT_SAYS_ANOTHER_PRINTING, "Select an arrow for another printing, or Close to return to the list."
#define TEXT_SAYS_BOOKS AT_SAYS_BOOKS, "%lld book. Enter words and select Search, or select a book.", "%lld books. Enter words and select Search, or select a book."
#define TEXT_SAYS_CLOSE_TO_RETURN AT_SAYS_CLOSE_TO_RETURN, "Select Close to return to the list."
#define TEXT_SAYS_CORRECT AT_SAYS_CORRECT, "Correct. %s. Select Next to continue."
#define TEXT_SAYS_DESKTOP AT_SAYS_DESKTOP, "%1$s. %2$lld event in the log. Select an icon.", "%1$s. %2$lld events in the log. Select an icon."
#define TEXT_SAYS_DRAG_A_HEADER AT_SAYS_DRAG_A_HEADER, "Drag a header to move its window. Press it twice to return it."
#define TEXT_SAYS_DRAG_A_TAB AT_SAYS_DRAG_A_TAB, "Drag a tab to move its window, or with Shift to slide it. Press it twice to return it."
#define TEXT_SAYS_DRAG_THE_FIELD AT_SAYS_DRAG_THE_FIELD, "Drag the field to another place, or change its properties."
#define TEXT_SAYS_EDIT_THE_STATEMENT AT_SAYS_EDIT_THE_STATEMENT, "%s. Edit the statement and run it."
#define TEXT_SAYS_ENTER_A_STATEMENT AT_SAYS_ENTER_A_STATEMENT, "Enter a statement and select Run."
#define TEXT_SAYS_ENTER_KEEPS AT_SAYS_ENTER_KEEPS, "Enter the text. Enter keeps it, and Escape cancels."
#define TEXT_SAYS_ENTER_OR_SELECT_A_TABLE AT_SAYS_ENTER_OR_SELECT_A_TABLE, "Enter a statement and select Run, or select a table."
#define TEXT_SAYS_ENTER_WORDS AT_SAYS_ENTER_WORDS, "Enter words and select Search."
#define TEXT_SAYS_FILTERED AT_SAYS_FILTERED, "%1$s. Filter: %2$s. Clear shows all events."
#define TEXT_SAYS_HAS_AN_ERROR AT_SAYS_HAS_AN_ERROR, "The statement has an error. Change it and select Run."
#define TEXT_SAYS_IS_AN_EXAMPLE AT_SAYS_IS_AN_EXAMPLE, "The statement is an example. Select Run to run it."
#define TEXT_SAYS_KEYS_IN_A_LIST AT_SAYS_KEYS_IN_A_LIST, "Up and Down select. Left and Right change the value."
#define TEXT_SAYS_KEYS_IN_A_SCENE AT_SAYS_KEYS_IN_A_SCENE, "Up and Down select a part. With Shift they move the field."
#define TEXT_SAYS_KEYS_IN_THE_BUILDER AT_SAYS_KEYS_IN_THE_BUILDER, "Tab goes to the next window. The arrows select and change."
#define TEXT_SAYS_LINE_AND_VERSION AT_SAYS_LINE_AND_VERSION, "Line %1$lld, version %2$lld. Enter the text and select Save."
#define TEXT_SAYS_LINES_FOUND AT_SAYS_LINES_FOUND, "%lld line found. Select a line to read the text.", "%lld lines found. Select a line to read the text."
#define TEXT_SAYS_LINES_LEFT AT_SAYS_LINES_LEFT, "%lld line isn't correct yet. Select it.", "%lld lines aren't correct yet. Select a line."
#define TEXT_SAYS_MELODY_BEGINS AT_SAYS_MELODY_BEGINS, "%1$sMelody: %2$s. It is looked for from %3$lld notes on."
#define TEXT_SAYS_MELODY_FOUND AT_SAYS_MELODY_FOUND, "%1$sMelody: %2$s. %3$lld place, with one mistake at most. Clear shows all notes.", "%1$sMelody: %2$s. %3$lld places, with one mistake at most. Clear shows all notes."
#define TEXT_SAYS_MELODY_NOT_FOUND AT_SAYS_MELODY_NOT_FOUND, "%1$sMelody: %2$s. It isn't in this piece, not even with one mistake."
#define TEXT_SAYS_NEXT AT_SAYS_NEXT, "%s. Select Next to continue."
#define TEXT_SAYS_NO_LINES AT_SAYS_NO_LINES, "No lines found. Enter other words and select Search."
#define TEXT_SAYS_NO_STATISTICS AT_SAYS_NO_STATISTICS, "No statistics."
#define TEXT_SAYS_NOT_CORRECT AT_SAYS_NOT_CORRECT, "Not correct. %s. Change the statement."
#define TEXT_SAYS_NOT_SAVED AT_SAYS_NOT_SAVED, "The log can't be saved. It is deleted when you leave the program."
#define TEXT_SAYS_NOTES_FILTERED AT_SAYS_NOTES_FILTERED, "%1$lld of %2$lld notes. Filter: %3$s. Clear shows all notes."
#define TEXT_SAYS_PIECE AT_SAYS_PIECE, "%1$lld notes in %2$lld bars, in %3$s. Scroll, or press the arrows, to go from note to note."
#define TEXT_SAYS_PIECE_WITH_AUTHOR AT_SAYS_PIECE_WITH_AUTHOR, "%1$s, %2$lld, in %3$s. %4$lld notes in %5$lld bars. Scroll, or press the arrows, to go from note to note."
#define TEXT_SAYS_PRESS_IN_THE_GAME AT_SAYS_PRESS_IN_THE_GAME, "%s. Press in the game to play on from there."
#define TEXT_SAYS_QUESTIONS_ANSWERED AT_SAYS_QUESTIONS_ANSWERED, "%1$lld of %2$lld questions answered. Select a note to open it."
#define TEXT_SAYS_ROOM_CLOSED AT_SAYS_ROOM_CLOSED, "The room is closed."
#define TEXT_SAYS_SELECT_A_CHART AT_SAYS_SELECT_A_CHART, "Select a table or a chart. SQL shows its statement. Edit changes it."
#define TEXT_SAYS_SELECT_A_FIELD AT_SAYS_SELECT_A_FIELD, "Select the field to filter by."
#define TEXT_SAYS_SELECT_A_PART AT_SAYS_SELECT_A_PART, "Select a part of the scene to change its properties."
#define TEXT_SAYS_SELECT_A_ROW AT_SAYS_SELECT_A_ROW, "%s. Select a row to see all of its values."
#define TEXT_SAYS_SELECT_A_TOPIC AT_SAYS_SELECT_A_TOPIC, "Select a topic, or Close."
#define TEXT_SAYS_SELECT_A_VALUE AT_SAYS_SELECT_A_VALUE, "Select the value to filter by."
#define TEXT_SAYS_SELECT_CONTENTS AT_SAYS_SELECT_CONTENTS, "Select Contents for all topics, or Close."
#define TEXT_SAYS_SELECT_WHAT AT_SAYS_SELECT_WHAT, "Select what is to be changed."
#define TEXT_SAYS_SESSION_AFTER AT_SAYS_SESSION_AFTER, "Session %lld, after %.1f seconds of the game"
#define TEXT_SAYS_SESSION_DIVERGES AT_SAYS_SESSION_DIVERGES, "Session %1$lld diverges from session %2$lld. Stop ends it."
#define TEXT_SAYS_STEP AT_SAYS_STEP, "Step %1$lld of %2$lld"
#define TEXT_SAYS_STREAM AT_SAYS_STREAM, "%s. Scroll to go back in time."
#define TEXT_SAYS_STREAM_FILTERED AT_SAYS_STREAM_FILTERED, "%1$s. Filter: %2$s. New ones are added as they happen. Clear shows all events."
#define TEXT_SAYS_STREAM_LATEST AT_SAYS_STREAM_LATEST, "%1$s, of which these are the latest %2$lld. Scroll to go back in time."
#define TEXT_SAYS_TEXTS_OF_A_BOOK AT_SAYS_TEXTS_OF_A_BOOK, "%1$s. %2$lld text. Select one to read it.", "%1$s. %2$lld texts. Select one to read it."
#define TEXT_SAYS_TWO_HAVE_CHANGED AT_SAYS_TWO_HAVE_CHANGED, "Two readers have changed line %lld. Select which version to use."
#define TEXT_SESSION_WHICH AT_SESSION_WHICH, "Session %lld"
#define TEXT_SHELF_MORE_LINES AT_SHELF_MORE_LINES, "%lld more line. More words find fewer.", "%lld more lines. More words find fewer."
#define TEXT_SHELF_NO_WORD AT_SHELF_NO_WORD, "Enter at least one word."
#define TEXT_SHELF_NOTHING AT_SHELF_NOTHING, "No line on the shelf matches."
#define TEXT_STREAM_NOW AT_STREAM_NOW, "Now"
#define TEXT_STREAM_OPEN_QUESTION AT_STREAM_OPEN_QUESTION, "%1$s, question %2$lld"
#define TEXT_STREAM_QUESTION AT_STREAM_QUESTION, "Question %1$lld of %2$lld. No answer yet."
#define TEXT_STREAM_QUESTIONS_LEFT AT_STREAM_QUESTIONS_LEFT, "%1$lld of %2$lld questions without an answer"
#define TEXT_TABLE_ANALYTICS AT_TABLE_ANALYTICS, "The events. Each row is one."
#define TEXT_TABLE_FIELD AT_TABLE_FIELD, "The properties of each kind of event."
#define TEXT_TABLE_GAME AT_TABLE_GAME, "The games."
#define TEXT_TABLE_KIND AT_TABLE_KIND, "The kinds of events."
#define TEXT_TABLE_SESSION AT_TABLE_SESSION, "The sessions of the games."
#define TEXT_TABLE_STORY AT_TABLE_STORY, "The events, each as a sentence."
#define TEXT_TABLE_UI AT_TABLE_UI, "The documents of the interface. UPDATE changes them."
#define TEXT_VALUE_NO AT_VALUE_NO, "No"
#define TEXT_VALUE_YES AT_VALUE_YES, "Yes"
#define TEXT_WHICH_OF AT_WHICH_OF, "%lld of %lld"
#define TEXT_WINDOW_PREVIEW AT_WINDOW_PREVIEW, "Preview"
#define TEXT_WINDOW_PROPERTIES_NAME AT_WINDOW_PROPERTIES_NAME, "Properties"
#define TEXT_WINDOW_STREAMS_NAME AT_WINDOW_STREAMS_NAME, "Streams"

#endif
