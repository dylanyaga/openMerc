/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "ui_screen.h"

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
    ImGui::SetCurrentContext(context);
    ImGuiIO &io = ImGui::GetIO();

    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(width + 400, height); /* room beside the panel for what opens over it */
    io.DeltaTime = 1.f / 60;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    io.ConfigInputTrickleEventQueue = false;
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
    widgets.clear();
    drawing = this;
    ImGui::NewFrame();
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(size);
    ImGui::LogToBuffer(0);
    ImGui::Begin("panel", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings);
    panel();
    ImGui::End();
    text = context->LogBuffer.c_str();
    ImGui::LogFinish();
    ImGui::Render();
    drawing = nullptr;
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
    const std::string whole = label;
    const size_t cut = whole.find("##");

    if (places.count(id)) {
        /* a box named only by its id ("##filter") keeps it */
        widgets[cut == 0 ? whole : whole.substr(0, cut)].push_back(places[id]);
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

ImVec2 UiScreen::middle(const std::string &label, int nth) const
{
    const auto at = widgets.find(label);

    const bool there = at != widgets.end() && nth < (int)at->second.size();

    const std::string missing = "no widget \"" + label + "\" in the panel: " + text;

    REQUIRE_MESSAGE(there, missing);
    const Widget &w = at->second[(size_t)nth];

    return ImVec2((w.from.x + w.to.x) / 2, (w.from.y + w.to.y) / 2);
}

void UiScreen::click(const std::string &label, int nth)
{
    const ImVec2 at = middle(label, nth);
    ImGuiIO &io = ImGui::GetIO();

    io.AddMousePosEvent(at.x, at.y);
    frame();
    io.AddMouseButtonEvent(0, true);
    frame();
    io.AddMouseButtonEvent(0, false);
    frame();
    frame(); /* what the click changed is drawn */
}

void UiScreen::press(ImGuiKey key)
{
    ImGuiIO &io = ImGui::GetIO();

    io.AddKeyEvent(key, true);
    frame();
    io.AddKeyEvent(key, false);
    frame();
}

void UiScreen::type(const std::string &label, const std::string &what, int nth)
{
    ImGuiIO &io = ImGui::GetIO();

    click(label, nth);
    io.AddKeyEvent(ImGuiMod_Ctrl, true);
    press(ImGuiKey_A);
    io.AddKeyEvent(ImGuiMod_Ctrl, false);
    io.AddInputCharactersUTF8(what.c_str());
    frame();
    press(ImGuiKey_Enter);
    frame();
}
