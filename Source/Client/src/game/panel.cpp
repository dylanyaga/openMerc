#include "core/compat.h"
#include "game/panel.h"
#include "game/purse.h"
#include "game/autowalk.h"
#include "game/log_scroll.h"
#include "game/spells.h"

const Panel *const ui_panels[] = {&purse_panel, &autowalk_panel, &log_scroll_panel, &spells_panel, &purse_dialog_panel};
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

int panels_mouse(int x, int y, int state)
{
    for (int n = 0; n < ui_panel_count; n++) {
        const Panel &p = *ui_panels[n];
        if (!p.overlay && p.mouse && p.mouse(x, y, state)) {
            return 1;
        }
    }
    return 0;
}

void draw_panels(void)
{
    for (int n = 0; n < ui_panel_count; n++) {
        if (!ui_panels[n]->overlay && ui_panels[n]->is_active()) {
            ui_panels[n]->draw();
        }
    }
}
