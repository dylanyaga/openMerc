/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "Common/tests/ui_screen.h"

#include <algorithm>

#include "doctest.h"
#include "imgui_internal.h"

namespace {

UiScreen *drawing = nullptr; /* the screen whose frame is being drawn */

} // namespace

void ImGuiTestEngineHook_ItemAdd(ImGuiContext *, ImGuiID id, const ImRect &bb, const ImGuiLastItemData *)
{
    if (drawing) {
        drawing->saw(id, bb.Min, bb.Max);
    }
}

void ImGuiTestEngineHook_ItemInfo(ImGuiContext *, ImGuiID id, const char *label, ImGuiItemStatusFlags)
{
    if (drawing && label) {
        drawing->named(id, label);
    }
}

void ImGuiTestEngineHook_Log(ImGuiContext *, const char *, ...)
{}

const char *ImGuiTestEngine_FindItemDebugLabel(ImGuiContext *, ImGuiID)
{
    return nullptr;
}

UiScreen::UiScreen(std::function<void()> contents, float width, float height)
    : panel(std::move(contents)), size(width, height), context(ImGui::CreateContext())
{
    begin(width + 400, height); /* room beside the panel for what opens over it */
}

UiScreen::UiScreen(Whole, std::function<void()> program, float width, float height)
    : panel(std::move(program)), whole(true), context(ImGui::CreateContext())
{
    begin(width, height);
}

void UiScreen::begin(float width, float height)
{
    ImGui::SetCurrentContext(context);
    ImGuiIO &io = ImGui::GetIO();

    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(width, height);
    io.DeltaTime = 1.f / 60;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    io.ConfigInputTrickleEventQueue = false;
    /* what a renderer sets: nothing is drawn here, so nothing is to be switched */
    ImGuiPlatformIO &platform = ImGui::GetPlatformIO();

    platform.DrawCallback_SetSamplerNearest =
            platform.DrawCallback_SetSamplerLinear = [](const ImDrawList *, const ImDrawCmd *) {
            };
    context->TestEngineHookItems = true;
    frame();
    frame();
}

UiScreen::~UiScreen()
{
    for (ImTextureData *t : ImGui::GetPlatformIO().Textures) {
        t->SetTexID(ImTextureID_Invalid);
        t->SetStatus(ImTextureStatus_Destroyed);
    }
    ImGui::DestroyContext(context);
}

void UiScreen::frame()
{
    places.clear();
    names.clear();
    widgets.clear();
    drawing = this;
    ImGui::NewFrame();
    ImGui::LogToBuffer(0);
    if (whole) {
        panel();
    } else {
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(size);
        ImGui::Begin("panel", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings);
        panel();
        ImGui::End();
    }
    text = context->LogBuffer.c_str();
    ImGui::LogFinish();
    ImGui::Render();
    drawing = nullptr;
    match_names();
    for (ImTextureData *t : ImGui::GetPlatformIO().Textures) { /* a renderer that draws nothing */
        if (t->Status == ImTextureStatus_WantCreate) {
            t->SetTexID((ImTextureID)1);
            t->SetStatus(ImTextureStatus_OK);
        } else if (t->Status == ImTextureStatus_WantUpdates) {
            t->SetStatus(ImTextureStatus_OK);
        } else if (t->Status == ImTextureStatus_WantDestroy) {
            t->SetTexID(ImTextureID_Invalid);
            t->SetStatus(ImTextureStatus_Destroyed);
        }
    }
}

void UiScreen::saw(ImGuiID id, ImVec2 from, ImVec2 to)
{
    places[id] = {from, to};
}

void UiScreen::named(ImGuiID id, const char *label)
{
    names.push_back({id, label});
}

/* some widgets say their name before their place */
void UiScreen::match_names()
{
    for (const auto &[id, label] : names) {
        const size_t cut = label.find("##");

        if (places.count(id)) {
            /* a box named only by its id ("##filter") keeps it */
            widgets[cut == 0 ? label : label.substr(0, cut)].push_back(places[id]);
        }
    }
}

bool UiScreen::has(const std::string &label) const
{
    return widgets.count(label) > 0;
}

bool UiScreen::shows(const std::string &want) const
{
    return text.find(want) != std::string::npos;
}

ImVec2 UiScreen::place_of(const std::string &label, int nth) const
{
    const auto at = widgets.find(label);

    const bool there = at != widgets.end() && nth < (int)at->second.size();

    const std::string missing = "no widget \"" + label + "\" in the panel: " + text;

    REQUIRE_MESSAGE(there, missing);
    const Widget &w = at->second[(size_t)nth];

    /* near its left end, where its words are: a row of a table has the borders of columns further on */
    return ImVec2(w.from.x + std::min((w.to.x - w.from.x) / 2, 20.f), (w.from.y + w.to.y) / 2);
}

void UiScreen::click(const std::string &label, int nth)
{
    const ImVec2 at = place_of(label, nth);

    move_to(at.x, at.y);
    hold(true);
    hold(false);
    frame(); /* what the click changed is drawn */
}

void UiScreen::move_to(double x, double y)
{
    ImGui::GetIO().AddMousePosEvent((float)x, (float)y);
    frame();
}

void UiScreen::hold(bool down, int button)
{
    ImGui::GetIO().AddMouseButtonEvent(button, down);
    frame();
}

void UiScreen::hold_key(ImGuiKey key, bool down)
{
    ImGui::GetIO().AddKeyEvent(key, down);
    frame();
}

void UiScreen::press(ImGuiKey key)
{
    hold_key(key, true);
    hold_key(key, false);
}

void UiScreen::press(ImGuiKey mod, ImGuiKey key)
{
    hold_key(mod, true);
    press(key);
    hold_key(mod, false);
}

void UiScreen::type(const std::string &label, const std::string &what, int nth)
{
    click(label, nth);
    press(ImGuiMod_Ctrl, ImGuiKey_A);
    ImGui::GetIO().AddInputCharactersUTF8(what.c_str());
    frame();
    press(ImGuiKey_Enter);
    frame();
}
