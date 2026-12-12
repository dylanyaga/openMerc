#include "core/compat.h"
#include "game/panel.h"
#include "game/purse.h"

const Panel *const ui_panels[] = {&purse_panel, &purse_dialog_panel};
const int ui_panel_count = sizeof(ui_panels) / sizeof(ui_panels[0]);

const Panel *modal_panel(void)
{
    for (int n = 0; n < ui_panel_count; n++) {
        if (ui_panels[n]->modal && ui_panels[n]->is_active()) {
            return ui_panels[n];
        }
    }
    return nullptr;
}

void draw_overlays(void)
{
    for (int n = 0; n < ui_panel_count; n++) {
        if (ui_panels[n]->overlay && ui_panels[n]->is_active()) {
            ui_panels[n]->draw();
        }
    }
}
