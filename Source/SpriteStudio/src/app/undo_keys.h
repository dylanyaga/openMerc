/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The keys that go back and forth, the same wherever something can be undone. */
#ifndef FIGURES_UNDO_KEYS_H
#define FIGURES_UNDO_KEYS_H

#include "imgui.h"

enum class UndoKey {
    None,
    Undo, /* Ctrl+Z */
    Redo  /* Ctrl+Y or Ctrl+Shift+Z */
};

/* the one that is pressed; None while somebody types */
inline UndoKey undo_key()
{
    const ImGuiIO &io = ImGui::GetIO();

    if (io.WantTextInput || !io.KeyCtrl) {
        return UndoKey::None;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Z)) {
        return io.KeyShift ? UndoKey::Redo : UndoKey::Undo;
    }
    return ImGui::IsKeyPressed(ImGuiKey_Y) ? UndoKey::Redo : UndoKey::None;
}

#endif
