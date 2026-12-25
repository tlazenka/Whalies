// The ride's accessibility element (milestone 4b), ported from StadiumKit's Views/Overlays.swift
// (FingerTouches.TouchView.refreshAccessibility): what VoiceOver reads for the ride, the custom actions it offers, and
// the one announcement a settled reveal makes. The label and the actions change only when what they say changes, so a
// screen reader's open actions menu is never reset by a tick that changes nothing in it.

#ifndef STADIUM_ACCESS_H
#define STADIUM_ACCESS_H

#include <stdbool.h>
#include <stddef.h>

#include "stadium/session.h"

#ifdef __cplusplus
extern "C" {
#endif

/// The custom actions, in the order they are offered when they apply.
typedef enum sc_access_action {
    SC_ACTION_SHOT,
    SC_ACTION_WHALEY,
    SC_ACTION_BOUNCE_LEFT,
    SC_ACTION_BOUNCE_RIGHT,
    SC_ACTIONS
} sc_access_action;

/// Each action's name as VoiceOver reads it.
extern const char *const sc_access_action_names[SC_ACTIONS];

typedef struct sc_access {
    /// What the label was last made for; a refresh with the same key changes nothing.
    bool has_key;
    char key[96];
    /// The reveal last announced, so each settled reveal is announced once.
    bool has_announced;
    int announced_reveal;
    char label[256];
    int action_count;
    int actions[SC_ACTIONS];
} sc_access;

void sc_access_init(sc_access *a);

/// refreshAccessibility: brings the label and actions to the snapshot. Returns whether they changed. When a reveal
/// has settled for a live request and a screen reader is running, `announcement` receives the words it announces,
/// once per reveal; otherwise it is left empty.
bool sc_access_refresh(sc_access *a, const sc_snapshot *s, bool voiceover_running, char *announcement, size_t size);

/// Runs a custom action on the session.
void sc_access_perform(sc_session *s, int action);

#ifdef __cplusplus
}
#endif

#endif
