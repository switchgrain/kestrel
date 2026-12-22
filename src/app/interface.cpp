#include "app/interface.hpp"

#include "app/shader_fixture.hpp"
#include "base/log.hpp"
#include "ui/fonts.hpp"
#include "ui/icons.hpp"
#include "ui/theme.hpp"

#include <SDL3/SDL_gpu.h>
#include <imgui.h>
#include <imgui_internal.h> // the DockBuilder functions, which Dear ImGui keeps out of imgui.h

#include <algorithm>
#include <iterator>

namespace kestrel::app {

namespace {

// The window's regions, as V1 lays them out:
//
//     +------------+-------------------------+-----------+
//     | left       |                         |           |
//     |            |        documents        |   right   |
//     +------------+                         |           |
//     | left lower +-------------------------+           |
//     |            |   bottom                |           |
//     +------------+-------------------------+-----------+
enum class Dock {
    left,
    left_lower,
    right,
    bottom,
    document,
};

// Sizes in logical pixels, from V1. The lower left dock takes half the left dock's height.
constexpr float LEFT_WIDTH = 384.0F;
constexpr float RIGHT_WIDTH = 300.0F;
constexpr float BOTTOM_HEIGHT = 168.0F;

struct Pane {
    const char* title; // also the pane's identity to Dear ImGui, so it must be unique
    Dock dock;         // where the pane goes in the default layout
};

// Some of V1's panes, as placeholders, in V1's default places. Panes that share a dock are tabs.
constexpr Pane PANES[] = {
    {"Input", Dock::left},         {"Cases", Dock::left},       {"Models", Dock::left_lower},
    {"Results", Dock::left_lower}, {"Properties", Dock::right}, {"Inspector", Dock::right},
    {"Log", Dock::bottom},         {"Jobs", Dock::bottom},      {"3D window", Dock::document},
};

// Splits the dock space into the regions above and puts each pane in its region.
void build_default_layout(ImGuiID dock_space, ImVec2 size) {
    const float scale = ImGui::GetStyle().FontScaleDpi;
    const float left_width = LEFT_WIDTH * scale;

    ImGui::DockBuilderAddNode(dock_space, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dock_space, size);

    // Each split cuts a region off `rest` and leaves the remainder in `rest`. A split is given as
    // a share of the region it cuts, so each size is divided by what is left at that point.
    ImGuiID rest = dock_space;
    ImGuiID left = ImGui::DockBuilderSplitNode(rest, ImGuiDir_Left, left_width / size.x, nullptr, &rest);
    const ImGuiID right =
        ImGui::DockBuilderSplitNode(rest, ImGuiDir_Right, RIGHT_WIDTH * scale / (size.x - left_width), nullptr, &rest);
    const ImGuiID bottom =
        ImGui::DockBuilderSplitNode(rest, ImGuiDir_Down, BOTTOM_HEIGHT * scale / size.y, nullptr, &rest);
    const ImGuiID left_lower = ImGui::DockBuilderSplitNode(left, ImGuiDir_Down, 0.5F, nullptr, &left);

    const ImGuiID nodes[] = {left, left_lower, right, bottom, rest}; // in the order of Dock
    for (const Pane& pane : PANES) {
        ImGui::DockBuilderDockWindow(pane.title, nodes[static_cast<int>(pane.dock)]);
    }
    ImGui::DockBuilderFinish(dock_space);
    KESTREL_INFO("Built the default layout with {} panes", std::size(PANES));
}

// Until the document area has documents, it shows what is running and the design system's text
// styles, with the Greek and the arrows that come from the fallback fonts.
void build_text_sample(SDL_GPUDevice* device) {
    ui::push_text(ui::Text::display);
    ImGui::Text("Kestrel %s", KESTREL_VERSION);
    ui::pop_text();

    ImGui::Text("Dear ImGui %s, drawn by SDL's %s backend", IMGUI_VERSION, SDL_GetGPUDeviceDriver(device));

    // A triangle from a shader of Kestrel's own, until there is a 3D view to draw.
    shader_fixture(96.0F);

    struct Sample {
        ui::Text style;
        const char* text;
    };
    const Sample samples[] = {
        {ui::Text::title, "Title: Make a property"},
        {ui::Text::heading, "Heading: Porosity and permeability"},
        {ui::Text::body, "Body: \u03c6 = 0.25 and k = 150 mD, so Sw \u2264 1 \u2192 flow"},
        {ui::Text::body_strong, "Body strong: 113344 active cells"},
        {ui::Text::label, "Label: Net to gross"},
        {ui::Text::caption, "Caption: last saved 10:43"},
        {ui::Text::overline, "OVERLINE: RESULTS"},
        {ui::Text::data, "Data: 455350  6781550  2002.5  0.102347  \u03b1\u03b2\u03b3 \u2192 \u2264"},
        {ui::Text::data_lg, "Data large: 0.01529"},
        {ui::Text::code, "Code: grid = ks.grids['NORNE']"},
    };
    for (const Sample& sample : samples) {
        ui::push_text(sample.style);
        ImGui::TextUnformatted(sample.text);
        ui::pop_text();
    }
}

// Every icon of the design system, at the two sizes it is used at. Hovering one shows its name.
void build_icon_sheet() {
    for (const float size : {ui::SIZE_ICON, ui::SIZE_ICON_LG}) {
        const float step = size * ImGui::GetStyle().FontScaleDpi + ImGui::GetStyle().ItemSpacing.x;
        const int columns = std::max(1, static_cast<int>(ImGui::GetContentRegionAvail().x / step));
        for (int index = 0; index < ui::ICON_COUNT; index += 1) {
            if (index % columns != 0) {
                ImGui::SameLine();
            }
            ui::icon(static_cast<ui::Icon>(index), size);
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%s", ui::ICON_NAMES[index]);
            }
        }
        ImGui::Spacing();
    }
}

// A bar across the foot of the window. It will show what Kestrel is doing; for now, that it is ready.
void build_status_bar() {
    const float scale = ImGui::GetStyle().FontScaleDpi;
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(ui::SPACE_3 * scale, 0.0F));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0F);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ui::colour(ui::Colour::bg_app));
    const float height = ui::SIZE_STATUSBAR * scale;
    const bool is_open =
        ImGui::BeginViewportSideBar("##status bar", ImGui::GetMainViewport(), ImGuiDir_Down, height, flags);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    if (is_open) {
        ui::push_text(ui::Text::caption);
        ImGui::SetCursorPosY((height - ImGui::GetFontSize()) / 2.0F);
        ImGui::TextColored(ui::colour(ui::Colour::ink_muted), "Ready");
        ui::pop_text();
    }
    ImGui::End();
}

} // namespace

void build_interface(SDL_GPUDevice* device, const WindowState& window, TitleBarRequests* requests) {
    // The two bars come first: each takes its room from the window, and the dock space fills
    // what they leave.
    build_title_bar(window.theme, window.is_maximized, window.has_focus, requests);
    build_status_bar();

    // The dock space fills the window. Its layout is built the first time, when Dear ImGui knows
    // neither it nor the panes; after that it is whatever the person has dragged it into. The
    // panes are asked about as well because Dear ImGui does not keep a dock space that every
    // pane has been dragged out of, and that layout must not be replaced by the default one.
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const ImGuiID dock_space = ImGui::GetID("Kestrel docks");
    if (ImGui::DockBuilderGetNode(dock_space) == nullptr &&
        ImGui::FindWindowSettingsByID(ImHashStr(PANES[0].title)) == nullptr) {
        build_default_layout(dock_space, viewport->WorkSize);
    }
    ImGui::DockSpaceOverViewport(dock_space, viewport);

    for (const Pane& pane : PANES) {
        // End is required even when Begin returns false, as it does for a hidden tab.
        if (ImGui::Begin(pane.title)) {
            if (pane.dock == Dock::document) {
                build_text_sample(device);
                ImGui::Separator();
                build_icon_sheet();
            } else {
                ImGui::TextDisabled("%s comes in a later phase.", pane.title);
            }
        }
        ImGui::End();
    }
}

} // namespace kestrel::app
