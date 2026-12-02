#pragma once

#include "imgui.h"

// 편집 화면에서 각 패널이 놓일 자리와 크기를 정합니다.
class EditorLayout final
{
public:
    struct Rect
    {
        ImVec2 position;
        ImVec2 size;
    };

    EditorLayout() = delete;

    static Rect GetGizmoToolbar();
    static Rect GetCreatePanel();
    static Rect GetHierarchyPanel();
    static Rect GetInspectorPanel();
    static Rect GetStylePanel();
    static Rect GetViewportHelpBar();
    // 그래픽스 실험실은 장면을 가리지 않도록 오른쪽 패널 자리, 아래 도움말 막대 위에 처음 엽니다.
    static Rect GetLabWindow();

    // 정해진 자리에 움직이지 않는 패널을 시작합니다. 끝날 때 ImGui::End를 부릅니다.
    static void BeginPanel(const char* title, const Rect& rect);
    static void BeginPanelWithoutTitle(const char* name, const Rect& rect);
};
