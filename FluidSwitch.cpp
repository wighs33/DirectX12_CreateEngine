#include "FluidSwitch.h"

#include "GuideHelpButton.h"
#include "LabValues.h"

#include "imgui.h"

#include <cmath>
#include <cstring>

namespace
{
    // GpuTimer가 물 시뮬레이션 뒤에 찍는 이름입니다.
    constexpr const char* SimulationSection = "Water sim";

    float FindSectionMilliseconds(const LabReadings& readings, const char* name)
    {
        for (const GpuTimeSection& section : readings.gpuSections)
        {
            if (std::strcmp(section.name, name) == 0)
            {
                return section.milliseconds;
            }
        }
        return 0.0f;
    }

    void DrawWallTest(const FluidReadings& fluid, EngineGuideWindow& guideWindow)
    {
        ImGui::Text("Depth at wall %.3f m", fluid.wallDepth);
        GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-wall-test");
        ImGui::Text("Theory        %.3f m", fluid.wallTheory);

        // 시간에 따른 벽 앞의 깊이입니다. 선 하나는 이론 값입니다.
        if (!fluid.wallHistory.empty())
        {
            const float top = fluid.wallTheory * 1.3f;
            ImGui::PlotLines(
                "##WallDepth",
                fluid.wallHistory.data(),
                static_cast<int>(fluid.wallHistory.size()),
                0,
                nullptr,
                0.0f,
                top,
                ImVec2(ImGui::GetContentRegionAvail().x, 60.0f));
            const ImVec2 min = ImGui::GetItemRectMin();
            const ImVec2 max = ImGui::GetItemRectMax();
            const float y = max.y - (max.y - min.y) * (fluid.wallTheory / top);
            ImGui::GetWindowDrawList()->AddLine(
                ImVec2(min.x, y),
                ImVec2(max.x, y),
                IM_COL32(255, 200, 80, 200));
            ImGui::TextDisabled("0 to %.0f s, line = theory", fluid.wallHistorySeconds);
        }

        if (fluid.isWallChecked)
        {
            const float error = std::fabs(fluid.wallDepthAtCheck - fluid.wallTheory) / fluid.wallTheory * 100.0f;
            ImGui::Text(
                "At %.1f s: %.3f m (%.2f%% off)",
                fluid.wallCheckSeconds,
                fluid.wallDepthAtCheck,
                error);
        }
        else
        {
            ImGui::TextDisabled("Checks against theory at %.1f s.", fluid.wallCheckSeconds);
        }
    }
}

void FluidSwitch::Draw(
    LabRenderState& state,
    LabRequests& requests,
    const LabReadings& readings,
    EngineGuideWindow& guideWindow)
{
    const FluidReadings& fluid = readings.fluid;

    ImGui::BeginDisabled(!state.showMeadow);
    ImGui::Checkbox("Shallow water", &state.showFluid);
    GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-shallow-water");

    ImGui::BeginDisabled(!state.showFluid);
    // 장면을 바꾸면 D3D12Context가 GPU를 기다린 뒤 처음부터 다시 채웁니다.
    int scene = static_cast<int>(state.fluidScene);
    ImGui::RadioButton("Ford", &scene, 0);
    ImGui::SameLine();
    ImGui::RadioButton("Wall test", &scene, 1);
    state.fluidScene = static_cast<UINT>(scene);

    int search = state.fluidAllPairs ? 1 : 0;
    ImGui::TextUnformatted("Neighbors");
    ImGui::SameLine();
    ImGui::RadioButton("Grid", &search, 0);
    ImGui::SameLine();
    ImGui::RadioButton("All pairs", &search, 1);
    state.fluidAllPairs = search == 1;
    GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-neighbor-grid");

    int view = state.fluidParticleView ? 1 : 0;
    ImGui::TextUnformatted("Show");
    ImGui::SameLine();
    ImGui::RadioButton("Surface", &view, 0);
    ImGui::SameLine();
    ImGui::RadioButton("Particles", &view, 1);
    state.fluidParticleView = view == 1;
    GuideHelpButton::DrawAtRight(guideWindow, "feature-lab-fluid-surface");

    if (state.fluidScene == 0)
    {
        ImGui::SetNextItemWidth(150.0f);
        ImGui::SliderFloat("Flow rate", &state.fluidFlowRate, 0.05f, 0.8f, "%.2f m3/s");
    }

    if (ImGui::SmallButton("Reset water"))
    {
        requests.resetFluid = true;
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Go to water"))
    {
        requests.moveCameraToFluid = true;
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Overview"))
    {
        requests.moveCameraOverFluid = true;
    }

    ImGui::Text(
        "Particles %u (%.2f L each, %.1f m3)",
        fluid.particleCount,
        fluid.particleLiters,
        fluid.waterVolume);
    ImGui::Text("Neighbors mean %.1f, max %.0f", fluid.meanNeighbors, fluid.maxNeighbors);
    ImGui::Text("Fastest %.2f m/s", fluid.maxSpeed);
    // GPU 시간과 걸음 수는 같은 Frame의 것입니다. 화면이 120 FPS보다 빠르면 걸음이 없는 Frame도 있습니다.
    const float simulationMilliseconds = FindSectionMilliseconds(readings, SimulationSection);
    if (fluid.substeps > 0)
    {
        ImGui::Text(
            "GPU %.3f ms per step (%u in frame)",
            simulationMilliseconds / static_cast<float>(fluid.substeps),
            fluid.substeps);
    }
    else
    {
        ImGui::Text("GPU %.3f ms (no step in frame)", simulationMilliseconds);
    }
    ImGui::TextDisabled("Simulated %.1f s", fluid.seconds);

    if (fluid.isWallTest)
    {
        ImGui::Separator();
        DrawWallTest(fluid, guideWindow);
    }
    ImGui::EndDisabled();
    ImGui::EndDisabled();
}
