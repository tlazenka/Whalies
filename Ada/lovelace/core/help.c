#include "help.h"

#include <stdio.h>
#include <string.h>

#define LEFT "\xe2\x86\x90"
#define RIGHT "\xe2\x86\x92"
#define NONE {0, NULL}

static const help_page pages[HELP_TOPICS] = {
    [HELP_CONTENTS] = {.name = {TEXT_HELP_CONTENTS_NAME}},

    /* ---- everywhere ---- */

    [HELP_DESKTOP] = {
        .group = {TEXT_HELP_GROUP_GENERAL}, .name = {TEXT_HELP_DESKTOP_NAME},
        .is = {TEXT_HELP_DESKTOP_IS},
        .lines = {
            {{AS_IT_IS("?")}, {TEXT_KEY_CTRL_QUESTION_MARK}, {TEXT_HELP_DESKTOP_CONTENTS}, ALWAYS},
            {{TEXT_COMMAND_END_SESSION}, {TEXT_KEY_CTRL_L}, {TEXT_HELP_DESKTOP_END_SESSION}, WITH_USERS},
            {{TEXT_COMMAND_LEAVE}, NONE, {TEXT_HELP_DESKTOP_LEAVE}, WITH_LEAVE},
            {{AS_IT_IS("\xe2\x99\xaa")}, NONE, {TEXT_HELP_DESKTOP_MUSIC}, ALWAYS},
            {{TEXT_HELP_THING_KEYBOARD_SIGN}, NONE, {TEXT_HELP_DESKTOP_KEYBOARD_SIGN}, ALWAYS},
            {NONE, {TEXT_KEY_F1_AND_ON}, {TEXT_HELP_DESKTOP_F1_AND_ON}, ALWAYS},
            {NONE, {TEXT_KEY_ARROWS_ENTER}, {TEXT_HELP_DESKTOP_ARROWS_ENTER}, ALWAYS},
            {NONE, {TEXT_KEY_ESC}, {TEXT_HELP_DESKTOP_ESC}, WITH_LEAVE},
            {NONE, {TEXT_KEY_ESC}, {TEXT_HELP_ANY_CLOSE}, WITHOUT_LEAVE}},
        .near = {HELP_HUNG, HELP_LOGON, HELP_WINDOWS, HELP_KEYBOARD}},
    [HELP_HUNG] = {
        .name = {TEXT_HELP_PICTURE_NAME},
        .is = {TEXT_HELP_PICTURE_IS},
        .lines = {
            {{TEXT_HELP_THING_SOURCES}, NONE, {TEXT_HELP_PICTURE_SOURCES}, ALWAYS}},
        .near = {HELP_DESKTOP, HELP_WINDOWS, HELP_SHELF}},
    [HELP_LOGON] = {
        .name = {TEXT_HELP_LOGON_NAME},
        .is = {TEXT_HELP_LOGON_IS},
        .lines = {
            {{TEXT_HELP_THING_A_NAME}, {TEXT_KEY_UP_DOWN}, {TEXT_HELP_LOGON_A_NAME}, ALWAYS},
            {{TEXT_COMMAND_START}, {TEXT_KEY_ENTER}, {TEXT_HELP_LOGON_START}, ALWAYS},
            {{TEXT_COMMAND_CANCEL}, {TEXT_KEY_ESC}, {TEXT_HELP_LOGON_CANCEL}, ALWAYS}},
        .near = {HELP_DESKTOP, HELP_WINDOWS}},
    [HELP_WINDOWS] = {
        .name = {TEXT_HELP_WINDOWS_NAME},
        .is = {TEXT_HELP_WINDOWS_IS},
        .lines = {
            {{AS_IT_IS("?")}, NONE, {TEXT_HELP_WINDOWS_CONTENTS}, ALWAYS},
            {{TEXT_COMMAND_CLOSE}, {TEXT_KEY_ESC}, {TEXT_HELP_ANY_CLOSE}, ALWAYS},
            {{TEXT_HELP_THING_HEADER}, NONE, {TEXT_HELP_WINDOWS_HEADER}, ALWAYS},
            {{TEXT_HELP_THING_SCROLL_BAR}, NONE, {TEXT_HELP_WINDOWS_SCROLL_BAR}, ALWAYS}},
        .near = {HELP_DESKTOP, HELP_UNDO}},
    [HELP_KEYBOARD] = {
        .name = {TEXT_HELP_KEYBOARD_NAME},
        .is = {TEXT_HELP_KEYBOARD_IS},
        .lines = {
            {{TEXT_HELP_THING_KEYBOARD_SIGN}, NONE, {TEXT_HELP_KEYBOARD_KEYBOARD_SIGN}, ALWAYS},
            {{AS_IT_IS("1 *")}, NONE, {TEXT_HELP_KEYBOARD_SIGNS}, ALWAYS},
            {{TEXT_HELP_THING_WORDS}, {TEXT_KEY_TAB}, {TEXT_HELP_ANY_WORDS}, ALWAYS},
            {NONE, {TEXT_KEY_SHIFT_ENTER}, {TEXT_HELP_ANY_NEW_LINE}, ALWAYS},
            {NONE, {TEXT_KEY_CTRL_A_C_X_V}, {TEXT_HELP_KEYBOARD_CTRL_A_C_X_V}, ALWAYS},
            {NONE, {TEXT_KEY_CTRL_Z_CTRL_Y}, {TEXT_HELP_KEYBOARD_CTRL_Z_CTRL_Y}, ALWAYS},
            {NONE, {TEXT_KEY_CTRL}, {TEXT_HELP_KEYBOARD_CTRL}, ALWAYS}},
        .near = {HELP_UNDO, HELP_ENGINE}},
    [HELP_UNDO] = {
        .name = {TEXT_HELP_UNDO_NAME}, .title = {TEXT_HELP_UNDO_TITLE},
        .is = {TEXT_HELP_UNDO_IS},
        .lines = {
            {{TEXT_COMMAND_UNDO}, {TEXT_KEY_CTRL_Z}, {TEXT_HELP_UNDO_UNDO}, ALWAYS},
            {{TEXT_COMMAND_REDO}, {TEXT_KEY_CTRL_Y}, {TEXT_HELP_UNDO_REDO}, ALWAYS},
            {{TEXT_HELP_THING_HANDLE}, NONE, {TEXT_HELP_UNDO_HANDLE}, ALWAYS}},
        .near = {HELP_ENGINE, HELP_SCENE, HELP_CHECKPOINTS}},
    [HELP_HELP] = {
        .name = {TEXT_HELP_HELP_NAME},
        .is = {TEXT_HELP_HELP_IS},
        .lines = {
            {{TEXT_COMMAND_CONTENTS}, NONE, {TEXT_HELP_HELP_CONTENTS}, ALWAYS},
            {{TEXT_COMMAND_PREVIOUS}, NONE, {TEXT_HELP_HELP_PREVIOUS}, ALWAYS},
            {{TEXT_COMMAND_CLOSE}, {TEXT_KEY_ESC}, {TEXT_HELP_HELP_CLOSE}, ALWAYS},
            {NONE, {TEXT_KEY_CTRL_QUESTION_MARK}, {TEXT_HELP_HELP_CTRL_QUESTION_MARK}, ALWAYS},
            {NONE, {TEXT_KEY_ARROWS_ENTER}, {TEXT_HELP_HELP_ARROWS_ENTER}, ALWAYS},
            {NONE, {TEXT_KEY_PAGE_UP_PAGE_DOWN}, {TEXT_HELP_HELP_PAGE_UP_PAGE_DOWN}, ALWAYS}},
        .near = {HELP_WINDOWS}},

    /* ---- a lesson, and the Engine ---- */

    [HELP_NOTES] = {
        .group = {TEXT_HELP_GROUP_NOTES_AND_ENGINE}, .name = {TEXT_HELP_NOTES_NAME},
        .is = {TEXT_HELP_NOTES_IS},
        .lines = {
            {{TEXT_COMMAND_CLOSE}, {TEXT_KEY_ESC}, {TEXT_HELP_NOTES_CLOSE}, ALWAYS},
            {NONE, {TEXT_KEY_ARROWS_ENTER}, {TEXT_HELP_NOTES_ARROWS_ENTER}, ALWAYS}},
        .near = {HELP_NOTE, HELP_QUOTATION}},
    [HELP_NOTE] = {
        .name = {TEXT_HELP_NOTE_NAME},
        .is = {TEXT_HELP_NOTE_IS},
        .lines = {
            {{TEXT_HELP_THING_CIRCLES}, NONE, {TEXT_HELP_NOTE_CIRCLES}, ALWAYS},
            {{TEXT_COMMAND_CLOSE}, {TEXT_KEY_ESC}, {TEXT_HELP_NOTE_CLOSE}, ALWAYS}},
        .near = {HELP_SQL, HELP_RESULT, HELP_NOTES}},
    [HELP_SQL] = {
        .name = {TEXT_HELP_SQL_NAME},
        .is = {TEXT_HELP_SQL_IS},
        .lines = {
            {{TEXT_COMMAND_RUN}, {TEXT_KEY_ENTER}, {TEXT_HELP_SQL_RUN}, ALWAYS},
            {{TEXT_COMMAND_NEXT}, {TEXT_KEY_ENTER}, {TEXT_HELP_SQL_NEXT}, ALWAYS},
            {{TEXT_COMMAND_HINT}, {AS_IT_IS("F7")}, {TEXT_HELP_SQL_HINT}, ALWAYS},
            {{TEXT_COMMAND_NEXT_HINT}, {AS_IT_IS("F7")}, {TEXT_HELP_SQL_NEXT_HINT}, ALWAYS},
            {{TEXT_COMMAND_POSTGRES}, {AS_IT_IS("F10")}, {TEXT_HELP_ANY_POSTGRES}, WITH_POSTGRES},
            {{TEXT_HELP_THING_WORDS}, {TEXT_KEY_TAB}, {TEXT_HELP_ANY_WORDS}, ALWAYS},
            {NONE, {TEXT_KEY_SHIFT_ENTER}, {TEXT_HELP_ANY_NEW_LINE}, ALWAYS}},
        .near = {HELP_NOTE, HELP_RESULT, HELP_UNDO, HELP_KEYBOARD, HELP_POSTGRES}},
    [HELP_ENGINE] = {
        .name = {TEXT_HELP_ENGINE_NAME},
        .is = {TEXT_HELP_ENGINE_IS},
        .lines = {
            {{TEXT_COMMAND_RUN}, {TEXT_KEY_ENTER}, {TEXT_HELP_ENGINE_RUN}, ALWAYS},
            {{TEXT_COMMAND_PREVIOUS}, {TEXT_KEY_CTRL_P}, {TEXT_HELP_ENGINE_PREVIOUS}, ALWAYS},
            {{TEXT_COMMAND_CLEAR}, NONE, {TEXT_HELP_ENGINE_CLEAR}, ALWAYS},
            {{TEXT_COMMAND_POSTGRES}, {AS_IT_IS("F10")}, {TEXT_HELP_ANY_POSTGRES}, WITH_POSTGRES},
            {{TEXT_COMMAND_CLOSE}, {TEXT_KEY_ESC}, {TEXT_HELP_ENGINE_CLOSE}, ALWAYS},
            {{TEXT_HELP_THING_WORDS}, {TEXT_KEY_TAB}, {TEXT_HELP_ANY_WORDS}, ALWAYS},
            {NONE, {TEXT_KEY_SHIFT_ENTER}, {TEXT_HELP_ANY_NEW_LINE}, ALWAYS}},
        .near = {HELP_TABLES, HELP_RESULT, HELP_UNDO, HELP_KEYBOARD, HELP_POSTGRES}},
    [HELP_POSTGRES] = {
        .name = {TEXT_HELP_POSTGRES_NAME},
        .is = {TEXT_HELP_POSTGRES_IS},
        .lines = {
            {{TEXT_COMMAND_COPY}, NONE, {TEXT_HELP_POSTGRES_COPY}, ALWAYS},
            {{TEXT_COMMAND_CLOSE}, NONE, {TEXT_HELP_POSTGRES_CLOSE}, ALWAYS}},
        .near = {HELP_SQL, HELP_ENGINE}},
    [HELP_TABLES] = {
        .name = {TEXT_HELP_TABLES_NAME},
        .is = {TEXT_HELP_TABLES_IS},
        .near = {HELP_ENGINE}},
    [HELP_RESULT] = {
        .name = {TEXT_HELP_RESULT_NAME},
        .is = {TEXT_HELP_RESULT_IS},
        .lines = {
            {{TEXT_COMMAND_ADD_TO_SCRUBAPPED}, NONE, {TEXT_HELP_RESULT_ADD_TO_SCRUBAPPED}, WITH_SCRUBAPPED},
            {NONE, {TEXT_KEY_PAGE_UP_PAGE_DOWN}, {TEXT_HELP_RESULT_PAGE_UP_PAGE_DOWN}, ALWAYS}},
        .near = {HELP_ROW, HELP_PAINTING, HELP_TEXT, HELP_TUNE, HELP_SCRUBAPPED}},
    [HELP_ROW] = {
        .name = {TEXT_HELP_ROW_NAME},
        .is = {TEXT_HELP_ROW_IS},
        .lines = {
            {{AS_IT_IS(LEFT)}, {TEXT_KEY_UP}, {TEXT_HELP_ROW_PREVIOUS}, ALWAYS},
            {{AS_IT_IS(RIGHT)}, {TEXT_KEY_DOWN}, {TEXT_HELP_ROW_NEXT}, ALWAYS},
            {{TEXT_COMMAND_CLOSE}, {TEXT_KEY_ESC}, {TEXT_HELP_ANY_CLOSE}, ALWAYS}},
        .near = {HELP_RESULT}},
    [HELP_PAINTING] = {
        .name = {TEXT_HELP_PAINTING_NAME},
        .is = {TEXT_HELP_PAINTING_IS},
        .near = {HELP_RESULT}},
    [HELP_TUNE] = {
        .name = {TEXT_HELP_TUNE_NAME},
        .is = {TEXT_HELP_TUNE_IS},
        .lines = {
            {{TEXT_COMMAND_PLAY}, {AS_IT_IS("F9")}, {TEXT_HELP_TUNE_PLAY}, ALWAYS},
            {{TEXT_COMMAND_OPEN}, {AS_IT_IS("F8")}, {TEXT_HELP_TUNE_OPEN}, ALWAYS}},
        .near = {HELP_RESULT, HELP_MUSIC, HELP_DESKTOP}},
    [HELP_QUOTATION] = {
        .name = {TEXT_HELP_QUOTATION_NAME},
        .is = {TEXT_HELP_QUOTATION_IS},
        .near = {HELP_NOTES}},

    /* ---- the log ---- */

    [HELP_PLAYED] = {
        .group = {TEXT_HELP_GROUP_LOG}, .name = {TEXT_DESK_WHALEY},
        .is = {TEXT_HELP_PLAYED_IS},
        .lines = {
            {{TEXT_HELP_THING_A_PRESS}, NONE, {TEXT_HELP_PLAYED_A_PRESS}, ALWAYS},
            {{TEXT_HELP_THING_A_BUBBLE}, NONE, {TEXT_HELP_PLAYED_A_BUBBLE}, ALWAYS},
            {{TEXT_HELP_THING_TOP_LINE}, NONE, {TEXT_HELP_PLAYED_TOP_LINE}, ALWAYS},
            {{TEXT_COMMAND_CLOSE}, {TEXT_KEY_ESC}, {TEXT_HELP_ANY_CLOSE}, ALWAYS}},
        .near = {HELP_GAME, HELP_STREAM, HELP_DESKTOP}},
    [HELP_RIDE] = {
        .name = {TEXT_DESK_CLOONEY},
        .is = {TEXT_HELP_RIDE_IS},
        .lines = {
            {{TEXT_HELP_THING_A_PRESS}, NONE, {TEXT_HELP_RIDE_A_PRESS}, ALWAYS},
            {{TEXT_HELP_THING_A_BUBBLE}, NONE, {TEXT_HELP_RIDE_A_BUBBLE}, ALWAYS},
            {{TEXT_HELP_THING_JUMBOTRON}, NONE, {TEXT_HELP_RIDE_JUMBOTRON}, ALWAYS},
            {NONE, {AS_IT_IS("F")}, {TEXT_HELP_RIDE_F}, ALWAYS},
            {NONE, {AS_IT_IS("W")}, {TEXT_HELP_RIDE_W}, ALWAYS},
            {NONE, {AS_IT_IS("[ ]")}, {TEXT_HELP_RIDE_BRACKETS}, ALWAYS},
            {{TEXT_COMMAND_CLOSE}, {TEXT_KEY_ESC}, {TEXT_HELP_ANY_CLOSE}, ALWAYS}},
        .near = {HELP_PLAYED, HELP_DESKTOP, HELP_WINDOWS}},
    [HELP_EXPLORER] = {
        .name = {TEXT_HELP_EXPLORER_NAME},
        .is = {TEXT_HELP_EXPLORER_IS},
        .lines = {
            {{TEXT_COMMAND_FILTER}, {AS_IT_IS("F")}, {TEXT_HELP_EXPLORER_FILTER}, ALWAYS},
            {{TEXT_COMMAND_CLEAR}, {AS_IT_IS("C")}, {TEXT_HELP_ANY_CLEAR}, ALWAYS},
            {{TEXT_COMMAND_SQL}, {AS_IT_IS("S")}, {TEXT_HELP_EXPLORER_SQL}, WITH_ENGINE},
            {{TEXT_COMMAND_STREAM}, {AS_IT_IS("T")}, {TEXT_HELP_EXPLORER_STREAM}, ALWAYS},
            {{TEXT_COMMAND_EDIT}, {AS_IT_IS("E")}, {TEXT_HELP_ANY_EDIT}, WITH_BUILDER},
            {{TEXT_COMMAND_CLOSE}, {TEXT_KEY_ESC}, {TEXT_HELP_ANY_CLOSE_THE_EXPLORER}, ALWAYS},
            {{AS_IT_IS(LEFT)}, NONE, {TEXT_HELP_EXPLORER_PREVIOUS}, WITH_PAGES},
            {{AS_IT_IS(RIGHT)}, NONE, {TEXT_HELP_EXPLORER_NEXT}, WITH_PAGES},
            {NONE, {TEXT_KEY_UP_DOWN}, {TEXT_HELP_EXPLORER_UP_DOWN}, ALWAYS},
            {NONE, {TEXT_KEY_RIGHT}, {TEXT_HELP_ANY_TO_THE_VALUES}, ALWAYS},
            {NONE, {TEXT_KEY_ENTER}, {TEXT_HELP_EXPLORER_ENTER}, ALWAYS}},
        .near = {HELP_EVENT, HELP_FILTER, HELP_ENGINE, HELP_STREAM}},
    [HELP_STREAM] = {
        .name = {TEXT_HELP_STREAM_NAME},
        .is = {TEXT_HELP_STREAM_IS},
        .lines = {
            {{TEXT_COMMAND_FILTER}, {AS_IT_IS("F")}, {TEXT_HELP_STREAM_FILTER}, ALWAYS},
            {{TEXT_COMMAND_CLEAR}, {AS_IT_IS("C")}, {TEXT_HELP_ANY_CLEAR}, ALWAYS},
            {{TEXT_COMMAND_SUMMARY}, {AS_IT_IS("M")}, {TEXT_HELP_STREAM_SUMMARY}, WITH_ENGINE},
            {{TEXT_COMMAND_SQL}, {AS_IT_IS("S")}, {TEXT_HELP_STREAM_SQL}, WITH_ENGINE},
            {{TEXT_COMMAND_LIST}, {AS_IT_IS("L")}, {TEXT_HELP_STREAM_LIST}, ALWAYS},
            {{TEXT_COMMAND_EDIT}, {AS_IT_IS("E")}, {TEXT_HELP_ANY_EDIT}, WITH_BUILDER},
            {{TEXT_COMMAND_OPEN}, {TEXT_KEY_ENTER}, {TEXT_HELP_STREAM_OPEN}, WITH_ENGINE},
            {{TEXT_COMMAND_CLOSE}, {TEXT_KEY_ESC}, {TEXT_HELP_ANY_CLOSE_THE_EXPLORER}, ALWAYS},
            {NONE, {TEXT_KEY_UP_DOWN}, {TEXT_HELP_STREAM_UP_DOWN}, ALWAYS},
            {NONE, {TEXT_KEY_HOME_END}, {TEXT_HELP_STREAM_HOME_END}, ALWAYS},
            {NONE, {TEXT_KEY_RIGHT}, {TEXT_HELP_ANY_TO_THE_VALUES}, ALWAYS}},
        .near = {HELP_GAME, HELP_EXPLORER, HELP_EVENT, HELP_FILTER, HELP_ENGINE}},
    [HELP_GAME] = {
        .name = {TEXT_HELP_GAME_NAME}, .title = {TEXT_HELP_GAME_TITLE},
        .is = {TEXT_HELP_GAME_IS},
        .lines = {
            {{TEXT_COMMAND_PLAY}, {AS_IT_IS("P")}, {TEXT_HELP_GAME_PLAY}, ALWAYS},
            {{TEXT_COMMAND_STOP}, {AS_IT_IS("P")}, {TEXT_HELP_ANY_STOP}, ALWAYS},
            {{TEXT_COMMAND_OTHER}, {AS_IT_IS("O")}, {TEXT_HELP_GAME_OTHER}, ALWAYS},
            {{TEXT_COMMAND_EVENTS}, {AS_IT_IS("V")}, {TEXT_HELP_GAME_EVENTS}, ALWAYS},
            {{TEXT_COMMAND_CLOSE}, {TEXT_KEY_ESC}, {TEXT_HELP_GAME_CLOSE}, ALWAYS},
            {{TEXT_HELP_THING_LINE_OF_A_STREAM}, NONE, {TEXT_HELP_GAME_LINE_OF_A_STREAM}, ALWAYS},
            {NONE, {AS_IT_IS(", .")}, {TEXT_HELP_GAME_BY_ONE_TICK}, ALWAYS}},
        .near = {HELP_STREAM, HELP_EVENT}},
    [HELP_EVENT] = {
        .name = {TEXT_HELP_EVENT_NAME}, .title = {TEXT_HELP_EVENT_TITLE},
        .is = {TEXT_HELP_EVENT_IS},
        .lines = {{{TEXT_COMMAND_EDIT}, {AS_IT_IS("E")}, {TEXT_HELP_ANY_EDIT}, ALWAYS}},
        .near = {HELP_EXPLORER, HELP_FILTER, HELP_SCENE}},
    [HELP_FILTER] = {
        .name = {TEXT_HELP_FILTER_NAME},
        .is = {TEXT_HELP_FILTER_IS},
        .lines = {
            {{TEXT_COMMAND_CLOSE}, {TEXT_KEY_ESC}, {TEXT_HELP_FILTER_CLOSE}, ALWAYS},
            {NONE, {TEXT_KEY_ARROWS_ENTER}, {TEXT_HELP_FILTER_ARROWS_ENTER}, ALWAYS}},
        .near = {HELP_EXPLORER, HELP_EVENT}},
    [HELP_SCRUBAPPED] = {
        .name = {TEXT_HELP_SCRUBAPPED_NAME},
        .is = {TEXT_HELP_SCRUBAPPED_IS},
        .lines = {
            {{TEXT_COMMAND_EDIT}, {AS_IT_IS("E")}, {TEXT_HELP_SCRUBAPPED_EDIT}, ALWAYS},
            {{TEXT_COMMAND_SQL}, {AS_IT_IS("S")}, {TEXT_HELP_SCRUBAPPED_SQL}, ALWAYS},
            {{TEXT_COMMAND_CLOSE}, {TEXT_KEY_ESC}, {TEXT_HELP_SCRUBAPPED_CLOSE}, ALWAYS},
            {NONE, {TEXT_KEY_ARROWS}, {TEXT_HELP_SCRUBAPPED_ARROWS}, ALWAYS},
            {NONE, {TEXT_KEY_PAGE_UP_PAGE_DOWN}, {TEXT_HELP_SCRUBAPPED_PAGE_UP_PAGE_DOWN}, ALWAYS}},
        .near = {HELP_ENGINE, HELP_SCENE}},

    /* ---- the Builder ---- */

    [HELP_SCENES] = {
        .group = {TEXT_HELP_GROUP_BUILDER}, .name = {TEXT_HELP_SCENES_NAME},
        .is = {TEXT_HELP_SCENES_IS},
        .lines = {
            {{TEXT_COMMAND_NEW_TABLE}, NONE, {TEXT_HELP_SCENES_NEW_TABLE}, ALWAYS},
            {{TEXT_COMMAND_RESTORE_ALL}, NONE, {TEXT_HELP_SCENES_RESTORE_ALL}, ALWAYS},
            {{TEXT_COMMAND_CLOSE}, NONE, {TEXT_HELP_SCENES_CLOSE}, ALWAYS},
            {NONE, {TEXT_KEY_TAB}, {TEXT_HELP_ANY_NEXT_WINDOW}, ALWAYS},
            {NONE, {TEXT_KEY_UP_DOWN}, {TEXT_HELP_SCENES_UP_DOWN}, ALWAYS},
            {NONE, {TEXT_KEY_DELETE}, {TEXT_HELP_SCENES_DELETE}, ALWAYS}},
        .near = {HELP_SCENE, HELP_PART, HELP_CHECKPOINTS, HELP_SCRUBAPPED}},
    [HELP_SCENE] = {
        .name = {TEXT_HELP_SCENE_NAME},
        .is = {TEXT_HELP_SCENE_IS},
        .lines = {
            {{TEXT_COMMAND_SQL}, {AS_IT_IS("S")}, {TEXT_HELP_SCENE_SQL}, ALWAYS},
            {{TEXT_COMMAND_CLOSE}, {TEXT_KEY_ESC}, {TEXT_HELP_SCENE_CLOSE}, ALWAYS},
            {{TEXT_HELP_THING_FIELDS}, NONE, {TEXT_HELP_SCENE_FIELDS}, ALWAYS},
            {NONE, {TEXT_KEY_TAB}, {TEXT_HELP_ANY_NEXT_WINDOW}, ALWAYS},
            {NONE, {TEXT_KEY_UP_DOWN}, {TEXT_HELP_SCENE_UP_DOWN}, ALWAYS},
            {NONE, {TEXT_KEY_ENTER}, {TEXT_HELP_SCENE_ENTER}, ALWAYS}},
        .near = {HELP_PART, HELP_SCENES, HELP_UNDO}},
    [HELP_PART] = {
        .name = {TEXT_HELP_PART_NAME}, .title = {TEXT_HELP_PART_TITLE},
        .is = {TEXT_HELP_PART_IS},
        .lines = {
            {{TEXT_COMMAND_RESTORE}, NONE, {TEXT_HELP_PART_RESTORE}, ALWAYS},
            {{TEXT_COMMAND_REMOVE}, NONE, {TEXT_HELP_PART_REMOVE}, ALWAYS},
            {NONE, {TEXT_KEY_UP_DOWN}, {TEXT_HELP_PART_UP_DOWN}, ALWAYS},
            {NONE, {TEXT_KEY_LEFT_RIGHT}, {TEXT_HELP_PART_LEFT_RIGHT}, ALWAYS},
            {NONE, {TEXT_KEY_ENTER}, {TEXT_HELP_PART_ENTER}, ALWAYS},
            {NONE, {TEXT_KEY_DELETE}, {TEXT_HELP_PART_DELETE}, ALWAYS}},
        .near = {HELP_SCENE, HELP_UNDO}},
    [HELP_CHECKPOINTS] = {
        .name = {TEXT_HELP_CHECKPOINTS_NAME},
        .is = {TEXT_HELP_CHECKPOINTS_IS},
        .lines = {
            {{TEXT_COMMAND_SAVE_CHECKPOINT}, {TEXT_KEY_CTRL_S}, {TEXT_HELP_CHECKPOINTS_SAVE}, ALWAYS},
            {{TEXT_COMMAND_TIMELINE}, {TEXT_KEY_CTRL_T}, {TEXT_HELP_CHECKPOINTS_TIMELINE}, WITH_FOSSIL},
            {{TEXT_HELP_THING_A_CHECKPOINT}, {TEXT_KEY_ENTER}, {TEXT_HELP_CHECKPOINTS_A_CHECKPOINT}, ALWAYS},
            {NONE, {TEXT_KEY_TAB}, {TEXT_HELP_ANY_NEXT_WINDOW}, ALWAYS},
            {NONE, {TEXT_KEY_UP_DOWN}, {TEXT_HELP_CHECKPOINTS_UP_DOWN}, ALWAYS}},
        .near = {HELP_UNDO, HELP_SCENES}},

    /* ---- the shelf ---- */

    [HELP_SHELF] = {
        .group = {TEXT_HELP_GROUP_SHELF}, .name = {TEXT_HELP_SHELF_NAME},
        .is = {TEXT_HELP_SHELF_IS},
        .lines = {
            {{TEXT_COMMAND_SEARCH}, {TEXT_KEY_ENTER}, {TEXT_HELP_SHELF_SEARCH}, ALWAYS},
            {{TEXT_COMMAND_BOOKS}, NONE, {TEXT_HELP_SHELF_BOOKS}, ALWAYS},
            {{TEXT_COMMAND_SQL}, NONE, {TEXT_HELP_SHELF_SQL}, ALWAYS},
            {{TEXT_COMMAND_CLOSE}, {TEXT_KEY_ESC}, {TEXT_HELP_SHELF_CLOSE}, ALWAYS},
            {{TEXT_HELP_THING_WORDS}, {TEXT_KEY_TAB}, {TEXT_HELP_ANY_WORDS}, ALWAYS},
            {NONE, {TEXT_KEY_UP_DOWN}, {TEXT_HELP_SHELF_UP_DOWN}, ALWAYS},
            {NONE, {TEXT_KEY_PAGE_UP_PAGE_DOWN}, {TEXT_HELP_SHELF_PAGE_UP_PAGE_DOWN}, ALWAYS}},
        .near = {HELP_EXAMPLES, HELP_TEXT, HELP_ENGINE}},
    [HELP_EXAMPLES] = {
        .name = {TEXT_HELP_EXAMPLES_NAME},
        .is = {TEXT_HELP_EXAMPLES_IS},
        .near = {HELP_SHELF}},
    [HELP_TEXT] = {
        .name = {TEXT_HELP_TEXT_NAME},
        .is = {TEXT_HELP_TEXT_IS},
        .lines = {
            {{AS_IT_IS(LEFT)}, {AS_IT_IS("F8")}, {TEXT_HELP_TEXT_PREVIOUS}, ALWAYS},
            {{AS_IT_IS(RIGHT)}, {AS_IT_IS("F9")}, {TEXT_HELP_TEXT_NEXT}, ALWAYS},
            {{TEXT_COMMAND_CLOSE}, {TEXT_KEY_ESC}, {TEXT_HELP_TEXT_CLOSE}, ALWAYS}},
        .near = {HELP_SHELF, HELP_RESULT}},

    /* ---- the room ---- */

    [HELP_SHEET] = {
        .group = {TEXT_HELP_GROUP_ROOM}, .name = {TEXT_HELP_SHEET_NAME},
        .is = {TEXT_HELP_SHEET_IS},
        .lines = {
            {{TEXT_COMMAND_NEXT_SHEET}, NONE, {TEXT_HELP_SHEET_NEXT_SHEET}, ALWAYS},
            {{TEXT_COMMAND_CLOSE}, {TEXT_KEY_ESC}, {TEXT_HELP_ANY_LEAVE_THE_ROOM}, ALWAYS},
            {NONE, {TEXT_KEY_UP_DOWN}, {TEXT_HELP_SHEET_UP_DOWN}, ALWAYS},
            {NONE, {TEXT_KEY_PAGE_UP_PAGE_DOWN}, {TEXT_HELP_SHEET_PAGE_UP_PAGE_DOWN}, ALWAYS}},
        .near = {HELP_LINE, HELP_READERS}},
    [HELP_LINE] = {
        .name = {TEXT_HELP_LINE_NAME},
        .is = {TEXT_HELP_LINE_IS},
        .lines = {
            {{TEXT_COMMAND_SAVE}, {TEXT_KEY_ENTER}, {TEXT_HELP_LINE_SAVE}, ALWAYS},
            {{TEXT_COMMAND_CANCEL}, {TEXT_KEY_ESC}, {TEXT_HELP_LINE_CANCEL}, ALWAYS},
            {{TEXT_COMMAND_USE_THEIRS}, NONE, {TEXT_HELP_LINE_USE_THEIRS}, ALWAYS},
            {{TEXT_COMMAND_USE_MINE}, NONE, {TEXT_HELP_LINE_USE_MINE}, ALWAYS},
            {{TEXT_COMMAND_KEEP_BOTH}, NONE, {TEXT_HELP_LINE_KEEP_BOTH}, ALWAYS},
            {{TEXT_COMMAND_CLOSE}, {TEXT_KEY_ESC}, {TEXT_HELP_ANY_LEAVE_THE_ROOM}, ALWAYS}},
        .near = {HELP_SHEET, HELP_READERS, HELP_UNDO}},
    [HELP_READERS] = {
        .name = {TEXT_HELP_READERS_NAME},
        .is = {TEXT_HELP_READERS_IS},
        .lines = {
            {{TEXT_COMMAND_ADD_READER}, NONE, {TEXT_HELP_READERS_ADD}, ALWAYS},
            {{TEXT_COMMAND_REMOVE_READER}, NONE, {TEXT_HELP_READERS_REMOVE}, ALWAYS}},
        .near = {HELP_SHEET, HELP_LINE}},

    /* ---- the music ---- */

    [HELP_MUSIC] = {
        .group = {TEXT_HELP_GROUP_MUSIC}, .name = {TEXT_HELP_MUSIC_NAME},
        .is = {TEXT_HELP_MUSIC_IS},
        .lines = {
            {{TEXT_COMMAND_PLAY}, {AS_IT_IS("P")}, {TEXT_HELP_MUSIC_PLAY}, ALWAYS},
            {{TEXT_COMMAND_STOP}, {AS_IT_IS("P")}, {TEXT_HELP_ANY_STOP}, ALWAYS},
            {{TEXT_COMMAND_PIECE}, {AS_IT_IS("N")}, {TEXT_HELP_MUSIC_PIECE}, ALWAYS},
            {{TEXT_COMMAND_SQL}, {AS_IT_IS("S")}, {TEXT_HELP_MUSIC_SQL}, ALWAYS},
            {{TEXT_COMMAND_CLEAR}, {AS_IT_IS("C")}, {TEXT_HELP_MUSIC_CLEAR}, ALWAYS},
            {{TEXT_COMMAND_CLOSE}, {TEXT_KEY_ESC}, {TEXT_HELP_ANY_CLOSE}, ALWAYS},
            {NONE, {TEXT_KEY_UP_DOWN}, {TEXT_HELP_MUSIC_UP_DOWN}, ALWAYS},
            {NONE, {TEXT_KEY_LEFT_RIGHT}, {TEXT_HELP_MUSIC_LEFT_RIGHT}, ALWAYS},
            {NONE, {TEXT_KEY_HOME_END}, {TEXT_HELP_MUSIC_HOME_END}, ALWAYS},
            {{TEXT_HELP_THING_A_VALUE}, NONE, {TEXT_HELP_MUSIC_A_VALUE}, ALWAYS},
            {{TEXT_HELP_THING_THE_KEYS}, NONE, {TEXT_HELP_MUSIC_THE_KEYS}, ALWAYS},
            {NONE, {TEXT_KEY_BACKSPACE}, {TEXT_HELP_MUSIC_BACKSPACE}, ALWAYS}},
        .near = {HELP_TUNE, HELP_ENGINE, HELP_STREAM}},

    /* ---- scripts for the game ---- */

    [HELP_SCRIPT] = {
        .group = {TEXT_SCRIPT_ICON}, .name = {TEXT_SCRIPT_ICON},
        .is = {TEXT_HELP_SCRIPT_IS},
        .lines = {
            {{TEXT_COMMAND_RUN}, {AS_IT_IS("F9")}, {TEXT_HELP_SCRIPT_RUN}, ALWAYS},
            {{TEXT_COMMAND_STOP}, {AS_IT_IS("F9")}, {TEXT_HELP_ANY_STOP}, ALWAYS},
            {{TEXT_COMMAND_PREVIOUS}, {TEXT_KEY_CTRL_P}, {TEXT_HELP_SCRIPT_PREVIOUS}, ALWAYS},
            {{TEXT_COMMAND_CLEAR}, NONE, {TEXT_HELP_ENGINE_CLEAR}, ALWAYS},
            {{TEXT_COMMAND_SQL}, NONE, {TEXT_HELP_SCRIPT_SQL}, ALWAYS},
            {{TEXT_COMMAND_UNIT}, NONE, {TEXT_HELP_SCRIPT_UNIT}, ALWAYS},
            {{TEXT_COMMAND_CLOSE}, {TEXT_KEY_ESC}, {TEXT_HELP_ANY_CLOSE}, ALWAYS},
            {{TEXT_HELP_THING_WORDS}, {TEXT_KEY_TAB}, {TEXT_HELP_ANY_WORDS}, ALWAYS},
            {NONE, {TEXT_KEY_ENTER}, {TEXT_HELP_ANY_NEW_LINE}, ALWAYS}},
        .near = {HELP_ENGINE, HELP_GAME, HELP_UNDO, HELP_KEYBOARD}},
};

const help_page *help_about(help_topic which) { return &pages[which]; }

const char *help_words(const char *words, const char *teacher, char *to, size_t size)
{
    const char *at = strstr(words, "%s");
    if (at) snprintf(to, size, "%.*s%s%s", (int)(at - words), words, teacher ? teacher : "", at + 2);
    else snprintf(to, size, "%s", words);
    return to;
}

bool help_tells(help_topic which, const char *command, const char *key, const char *teacher)
{
    char own[80];
    for (int i = 0; i < HELP_LINES && pages[which].lines[i].does.english; i++) {
        const char *has = local_of(pages[which].lines[i].command), *with = local_of(pages[which].lines[i].key);
        if (has && !strcmp(help_words(has, teacher, own, sizeof own), command)) return !key || (with && !strcmp(with, key));
    }
    return false;
}
