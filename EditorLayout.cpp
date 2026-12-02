#include "EditorLayout.h"

#include <algorithm>

namespace
{
    constexpr float PanelMargin = 10.0f;
    constexpr float PanelGap = 10.0f;
    constexpr float LeftPanelWidth = 220.0f;
    constexpr float RightPanelWidth = 280.0f;
    constexpr float CreatePanelHeight = 162.0f;
    constexpr float InspectorPanelHeight = 205.0f;
    constexpr float GizmoToolbarWidth = 320.0f;
    constexpr float GizmoToolbarHeight = 46.0f;
    constexpr float ViewportHelpWidth = 680.0f;
    constexpr float ViewportHelpHeight = 36.0f;
    constexpr float MinimumPanelHeight = 100.0f;
    constexpr float LabWindowWidth = 340.0f;

    float GetRightPanelX()
    {
        const ImGuiViewport* const viewport = ImGui::GetMainViewport();
        return (std::max)(
            viewport->WorkPos.x + PanelMargin,
            viewport->WorkPos.x + viewport->WorkSize.x -
                RightPanelWidth - PanelMargin);
    }

    void BeginFixedPanel(
        const char* title,
        const EditorLayout::Rect& rect,
        ImGuiWindowFlags additionalFlags)
    {
        ImGui::SetNextWindowPos(rect.position, ImGuiCond_Always);
        ImGui::SetNextWindowSize(rect.size, ImGuiCond_Always);
        ImGui::Begin(
            title,
            nullptr,
            ImGuiWindowFlags_NoCollapse |
                ImGuiWindowFlags_NoMove |
                ImGuiWindowFlags_NoResize |
                ImGuiWindowFlags_NoSavedSettings |
                additionalFlags);
    }
}

EditorLayout::Rect EditorLayout::GetGizmoToolbar()
{
    const ImGuiViewport* const viewport = ImGui::GetMainViewport();
    return
    {
        ImVec2(
            viewport->WorkPos.x +
                (viewport->WorkSize.x - GizmoToolbarWidth) * 0.5f,
            viewport->WorkPos.y + PanelMargin),
        ImVec2(GizmoToolbarWidth, GizmoToolbarHeight)
    };
}

EditorLayout::Rect EditorLayout::GetCreatePanel()
{
    const ImGuiViewport* const viewport = ImGui::GetMainViewport();
    return
    {
        ImVec2(
            viewport->WorkPos.x + PanelMargin,
            viewport->WorkPos.y + PanelMargin),
        ImVec2(LeftPanelWidth, CreatePanelHeight)
    };
}

EditorLayout::Rect EditorLayout::GetHierarchyPanel()
{
    const ImGuiViewport* const viewport = ImGui::GetMainViewport();
    return
    {
        ImVec2(
            viewport->WorkPos.x + PanelMargin,
            viewport->WorkPos.y + PanelMargin + CreatePanelHeight + PanelGap),
        ImVec2(
            LeftPanelWidth,
            (std::max)(
                MinimumPanelHeight,
                viewport->WorkSize.y - CreatePanelHeight - PanelMargin * 3.0f))
    };
}

EditorLayout::Rect EditorLayout::GetInspectorPanel()
{
    const ImGuiViewport* const viewport = ImGui::GetMainViewport();
    return
    {
        ImVec2(
            GetRightPanelX(),
            viewport->WorkPos.y + PanelMargin),
        ImVec2(RightPanelWidth, InspectorPanelHeight)
    };
}

EditorLayout::Rect EditorLayout::GetStylePanel()
{
    const ImGuiViewport* const viewport = ImGui::GetMainViewport();
    return
    {
        ImVec2(
            GetRightPanelX(),
            viewport->WorkPos.y + PanelMargin + InspectorPanelHeight + PanelGap),
        ImVec2(
            RightPanelWidth,
            (std::max)(
                MinimumPanelHeight,
                viewport->WorkSize.y - InspectorPanelHeight -
                    PanelMargin * 2.0f - PanelGap))
    };
}

EditorLayout::Rect EditorLayout::GetViewportHelpBar()
{
    const ImGuiViewport* const viewport = ImGui::GetMainViewport();
    return
    {
        ImVec2(
            viewport->WorkPos.x +
                (viewport->WorkSize.x - ViewportHelpWidth) * 0.5f,
            viewport->WorkPos.y + viewport->WorkSize.y -
                ViewportHelpHeight - PanelMargin),
        ImVec2(ViewportHelpWidth, ViewportHelpHeight)
    };
}

EditorLayout::Rect EditorLayout::GetLabWindow()
{
    const ImGuiViewport* const viewport = ImGui::GetMainViewport();
    return
    {
        ImVec2(
            (std::max)(
                viewport->WorkPos.x + PanelMargin,
                viewport->WorkPos.x + viewport->WorkSize.x -
                    LabWindowWidth - PanelMargin),
            viewport->WorkPos.y + PanelMargin),
        ImVec2(
            LabWindowWidth,
            (std::max)(
                MinimumPanelHeight,
                viewport->WorkSize.y - ViewportHelpHeight - PanelMargin * 3.0f))
    };
}

void EditorLayout::BeginPanel(const char* title, const Rect& rect)
{
    BeginFixedPanel(title, rect, ImGuiWindowFlags_None);
}

void EditorLayout::BeginPanelWithoutTitle(const char* name, const Rect& rect)
{
    BeginFixedPanel(name, rect, ImGuiWindowFlags_NoTitleBar);
}
